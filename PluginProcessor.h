#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Phase90Engine.h"
#include "NineHandsPresets.h"
#include "NineHandsSize.h"

namespace p9ui
{
// pedale simple NINE HANDS | DSP (Echoflex, Holyverb, Screamer, Small Tone) : ouverture par defaut 493 px (« 60 % »,
// = taille minimale), 75 % = 719 px, 100 % = 958 px, jusqu'a 150 %
constexpr int heightDefault = 493, height75 = 719, height100 = 958, heightMax = 1437;
constexpr int numSizes = 3;
constexpr int sizeHeights[numSizes] = { heightDefault, height75, height100 };
}

struct FactoryPreset { const char* name; double hz; bool block; int sync; };

class Phase90Processor : public juce::AudioProcessor,
                         private juce::Timer
{
public:
    Phase90Processor();
    ~Phase90Processor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Phase 90"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.01; }

    // presets usine = programmes VST3 (menu déroulant de presets de la fenêtre du DAW)
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // ----- presets
    static const std::vector<FactoryPreset>& factoryPresets();
    std::atomic<int> currentPreset { 0 };    // 0.. usine, puis userIndex / editedIndex de NineHandsPresets.h
    void applyPreset (float speed, bool block, int sync);
    void writePreset (juce::XmlElement&) const;        // presets du dossier choisi (NineHandsPresets.h)
    void readPreset (const juce::XmlElement&);

    // ----- MIDI
    std::atomic<int> ccFoot { -1 }, ccSpeed { -1 }, ccVoice { -1 }, ccSync { -1 };   // aucun CC par défaut (MIDI Learn)
    std::atomic<int> learnTarget { -1 };      // 0 foot, 1 speed, 2 script/block, 3 sync
    static constexpr int numLearn = 4;
    static const char* learnName (int i);
    std::atomic<int>& ccOf (int i) { return i == 0 ? ccFoot : i == 1 ? ccSpeed : i == 2 ? ccVoice : ccSync; }
    void clearMidi() { ccFoot = -1; ccSpeed = -1; ccVoice = -1; ccSync = -1; }
    std::atomic<int> presetCounter { 0 };    // incremente a chaque chargement de preset (la barre de presets reste affichee)
    NineHandsPresets::Library presets { JucePlugin_Name, [this] (juce::XmlElement& x) { writePreset (x); }, [this] (const juce::XmlElement& x) { readPreset (x); },
                                        [this] { currentPreset = NineHandsPresets::userIndex; ++presetCounter; }, [] (NineHandsPresets::Library& l) { l.importSlots (l.appData().getChildFile ("Phase 90").getChildFile ("user_presets.xml")); } };
    std::atomic<int> lastLearned { -1 };      // pour l'affichage
    NineHandsSize::OwnSize ownSize;          // taille choisie pour cette fenêtre, enregistrée avec le projet

    // ----- infos pour l'interface
    std::atomic<float> lfoVisual { 0.5f }, sweepVisual { 1000.0f };
    std::atomic<double> hostBpm { 120.0 };
    std::atomic<float> lfoPhaseVisual { 0.0f };
    // bouton SYNC : 0 = OFF (SPEED en Hz), 1 = 1/4, 2 = 1/8, 3 = 1/2 (un cycle complet du balayage par division)
    static juce::String syncDivisionName (int i);
    static double syncDivisionBeats (int i);
    static constexpr int numSyncStates = 4;
    int syncState() const { return juce::jlimit (0, numSyncStates - 1, (int) rSyncDiv->load (std::memory_order_relaxed)); }
    void cycleSync();                         // OFF -> 1/4 -> 1/8 -> 1/2 -> OFF (thread de l'interface)

    bool isOn() const      { return rOn->load (std::memory_order_relaxed) > 0.5f; }
    bool isBlock() const   { return rBlock->load (std::memory_order_relaxed) > 0.5f; }
    float getSpeed() const { return rSpeed->load (std::memory_order_relaxed); }
    double speedHz() const { return phase90::Engine::speedHz (getSpeed(), isBlock()); }

private:
    // Anti-gel v2 : pointeurs de parametres obtenus une fois (constructeur), aucune recherche par chaine
    // dans le thread audio ; les changements venant du MIDI sont mis en file et transmis a l'hote par
    // un timer du thread de messages (60 Hz), jamais depuis le thread audio.
    std::atomic<float> *rSpeed = nullptr, *rBlock = nullptr, *rOn = nullptr, *rSyncDiv = nullptr,
                       *rStereo = nullptr, *rMidiChan = nullptr, *rCcMomentary = nullptr;
    void timerCallback() override;
    void setParam (const juce::String& id, float plainValue);
    void setParamFromAudio (const char* id, float plain);
    float queuedOrCurrent (const char* id, std::atomic<float>* current) const;
    static constexpr int numQueued = 3;
    static const char* queuedId (int i);
    std::atomic<float> pendingValue[numQueued];
    std::atomic<bool>  pendingSet[numQueued];

    phase90::Engine engine;
    int currentProgram = 0;

    // changements venant du MIDI (thread audio) appliqués sur le thread de l'interface (timer)
    std::atomic<int> pendingSyncStep { 0 }, pendingProgram { -1 };
    std::atomic<bool> pendingPresetClear { false };   // un CC a modifié le réglage : le nom de preset s'efface
    bool footCcWasHigh = false, syncCcWasHigh = false;
    int speedCcMin = 127, speedCcMax = 0;      // course de la pedale d'expression (apprise)

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Phase90Processor)
};
