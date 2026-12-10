#include "ZoomDynamicsEQ.hpp"
#include <string>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <initializer_list>

class ZdlDynamicsEQAdapterDSP : public IZoomEffectDSP {
    ZoomUniversalDynamicsEQDSP dyn;
    ZdlEffectMetadata fMeta;
    ZoomUniversalDynamicsEQDSP::Mode mode = ZoomUniversalDynamicsEQDSP::MODE_COMP_CLASSIC;

    float pSenseThresh = 0.50f;
    float pRatioKnee   = 0.50f;
    float pAttack      = 0.30f;
    float pRelease     = 0.40f;
    float pTone        = 0.55f;
    float pMakeupGain  = 0.50f;
    float pLevel       = 0.80f;

    float f1 = 400.0f, q1 = 1.4f, g1 = 0.0f;
    float f2 = 2500.0f, q2 = 1.4f, g2 = 0.0f;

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

    float signedDb(int index, int32_t val) const {
        if (index < 0 || index >= static_cast<int>(fMeta.parameters.size())) return 0.0f;
        const auto& p = fMeta.parameters[index];
        if (p.minVal < 0) return static_cast<float>(val);
        float norm = normalize(index, val);
        return (norm - 0.5f) * 24.0f;
    }

public:
    explicit ZdlDynamicsEQAdapterDSP(const ZdlEffectMetadata& meta) : fMeta(meta) {
        std::string en = toUpper(meta.effectName);
        bool isBass = hasAny(en, {"BA ", "BA_", "BASS", "B_GEQ", "B_PEQ", "ST BS", "GE7", "GEQ7"});

        if (hasAny(en, {"PARA", "PEQ"})) {
            mode = ZoomUniversalDynamicsEQDSP::MODE_PEQ;
        } else if (hasAny(en, {"GEQ", "GE7", "GE1U", "HIGHEQ", "LOWEQ", "GRAPHIC"})) {
            mode = isBass ? ZoomUniversalDynamicsEQDSP::MODE_GEQ_BASS
                          : ZoomUniversalDynamicsEQDSP::MODE_GEQ_GUITAR;
        } else if (hasAny(en, {"EXCIT"})) {
            mode = ZoomUniversalDynamicsEQDSP::MODE_EXCITER;
        } else if (hasAny(en, {"ZNR", "NOISE", "GATE"})) {
            mode = ZoomUniversalDynamicsEQDSP::MODE_GATE_ZNR;
        } else if (hasAny(en, {"LIMIT"})) {
            mode = ZoomUniversalDynamicsEQDSP::MODE_LIMITER;
        } else if (hasAny(en, {"160"})) {
            mode = ZoomUniversalDynamicsEQDSP::MODE_COMP_160;
        } else if (hasAny(en, {"GRAY"})) {
            mode = ZoomUniversalDynamicsEQDSP::MODE_COMP_GRAY;
        } else if (hasAny(en, {"RACK", "M COMP", "M_COMP"})) {
            mode = ZoomUniversalDynamicsEQDSP::MODE_COMP_RACK;
        } else {
            mode = ZoomUniversalDynamicsEQDSP::MODE_COMP_CLASSIC;
        }
        dyn.configure(mode, isBass);
    }

    void prepare(double sampleRate) override { dyn.prepare(sampleRate); }
    void reset() override { dyn.reset(); }

    void setParameter(int index, int32_t value) override {
        float norm = normalize(index, value);
        std::string pName = "";
        int32_t maxV = 100;
        if (index >= 0 && index < static_cast<int>(fMeta.parameters.size())) {
            pName = toUpper(fMeta.parameters[index].name);
            maxV = std::max(1, fMeta.parameters[index].maxVal);
        }

        if (hasAny(pName, {"LVL", "LEVEL", "OUT", "VOL"})) {
            pLevel = (maxV >= 120) ? (static_cast<float>(value) / 100.0f) : norm;
        }

        if (mode == ZoomUniversalDynamicsEQDSP::MODE_GEQ_GUITAR) {
            int maxGeqBands = (fMeta.parameters.size() >= 8) ? 7 : 6;
            if (index >= 0 && index < maxGeqBands) {
                dyn.setGeqBand(index, signedDb(index, value), pLevel);
            } else {
                dyn.setGeqBand(-1, 0.0f, pLevel);
            }
            return;
        }

        if (mode == ZoomUniversalDynamicsEQDSP::MODE_GEQ_BASS) {
            if (index >= 0 && index < 7) {
                dyn.setGeqBand(index, signedDb(index, value), pLevel);
            } else {
                dyn.setGeqBand(-1, 0.0f, pLevel);
            }
            return;
        }

        if (mode == ZoomUniversalDynamicsEQDSP::MODE_PEQ) {
            if (pName.find("FREQ1") != std::string::npos || index == 0) f1 = 40.0f * std::pow(200.0f, norm);
            else if (pName.find("Q1") != std::string::npos || index == 1) q1 = 0.5f + norm * 9.5f;
            else if (pName.find("GAIN1") != std::string::npos || index == 2) g1 = signedDb(index, value);
            else if (pName.find("FREQ2") != std::string::npos || index == 3) f2 = 120.0f * std::pow(100.0f, norm);
            else if (pName.find("Q2") != std::string::npos || index == 4) q2 = 0.5f + norm * 9.5f;
            else if (pName.find("GAIN2") != std::string::npos || index == 5) g2 = signedDb(index, value);
            dyn.setPeqParams(f1, q1, g1, f2, q2, g2, pLevel);
            return;
        }

        if (hasAny(pName, {"SENSE", "SUST", "THRSH", "BASS"})) pSenseThresh = norm;
        else if (hasAny(pName, {"RATIO", "KNEE"})) pRatioKnee = norm;
        else if (hasAny(pName, {"ATTCK", "ATT"})) pAttack = norm;
        else if (hasAny(pName, {"REL", "DETCT", "DEC"})) pRelease = norm;
        else if (hasAny(pName, {"TONE", "TREBL"})) pTone = norm;
        else if (hasAny(pName, {"GAIN"})) pMakeupGain = norm;
        else if (!hasAny(pName, {"LVL", "LEVEL", "OUT", "VOL"})) {
            if (index == 0) pSenseThresh = norm;
            else if (index == 1) { pRatioKnee = norm; pTone = norm; pRelease = norm; }
            else if (index == 2) pLevel = (maxV >= 120) ? (static_cast<float>(value) / 100.0f) : norm;
            else if (index == 3) { pAttack = norm; pRelease = norm; }
        }

        dyn.setCompParams(pSenseThresh, pRatioKnee, pAttack, pRelease, pTone, pMakeupGain, pLevel);
    }

    void process(float* left, float* right, int frames) override {
        dyn.process(left, right, frames);
    }
};
