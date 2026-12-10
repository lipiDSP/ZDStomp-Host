#include "ZoomReverbs.hpp"
#include <string>
#include <algorithm>
#include <cctype>
#include <initializer_list>

class ZdlReverbAdapterDSP : public IZoomEffectDSP {
    ZoomUniversalReverbDSP rev;
    ZdlEffectMetadata fMeta;

    float pDecay  = 0.50f;
    float pPreD   = 0.15f;
    float pTone   = 0.65f;
    float pLoDamp = 0.15f;
    float pMod    = 0.45f;
    float pShimLo = 0.30f;
    float pSense  = 0.50f;
    float pMix    = 0.45f;
    float pLvl    = 1.00f;
    bool  pDryOn  = true;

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

public:
    explicit ZdlReverbAdapterDSP(const ZdlEffectMetadata& meta) : fMeta(meta) {
        std::string en = toUpper(meta.effectName);

        if (hasAny(en, {"SPRING"})) {
            rev.configure(ZoomUniversalReverbDSP::MODE_SPRING, 0.85f, false, false);
        } else if (hasAny(en, {"GATE", "RVS"})) {
            bool isRvs = (en.find("RVS") != std::string::npos);
            rev.configure(ZoomUniversalReverbDSP::MODE_GATEREV, 1.05f, isRvs, false);
        } else if (hasAny(en, {"DYNA", "DUAL"})) {
            rev.configure(ZoomUniversalReverbDSP::MODE_DYNDUAL, 1.15f, false, false);
        } else if (hasAny(en, {"MOD", "SHIM", "SPC", "HOLE", "TREM", "PARTIC", "HOLY", "CHORAL", "GALAC", "HYDRA", "STASIS"})) {
            bool isShim = hasAny(en, {"SHIM", "PARTIC", "GALAC", "HYDRA", "HOLY"});
            rev.configure(ZoomUniversalReverbDSP::MODE_MODSHIM, 1.30f, false, isShim);
        } else {
            float rScale = 1.0f;
            if (hasAny(en, {"CAVE"})) {
                rScale = 1.55f;
                pTone = 0.42f;
            } else if (hasAny(en, {"ROOM", "CLOSET", "AMBI", "EARLY", "TINY", "AIR"})) {
                rScale = 0.68f;
            } else if (hasAny(en, {"HALL", "CHURCH", "ARENA"})) {
                rScale = 1.35f;
            }
            rev.configure(ZoomUniversalReverbDSP::MODE_SPACE, rScale, false, false);
        }
    }

    void prepare(double sampleRate) override {
        rev.prepare(sampleRate);
    }

    void reset() override {
        rev.reset();
    }

    void setParameter(int index, int32_t value) override {
        float norm = normalize(index, value);
        std::string pName = "";
        int32_t maxV = 100;
        if (index >= 0 && index < static_cast<int>(fMeta.parameters.size())) {
            pName = toUpper(fMeta.parameters[index].name);
            maxV = std::max(1, fMeta.parameters[index].maxVal);
        }

        if (pName == "DRY") {
            pDryOn = (value > 0);
        } else if (pName == "TAIL" || pName == "ON" || pName == "TI" || pName == "LOOP" || pName == "L3" || pName == "P8" || pName == "X8") {
            // Internal Zoom DSP flags / tail mode - do not override Mix or Decay
        } else if (hasAny(pName, {"H8", "HI8", "OCT+", "OCT1", "SHIM"})) {
            pMod = norm;
        } else if (hasAny(pName, {"L8", "LO8", "OCT-", "OCT2", "SUB"})) {
            pShimLo = norm;
        } else if (hasAny(pName, {"LODMP", "LO-DMP", "LOWDMP", "LO DAMP", "LOW", "BASS"})) {
            pLoDamp = norm;
        } else if (hasAny(pName, {"HIDMP", "HI-DMP", "HIGHDMP", "HI DAMP", "DAMP", "DMP"})) {
            pTone = 1.0f - norm;
        } else if (hasAny(pName, {"TONE", "COLOR", "BRIGHT", "TREB", "HI", "EQ", "FILT"})) {
            pTone = norm;
        } else if (hasAny(pName, {"DECAY", "TIME", "SIZE", "LEN"})) {
            pDecay = norm;
        } else if (hasAny(pName, {"PRE", "PDLY", "P-DLY", "PRED", "DLY"})) {
            pPreD = norm;
        } else if (hasAny(pName, {"MOD", "PITCH", "DEPTH", "RATE", "SPEED", "CHOR", "DET"})) {
            pMod = norm;
        } else if (hasAny(pName, {"SENS", "THRSH", "GATE", "ATT", "DUCK"})) {
            pSense = norm;
        } else if (hasAny(pName, {"MIX", "BAL", "WET", "BLEND", "E.LVL", "ELVL"})) {
            pMix = norm;
        } else if (hasAny(pName, {"LVL", "LEVEL", "VOL", "OUT"})) {
            pLvl = (maxV >= 120) ? (static_cast<float>(value) / 100.0f) : (0.5f + norm * 0.7f);
        } else {
            if (index == 0) pDecay = norm;
            else if (index == 1) pPreD = norm;
            else if (index == 2) pTone = norm;
            else if (index == 3) pMix = norm;
            else if (index == 4) pLvl = norm * 1.2f;
        }

        // If Dry=0 (Kill-Dry), force 100% wet mix; otherwise use smooth pMix
        float effectiveMix = pDryOn ? (pMix * 0.85f) : 1.0f;
        rev.setParams(pDecay, pPreD, pTone, pLoDamp, pMod, pShimLo, pSense, effectiveMix, pLvl);
    }

    void process(float* left, float* right, int frames) override {
        rev.process(left, right, frames);
    }
};
