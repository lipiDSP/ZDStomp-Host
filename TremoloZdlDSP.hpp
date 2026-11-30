#pragma once
#include "ZDLparser.hpp"
#include "ZoomEffectDspBase.hpp"
#include <array>
#include <cmath>
#include <cstdint>
#include <string>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/**
 * Generic stereo Harmonic & Amplitude Tremolo DSP engine for Zoom .ZDL effects
 * (e.g. Harmonic Tremolo, Optical/EA/Diamond Amp Tremolo, standard Tremolo)
 * with arbitrary sample-rate compensation and DAW host tempo sync.
 */
class TremoloZdlDSP : public IZoomEffectDSP {
public:
    enum ParamRole {
        kRoleUnknown = -1,
        kRoleSpeed = 0,
        kRoleDepth = 1,
        kRoleMix   = 2,
        kRoleMode  = 3,
        kRoleWave  = 4,
        kRoleSync  = 5,
        kRoleLevel = 6,
        kRoleTone  = 7,
        kRolePan   = 8
    };

    explicit TremoloZdlDSP(const ZdlEffectMetadata& meta) {
        fParamRoles.fill(kRoleUnknown);
        fParamMin.fill(0);
        fParamMax.fill(100);

        std::string ename = toUpperStr(meta.effectName);
        fMode = (ename.find("HARM") != std::string::npos ||
                 ename.find("MONK") != std::string::npos ||
                 ename.find("BILLOW") != std::string::npos) ? 0 : 1;

        for (size_t i = 0; i < meta.parameters.size() && i < fParamRoles.size(); ++i) {
            const auto& pm = meta.parameters[i];
            fParamMin[i] = pm.minVal;
            fParamMax[i] = pm.maxVal;
            std::string p = toUpperStr(pm.name);
            if (p.find("SPEED") != std::string::npos || p.find("RATE") != std::string::npos) {
                fParamRoles[i] = kRoleSpeed;
            } else if (p.find("DEPTH") != std::string::npos || p.find("INTENS") != std::string::npos) {
                fParamRoles[i] = kRoleDepth;
            } else if (p.find("MIX") != std::string::npos || p.find("BLEND") != std::string::npos || p.find("BAL") != std::string::npos) {
                fParamRoles[i] = kRoleMix;
            } else if (p.find("MODE") != std::string::npos) {
                fParamRoles[i] = kRoleMode;
            } else if (p.find("WAVE") != std::string::npos || p.find("SHAPE") != std::string::npos) {
                fParamRoles[i] = kRoleWave;
            } else if (p.find("SYNC") != std::string::npos || p.find("TEMPO") != std::string::npos) {
                fParamRoles[i] = kRoleSync;
            } else if (p.find("LEVEL") != std::string::npos || p.find("VOL") != std::string::npos) {
                fParamRoles[i] = kRoleLevel;
            } else if (p.find("TONE") != std::string::npos || p.find("COLOR") != std::string::npos) {
                fParamRoles[i] = kRoleTone;
            } else if (p.find("PAN") != std::string::npos || p.find("SPREAD") != std::string::npos || p.find("WIDTH") != std::string::npos) {
                fParamRoles[i] = kRolePan;
            }
        }
        reset();
    }

    void prepare(double sampleRate) override {
        fSampleRate = (sampleRate > 1000.0) ? sampleRate : 44100.0;
        double ratio = 44100.0 / fSampleRate;
        fSmoothParam = 1.0f - std::pow(1.0f - 0.005f, static_cast<float>(ratio));
        fSmoothFilter = 1.0f - std::pow(1.0f - 0.05f, static_cast<float>(ratio / 8.0));
        fSqSlewCoeff = 1.0f - std::pow(1.0f - 0.045f, static_cast<float>(ratio));
        fRampSlewCoeff = 1.0f - std::pow(1.0f - 0.065f, static_cast<float>(ratio));
        reset();
    }

    void reset() override {
        fPhase = 0u;
        fLp1.fill(0.0f);
        fLp2.fill(0.0f);
        fHp1.fill(0.0f);
        fHp2.fill(0.0f);
        fAp1.fill(0.0f);
        fAp2.fill(0.0f);
        fAmpTone.fill(0.0f);
        fSqSlew.fill(1.0f);
        fRampSlew.fill(0.0f);
        fFirstBlock = true;
    }

    void setTempoBpm(float bpm) override {
        if (bpm >= 40.0f && bpm <= 250.0f) {
            fTempoBpm = bpm;
        } else {
            fTempoBpm = 120.0f;
        }
    }

