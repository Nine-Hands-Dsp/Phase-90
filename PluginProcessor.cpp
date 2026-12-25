#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cstring>

using namespace juce;

//==============================================================================
const std::vector<FactoryPreset>& Phase90Processor::factoryPresets()
{
    // vitesse du LFO en Hz (convertie en position du potard SPEED) / BLOCK (R28) ou SCRIPT
    static const std::vector<FactoryPreset> p {
        { "Classic Block",    0.92, true,  0 },   // potard à midi, voicing actuel
        { "Script '74",       0.70, false, 0 },   // le son doux et rond des premiers modèles
        { "Slow Lead",        0.28, false, 0 },   // balayage lent sur un son saturé
        { "Crunch Swirl",     0.40, true,  0 },   // rythmique crunch, R28 pour le mordant
        { "Slow Jet",         0.12, true,  0 },   // effet "avion" très lent
        { "Funk Rhythm",      2.20, true,  0 },   // rythmique funk en clean
        { "Fast Warble",      4.40, false, 0 },   // vitesse maxi Script
        { "Rotary Fast",      5.10, true,  0 },   // vitesse maxi Block, façon haut-parleur tournant
        { "Bass Swirl",       0.50, false, 0 },   // pour la basse (Script = moins de creux)
        { "Tempo 1/4",        0.92, true,  1 },   // un balayage par temps, calé sur le DAW
        { "Tempo 1/8 Funk",   2.20, true,  2 },   // deux balayages par temps
        { "Tempo 1/2 Swell",  0.40, false, 3 },   // un balayage tous les 2 temps
    };
    return p;
}

//==============================================================================
// voicing courant, pour afficher la vitesse du SPEED en Hz dans le DAW (le BLOCK va un peu plus vite)
static std::atomic<bool> gBlockForDisplay { true };

AudioProcessorValueTreeState::ParameterLayout Phase90Processor::createLayout()
{
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "speed", 1 }, "Speed",
        NormalisableRange<float> (0.0f, 1.0f), 0.5f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
        {
            return String (phase90::Engine::speedHz (v, gBlockForDisplay.load (std::memory_order_relaxed)), 2) + " Hz";
        })));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "block", 1 }, "Voicing - Script / Block", true,
        AudioParameterBoolAttributes().withStringFromValueFunction ([] (bool v, int) { return v ? String ("BLOCK") : String ("SCRIPT"); })));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "on", 1 }, "Effect On", true));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "syncdiv", 1 }, "Tempo Sync",
                                                          StringArray { "Off", "1/4", "1/8", "1/2" }, 0));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "stereo", 1 }, "Stereo Spread", false));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "ticklfo", 1 }, "Speed Ring Follows LFO", true));
    p.push_back (std::make_unique<AudioParameterInt>  (ParameterID { "midichan", 1 }, "MIDI Channel", 0, 16, 0));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "ccmomentary", 1 }, "Footswitch CC Momentary", false));
    return { p.begin(), p.end() };
}

Phase90Processor::Phase90Processor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  AudioChannelSet::stereo(), true)
                        .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Phase90State", createLayout())
{
    rSpeed = apvts.getRawParameterValue ("speed");
    rBlock = apvts.getRawParameterValue ("block");
    rOn = apvts.getRawParameterValue ("on");
    rSyncDiv = apvts.getRawParameterValue ("syncdiv");
    rStereo = apvts.getRawParameterValue ("stereo");
    rMidiChan = apvts.getRawParameterValue ("midichan");
    rCcMomentary = apvts.getRawParameterValue ("ccmomentary");
    for (int i = 0; i < numQueued; ++i) { pendingValue[i].store (0.0f); pendingSet[i].store (false); }
    startTimerHz (60);
}

Phase90Processor::~Phase90Processor() { stopTimer(); }

bool Phase90Processor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return in == out || (in == AudioChannelSet::mono() && out == AudioChannelSet::stereo());
}

void Phase90Processor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
}

//==============================================================================
String Phase90Processor::syncDivisionName (int i)
{
    static const char* n[] = { "OFF", "1/4", "1/8", "1/2" };
    return n[jlimit (0, numSyncStates - 1, i)];
}
double Phase90Processor::syncDivisionBeats (int i)
{
    static const double b[] = { 0.0, 1.0, 0.5, 2.0 };       // durée d'un cycle, en temps (noires)
    return b[jlimit (0, numSyncStates - 1, i)];
}
const char* Phase90Processor::learnName (int i)
{
    static const char* n[numLearn] = { "Bypass", "Speed", "Script / Block", "Sync Button" };
    return n[jlimit (0, numLearn - 1, i)];
}

void Phase90Processor::cycleSync()
{
    setParam ("syncdiv", (float) ((syncState() + 1) % numSyncStates));
}

