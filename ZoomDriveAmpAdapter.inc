#include "ZoomDriveAmp.hpp"
#include <string>
#include <algorithm>
#include <cctype>
#include <initializer_list>

class ZdlDriveAmpAdapterDSP : public IZoomEffectDSP {
    ZoomUniversalDriveAmpDSP drv;
    ZdlEffectMetadata fMeta;

    float pGain = 0.55f, pTone = 0.55f, pBass = 0.50f, pMid = 0.50f;
    float pPres = 0.50f, pTube = 0.40f, pBlend = 0.00f, pLvl = 0.80f;
    bool hasExplicitBlend = false;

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
    explicit ZdlDriveAmpAdapterDSP(const ZdlEffectMetadata& meta) : fMeta(meta) {
        std::string en = toUpper(meta.effectName);
        ZoomUniversalDriveAmpDSP::CircuitType ctype = ZoomUniversalDriveAmpDSP::TYPE_TS_OD;

        bool isOct = hasAny(en, {"OCT", "OCTAVE"});
        bool isRat = hasAny(en, {"SQUEAK", "SQUEK", "RAT", "POLLEX", "POLEX"});
        bool isWF  = hasAny(en, {"WAVEFOLD", "BITCRUSH"});
        bool isBas = hasAny(en, {"BASS", "SVT", "HRT3500", "MARK_B", "AC_B_PRE", "CMN_BASS", "B_MAN", "FLIPTOP", "GKRUEGR", "_SMR", "B_OD", "DI5", "DI_PLUS"});
        bool isAlien = hasAny(en, {"ALIEN"});
        bool isKramp = hasAny(en, {"KRMPS", "KRAMPUS"});
        if (hasAny(en, {"CAB", "1960", "GJ_IR", "HYBRIDIR", "IRDUAL"})) {
            ctype = ZoomUniversalDriveAmpDSP::TYPE_CABINET;
        } else if (hasAny(en, {"SVT", "HRT3500", "MARK_B", "BASS_PRE", "AC_B_PRE", "CMN_BASS", "B_MAN", "FLIPTOP", "GKRUEGR", "_SMR"})) {
            ctype = ZoomUniversalDriveAmpDSP::TYPE_AMP_BASS;
        } else if (hasAny(en, {"ENGL", "Z_NEOS", "DZ_DRV", "DZ DRV", "DZ DRIVE", "DIEZEL", "KRMPS", "KRAMPUS"})) {
            ctype = ZoomUniversalDriveAmpDSP::TYPE_AMP_ENGL;
        } else if (hasAny(en, {"BGGRID", "BGTHRTTL", "BG_CRNCH", "Z_DREAM", "RCTORG", "RECTI", "RECT", "BGMK", "BG MARK", "BOOGIE"})) {
            ctype = ZoomUniversalDriveAmpDSP::TYPE_AMP_RECTO;
        } else if (hasAny(en, {"5150", "REVO_1", "ALIEN", "SYNX2", "_HEAVEN", "7HEVN", "7 HEVN", "7 HEAVEN", "NAMR"})) {
            ctype = ZoomUniversalDriveAmpDSP::TYPE_AMP_HIGAIN;
        } else if (hasAny(en, {"JCM800", "MS800", "MS 800", "PLEXI", "MS_1959", "MS1959", "MS 1959", "MS45", "MS 45", "MSCRUNCH", "NAMPLEX", "HW_STACK", "HW100", "HW 100", "ORG120", "OR120"})) {
            ctype = ZoomUniversalDriveAmpDSP::TYPE_AMP_MARSHALL;
        } else if (hasAny(en, {"VX_COMBO", "VX_JMI", "UK30A", "UK 30A", "MATCH_30", "MACH30", "MATCH30", "TONECITY"})) {
            ctype = ZoomUniversalDriveAmpDSP::TYPE_AMP_VOX;
        } else if (hasAny(en, {"FDCOMBO", "FD_VIBRO", "FD VIBRO", "FDBMAN", "FD B-MAN", "FDDLX", "FD DLX", "FDMSTR", "FD MASTER", "FD_TWR", "FD TWIN", "DELUXE", "TW_ROCK", "Z_CLEAN", "_SUPERB", "AG_AMP", "ACOSIM"})) {
            ctype = ZoomUniversalDriveAmpDSP::TYPE_AMP_FENDER;
        } else if (hasAny(en, {"MUFF", "FUZZ", "FZSML", "TB_MK15", "DIRTBOX", "WAVEFOLD", "BITCRUSH", "VELVET", "VELVT"})) {
            ctype = ZoomUniversalDriveAmpDSP::TYPE_FUZZ;
        } else if (hasAny(en, {"METAL", "MTLWRLD", "EXTRMDS", "BOTTOM", "RED_CRU", "TANGERIN", "SCORCH", "REDLM"})) {
            ctype = ZoomUniversalDriveAmpDSP::TYPE_METAL;
        } else if (hasAny(en, {"DIST", "SQUEAK", "SQUEK", "GOVERNOR", "HOTBOX", "LEAD", "Z_WILD", "Z_MP1", "POLLEX", "POLEX", "MUDDY"})) {
            ctype = ZoomUniversalDriveAmpDSP::TYPE_DISTORTION;
        } else if (hasAny(en, {"CENTA", "BLUES", "BRKR", "BOOST", "GAIN", "DI5", "DI_PLUS", "BASS_BB", "PURESTDR", "XTASY", "XTSBL"})) {
            ctype = ZoomUniversalDriveAmpDSP::TYPE_KLON_BOOST;
        } else {
            ctype = ZoomUniversalDriveAmpDSP::TYPE_TS_OD;
        }
        drv.configure(ctype, isOct, isRat, isWF, isBas, isAlien, isKramp);
    }