    void setParameter(int index, int32_t value) override {
        if (index < 0 || index >= static_cast<int>(fParamRoles.size())) return;
        int role = fParamRoles[index];
        if (role == kRoleUnknown) return;

        auto norm01 = [&]() -> float {
            int32_t span = fParamMax[index] - fParamMin[index];
            if (span <= 0) return 0.5f;
            return clampVal(static_cast<float>(value - fParamMin[index]) / static_cast<float>(span), 0.0f, 1.0f);
        };

        switch (role) {
            case kRoleSpeed:
                fSpeedKnob = norm01();
                break;
            case kRoleDepth:
                fDepthKnob = norm01();
                break;
            case kRoleMix:
                fMixTarget = norm01();
                break;
            case kRoleMode:
                fMode = (value > fParamMin[index]) ? 1 : 0;
                break;
            case kRoleWave:
                fWave = clampVal(value - fParamMin[index], 0, 4);
                break;
            case kRoleSync:
                fSyncIdx = clampVal(value - fParamMin[index], 0, 9);
                break;
            case kRoleLevel: {
                float raw = (fParamMax[index] > 100)
                    ? clampVal(static_cast<float>(value) / 100.0f, 0.0f, 2.0f)
                    : norm01();
                fLevelTarget = (raw > 1.0f) ? (1.0f + 2.0f * (raw - 1.0f)) : raw;
                break;
            }
            case kRoleTone:
                fToneKnob = norm01();
                break;
            case kRolePan:
                fPanTarget = norm01();
                break;
            default:
                break;
        }
    }

