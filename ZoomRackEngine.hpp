#include <fstream>
#pragma once
#include "ZDLparser.hpp"
#include <mutex>
#include "QuadIrCab.hpp"
#include <array>
#include <cmath>
#include <cctype>
#include <memory>
#include <algorithm>
#include <string>
#include <vector>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

template <typename T>
static inline T clampVal(T v, T lo, T hi) {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

static inline std::string toUpperStr(std::string s) {
    for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

class IZoomEffectDSP {
public:
    virtual ~IZoomEffectDSP() = default;
    virtual void prepare(double sampleRate) = 0;
    virtual void reset() = 0;
    virtual void setParameter(int index, int32_t value) = 0;
    virtual void process(float* left, float* right, int numSamples) = 0;
};
#include "NamCoreAdapter.hpp"

class BypassEffectDSP : public IZoomEffectDSP {
public:
    void prepare(double) override {}
    void reset() override {}
    void setParameter(int, int32_t) override {}
    void process(float*, float*, int) override {}
};

// Univerzális ZDL DSP motor, amely a ZDL fájl paraméterei és neve alapján
// valós idejű erősítő/drive, EQ, vibrato/chorus/tremolo és delay/reverb feldolgozást végez.
class UniversalZdlDSP : public IZoomEffectDSP {
public:
    static constexpr int kDelayBufSize = 65536; // ~1.4 mp @ 44.1kHz

    explicit UniversalZdlDSP(const ZdlEffectMetadata& meta) : fMeta(meta) {
        std::string ename = toUpperStr(meta.effectName);

        fHasAmpOrDrive = (ename.find("FD ") != std::string::npos ||
                          ename.find("UK ") != std::string::npos ||
                          ename.find("VX ") != std::string::npos ||
                          ename.find("OR ") != std::string::npos ||
                          ename.find("VIBRO") != std::string::npos ||
                          ename.find("AMP") != std::string::npos ||
                          ename.find("PRE") != std::string::npos ||
                          ename.find("DRIVE") != std::string::npos ||
                          ename.find("DRV") != std::string::npos ||
                          ename.find("DIST") != std::string::npos ||
                          ename.find("FUZZ") != std::string::npos ||
                          ename.find("MUFF") != std::string::npos ||
                          ename.find("DIRT") != std::string::npos ||
                          ename.find("OVERDRIVE") != std::string::npos ||
                          ename.find("BOOST") != std::string::npos ||
                          ename.find("SQUEAK") != std::string::npos ||
                          ename.find("BG ") != std::string::npos ||
                          ename.find("BGN") != std::string::npos ||
                          ename.find("MS ") != std::string::npos ||
                          ename.find("TW ") != std::string::npos ||
                          ename.find("DZ ") != std::string::npos ||
                          ename.find("MATCH") != std::string::npos ||
                          ename.find("CAROL") != std::string::npos ||
                          ename.find("SUPRO") != std::string::npos ||
                          ename.find("HIWATT") != std::string::npos ||
                          ename.find("HW ") != std::string::npos ||
                          ename.find("SVT") != std::string::npos ||
                          ename.find("B15") != std::string::npos ||
                          ename.find("AG ") != std::string::npos ||
                          ename.find("SM ") != std::string::npos ||
                          ename.find("MB ") != std::string::npos ||
                          ename.find("DARK") != std::string::npos);
        fIsHiGain = (ename.find("7TH") != std::string::npos || ename.find("HEAVEN") != std::string::npos || ename.find("RECT") != std::string::npos || ename.find("DZ") != std::string::npos || ename.find("ALIEN") != std::string::npos || ename.find("REVO") != std::string::npos || ename.find("METAL") != std::string::npos || ename.find("5150") != std::string::npos || ename.find("BG ") != std::string::npos || ename.find("BGN") != std::string::npos || ename.find("MS ") != std::string::npos || ename.find("KRANK") != std::string::npos || ename.find("ENGL") != std::string::npos || ename.find("KRAMP") != std::string::npos || ename.find("XTC") != std::string::npos || ename.find("BOG") != std::string::npos || ename.find("TREAD") != std::string::npos || ename.find("OR ") != std::string::npos);

        fHasModulation = (ename.find("VIBR") != std::string::npos ||
                          ename.find("CHOR") != std::string::npos ||
                          ename.find("FLANG") != std::string::npos ||
                          ename.find("PHAS") != std::string::npos ||
                          ename.find("TREM") != std::string::npos ||
                          ename.find("MOD") != std::string::npos ||
                          ename.find("CE-") != std::string::npos ||
                          ename.find("CLONE") != std::string::npos);

        fHasGate = (ename.find("ZNR") != std::string::npos || ename.find("GATE") != std::string::npos || ename.find("NOISE") != std::string::npos);
        fHasDelay = (ename.find("DELAY") != std::string::npos || ename.find("ECHO") != std::string::npos || ename.find("TAPE") != std::string::npos);
        fHasReverb = (ename.find("CHAMB") != std::string::npos || ename.find("CHURCH") != std::string::npos || ename.find("ARENA") != std::string::npos || ename.find("CAVE") != std::string::npos || ename.find("AIR") != std::string::npos || ename.find("EARLY") != std::string::npos || ename.find("TILED") != std::string::npos || ename.find("MODRV") != std::string::npos || ename.find("SPACE") != std::string::npos ||
                           ename.find("ECHO") != std::string::npos ||
                           ename.find("REV") != std::string::npos ||
                           ename.find("HALL") != std::string::npos ||
                           ename.find("ROOM") != std::string::npos ||
                           ename.find("SPRING") != std::string::npos ||
                           ename.find("PLATE") != std::string::npos ||
                           ename.find("HD ") != std::string::npos);

        if (fHasGate) { fHasAmpOrDrive = false; fHasModulation = false; fHasDelay = false; fHasReverb = false; }
        fNormParams.fill(0.5f);
        for (size_t i = 0; i < meta.parameters.size() && i < 12; ++i) {
            std::string pname = toUpperStr(meta.parameters[i].name);
            if (pname.find("GAIN") != std::string::npos || pname.find("DRIVE") != std::string::npos ||
                pname.find("TUBE") != std::string::npos || pname.find("THRST") != std::string::npos) {
                fHasAmpOrDrive = true;
            }
            if (pname.find("DEPTH") != std::string::npos || pname.find("RATE") != std::string::npos ||
                pname.find("SPEED") != std::string::npos || pname.find("VIB") != std::string::npos ||
                pname.find("CHOIR") != std::string::npos || pname.find("PACE") != std::string::npos) {
                fHasModulation = true;
            }
            if (!fHasGate && (pname.find("TIME") != std::string::npos || pname.find("DECAY") != std::string::npos ||
                pname.find("F.B") != std::string::npos || pname.find("FB") != std::string::npos ||
                pname.find("DWELL") != std::string::npos)) {
                if (pname.find("DECAY")!=std::string::npos || pname.find("DWELL")!=std::string::npos || pname.find("PREDLY")!=std::string::npos) fHasReverb = true; else if (!fHasReverb) fHasDelay = true;
            }
        }

        // Ha egyik kategóriába sem esett bele, alapból enyhe karakter + szűrő + moduláció engedélyezve
        // Auto-Drive fallback kikapcsolva a tiszta effektek (ZNR/EQ) miatt
    }

    void prepare(double sr) override {
        fSr = (sr > 0.0) ? static_cast<float>(sr) : 44100.0f;
        reset();
    }

    void reset() override {
        std::fill(std::begin(fDelayL), std::end(fDelayL), 0.0f);
        std::fill(std::begin(fDelayR), std::end(fDelayR), 0.0f);
        for(int c=0;c<4;++c){std::fill(std::begin(fRevCombL[c]),std::end(fRevCombL[c]),0.0f);std::fill(std::begin(fRevCombR[c]),std::end(fRevCombR[c]),0.0f);fRevCombPosL[c]=fRevCombPosR[c]=0;fRevCombLpL[c]=fRevCombLpR[c]=0.0f;}
        for(int a=0;a<2;++a){std::fill(std::begin(fRevApL[a]),std::end(fRevApL[a]),0.0f);std::fill(std::begin(fRevApR[a]),std::end(fRevApR[a]),0.0f);fRevApPosL[a]=fRevApPosR[a]=0;}
        fWritePos = 0;
        fLfoPhase = 0.0f;
        for (int c = 0; c < 2; ++c) {
            fLpTone[c] = fLowState[c] = fMidState[c] = fCabLp[c] = fCabHp[c] = fEnv[c] = 0.0f;
        }
    }

    void setParameter(int index, int32_t value) override {
        if (index < 0 || index >= static_cast<int>(fMeta.parameters.size()) || index >= 12) return;
        const auto& pm = fMeta.parameters[index];
        float span = static_cast<float>(pm.maxVal - pm.minVal);
        float norm = (span > 0.0f) ? clampVal((value - pm.minVal) / span, 0.0f, 1.0f) : 0.5f;
        fNormParams[index] = norm;
        updateInternalControls();
    }

    void process(float* left, float* right, int frames) override {
        float* chans[2] = { left, right };

        const float preGain = fHasAmpOrDrive ? (2.2f + std::pow(fDrive, 1.35f) * 26.0f + fTube * 8.0f) : (1.0f + fDrive * 2.0f);
        const float asymBias = 0.06f + fTube * 0.24f;
        const float toneCut = clampVal(0.08f + fTone * 0.68f, 0.04f, 0.88f);
        const float lowCoeff = clampVal(220.0f * 6.283185f / fSr, 0.005f, 0.4f);
        const float midCoeff = clampVal(1150.0f * 6.283185f / fSr, 0.02f, 0.7f);
        const float cabLpCoeff = clampVal(6500.0f * 6.283185f / fSr, 0.15f, 0.92f);
        const float cabHpCoeff = clampVal(85.0f * 6.283185f / fSr, 0.002f, 0.1f);

        const float lfoHz = 0.25f + fModRate * 8.5f;
        const float modDelayBase = (0.004f + fModDepth * 0.008f) * fSr;
        const float modDelaySwing = (fModDepth * 0.0035f) * fSr;

        const float echoSamples = (0.04f + fDelayTime * 0.55f) * fSr;
        const float feedback = clampVal(fDelayFb * 0.78f, 0.0f, 0.85f);
        const float revFb = clampVal(0.68f + fReverbDecay * 0.27f, 0.60f, 0.96f);
        const float revDamp = clampVal(0.18f + (1.0f - fTone) * 0.55f, 0.10f, 0.75f);
        const float preDlySamples = (0.002f + fPreDelay * 0.075f) * fSr;
        const float srScale = fSr / 44100.0f;
        const int combLenL[4] = { std::max(64, std::min(2040, (int)(1116*srScale))), std::max(64, std::min(2040, (int)(1188*srScale))), std::max(64, std::min(2040, (int)(1277*srScale))), std::max(64, std::min(2040, (int)(1356*srScale))) };
        const int combLenR[4] = { std::max(64, std::min(2040, (int)(1139*srScale))), std::max(64, std::min(2040, (int)(1211*srScale))), std::max(64, std::min(2040, (int)(1300*srScale))), std::max(64, std::min(2040, (int)(1379*srScale))) };
        const int apLenL[2] = { std::max(32, std::min(600, (int)(556*srScale))), std::max(32, std::min(600, (int)(441*srScale))) };
        const int apLenR[2] = { std::max(32, std::min(600, (int)(579*srScale))), std::max(32, std::min(600, (int)(464*srScale))) };
        const float outGain = fHasGate ? 1.0f : (fLevel * 1.8f);

        for (int i = 0; i < frames; ++i) {
            // --- V4 LO-FI ENGINE (PRO) ---
            if (fSampleRate < 0.99f) {
                fShtPhase += (0.01f + fSampleRate * 0.99f);
                if (fShtPhase >= 1.0f) { fShtPhase -= 1.0f; fShtL = chans[0][i]; fShtR = chans[1][i]; }
                chans[0][i] = fShtL; chans[1][i] = fShtR;
            }
            if (fBits < 0.99f) {
                float bit_depth = 5.0f + fBits * 19.0f; // 5 es 24 bit kozott finoman! Nincs nema csond!
                float st = std::pow(2.0f, bit_depth);
                chans[0][i] = std::round(chans[0][i] * st) / st;
                chans[1][i] = std::round(chans[1][i] * st) / st;
            }
            if (fVinyl > 0.01f) {
                fLcg = fLcg * 1664525 + 1013904223;
                float nz = (static_cast<float>(fLcg) / 4294967295.0f) * 2.0f - 1.0f;
                fVinylHiss = fVinylHiss * 0.8f + nz * 0.2f; // Meleg alap bugas
                float hiss = fVinylHiss * fVinyl * 0.01f;
                float crackle = 0.0f;
                // Tűszerű pattanás (valószínűségszámítással!)
                if ((fLcg & 0xFFFFF) < static_cast<uint32_t>(fVinyl * 1500.0f)) crackle = nz * fVinyl * 0.8f;
                chans[0][i] += hiss + crackle; chans[1][i] += hiss + crackle;
            }
            // --- V8 PING-PONG & AUTO-PAN ENGINE ---
            if (fPanWidth > 0.01f || fPingPong > 0.5f) {
                float pRate = (fPingPong > 0.5f) ? (fSr / (echoSamples * 2.0f + 1.0f)) : (0.1f + fModRate * 8.0f);
                float pDepth = (fPingPong > 0.5f) ? 0.9f : fPanWidth;
                fPanPhase += pRate / fSr;
                if (fPanPhase > 1.0f) fPanPhase -= 1.0f;
                float panLfo = std::sin(fPanPhase * 6.283185f) * pDepth;
                chans[0][i] *= (1.0f + panLfo * 0.8f);
                chans[1][i] *= (1.0f - panLfo * 0.8f);
            }
            fLfoPhase += lfoHz / fSr;
            if (fLfoPhase >= 1.0f) fLfoPhase -= 1.0f;
            const float lfoL = std::sin(2.0f * static_cast<float>(M_PI) * fLfoPhase);
            const float lfoR = std::cos(2.0f * static_cast<float>(M_PI) * fLfoPhase);

            for (int c = 0; c < 2; ++c) {
                const float dry = chans[c][i];
                float x = dry;

                // 0. Noise Gate (ZNR)
                if (fHasGate) {
                    float thresh = (fGateThresh <= 0.005f) ? 0.0f : (0.00015f + std::pow(fGateThresh, 2.2f) * 0.16f);
                    float envIn = std::fabs(x);
                    float relMs = 8.0f + fGateDecay * 420.0f;
                    float relCoeff = std::exp(-1000.0f / (relMs * fSr));
                    if (envIn > fGateEnv[c]) fGateEnv[c] = envIn;
                    else fGateEnv[c] = envIn + relCoeff * (fGateEnv[c] - envIn);
                    float targetGain = 1.0f;
                    if (thresh > 0.0f && fGateEnv[c] < thresh) {
                        float ratio = fGateEnv[c] / thresh;
                        targetGain = ratio * ratio * ratio * ratio;
                    }
                    float smoothCoeff = (targetGain > fGateGain[c]) ? 0.04f : (1.0f - relCoeff);
                    fGateGain[c] += smoothCoeff * (targetGain - fGateGain[c]);
                    x *= fGateGain[c];
                }

                // 1. Erosito / Csoves telites / Drive szekcio (dinamikatartomany-megorzo fokozatok)
                if (fHasAmpOrDrive) {
                    float hpf = x - fEnv[c]; // Pre-amp feszesito melyvagas
                    fEnv[c] += (fIsHiGain ? 0.14f : 0.07f) * hpf;
                    x = hpf;

                    if (fIsHiGain) {
                        float stageGain = preGain * (1.8f + fDrive * 2.6f);
                        x *= stageGain;
                        float b1 = x + asymBias * 0.6f;
                        x = std::tanh(b1 * (1.1f + fDrive * 1.4f)) - std::tanh(asymBias * 0.6f);
                        x = std::tanh(x * (1.1f + fDrive * 2.8f));
                        x = std::atan(x * (1.1f + fTube * 1.6f)) * 0.72f;
                    } else {
                        x *= (preGain * 1.35f);
                        float dynBias = asymBias * (0.5f + 0.5f * std::min(1.0f, std::fabs(x)));
                        float biased = x + dynBias;
                        float s1 = std::tanh(biased * (0.85f + fDrive * 1.65f + fTube * 0.75f)) - std::tanh(dynBias);
                        float s2 = std::atan(s1 * (1.0f + fDrive * 1.8f)) * 0.76f;
                        float blend = clampVal(fDrive * 1.15f, 0.0f, 1.0f);
                        x = s1 * (1.0f - blend) + s2 * blend;
                    }
                }

                // 2. Tone & 3-sávos EQ szekció
                fLpTone[c] += (x - fLpTone[c]) * toneCut;
                float eq = fLpTone[c];

                fLowState[c] += (eq - fLowState[c]) * lowCoeff;
                fMidState[c] += (eq - fMidState[c]) * midCoeff;

                const float lowBand  = fLowState[c];
                const float midBand  = fMidState[c] - fLowState[c];
                const float highBand = eq - fMidState[c];

                eq += lowBand  * (fBass - 0.5f) * 1.6f
                    + midBand  * (fMid  - 0.5f) * 1.6f
                    + highBand * (fTreble - 0.5f) * 1.6f;

                // Hangfal (Cabinet) szimuláció erősítő modellekhez
                if (fHasAmpOrDrive) {
                    fCabHp[c] += (eq - fCabHp[c]) * cabHpCoeff;
                    float hpOut = eq - fCabHp[c];
                    fCabLp[c] += (hpOut - fCabLp[c]) * cabLpCoeff;
                    eq = fCabLp[c];
                }

                chans[c][i] = eq;
            }

            // 3. Moduláció (Vibrato / Chorus / Tremolo) + Delay / Reverb vonal
            float sigL = chans[0][i];
            float sigR = chans[1][i];

            float delayedL = readInterp(fDelayL, fWritePos - echoSamples);
            float delayedR = readInterp(fDelayR, fWritePos - echoSamples * 1.07f);

            fDelayL[fWritePos] = sigL + (fHasDelay ? delayedR * feedback : 0.0f);
            fDelayR[fWritePos] = sigR + (fHasDelay ? delayedL * feedback : 0.0f);

            if (fHasModulation && fModDepth > 0.01f) {
                float modL = readInterp(fDelayL, fWritePos - (modDelayBase + lfoL * modDelaySwing));
                float modR = readInterp(fDelayR, fWritePos - (modDelayBase + lfoR * modDelaySwing));
                // Tremolo + Pitch/Chorus vibrato kombináció (pl. FD VIBRO-hoz)
                float trem = 1.0f - (fModDepth * 0.35f * (0.5f + 0.5f * lfoL));
                sigL = (sigL * (1.0f - fModDepth * 0.6f) + modL * (fModDepth * 0.6f)) * trem;
                sigR = (sigR * (1.0f - fModDepth * 0.6f) + modR * (fModDepth * 0.6f)) * trem;
            }

            if (fHasDelay) {
                sigL = sigL * (1.0f - fWetMix * 0.45f) + delayedL * (fWetMix * 0.75f);
                sigR = sigR * (1.0f - fWetMix * 0.45f) + delayedR * (fWetMix * 0.75f);
            }
            if (fHasReverb) {
                float revInL = readInterp(fDelayL, fWritePos - preDlySamples) * 0.25f;
                float revInR = readInterp(fDelayR, fWritePos - preDlySamples) * 0.25f;
                float sumL = 0.0f, sumR = 0.0f;
                for (int c = 0; c < 4; ++c) {
                    float oL = fRevCombL[c][fRevCombPosL[c]], oR = fRevCombR[c][fRevCombPosR[c]];
                    fRevCombLpL[c] = oL * (1.0f - revDamp) + fRevCombLpL[c] * revDamp;
                    fRevCombLpR[c] = oR * (1.0f - revDamp) + fRevCombLpR[c] * revDamp;
                    fRevCombL[c][fRevCombPosL[c]] = revInL + fRevCombLpL[c] * revFb;
                    fRevCombR[c][fRevCombPosR[c]] = revInR + fRevCombLpR[c] * revFb;
                    if (++fRevCombPosL[c] >= combLenL[c]) fRevCombPosL[c] = 0;
                    if (++fRevCombPosR[c] >= combLenR[c]) fRevCombPosR[c] = 0;
                    sumL += oL; sumR += oR;
                }
                for (int a = 0; a < 2; ++a) {
                    float bL = fRevApL[a][fRevApPosL[a]], iL = sumL; sumL = -iL * 0.5f + bL; fRevApL[a][fRevApPosL[a]] = iL + bL * 0.5f;
                    if (++fRevApPosL[a] >= apLenL[a]) fRevApPosL[a] = 0;
                    float bR = fRevApR[a][fRevApPosR[a]], iR = sumR; sumR = -iR * 0.5f + bR; fRevApR[a][fRevApPosR[a]] = iR + bR * 0.5f;
                    if (++fRevApPosR[a] >= apLenR[a]) fRevApPosR[a] = 0;
                }
                sigL = sigL * (1.0f - fWetMix * 0.45f) + (sumL * 0.85f + sumR * 0.15f) * (fWetMix * 0.85f);
                sigR = sigR * (1.0f - fWetMix * 0.45f) + (sumR * 0.85f + sumL * 0.15f) * (fWetMix * 0.85f);
            }

            chans[0][i] = clampVal(sigL * outGain, -1.5f, 1.5f);
            chans[1][i] = clampVal(sigR * outGain, -1.5f, 1.5f);

            fWritePos = (fWritePos + 1) & (kDelayBufSize - 1);
        }
    }

private:
    void updateInternalControls() {
        // Alapértékek, ha egy adott paraméter nincs külön elnevezve a ZDL-ben
        fDrive     = fNormParams[0];
        fTube      = fNormParams[1];
        fLevel     = 0.7f;
        fTone      = 0.65f;
        fBits=1.0f; fSampleRate=1.0f; fVinyl=0.0f; fPingPong=0.0f; fPanWidth=0.0f;
        fBass      = 0.5f;
        fMid       = 0.5f;
        fTreble    = 0.5f;
        fModDepth  = fHasModulation ? 0.45f : 0.0f;
        fModRate   = 0.4f;
        if (fHasGate) fGateThresh = fNormParams[0];
        fDelayTime = 0.35f; fReverbDecay = 0.55f; fPreDelay = 0.15f;
        fDelayFb   = 0.35f;
        fWetMix    = 0.5f;

        for (size_t i = 0; i < fMeta.parameters.size() && i < 12; ++i) {
            std::string dynName = fMeta.parameters[i].name;
            for(auto &c : dynName) c = toupper(c);
            if (fHasGate) {
                fHasModulation = false; fHasDelay = false; fHasReverb = false; fHasAmpOrDrive = false;
                if (dynName.find("THR") != std::string::npos) fGateThresh = fNormParams[i];
                if (dynName.find("DEC") != std::string::npos || dynName.find("REL") != std::string::npos) fGateDecay = fNormParams[i];
                continue; // Ha ez egy Gate, a ciklus itt megall, a 'Depth' hiba nem tud lefutni!
            }

            std::string p = toUpperStr(fMeta.parameters[i].name);
            float v = fNormParams[i];

            if (p.find("GAIN") != std::string::npos || p.find("DRIVE") != std::string::npos ||
                p.find("DIST") != std::string::npos || p.find("SUST") != std::string::npos ||
                p.find("COMP") != std::string::npos || p.find("SENS") != std::string::npos) {
                fDrive = v;
            } else if (p.find("TUBE") != std::string::npos || p.find("THRST") != std::string::npos ||
                       p.find("CHAR") != std::string::npos || p.find("BODY") != std::string::npos) {
                fTube = v;
            } else if (p.find("LEVEL") != std::string::npos || p.find("VOL") != std::string::npos ||
                       false) {
                fLevel = v;
            } else if (p.find("P-P") != std::string::npos) { fPingPong = v; } else if (p.find("WIDTH") != std::string::npos) { fPanWidth = v; } else if (p.find("BIT") != std::string::npos) { fBits = v; } else if (p.find("SMP") != std::string::npos) { fSampleRate = v; } else if (p.find("VINY") != std::string::npos) { fVinyl = v; } else if (p.find("TONE") != std::string::npos || p.find("DAMP") != std::string::npos || p.find("FLT") != std::string::npos || p.find("RESO") != std::string::npos || p.find("HC") != std::string::npos || p.find("PRES") != std::string::npos ||
                       p.find("CUT") != std::string::npos || p.find("HI-DMP") != std::string::npos) {
                fTone = v;
            } else if (p.find("BASS") != std::string::npos || p.find("LOW") != std::string::npos ||
                       p.find("LO") != std::string::npos || p.find("BOTTOM") != std::string::npos) {
                fBass = v;
            } else if (p.find("MID") != std::string::npos) {
                fMid = v;
            } else if (p.find("TREB") != std::string::npos || p.find("HIGH") != std::string::npos ||
                       p.find("HI") != std::string::npos || p.find("TOP") != std::string::npos) {
                fTreble = v;
            } else if (p.find("DEPTH") != std::string::npos || p.find("VIB") != std::string::npos ||
                       p.find("CHOIR") != std::string::npos || p.find("INTENS") != std::string::npos ||
                       p.find("WIDTH") != std::string::npos) {
                fModDepth = v;
                fHasModulation = true;
            } else if (p.find("RATE") != std::string::npos || p.find("SPEED") != std::string::npos ||
                       p.find("PACE") != std::string::npos || p.find("FREQ") != std::string::npos) {
                fModRate = v;
                fHasModulation = true;
            } else if (p.find("TIME") != std::string::npos || p.find("DLY") != std::string::npos || p.find("DECAY") != std::string::npos || p.find("TAIL") != std::string::npos ||
                       p.find("SIZE") != std::string::npos || p.find("PREDLY") != std::string::npos || p.find("PRED") != std::string::npos) {
                if (p.find("PREDLY")!=std::string::npos) { fPreDelay = v; fHasReverb = true; } else if (fHasReverb || p.find("DECAY")!=std::string::npos || p.find("SIZE")!=std::string::npos) { fReverbDecay = v; fHasReverb = true; } else { fDelayTime = v; }
            } else if (p.find("F.B") != std::string::npos || p.find("FB") != std::string::npos ||
                       p.find("FEED") != std::string::npos || p.find("F.B") != std::string::npos || p.find("TAIL") != std::string::npos) {
                fDelayFb = v;
            } else if (p.find("MIX") != std::string::npos || p.find("FXLVL") != std::string::npos || p.find("BLEND") != std::string::npos || p.find("DLYMX") != std::string::npos || p.find("BAL") != std::string::npos ||
                       p.find("DWEL") != std::string::npos) {
                fWetMix = v;
            }
        }
    }

    static float readInterp(const float* buf, float pos) {
        while (pos < 0.0f) pos += kDelayBufSize;
        int i0 = static_cast<int>(pos) & (kDelayBufSize - 1);
        int i1 = (i0 + 1) & (kDelayBufSize - 1);
        float frac = pos - std::floor(pos);
        return buf[i0] + (buf[i1] - buf[i0]) * frac;
    }

    ZdlEffectMetadata fMeta;
    std::array<float, 12> fNormParams{};
    float fSr = 44100.0f;

    bool fHasAmpOrDrive = false;
    bool fHasModulation = false;
    bool fHasDelay = false;
    bool fHasReverb = false;
    bool fHasGate = false;
    bool fIsHiGain = false;
    float fReverbDecay = 0.55f, fPreDelay = 0.15f;
    float fRevCombL[4][2048]{}, fRevCombR[4][2048]{}, fRevCombLpL[4]{}, fRevCombLpR[4]{};
    int fRevCombPosL[4]{}, fRevCombPosR[4]{}, fRevApPosL[2]{}, fRevApPosR[2]{};
    float fRevApL[2][640]{}, fRevApR[2][640]{};

    float fDrive = 0.5f, fTube = 0.4f, fLevel = 0.7f, fTone = 0.65f;
    float fBass = 0.5f, fMid = 0.5f, fTreble = 0.5f;
    float fModDepth = 0.0f, fModRate = 0.4f;
    float fGateThresh = 0.0f, fGateDecay = 0.5f, fGateEnv[2]{}, fGateGain[2]{1.0f, 1.0f};
    float fDelayTime = 0.3f, fDelayFb = 0.3f, fWetMix = 0.5f;

    float fDelayL[kDelayBufSize]{}, fDelayR[kDelayBufSize]{};
    int   fWritePos = 0;
    float fLfoPhase = 0.0f;
    float fBits=1.0f, fSampleRate=1.0f, fVinyl=0.0f, fShtL=0.0f, fShtR=0.0f, fShtPhase=0.0f, fVinylHiss=0.0f, fPingPong=0.0f, fPanWidth=0.0f, fPanPhase=0.0f;
    uint32_t fLcg=1;
    float fLpTone[2]{}, fLowState[2]{}, fMidState[2]{}, fCabLp[2]{}, fCabHp[2]{}, fEnv[2]{};
};

struct ZoomSlot {
    bool enabled = false;
    std::string zdlPath;
    ZdlEffectMetadata metadata;
    std::vector<int32_t> currentValues;
    std::unique_ptr<IZoomEffectDSP> dsp = std::unique_ptr<IZoomEffectDSP>(new BypassEffectDSP());
};

#include "ZoomDynamicsEQAdapter.inc"
#include "ZoomFilterAdapter.inc"
#include "ZoomModulationAdapter.inc"
#include "ZoomDelayAdapter.inc"
#include "ZoomReverbAdapter.inc"
#include "ZoomDriveAmpAdapter.inc"

class ZoomRackEngine {
public:
    static constexpr int kMaxSlots = 15;

    ZoomRackEngine() {
        prepare(44100.0);
    }

    void prepare(double sampleRate) {
        std::lock_guard<std::mutex> lock(fSlotMutex);
        fSampleRate = sampleRate;
        fCab.prepare(sampleRate);
        for (auto& slot : fSlots) {
            if (slot.dsp) slot.dsp->prepare(sampleRate);
        }
    }

    void clearSlot(int slotIndex) {
        if (slotIndex < 0 || slotIndex >= kMaxSlots) return;
        std::lock_guard<std::mutex> lock(fSlotMutex);
        if (slotIndex < 0 || slotIndex >= kMaxSlots) return;
        auto& slot = fSlots[slotIndex];
        slot.enabled = false;
        slot.zdlPath.clear();
        slot.metadata = ZdlEffectMetadata{};
        slot.currentValues.clear();
        slot.dsp = std::unique_ptr<IZoomEffectDSP>(new BypassEffectDSP());
        slot.dsp->prepare(fSampleRate);
    }

    bool loadZdlIntoSlot(int slotIndex, const std::string& zdlPath) {
        if (slotIndex < 0 || slotIndex >= kMaxSlots) return false;
        if (zdlPath.empty()) {
            clearSlot(slotIndex);
            return true;
        }
        ZdlEffectMetadata meta = ZdlParser::parseFile(zdlPath);
        if (!meta.valid) return false;
        double srCopy = fSampleRate;
        if (meta.version == "NAM") {
            auto namDsp = std::make_unique<ZdlNamCoreAdapterDSP>();
            if (!namDsp->loadNam(zdlPath, srCopy)) return false;
            std::vector<int32_t> vals(meta.parameters.size());
            for (size_t i = 0; i < meta.parameters.size(); ++i) {
                vals[i] = meta.parameters[i].defaultVal;
                namDsp->setParameter(static_cast<int>(i), vals[i]);
            }
            std::lock_guard<std::mutex> lock(fSlotMutex);
            auto& slot = fSlots[slotIndex];
            slot.zdlPath = zdlPath;
            slot.metadata = std::move(meta);
            slot.enabled = true;
            slot.currentValues = std::move(vals);
            slot.dsp = std::move(namDsp);
            return true;
        }
        if (slotIndex < 0 || slotIndex >= kMaxSlots) return false;
        if (zdlPath.empty()) {
            clearSlot(slotIndex);
            return true;
        }


        std::string uName = meta.effectName;
        for (auto& c : uName) c = std::toupper(static_cast<unsigned char>(c));
        if (uName.find("CLONE") != std::string::npos && meta.parameters.size() > 0) { meta.parameters[0].maxVal = 100; }
        auto& slot = fSlots[slotIndex];
        slot.zdlPath  = zdlPath;
        slot.metadata = meta;
        slot.enabled  = true;
        std::string enCmp = meta.effectName;
        for(auto& c: enCmp) c = std::toupper(static_cast<unsigned char>(c));
        auto hasKey = [](const std::string& hay, std::initializer_list<const char*> keys) {
            for (const char* k : keys) if (hay.find(k) != std::string::npos) return true;
            return false;
        };
        bool isRevName = hasKey(enCmp, {"REVERB", "REV", "ARENA", "HALL", "ROOM", "PLATE", "SPRING", "CAVE", "CHURCH", "CLOSET", "AMBI", "EARLY", "TINY", "AIR", "SHIM", "SPC", "SPACE", "HOLE", "PARTIC", "HOLY", "CHORAL", "GALAC", "HYDRA", "STASIS"}) && !hasKey(enCmp, {"RVRS", "REVERSE DLY", "REVDLY", "REV DLY"});
        if (isRevName) {
            slot.dsp = std::unique_ptr<IZoomEffectDSP>(new ZdlReverbAdapterDSP(meta));
        } else if (hasKey(enCmp, {"DELAY", "DLY", "ECHO", "TAPE", "ANLG", "RVRS", "DUAL", "DYNA", "ICE", "TGHLDDLY", "MULTI", "PING", "SLAP"})) {
            slot.dsp = std::unique_ptr<IZoomEffectDSP>(new ZdlDelayAdapterDSP(meta));
        } else if (hasKey(enCmp, {"ZNR", "GATE", "NOISE", "COMP", "LIMIT", "LIM", "OPT", "160", "BLACK", "GRAY", "RED", "SLOW", "GEQ", "GE7", "GE1U", "PEQ", "PARA", "GRAPHIC", "EXCIT", "HIGHEQ", "LOWEQ"})) {
            slot.dsp = std::unique_ptr<IZoomEffectDSP>(new ZdlDynamicsEQAdapterDSP(meta));
        } else if (hasKey(enCmp, {"WAH", "AUTO", "ENV", "CRY", "SYNTLK", "TALK", "PPD", "PEDAL", "DJF", "COMB", "SEQ", "RNDM", "RANDOM", "STEP", "6BAND", "FILTER", "FLTR"})) {
            slot.dsp = std::unique_ptr<IZoomEffectDSP>(new ZdlFilterAdapterDSP(meta));
        } else if (hasKey(enCmp, {"CHORUS", "CHOR", "CHRS", "MIRAGECH", "CRN_", "CLONE", "FLANG", "FLNGR", "FLG", "PHAS", "PHS", "TRM", "VIBR", "ROTARY", "DETUNE", "PITCH", "OCT", "HARM", "RING"}) || (enCmp.find("CHO")!=std::string::npos && enCmp.find("ECHO")==std::string::npos) || (enCmp.find("TREM")!=std::string::npos && enCmp.find("DLY")==std::string::npos && enCmp.find("DELAY")==std::string::npos)) {
            slot.dsp = std::unique_ptr<IZoomEffectDSP>(new ZdlModulationAdapterDSP(meta));
        } else if (hasKey(enCmp, {"_ST", "DRVST", "ORGST", "7HEVN", "7TH", "DZ", "RECT", "RCTOR", "KRMPS", "KRAMP", "REDLM", "POLEX", "VELVT", "MUDDY", "XTSBL", "BGMK", "BGN", "MS800", "MS45", "JTM", "MS1959", "MS ", "ORG120", "OR ", "HW100", "HIWATT", "UK30", "VX ", "MACH30", "MATCH", "FD", "TW ", "VIBRO", "SVT", "B15", "AG ", "SM ", "MB ", "DARK", "AMP", "DRV", "DRIVE", "DIST", "METAL", "FUZZ", "MUFF", "SLAM", "KLON", "CENTA", "SCREAM", "TS", "OD", "OVERDRIVE", "BOOST", "SQUEAK", "RAT", "CAB"})) {
            slot.dsp = std::unique_ptr<IZoomEffectDSP>(new ZdlDriveAmpAdapterDSP(meta, zdlPath));
        } else {
            slot.dsp = std::unique_ptr<IZoomEffectDSP>(new UniversalZdlDSP(meta));
        }
        slot.dsp->prepare(fSampleRate);

        slot.currentValues.resize(meta.parameters.size());
        for (size_t i = 0; i < meta.parameters.size(); ++i) {
            slot.currentValues[i] = meta.parameters[i].defaultVal;
            slot.dsp->setParameter(static_cast<int>(i), slot.currentValues[i]);
        }
        return true;
    }

    void setSlotNormalizedParameter(int slotIndex, int paramIndex, float norm0to100) {
        if (slotIndex < 0 || slotIndex >= kMaxSlots) return;
        auto& slot = fSlots[slotIndex];
        if (paramIndex < 0 || paramIndex >= static_cast<int>(slot.currentValues.size())) return;

        const auto& pMeta = slot.metadata.parameters[paramIndex];
        float ratio = clampVal(norm0to100 / 100.0f, 0.0f, 1.0f);
        int32_t val = pMeta.minVal + static_cast<int32_t>(std::round(ratio * (pMeta.maxVal - pMeta.minVal)));
        setSlotParameter(slotIndex, paramIndex, val);
    }

    void setSlotParameter(int slotIndex, int paramIndex, int32_t value) {
        if (slotIndex < 0 || slotIndex >= kMaxSlots) return;
        std::lock_guard<std::mutex> lock(fSlotMutex);
        if (slotIndex < 0 || slotIndex >= kMaxSlots) return;
        auto& slot = fSlots[slotIndex];
        if (paramIndex < 0 || paramIndex >= static_cast<int>(slot.currentValues.size())) return;

        const auto& pMeta = slot.metadata.parameters[paramIndex];
        int32_t clamped = clampVal(value, pMeta.minVal, pMeta.maxVal);
        slot.currentValues[paramIndex] = clamped;
        if (slot.dsp) slot.dsp->setParameter(paramIndex, clamped);
    }

    void setSlotEnabled(int slotIndex, bool enabled) {
        if (slotIndex >= 0 && slotIndex < kMaxSlots) {
            std::lock_guard<std::mutex> lock(fSlotMutex);
            fSlots[slotIndex].enabled = enabled;
        }
    }

    void processBlock(float* left, float* right, int numSamples, bool dualMode = false, float abMix0to100 = 50.0f) {
        std::unique_lock<std::mutex> lock(fSlotMutex, std::try_to_lock);
        if (!lock.owns_lock()) return;
        if (!dualMode) {
            for (auto& slot : fSlots) {
                if (slot.enabled && slot.dsp) slot.dsp->process(left, right, numSamples);
            }
            fCab.process(left, right, numSamples);
            return;
        }
        // Slot 1..5 (index 0..4): Közös Pre-FX szekció
        for (int i = 0; i < 5; ++i) {
            if (fSlots[i].enabled && fSlots[i].dsp) fSlots[i].dsp->process(left, right, numSamples);
        }
        if (static_cast<int>(fBufAL.size()) < numSamples) {
            fBufAL.resize(numSamples); fBufAR.resize(numSamples);
            fBufBL.resize(numSamples); fBufBR.resize(numSamples);
        }
        std::copy(left, left + numSamples, fBufAL.begin());
        std::copy(right, right + numSamples, fBufAR.begin());
        std::copy(left, left + numSamples, fBufBL.begin());
        std::copy(right, right + numSamples, fBufBR.begin());
        // Slot 6..10 (index 5..9): Chain A
        for (int i = 5; i < 10; ++i) {
            if (fSlots[i].enabled && fSlots[i].dsp) fSlots[i].dsp->process(fBufAL.data(), fBufAR.data(), numSamples);
        }
        // Slot 11..15 (index 10..14): Chain B
        for (int i = 10; i < kMaxSlots; ++i) {
            if (fSlots[i].enabled && fSlots[i].dsp) fSlots[i].dsp->process(fBufBL.data(), fBufBR.data(), numSamples);
        }
        float mix = clampVal(abMix0to100 / 100.0f, 0.0f, 1.0f);
        float gainA = (mix <= 0.5f) ? 1.0f : (1.0f - (mix - 0.5f) * 2.0f);
        float gainB = (mix >= 0.5f) ? 1.0f : (mix * 2.0f);
        for (int s = 0; s < numSamples; ++s) {
            left[s]  = fBufAL[s] * gainA + fBufBL[s] * gainB;
            right[s] = fBufAR[s] * gainA + fBufBR[s] * gainB;
        }
        fCab.process(left, right, numSamples);
    }
    QuadIrCabEngine& getCab() { return fCab; }
    const QuadIrCabEngine& getCab() const { return fCab; }
    const ZoomSlot& getSlot(int slotIndex) const { return fSlots[slotIndex]; }

private:
    mutable std::mutex fSlotMutex;
    double fSampleRate = 44100.0;
    QuadIrCabEngine fCab;
    std::array<ZoomSlot, kMaxSlots> fSlots;
    std::vector<float> fBufAL, fBufAR, fBufBL, fBufBR;
};
