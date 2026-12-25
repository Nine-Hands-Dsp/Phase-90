#pragma once
// ============================================================================
//  Phase 90 (NINE HANDS | DSP) — moteur DSP (C++17 pur, sans JUCE : testé seul par dsp_test.cpp)
// Modèle"composant par composant" Phase 90 :
//   ENTRÉE : buffer à gain unité, polarisé sur la référence 5.1 V (Zener D2) ;
//            liaison C5 0.01 µF / 470k -> passe-haut ≈ 34 Hz.
//   DÉPHASAGE : 4 cellules passe-tout identiques (ampli-op inverseur 10k/10k,
//            réseau RC sur l'entrée +) : C = 47 nF, R = 24k en parallèle avec la
//            résistance drain-source d'un JFET 2N5952 (résistance variable).
//            H(s) = -(1 - sRC)/(1 + sRC) : 0 à -180° par cellule, 720° au total
//            -> 2 encoches (déphasages de 180° et 540°) à 0.414·fc et 2.414·fc.
//            JFET coupé (VGS < VP) : R = 24k -> fc = 141 Hz, encoches 58 Hz / 340 Hz.
//            JFET conducteur : rDS ≈ Ron / (1 - VGS/VP) -> fc monte à ~5.5 kHz.
//   LFO : trigger de Schmitt + intégrateur, C7 = 0.01 µF, potard SPEED 470k
//            (courbe log) : triangle ≈ 0.1 Hz … 4.5 Hz (Script) / 5.2 Hz (Block).
//            Le triangle est appliqué aux grilles (source à 5.1 V) ; comme rDS est
//            hyperbolique en VGS, la fréquence de coupure suit une courbe
//            asymétrique : long passage dans les aigus, plongée rapide dans les graves
//            (le "swoosh" typique du Phase 90).
//   R28 (BLOCK, 1977+) : 24k de la sortie de la 4e cellule vers l'entrée de la 2e
//            (gain 10k / 24k) -> réinjection : résonance, bosse de ~ +4 dB dans les
//            médiums entre les encoches, balayage plus "agressif". Absente sur le SCRIPT (1974).
//   MIX : sec + déphasé à parts égales (R8 = R16 = 150k), sortie PNP, passe-haut 22 Hz.
// ============================================================================
#include <cmath>
#include <cstdint>
#include <algorithm>