    void process(float* left, float* right, int numSamples) override {
        if (numSamples <= 0) return;

        static constexpr float kSyncHzPerBpm[10] = {
            0.0f,
            1.0f / 240.0f,
            1.0f / 180.0f,
            1.0f / 120.0f,
            1.0f / 90.0f,
            1.0f / 60.0f,
            1.0f / 45.0f,
            1.0f / 30.0f,
            1.0f / 20.0f,
            1.0f / 15.0f,
        };

        float freqHz = 2.0f;
        if (fSyncIdx == 0) {
            if (fSpeedKnob < 0.005f) {
                freqHz = fTempoBpm * kSyncHzPerBpm[5];
            } else {
                float s = std::max(0.0f, (fSpeedKnob - 0.01f) * 1.0101010f);
                freqHz = 0.20f + 1.60f * s + 12.20f * (s * s * s);
            }
        } else {
            freqHz = fTempoBpm * kSyncHzPerBpm[fSyncIdx];
        }

        uint32_t phaseInc = static_cast<uint32_t>(
            std::llround((4294967296.0 / fSampleRate) * static_cast<double>(freqHz)));

        float targetDepth = fDepthKnob;

        float fc = 200.0f + 700.0f * (fToneKnob * fToneKnob);
        float w = static_cast<float>(2.0 * M_PI * static_cast<double>(fc) / fSampleRate);
        float targetGXover = clampVal(w - 0.5f * w * w, 0.0005f, 0.45f);

        float g44 = (fToneKnob < 0.5f) ? (0.30f + 1.40f * fToneKnob) : 0.22f;
        float targetGAmp = (g44 >= 0.9999f)
            ? 1.0f
            : clampVal(1.0f - std::pow(1.0f - g44, static_cast<float>(44100.0 / fSampleRate)), 0.01f, 1.0f);
        float targetBright = (fToneKnob < 0.5f) ? 0.0f : (0.70f * (fToneKnob - 0.5f));

        if (fFirstBlock) {
            fDepth = targetDepth;
            fMix = fMixTarget;
            fLevel = fLevelTarget;
            fPan = fPanTarget;
            fGXover = targetGXover;
            fGAmpTone = targetGAmp;
            fAmpBright = targetBright;
            fFirstBlock = false;
        }

        const float isAmp = (fMode == 1) ? 1.0f : 0.0f;
        const float isHarm = 1.0f - isAmp;
        const float wTri = (fWave == 1) ? 1.0f : 0.0f;
        const float wSq = (fWave == 2) ? 1.0f : 0.0f;
        const float wRamp = (fWave == 3) ? 1.0f : 0.0f;
        const float wBump = (fWave == 4) ? 1.0f : 0.0f;
        const float wSine = 1.0f - wTri - wSq - wRamp - wBump;
        const float ampMixLP = (fToneKnob < 0.5f) ? 1.0f : 0.0f;
        const float ampMixRaw = 1.0f - ampMixLP;
        const float apScale = static_cast<float>(44100.0 / fSampleRate);

        for (int i = 0; i < numSamples; ++i) {
            fDepth += fSmoothParam * (targetDepth - fDepth);
            fMix += fSmoothParam * (fMixTarget - fMix);
            fLevel += fSmoothParam * (fLevelTarget - fLevel);
            fPan += fSmoothParam * (fPanTarget - fPan);
            fGXover += fSmoothFilter * (targetGXover - fGXover);
            fGAmpTone += fSmoothFilter * (targetGAmp - fGAmpTone);
            fAmpBright += fSmoothFilter * (targetBright - fAmpBright);

            uint32_t panOffset = static_cast<uint32_t>(static_cast<int32_t>(fPan * 1073741824.0f)) << 1;

            float chIn[2] = { left[i], right[i] };
            for (int c = 0; c < 2; ++c) {
                uint32_t ph = (c == 0) ? fPhase : (fPhase + panOffset);
                float t = static_cast<float>(static_cast<int32_t>(ph)) * (1.0f / 2147483648.0f);
                float at = std::fabs(t);

                float y = 4.0f * t * (1.0f - at);
                float lfoSine = 0.225f * (y * std::fabs(y) - y) + y;
                float lfoTri = 1.0f - 2.0f * at;
                float sqTarget = (t >= 0.0f) ? 1.0f : -1.0f;
                fSqSlew[c] += fSqSlewCoeff * (sqTarget - fSqSlew[c]);
                float rampTarget = 2.0f * (static_cast<float>(ph) * (1.0f / 4294967296.0f)) - 1.0f;
                fRampSlew[c] += fRampSlewCoeff * (rampTarget - fRampSlew[c]);
                float xBump = 1.0f - at;
                float lfoBump = 2.0f * (xBump * xBump * (3.0f - 2.0f * xBump)) - 1.0f;

                float lfo = wSine * lfoSine + wTri * lfoTri + wSq * fSqSlew[c] + wRamp * fRampSlew[c] + wBump * lfoBump;

                float uBase = 0.5f + 0.5f * lfo;
                float uSine = uBase * (0.55f + 0.45f * uBase);
                float uAmp = wSine * uSine + (1.0f - wSine) * uBase;
                float gLowH = (1.0f - fDepth) + fDepth * uBase;
                float gHighH = (1.0f - fDepth) + fDepth * (1.0f - uBase);
                float gAmp = ((1.0f - fDepth) + fDepth * uAmp) * (1.0f + 0.20f * fDepth);

                float vibeAmt = fDepth * fDepth;
                float gMod = clampVal(fGXover * (1.0f + 0.55f * vibeAmt * lfo), 0.0002f, 0.699f);
                float a = 1.0f - clampVal((0.035f + 0.170f * uBase) * apScale, 0.005f, 0.45f);
                float vibeMix = 0.45f * vibeAmt;

                float in = chIn[c];

                fLp1[c] += gMod * (in - fLp1[c]);
                fLp2[c] += gMod * (fLp1[c] - fLp2[c]);
                float h1 = in - fHp1[c];
                fHp1[c] += gMod * h1;
                float h2 = h1 - fHp2[c];
                fHp2[c] += gMod * h2;

                float harm = fLp2[c] * gLowH - h2 * gHighH;

                float y1 = -a * harm + fAp1[c];
                fAp1[c] = harm + a * y1;
                float y2 = -a * y1 + fAp2[c];
                fAp2[c] = y1 + a * y2;
                harm += vibeMix * (y2 - harm);

                float ampRaw = in * gAmp;
                fAmpTone[c] += fGAmpTone * (ampRaw - fAmpTone[c]);
                float ampOut = ampMixLP * fAmpTone[c] + ampMixRaw * (ampRaw + fAmpBright * (ampRaw - fAmpTone[c]));

                float wet = isHarm * harm + isAmp * ampOut;
                float out = (in + fMix * (wet - in)) * fLevel;
                if (c == 0) left[i] = out;
                else right[i] = out;
            }

            fPhase += phaseInc;
        }
    }

private:
    double fSampleRate = 44100.0;
    float fSmoothParam = 0.005f;
    float fSmoothFilter = 0.00639f;
    float fSqSlewCoeff = 0.045f;
    float fRampSlewCoeff = 0.065f;

    std::array<int, 12> fParamRoles{};
    std::array<int32_t, 12> fParamMin{};
    std::array<int32_t, 12> fParamMax{};
    float fSpeedKnob = 0.45f;
    float fDepthKnob = 0.65f;
    float fMixTarget = 1.0f;
    int fMode = 0;
    int fWave = 0;
    int fSyncIdx = 0;
    float fLevelTarget = 1.0f;
    float fToneKnob = 0.5f;
    float fPanTarget = 0.0f;
    float fTempoBpm = 120.0f;

    uint32_t fPhase = 0u;
    std::array<float, 2> fLp1{}, fLp2{}, fHp1{}, fHp2{}, fAp1{}, fAp2{}, fAmpTone{};
    std::array<float, 2> fSqSlew{1.0f, 1.0f}, fRampSlew{0.0f, 0.0f};
    float fDepth = 0.0f;
    float fMix = 1.0f;
    float fLevel = 1.0f;
    float fPan = 0.0f;
    float fGXover = 0.052f;
    float fGAmpTone = 1.0f;
    float fAmpBright = 0.0f;
    bool fFirstBlock = true;
};