//==============================================================================
void Phase90Processor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int inCh = getTotalNumInputChannels(), outCh = getTotalNumOutputChannels();
    for (int c = inCh; c < outCh; ++c) buffer.copyFrom (c, 0, buffer, 0, 0, n);   // mono -> stéréo

    // ---- MIDI : learn, CC, program change
    const int chan = (int) rMidiChan->load (std::memory_order_relaxed);
    const bool momentary = false;                   // footswitch MIDI : 127 = on / 0 = off (menu final)
    for (const auto m : midi)
    {
        const auto msg = m.getMessage();
        if (chan != 0 && msg.getChannel() != chan) continue;
        if (msg.isController())
        {
            const int cc = msg.getControllerNumber(), v = msg.getControllerValue();
            const int lt = learnTarget.load();
            if (lt >= 0)
            {
                if (lt == 1) { speedCcMin = 127; speedCcMax = 0; }          // nouvelle pedale : course a reapprendre
                (lt == 0 ? ccFoot : lt == 1 ? ccSpeed : lt == 2 ? ccVoice : ccSync).store (cc);
                lastLearned.store (lt); learnTarget.store (-1);
                continue;
            }
            if (cc == ccFoot.load())
            {
                const bool high = v >= 64;
                // bascule : on part de la valeur deja en file si elle existe, sinon de la valeur courante
                if (momentary) { if (high && ! footCcWasHigh) setParamFromAudio ("on", queuedOrCurrent ("on", rOn) > 0.5f ? 0.0f : 1.0f); }
                else setParamFromAudio ("on", high ? 1.0f : 0.0f);
                footCcWasHigh = high;
            }
            if (cc == ccSpeed.load())
            {
                // pedale d'expression : course apprise automatiquement (0 et 100 % exacts meme si la pedale
                // n'envoie que 2 a 116), petites zones mortes aux butees
                if (v < speedCcMin) speedCcMin = v;
                if (v > speedCcMax) speedCcMax = v;
                float x = speedCcMax - speedCcMin >= 24 ? (float) (v - speedCcMin) / (float) (speedCcMax - speedCcMin) : v / 127.0f;
                x = jlimit (0.0f, 1.0f, (x - 0.015f) / 0.97f);
                setParamFromAudio ("speed", x);
                pendingPresetClear.store (true);
            }
            if (cc == ccVoice.load()) { setParamFromAudio ("block", v >= 64 ? 1.0f : 0.0f); pendingPresetClear.store (true); }
            if (cc == ccSync.load())                             // chaque appui = état suivant (comme un clic)
            {
                const bool high = v >= 64;
                if (high && ! syncCcWasHigh) pendingSyncStep.fetch_add (1);
                syncCcWasHigh = high;
            }
        }
    }
    midi.clear();       // anti-gel v2 : plus de triggerAsyncUpdate() depuis l'audio, le timer vide la file

    // ---- tempo et position du DAW
    double bpm = hostBpm.load();
    double ppq = -1.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            if (pos->getIsPlaying())
                if (auto q = pos->getPpqPosition()) ppq = *q;
        }
    hostBpm.store (bpm);

    phase90::Engine::Settings st;
    st.speed = getSpeed();
    st.block = isBlock();
    gBlockForDisplay.store (st.block, std::memory_order_relaxed);
    st.on = isOn();
    st.stereoSpread = rStereo->load (std::memory_order_relaxed) > 0.5f;
    if (const int sd = syncState(); sd > 0)
    {
        const double beats = syncDivisionBeats (sd);
        st.syncHz = jlimit (0.02, 20.0, bpm / 60.0 / beats);
        if (ppq >= 0.0) st.syncPhase = ppq / beats;          // lecture en cours : balayage calé sur la grille
    }

    float* io[2] { buffer.getWritePointer (0), buffer.getWritePointer (jmin (1, outCh - 1)) };
    engine.process (io, jmin (2, outCh), n, st);

    lfoVisual.store ((float) engine.lfoNormalised());
    sweepVisual.store ((float) engine.sweepHz());
    lfoPhaseVisual.store ((float) engine.lfoPhase());
}

//==============================================================================
void Phase90Processor::setParam (const String& id, float plain)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (plain));
        p->endChangeGesture();
    }
}

// Anti-gel v2 (NINE HANDS | DSP) : jamais d'appel a l'hote (setValueNotifyingHost) ni de triggerAsyncUpdate()
// depuis le thread audio. Le MIDI met la valeur en file ; ce timer (thread de messages, 60 Hz) la transmet.
const char* Phase90Processor::queuedId (int i)
{
    static const char* ids[numQueued] = { "speed", "block", "on" };
    return ids[jlimit (0, numQueued - 1, i)];
}