namespace phase90
{
constexpr double kPi = 3.14159265358979323846;

//------------------------------------------------------------------------------
struct OnePoleHP          // passe-haut du 1er ordre (liaisons capacitives)
{
    double a = 0, x1 = 0, y1 = 0;
    void set (double fs, double fc) { const double rc = 1.0 / (2 * kPi * fc); a = rc / (rc + 1.0 / fs); }
    inline double process (double x) { const double y = a * (y1 + x - x1); x1 = x; y1 = y; return y; }
    void reset() { x1 = y1 = 0; }
};

//------------------------------------------------------------------------------
// JFET 2N5952 en résistance variable (région ohmique), coupure adoucie près de VP
struct Jfet
{
    double ron = 400.0;     // rDS à VGS = 0
    double vp  = -2.4;      // tension de pincement
    inline double onFactor (double vgs) const       // 1 a VGS = 0, ~0 au pincement (coude arrondi)
    {
        const double u = 1.0 - vgs / vp;
        constexpr double k = 28.0;
        return u > 0.4 ? u : std::log1p (std::exp (k * u)) / k;
    }
    inline double rds (double vgs) const { return ron / std::max (onFactor (vgs), 1.0e-9); }
};

//------------------------------------------------------------------------------
// Cellule passe-tout (TPT / transformée bilinéaire avec pré-distorsion, R variable à chaque échantillon)
//   y = x - 2·LP(x - inject)   (inject = a·f : réinjection éventuelle de R28 vers le nœud +)
struct AllpassStage
{
    double s = 0;        // etat de l'integrateur (tension du condensateur)
    double vds = 0;      // tension aux bornes de la resistance variable (noeud +) au dernier echantillon
    // y = a * x + b pour le G donne (sert a resoudre la boucle de R28 sans retard d'un echantillon)
    inline void affine (double G, double& a, double& b) const { a = 1.0 - 2.0 * G; b = -2.0 * (1.0 - G) * s; }
    inline double process (double x, double G)
    {
        const double v = (x - s) * G;
        const double lp = v + s;
        s = lp + v;
        vds = x - lp;                // le JFET (en parallele avec 24k) voit la partie passe-haut du signal
        return x - 2.0 * lp;         // inverseur : -1 en continu, +1 en haut du spectre
    }
    void reset() { s = 0; vds = 0; }
};

//------------------------------------------------------------------------------
// Potard SPEED 470k log + résistance série -> fréquence du LFO
inline double speedPotResistance (double pos01)
{
    pos01 = std::clamp (pos01, 0.0, 1.0);
    // piste "audio" (log 10 %) parcourue à l'envers : sens horaire = plus rapide
    const double p = 1.0 - pos01;
    return 470.0e3 * (std::pow (10.0, 2.0 * p) - 1.0) / 99.0;
}

class Engine
{
public:
    struct Settings
    {
        double speed = 0.5;         // position du potard 0 … 1
        bool block = true;          // true = BLOCK (R28 présente), false = SCRIPT '74
        bool on = true;             // footswitch
        bool stereoSpread = false;  // LFO du canal droit en opposition (option, l'original est mono)
        double syncHz = 0.0;        // > 0 : fréquence du LFO imposée (synchro tempo)
        double syncPhase = -1.0;    // >= 0 : phase du LFO (0 … 1) calée sur la position du DAW en début de bloc
        double lfoHold = -1.0;      // >= 0 : LFO figé à cette valeur (tests / mesures)
    };

    static constexpr double C = 47.0e-9, Rpar = 24.0e3, Rf = 24.0e3;
    // excursion du triangle sur les grilles (trimmer regle) : SCRIPT = pont 3,9M / 1M entre le LFO et la polarisation,
    // BLOCK = pont 2,1M / 750k (rapport 0,263 contre 0,204) : balayage ~29 % plus large autour du meme point de repos
    static constexpr double VgsTop = -0.80, VgsBottom = -2.55;     // SCRIPT
    static constexpr double kBlockSwing = (0.75 / 2.85) / (1.0 / 4.9);
    static constexpr double kVgsMid = 0.5 * (VgsTop + VgsBottom), kVgsHalf = 0.5 * (VgsBottom - VgsTop);
    static constexpr double kVolt = 0.5;          // 0 dBFS = 0,5 V crete sur les noeuds du circuit (niveau guitare)
    static constexpr double kSeriesScript = 10.9e3, kSeriesBlock = 9.3e3;
    static constexpr double kLfoK = 0.1 * (470.0e3 + 10.9e3);      // Hz·ohm (C7 = 0.01 µF + seuils du trigger)

    static double speedHz (double pos, bool block)
    {
        return kLfoK / ((block ? kSeriesBlock : kSeriesScript) + speedPotResistance (pos));
    }
    // inverse (pour les presets exprimés en Hz)
    static double posForHz (double hz, bool block)
    {
        const double R = kLfoK / hz - (block ? kSeriesBlock : kSeriesScript);
        const double v = std::clamp (R / 470.0e3 * 99.0 + 1.0, 1.0, 100.0);
        return std::clamp (1.0 - std::log10 (v) / 2.0, 0.0, 1.0);
    }

