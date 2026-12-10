#include "ZoomModulations.hpp"
#include <string>
#include <vector>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <initializer_list>

class ZdlModulationAdapterDSP : public IZoomEffectDSP {
    ZoomChorus chorus;
    ZoomFlanger flanger;
    ZoomPhaser phaser;
    ZoomTremolo tremolo;
    ZoomTriChorus triChorus;

    int effectType = 0; // 0 = Chorus/Detune/Ensemble, 1 = Flanger, 2 = Phaser/Vibe, 3 = Tremolo/Pan/Slicer/Vibrato, 4 = TriChorus
    float pRate = 0.5f;
    float pDepth = 0.5f;
    float pExtra = 0.5f;
    float pMix = 0.5f;

    // Tone, Dual-Pitch (Lo-Pit / Hi-Pit), Pre-Delay, and Mono/Stereo width
    float pTone = 0.5f;
    bool hasTone = false;
    float pLoPit = 0.5f;
    float pHiPit = 0.5f;
    bool hasDualPit = false;

    float pPreDly = 0.0f;
    bool hasPreDly = false;
    std::vector<float> preBufL;
    std::vector<float> preBufR;
    int preWriteIdx = 0;

    bool hasStereoMode = false;
    bool isStereoOn = true;

    double sr = 44100.0;
    float lpStateL = 0.0f;
    float lpStateR = 0.0f;

    ZdlEffectMetadata fMeta;
    std::string effectNameStr;

    static std::string toUpper(const std::string& s) {
        std::string out = s;
        for (auto& c : out) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        return out;
    }

    static bool hasAny(const std::string& hay, const std::initializer_list<const char*>& needles) {
        for (const char* n : needles) {
            if (hay.find(n) != std::string::npos) return true;
        }
        return false;
    }

    float normalize(int index, int32_t val) const {
        if (index < 0 || index >= static_cast<int>(fMeta.parameters.size())) return 0.5f;
        const auto& p = fMeta.parameters[index];
        float span = static_cast<float>(p.maxVal - p.minVal);
        return (span > 0.0f) ? std::max(0.0f, std::min(1.0f, (val - p.minVal) / span)) : 0.5f;
    }

    void applyPostTone(float* left, float* right, int frames) {
        if (!hasTone || std::abs(pTone - 0.5f) < 0.01f) return;
        float cutoff = 1200.0f;
        float alpha = static_cast<float>(1.0 - std::exp(-2.0 * 3.14159265358979323846 * cutoff / sr));
        float tilt = (pTone - 0.5f) * 1.4f;
        for (int i = 0; i < frames; ++i) {
            lpStateL += alpha * (left[i] - lpStateL);
            lpStateR += alpha * (right[i] - lpStateR);
            float hpL = left[i] - lpStateL;
            float hpR = right[i] - lpStateR;
            left[i]  = left[i]  + tilt * (hpL - lpStateL * 0.5f);
            right[i] = right[i] + tilt * (hpR - lpStateR * 0.5f);
        }
    }

public:
    explicit ZdlModulationAdapterDSP(const ZdlEffectMetadata& meta) : fMeta(meta) {
        effectNameStr = toUpper(meta.effectName);

        // Keep Silky Chorus on standard Chorus (effectType 0) so Lo-Pit/Hi-Pit have strong, audible detune sweep
        if (hasAny(effectNameStr, {"CRN_TRI", "TRI"})) {
            effectType = 4;
        } else if (hasAny(effectNameStr, {"FLANG", "FLNGR", "FLG", "SWEEP"})) {
            effectType = 1;
        } else if (hasAny(effectNameStr, {"PHAS", "PHS", "PHA", "VIBE"})) {
            effectType = 2;
        } else if (hasAny(effectNameStr, {"TREM", "TRM", "VIBR", "VIBRO", "PAN", "SLICER", "RING"})) {
            effectType = 3;
        } else {
            effectType = 0;
        }

        preBufL.assign(4096, 0.0f);
        preBufR.assign(4096, 0.0f);
    }