void Phase90Processor::setParamFromAudio (const char* id, float plain)
{
    for (int i = 0; i < numQueued; ++i)
        if (std::strcmp (id, queuedId (i)) == 0)
        {
            pendingValue[i].store (plain, std::memory_order_relaxed);
            pendingSet[i].store (true, std::memory_order_release);
            return;
        }
}

float Phase90Processor::queuedOrCurrent (const char* id, std::atomic<float>* current) const
{
    for (int i = 0; i < numQueued; ++i)
        if (std::strcmp (id, queuedId (i)) == 0 && pendingSet[i].load (std::memory_order_acquire))
            return pendingValue[i].load (std::memory_order_relaxed);
    return current->load (std::memory_order_relaxed);
}

void Phase90Processor::timerCallback()
{
    if (pendingPresetClear.exchange (false)) currentPreset = NineHandsPresets::editedIndex;
    for (int i = 0; i < numQueued; ++i)
        if (pendingSet[i].exchange (false, std::memory_order_acquire))
            setParam (queuedId (i), pendingValue[i].load (std::memory_order_relaxed));
    const int ss = pendingSyncStep.exchange (0);
    for (int i = 0; i < ss; ++i) cycleSync();
    const int pg = pendingProgram.exchange (-1);
    if (pg >= 0 && pg < getNumPrograms()) setCurrentProgram (pg);
}

//==============================================================================
int Phase90Processor::getNumPrograms() { return (int) factoryPresets().size(); }

const String Phase90Processor::getProgramName (int i)
{
    if (isPositiveAndBelow (i, (int) factoryPresets().size())) return factoryPresets()[(size_t) i].name;
    return {};
}

void Phase90Processor::setCurrentProgram (int i)
{
    if (! isPositiveAndBelow (i, (int) factoryPresets().size())) return;
    currentProgram = i;
    const auto& p = factoryPresets()[(size_t) i];
    applyPreset ((float) phase90::Engine::posForHz (p.hz, p.block), p.block, p.sync);
    currentPreset = i;
    presets.noteFactory (i);
    presetCounter.fetch_add (1);
}

void Phase90Processor::applyPreset (float speed, bool block, int sync)
{
    setParam ("speed", speed);
    setParam ("block", block ? 1.0f : 0.0f);
    setParam ("syncdiv", (float) jlimit (0, numSyncStates - 1, sync));
    setParam ("on", 1.0f);
}

//==============================================================================
void Phase90Processor::readPreset (const juce::XmlElement& x)
{
    applyPreset ((float) x.getDoubleAttribute ("speed", 0.5), x.getBoolAttribute ("block", true), x.getIntAttribute ("sync", 0));
}

void Phase90Processor::writePreset (juce::XmlElement& x) const
{
    x.setAttribute ("speed", (double) getSpeed());
    x.setAttribute ("block", isBlock());
    x.setAttribute ("sync", syncState());
}

//==============================================================================
void Phase90Processor::getStateInformation (MemoryBlock& dest)
{
    auto state = apvts.copyState();
    std::unique_ptr<XmlElement> xml (state.createXml());
    xml->setAttribute ("ccFoot", ccFoot.load());
    xml->setAttribute ("ccSpeed", ccSpeed.load());
    xml->setAttribute ("ccVoice", ccVoice.load());
    xml->setAttribute ("ccSync", ccSync.load());
    xml->setAttribute ("currentPreset", currentPreset.load());
    presets.store (*xml);
    xml->setAttribute ("program", currentProgram);
    ownSize.save (*xml);
    copyXmlToBinary (*xml, dest);
}

void Phase90Processor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        ownSize.load (*xml);
        if (xml->hasTagName (apvts.state.getType()))
        {
            ccFoot = xml->getIntAttribute ("ccFoot", -1);
            ccSpeed = xml->getIntAttribute ("ccSpeed", -1);
            ccVoice = xml->getIntAttribute ("ccVoice", -1);
            ccSync = xml->getIntAttribute ("ccSync", -1);
            // anciens projets (< 1.4.1) : ancienne table d'usine CC 80-83 jamais modifiée -> plus aucune assignation
            if (xml->getIntAttribute ("ccFoot", 80) == 80 && xml->getIntAttribute ("ccSpeed", 81) == 81
                && xml->getIntAttribute ("ccVoice", 82) == 82 && xml->getIntAttribute ("ccSync", 83) == 83)
            { ccFoot = -1; ccSpeed = -1; ccVoice = -1; ccSync = -1; }
            currentPreset = presets.restoreNamed (*xml, xml->getStringAttribute ("presetName"), (int) factoryPresets().size(), [] (int i) { return factoryPresets()[(size_t) i].name; });
            currentProgram = xml->getIntAttribute ("program", 0);
            apvts.replaceState (ValueTree::fromXml (*xml));
            presetCounter.fetch_add (1);
        }
    }
}

AudioProcessorEditor* Phase90Processor::createEditor() { return new Phase90Editor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Phase90Processor(); }