    void prepare (double sampleRate, int /*maxBlock*/)
    {
        fs = sampleRate;
        for (auto& ch : chans)
        {
            ch.hpIn.set (fs, 34.0); ch.hpOut.set (fs, 22.0);
            ch.hpIn.reset(); ch.hpOut.reset();
            for (auto& st : ch.ap) st.reset();
        }
        // 4 JFET non appariés (dispersion de fabrication, comme une vraie pédale)
        const double ronK[4] { 1.00, 1.06, 0.95, 1.03 };
        const double vpK[4]  { -2.40, -2.33, -2.47, -2.42 };
        for (int i = 0; i < 4; ++i) { fets[i].ron = 400.0 * ronK[i]; fets[i].vp = vpK[i]; }
        mix = 1.0; phase = 0.25; hz = speedHz (0.5, true); fbAmt = 1.0;
    }

    // fréquence de coupure d'une cellule pour une tension de grille donnée
    double cutoffHz (int stage, double vgs) const
    {
        const double r = fets[stage].rds (vgs);
        const double R = r * Rpar / (r + Rpar);
        return 1.0 / (2 * kPi * R * C);
    }
    // triangle (0 … 1) -> VGS (swing 0 = SCRIPT, 1 = BLOCK ; valeurs intermediaires pendant le fondu du voicing)
    static double vgsFromLfo (double t01, double swing01 = 0.0)
    {
        const double k = 1.0 + (kBlockSwing - 1.0) * swing01;
        return kVgsMid + kVgsHalf * k * (2.0 * t01 - 1.0);
    }

    void process (float* const* io, int nCh, int n, const Settings& st)
    {
        const double targetHz = st.syncHz > 0.0 ? st.syncHz : speedHz (st.speed, st.block);
        const double hCoef = std::exp (-1.0 / (0.030 * fs));          // potard : pas de saut de vitesse
        const double fbTarget = st.block ? 1.0 : 0.0;
        const double fbCoef = std::exp (-1.0 / (0.020 * fs));
        const double mixTarget = st.on ? 1.0 : 0.0;
        const double mixStep = 1.0 / (0.008 * fs);
        const double gMaxArg = kPi * 0.49;                             // garde-fou sous Nyquist
        if (st.syncHz > 0.0 && st.syncPhase >= 0.0)
        {
            phase = st.syncPhase - std::floor (st.syncPhase);          // le balayage suit la grille du DAW
            hz = targetHz;
        }

        for (int i = 0; i < n; ++i)
        {
            hz = targetHz + (hz - targetHz) * hCoef;
            fbAmt = fbTarget + (fbAmt - fbTarget) * fbCoef;            // sert aussi de fondu SCRIPT <-> BLOCK
            drift += (rnd() * 2.0 - 1.0) * 0.0004; drift *= 0.9995;
            phase += hz * (1.0 + drift * 0.02) / fs;
            if (phase >= 1.0) phase -= 1.0;
            const double round = kRoundScript + (kRoundBlock - kRoundScript) * fbAmt;
            const double triL = st.lfoHold >= 0.0 ? st.lfoHold : tri (phase, round);
            const double triR = st.lfoHold >= 0.0 ? st.lfoHold : (st.stereoSpread ? tri (std::fmod (phase + 0.5, 1.0), round) : triL);
            lfoVis = triL;

            if (mix < mixTarget) mix = std::min (mixTarget, mix + mixStep);
            else if (mix > mixTarget) mix = std::max (mixTarget, mix - mixStep);
            const double outGain = kGainScript + (kGainBlock - kGainScript) * fbAmt;
            const double kf = kFbSign * fbAmt * (10.0e3 / Rf);         // R28 sur l'entree inverseuse de la 2e cellule

            for (int c = 0; c < nCh && c < 2; ++c)
            {
                auto& ch = chans[c];
                const double vgs = vgsFromLfo (c == 0 ? triL : triR, fbAmt);
                double G[4];
                for (int k = 0; k < 4; ++k)
                {
                    // JFET en region ohmique : la conductance depend aussi de VDS (Id = K[2(VGS-VP)VDS - VDS^2]),
                    // d'ou la legere distorsion "vivante" du circuit quand le niveau monte
                    const double u = fets[k].onFactor (vgs);
                    const double ov = -fets[k].vp * u;                  // VGS - VP (V)
                    const double m = std::clamp (1.0 - ch.ap[k].vds * kVolt / (2.0 * std::max (ov, 0.05)), 0.35, 1.65);
                    const double gj = m / fets[k].rds (vgs);
                    const double R = 1.0 / (gj + 1.0 / Rpar);
                    const double fc = 1.0 / (2 * kPi * R * C);
                    const double g = std::tan (std::min (kPi * fc / fs, gMaxArg));
                    G[k] = g / (1.0 + g);
                }
                if (c == 0) fcVis = cutoffHz (0, vgs);

                const double x = io[c][i];
                const double dry = ch.hpIn.process (x);
                // boucle de R28 resolue sans retard (y4 = A * y4 + B) : resonance identique a toutes les frequences d'echantillonnage
                double a1, b1, a2, b2, a3, b3, a4, b4;
                ch.ap[0].affine (G[0], a1, b1); ch.ap[1].affine (G[1], a2, b2);
                ch.ap[2].affine (G[2], a3, b3); ch.ap[3].affine (G[3], a4, b4);
                const double y1lin = a1 * dry + b1;
                const double y2open = a2 * y1lin + b2;
                const double y4 = (a4 * (a3 * y2open + b3) + b4) / (1.0 - a4 * a3 * kf);
                double y = opamp (ch.ap[0].process (dry, G[0]));
                y = opamp (ch.ap[1].process (y, G[1]) + kf * y4);
                y = opamp (ch.ap[2].process (y, G[2]));
                y = opamp (ch.ap[3].process (y, G[3]));
                const double m = 0.5 * (dry + y);                         // R8 = R16 : 50 / 50
                double out = ch.hpOut.process (m) * outGain;
                io[c][i] = (float) (x + (out - x) * mix);
            }
        }
    }