    void prepare(double sampleRate) override {
        if (sampleRate > 1000.0) sr = sampleRate;
        int bufLen = static_cast<int>(sr * 0.08) + 16; // up to 80ms pre-delay
        preBufL.assign(bufLen, 0.0f);
        preBufR.assign(bufLen, 0.0f);
        preWriteIdx = 0;
        lpStateL = 0.0f;
        lpStateR = 0.0f;
    }

    void reset() override {
        std::fill(preBufL.begin(), preBufL.end(), 0.0f);
        std::fill(preBufR.begin(), preBufR.end(), 0.0f);
        preWriteIdx = 0;
        lpStateL = 0.0f;
        lpStateR = 0.0f;
    }
    void setParameter(int index, int32_t value) override {
        float norm = normalize(index, value);
        std::string pName = "";
        int32_t maxV = 100;
        int32_t minV = 0;
        if (index >= 0 && index < static_cast<int>(fMeta.parameters.size())) {
            pName = toUpper(fMeta.parameters[index].name);
            maxV = std::max(1, fMeta.parameters[index].maxVal);
            minV = fMeta.parameters[index].minVal;
        }

        bool matched = false;

        if (hasAny(pName, {"PRE", "PDLY", "P-DLY", "PRED"})) {
            pPreDly = norm;
            hasPreDly = true;
            matched = true;
        } else if (hasAny(pName, {"MONO", "STEREO", "ST/MN", "MN/ST", "MODE", "SPREAD"})) {
            hasStereoMode = true;
            isStereoOn = (value > minV);
            matched = true;
        } else if (hasAny(pName, {"LO-PIT", "LOPIT", "LO_PIT", "LOWPIT", "LO PIT", "LOW"})) {
            pLoPit = norm;
            hasDualPit = true;
            matched = true;
        } else if (hasAny(pName, {"HI-PIT", "HIPIT", "HI_PIT", "HIGHPIT", "HI PIT", "HIGH"})) {
            pHiPit = norm;
            hasDualPit = true;
            matched = true;
        } else if (hasAny(pName, {"TONE", "BRIGHT", "TREB", "HI-DAMP", "DAMP", "EQ"})) {
            pTone = norm;
            hasTone = true;
            if (effectType == 2) pExtra = norm;
            matched = true;
        } else if (hasAny(pName, {"RATE", "SPEED", "FREQ", "TIME", "TEMPO"})) {
            pRate = norm;
            matched = true;
        } else if (hasAny(pName, {"DEPTH", "DPT", "INTENS", "MOD", "WIDTH", "SHIFT", "FINE", "PIT"})) {
            pDepth = norm;
            matched = true;
        } else if (hasAny(pName, {"RESO", "FB", "FEED", "REGEN", "COLOR", "STAGE", "WAVE", "SHAPE", "PAT", "PTTRN", "MANUAL", "MAN", "PHASE", "TYPE", "DUTY"})) {
            pExtra = norm;
            if (hasAny(pName, {"COLOR"})) { pTone = norm; hasTone = true; }
            matched = true;
        } else if (hasAny(pName, {"MIX", "BAL", "WET", "DRY", "BLEND", "E.LVL", "ELVL"})) {
            pMix = norm;
            matched = true;
        } else if (hasAny(pName, {"LVL", "LEVEL", "VOL", "OUT"})) {
            pMix = (maxV >= 120) ? std::min(1.0f, (static_cast<float>(value) / 100.0f) * 0.75f) : norm;
            matched = true;
        }

        if (!matched) {
            if (effectType == 0 || effectType == 4) {
                if (effectNameStr.find("CRN_") != std::string::npos) {
                    if (index == 0) pRate = norm;
                    else if (index == 1) pDepth = norm;
                    else if (index == 3) pMix = norm;
                } else {
                    if (index == 0) pDepth = norm;
                    else if (index == 1) pRate = norm;
                    else if (index == 2) pMix = norm;
                }
            } else if (effectType == 1) {
                if (index == 0) pDepth = norm;
                else if (index == 1) pRate = norm;
                else if (index == 2) pExtra = norm;
                else if (index == 3) pMix = norm;
            } else if (effectType == 2) {
                if (index == 0) pRate = norm;
                else if (index == 1) pExtra = norm;
                else if (index == 2) pMix = norm;
            } else if (effectType == 3) {
                if (index == 0) pDepth = norm;
                else if (index == 1) pRate = norm;
                else if (index == 2) pMix = norm;
                else if (index == 3) pExtra = norm;
            }
        }

        float effDepth = pDepth;
        float effRate = pRate;
        if (hasDualPit) {
            // Lo-Pit & Hi-Pit drive strong chorus pitch spread + lively chorus rate
            float spread = std::abs(pLoPit - 0.5f) + std::abs(pHiPit - 0.5f);
            effDepth = std::max(0.05f, std::min(1.0f, 0.15f + spread * 0.95f));
            effRate  = std::max(0.18f, std::min(0.85f, 0.25f + (pLoPit + pHiPit) * 0.35f));
            pTone    = std::max(0.0f, std::min(1.0f, 0.5f + (pHiPit - pLoPit) * 0.5f));
            hasTone  = true;
        }

        if (effectType == 0) {
            chorus.setParams(effRate, effDepth, pMix);
        } else if (effectType == 1) {
            flanger.setParams(effRate, effDepth, pExtra, pMix);
        } else if (effectType == 2) {
            phaser.setParams(effRate, pExtra, pMix);
        } else if (effectType == 3) {
            tremolo.setParams(effRate, effDepth, pExtra, pMix);
        } else if (effectType == 4) {
            triChorus.setParams(effRate, effDepth, pMix);
        }
    }