    void prepare(double sampleRate) override { drv.prepare(sampleRate); }
    void reset() override { drv.reset(); }
    void setParameter(int index, int32_t value) override {
        float norm = normalize(index, value);
        std::string pName = ""; int32_t maxV = 100;
        if (index >= 0 && index < static_cast<int>(fMeta.parameters.size())) {
            pName = toUpper(fMeta.parameters[index].name); maxV = std::max(1, fMeta.parameters[index].maxVal);
        }
        if (pName == "INPUT" || pName == "IN") { pGain = std::min(1.0f, pGain + (value > 0 ? 0.14f : 0.0f)); }
        else if (hasAny(pName, {"GAIN", "DIST", "DRV", "DRIVE", "OD", "FUZZ", "BASS_DRV"})) pGain = norm;
        else if (hasAny(pName, {"TONE", "TREB", "HI", "HIGH", "FILT", "COLOR", "BRIGHT"})) pTone = norm;
        else if (hasAny(pName, {"BASS", "LOW", "LO", "SUB", "BOTTOM", "DEPTH"})) pBass = norm;
        else if (hasAny(pName, {"MID", "MIDDLE", "PARA"})) pMid = norm;
        else if (hasAny(pName, {"PRES", "EDGE", "BITE"})) pPres = norm;
        else if (hasAny(pName, {"TUBE", "SAG", "BIAS", "COMP"})) pTube = norm;
        else if (hasAny(pName, {"BLEND", "MIX", "DRY", "BAL", "MIC"})) { pBlend = norm; hasExplicitBlend = true; }
        else if (pName == "OUT" || pName == "OUTPUT" || pName == "CAB") { drv.setBuiltInCab(value == 0); }
        else if (hasAny(pName, {"LVL", "LEVEL", "VOL", "MSTR", "MASTER"})) { pLvl = (maxV >= 120) ? (static_cast<float>(value) / 100.0f) : norm; }
        else {
            if (index == 0) pGain = norm; else if (index == 1) pTone = norm;
            else if (index == 2) pLvl = (maxV >= 120) ? (static_cast<float>(value) / 100.0f) : norm;
            else if (index == 3) pBass = norm; else if (index == 4) pMid = norm; else if (index == 5) pPres = norm;
        }
        drv.setParams(pGain, pTone, pBass, pMid, pPres, pTube, pBlend, pLvl, hasExplicitBlend);
    }
    void process(float* left, float* right, int frames) override { drv.process(left, right, frames); }
};