    // infos pour l'interface
    double lfoNormalised() const { return lfoVis; }          // 0 = haut du balayage, 1 = bas
    double sweepHz() const { return fcVis; }
    double currentSpeedHz() const { return hz; }
    double lfoPhase() const { return phase; }                 // 0 … 1, 0 = début d'un cycle (temps du DAW en synchro)

    static constexpr double kGainScript = 1.38, kGainBlock = 1.40;
    static constexpr double kFbSign = -1.0;
    static constexpr double kRoundScript = 0.08, kRoundBlock = 0.015;

private:
    struct Channel
    {
        OnePoleHP hpIn, hpOut;
        AllpassStage ap[4];
    };

    // triangle 0 … 1 (montee 48 % / descente 52 %, seuils du trigger de Schmitt) ; sommets arrondis sur la
    // largeur "round" (en fraction de la course) : SCRIPT (ampli-op lents) = demi-tour plus doux, BLOCK = net
    static inline double tri (double ph, double round = 0.0)
    {
        constexpr double up = 0.48;
        double t = ph < up ? ph / up : 1.0 - (ph - up) / (1.0 - up);
        if (round > 1.0e-4)
        {
            if (t < round)            t = 0.5 * round + 0.5 * t * t / round;
            else if (t > 1.0 - round) { const double d = 1.0 - t; t = 1.0 - (0.5 * round + 0.5 * d * d / round); }
            t = (t - 0.5 * round) / (1.0 - round);
        }
        return t;
    }
    static inline double opamp (double x)     // TL062 : saturation douce bien au-dessus du niveau guitare
    {
        constexpr double t = 2.2;
        const double a = std::abs (x);
        if (a <= t) return x;
        return std::copysign (t + 0.8 * std::tanh ((a - t) / 0.8), x);
    }
    inline double rnd() { seed = seed * 1664525u + 1013904223u; return (double) (seed >> 8) / 16777216.0; }

    double fs = 48000.0;
    Channel chans[2];
    Jfet fets[4];
    double phase = 0.25, hz = 1.0, mix = 1.0, fbAmt = 1.0, drift = 0;
    double lfoVis = 0, fcVis = 1000;
    uint32_t seed = 0x2468ACEu;
};
} // namespace phase90