    void process(float* left, float* right, int frames) override {
        // Save dry signal for Pre-Delay & Stereo widening
        std::vector<float> dryL(left, left + frames);
        std::vector<float> dryR(right, right + frames);

        // Apply Pre-Delay to the signal entering the modulation engine
        if (hasPreDly && pPreDly > 0.005f && !preBufL.empty()) {
            int bufLen = static_cast<int>(preBufL.size());
            int dlySamples = std::max(1, std::min(bufLen - 2, static_cast<int>(pPreDly * 0.050 * sr)));
            for (int i = 0; i < frames; ++i) {
                preBufL[preWriteIdx] = left[i];
                preBufR[preWriteIdx] = right[i];
                int readIdx = (preWriteIdx - dlySamples + bufLen) % bufLen;
                left[i]  = preBufL[readIdx];
                right[i] = preBufR[readIdx];
                preWriteIdx = (preWriteIdx + 1) % bufLen;
            }
        }

        if (effectType == 0) chorus.process(left, right, frames);
        else if (effectType == 1) flanger.process(left, right, frames);
        else if (effectType == 2) phaser.process(left, right, frames);
        else if (effectType == 3) tremolo.process(left, right, frames);
        else if (effectType == 4) triChorus.process(left, right, frames);

        applyPostTone(left, right, frames);

        // Apply Mono/Stereo handling
        if (hasStereoMode) {
            if (!isStereoOn) {
                // Mono sum
                for (int i = 0; i < frames; ++i) {
                    float m = 0.5f * (left[i] + right[i]);
                    left[i] = m;
                    right[i] = m;
                }
            } else {
                // True stereo wet-phase invert on Right channel (classic Boss/Zoom stereo chorus topology)
                for (int i = 0; i < frames; ++i) {
                    float wetR = right[i] - dryR[i];
                    right[i] = dryR[i] - wetR;
                }
            }
        }
    }
};
