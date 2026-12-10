#include "ZoomDriveAmp.hpp"
#include <string>
#include <vector>
#include <algorithm>
#include <cctype>
#include <cmath>

class ZdlDriveAmpAdapterDSP : public IZoomEffectDSP {
    ZoomUniversalDriveAmpDSP dsp;
    ZdlEffectMetadata fMeta;
    std::vector<float> fNormParams;

    enum SubModel {
        MOD_GENERIC = 0, MOD_DZ_HERBERT, MOD_RECTO_ORG, MOD_BOOGIE_MK1, MOD_BOOGIE_MK3,
        MOD_XTASY_BLUE, MOD_JCM800, MOD_7TH_HEAVEN, MOD_KRAMPUS, MOD_RED_LOOM,
        MOD_POLLEX, MOD_VELVET, MOD_MUDDY, MOD_JTM45
    };

    SubModel subModel = MOD_GENERIC;
    bool isHiGainModel = false;
    bool isStereoAmp = false;
    float fInputTrim = 1.0f;
    float fCurrentGain = 0.5f;

    static std::string upStr(std::string s) {
        for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        return s;
    }

    static std::string compactStr(std::string s) {
        std::string out;
        for (char c : s) {
            unsigned char uc = static_cast<unsigned char>(c);
            if (!std::isspace(uc) && c != '_' && c != '-')
                out.push_back(static_cast<char>(std::toupper(uc)));
        }
        return out;
    }

public:
    explicit ZdlDriveAmpAdapterDSP(const ZdlEffectMetadata& meta, const std::string& filePath = "") : fMeta(meta) {
        fNormParams.assign(meta.parameters.size(), 0.5f);
        std::string n = upStr(meta.effectName + " " + filePath);
        isStereoAmp = (n.find("_ST") != std::string::npos || n.find("DRVST") != std::string::npos || n.find("ORGST") != std::string::npos);

        ZoomUniversalDriveAmpDSP::CircuitType cType = ZoomUniversalDriveAmpDSP::TYPE_AMP_MARSHALL;
        bool octFuzz = false, ratFilt = false, wFold = false, bassMod = false, alien = false, kramp = false;
        if (n.find("DZ_DRV") != std::string::npos || n.find("DZ DRV") != std::string::npos || n.find("DIEZEL") != std::string::npos) {
            subModel = MOD_DZ_HERBERT; cType = ZoomUniversalDriveAmpDSP::TYPE_AMP_ENGL; isHiGainModel = true;
        } else if (n.find("RCTOR") != std::string::npos || n.find("RECT") != std::string::npos || n.find("TREAD") != std::string::npos) {
            subModel = MOD_RECTO_ORG; cType = ZoomUniversalDriveAmpDSP::TYPE_AMP_RECTO; isHiGainModel = true;
        } else if (n.find("BGMK1") != std::string::npos || n.find("BG MK1") != std::string::npos) {
            subModel = MOD_BOOGIE_MK1; cType = ZoomUniversalDriveAmpDSP::TYPE_AMP_HIGAIN; isHiGainModel = true;
        } else if (n.find("BGMK3") != std::string::npos || n.find("BG MK3") != std::string::npos || n.find("BGN") != std::string::npos) {
            subModel = MOD_BOOGIE_MK3; cType = ZoomUniversalDriveAmpDSP::TYPE_AMP_HIGAIN; isHiGainModel = true;
        } else if (n.find("XTSBL") != std::string::npos || n.find("XTASY") != std::string::npos || n.find("XTC") != std::string::npos || n.find("BOG") != std::string::npos) {
            subModel = MOD_XTASY_BLUE; cType = ZoomUniversalDriveAmpDSP::TYPE_AMP_HIGAIN; isHiGainModel = true;
        } else if (n.find("MS800") != std::string::npos || n.find("MS 800") != std::string::npos || n.find("JCM800") != std::string::npos) {
            subModel = MOD_JCM800; cType = ZoomUniversalDriveAmpDSP::TYPE_AMP_MARSHALL; isHiGainModel = true;
        } else if (n.find("MS45") != std::string::npos || n.find("MS 45") != std::string::npos || n.find("JTM45") != std::string::npos) {
            subModel = MOD_JTM45; cType = ZoomUniversalDriveAmpDSP::TYPE_AMP_MARSHALL; isHiGainModel = false;
        } else if (n.find("7HEVN") != std::string::npos || n.find("7TH") != std::string::npos || n.find("HEAVEN") != std::string::npos) {
            subModel = MOD_7TH_HEAVEN; cType = ZoomUniversalDriveAmpDSP::TYPE_AMP_HIGAIN; alien = true; isHiGainModel = true;
        } else if (n.find("KRMPS") != std::string::npos || n.find("KRAMP") != std::string::npos) {
            subModel = MOD_KRAMPUS; cType = ZoomUniversalDriveAmpDSP::TYPE_AMP_ENGL; kramp = true; isHiGainModel = true;
        } else if (n.find("REDLM") != std::string::npos || n.find("RED LOOM") != std::string::npos) {
            subModel = MOD_RED_LOOM; cType = ZoomUniversalDriveAmpDSP::TYPE_AMP_HIGAIN; isHiGainModel = true;
        } else if (n.find("POLEX") != std::string::npos || n.find("POLLEX") != std::string::npos) {
            subModel = MOD_POLLEX; cType = ZoomUniversalDriveAmpDSP::TYPE_AMP_RECTO; isHiGainModel = true;
        } else if (n.find("VELVT") != std::string::npos || n.find("VELVET") != std::string::npos) {
            subModel = MOD_VELVET; cType = ZoomUniversalDriveAmpDSP::TYPE_AMP_HIGAIN; isHiGainModel = true;
        } else if (n.find("MUDDY") != std::string::npos) {
            subModel = MOD_MUDDY; cType = ZoomUniversalDriveAmpDSP::TYPE_AMP_HIGAIN; isHiGainModel = true;
        } else if (n.find("ALIEN") != std::string::npos || n.find("REVO") != std::string::npos || n.find("5150") != std::string::npos || n.find("ENGL") != std::string::npos || n.find("KRANK") != std::string::npos) {
            cType = ZoomUniversalDriveAmpDSP::TYPE_AMP_HIGAIN; alien = true; isHiGainModel = true;
        } else if (n.find("MS1959") != std::string::npos || n.find("MS ") != std::string::npos || n.find("ORG120") != std::string::npos || n.find("HW100") != std::string::npos || n.find("HIWATT") != std::string::npos) {
            cType = ZoomUniversalDriveAmpDSP::TYPE_AMP_MARSHALL;
        } else if (n.find("UK30") != std::string::npos || n.find("VX ") != std::string::npos || n.find("MACH30") != std::string::npos || n.find("MATCH") != std::string::npos) {
            cType = ZoomUniversalDriveAmpDSP::TYPE_AMP_VOX;
        } else if (n.find("FDBMAN") != std::string::npos || n.find("FDDLX") != std::string::npos || n.find("FDMSTR") != std::string::npos || n.find("FD_TW") != std::string::npos || n.find("FD ") != std::string::npos || n.find("TW ") != std::string::npos || n.find("VIBRO") != std::string::npos) {
            cType = ZoomUniversalDriveAmpDSP::TYPE_AMP_FENDER;
        } else if (n.find("SVT") != std::string::npos || n.find("B15") != std::string::npos || n.find("AG ") != std::string::npos || n.find("SM ") != std::string::npos || n.find("MB ") != std::string::npos || n.find("DARK") != std::string::npos || n.find("BASS") != std::string::npos) {
            cType = ZoomUniversalDriveAmpDSP::TYPE_AMP_BASS; bassMod = true;
        } else if (n.find("METAL") != std::string::npos || n.find("SLAM") != std::string::npos) {
            cType = ZoomUniversalDriveAmpDSP::TYPE_METAL; isHiGainModel = true;
        } else if (n.find("FUZZ") != std::string::npos || n.find("MUFF") != std::string::npos) {
            cType = ZoomUniversalDriveAmpDSP::TYPE_FUZZ; octFuzz = (n.find("OCT") != std::string::npos);
        } else if (n.find("SQUEAK") != std::string::npos || n.find("DIST") != std::string::npos || n.find("DS-1") != std::string::npos) {
            cType = ZoomUniversalDriveAmpDSP::TYPE_DISTORTION; ratFilt = (n.find("SQUEAK") != std::string::npos || n.find("RAT") != std::string::npos);
        } else if (n.find("KLON") != std::string::npos || n.find("CENTA") != std::string::npos || n.find("BOOST") != std::string::npos) {
            cType = ZoomUniversalDriveAmpDSP::TYPE_KLON_BOOST;
        } else if (n.find("TS") != std::string::npos || n.find("SCREAM") != std::string::npos || n.find("OD") != std::string::npos || n.find("OVERDRIVE") != std::string::npos) {
            cType = ZoomUniversalDriveAmpDSP::TYPE_TS_OD;
        }
        int vProf = (subModel == MOD_7TH_HEAVEN) ? 1 : ((subModel == MOD_BOOGIE_MK1 || subModel == MOD_BOOGIE_MK3) ? 2 : ((subModel == MOD_RED_LOOM) ? 3 : ((subModel == MOD_POLLEX) ? 4 : ((subModel == MOD_VELVET) ? 5 : ((subModel == MOD_MUDDY) ? 6 : ((subModel == MOD_DZ_HERBERT) ? 7 : ((subModel == MOD_KRAMPUS) ? 8 : 0)))))));
        dsp.configure(cType, octFuzz, ratFilt, wFold, bassMod, alien, kramp, vProf);
        dsp.setBuiltInCab(!isStereoAmp);
        updateDspParams();
    }
    void prepare(double sampleRate) override { dsp.prepare(sampleRate); }
    void reset() override { dsp.reset(); }

    void setParameter(int index, int32_t value) override {
        if (index < 0 || index >= static_cast<int>(fMeta.parameters.size())) return;
        const auto& pm = fMeta.parameters[index];
        float span = static_cast<float>(pm.maxVal - pm.minVal);
        fNormParams[index] = (span > 0.0f) ? clampVal((value - pm.minVal) / span, 0.0f, 1.0f) : 0.5f;
        updateDspParams();
    }

    void process(float* left, float* right, int numSamples) override {
        // Dinamikus preBoost: 0-s gainnél nem tolja túl, 100%-nál megvan a teljes hi-gain tartalék
        float hiScale = isHiGainModel ? (0.55f + fCurrentGain * 1.80f) : 1.0f;
        float preBoost = fInputTrim * hiScale;
        if (std::fabs(preBoost - 1.0f) > 0.001f) {
            for (int i = 0; i < numSamples; ++i) { left[i] *= preBoost; right[i] *= preBoost; }
        }
        dsp.process(left, right, numSamples);
    }

private:
    void updateDspParams() {
        float gain1 = -1.0f, gain2 = -1.0f;
        float in1 = -1.0f, in2 = -1.0f;
        float bass = 0.5f, mid = 0.5f, treble = 0.55f, pres = 0.55f;
        float tube = isHiGainModel ? 0.55f : 0.40f, blend = 0.0f, lvl = 0.75f;
        bool hasBlend = false;
        float deepVal = 0.5f, midCutVal = 0.0f, modeVal = 0.5f, structVal = 0.5f;

        for (size_t i = 0; i < fMeta.parameters.size() && i < fNormParams.size(); ++i) {
            std::string p = compactStr(fMeta.parameters[i].name);
            float v = fNormParams[i];
            if (p == "GAIN1" || p == "PREGAIN" || p == "DRIVE1" || p == "CH1GAIN" || p == "RHYGAIN") {
                gain1 = v;
            } else if (p == "GAIN2" || p == "POSTGAIN" || p == "DRIVE2" || p == "CH2GAIN" || p == "LEADGAIN" || p == "LEAD" || p == "OVERDRIVE" || p == "OD") {
                gain2 = v;
            } else if (p.find("GAIN") != std::string::npos || p.find("DRIVE") != std::string::npos || p.find("DIST") != std::string::npos || p.find("SUST") != std::string::npos) {
                if (gain1 < 0.0f) gain1 = v;
                else if (gain2 < 0.0f) gain2 = v;
                else gain1 = 0.5f * (gain1 + v);
            } else if (p == "IN1" || p == "INPUT1" || p == "CH1IN" || p == "NORM" || p == "NORMAL") {
                in1 = v;
            } else if (p == "IN2" || p == "INPUT2" || p == "CH2IN" || p == "BRIGHT" || p == "HIGH") {
                in2 = v;
            } else if (p == "IN" || p == "INPUT" || p == "SENS" || p == "TRIM" || p == "INLVL" || p == "INPUTLVL") {
                if (in1 < 0.0f) in1 = v;
                else if (in2 < 0.0f) in2 = v;
            } else if (p.find("BASS") != std::string::npos || p.find("LOW") != std::string::npos) {
                bass = v;
            } else if (p == "MIDCUT") {
                midCutVal = v;
            } else if (p.find("MID") != std::string::npos) {
                mid = v;
            } else if (p.find("TREB") != std::string::npos || p.find("TONE") != std::string::npos) {
                treble = v;
            } else if (p.find("PRES") != std::string::npos) {
                pres = v;
            } else if (p.find("DEEP") != std::string::npos) {
                deepVal = v;
            } else if (p.find("MODE") != std::string::npos) {
                modeVal = v;
            } else if (p.find("STRUCT") != std::string::npos) {
                structVal = v;
            } else if (p.find("TUBE") != std::string::npos) {
                tube = v;
            } else if (p.find("BLEND") != std::string::npos || p.find("MIX") != std::string::npos) {
                blend = v; hasBlend = true;
            } else if (p.find("VOL") != std::string::npos || p.find("LEVEL") != std::string::npos || p.find("OUT") != std::string::npos) {
                lvl = v;
            }
        }

        float gain = 0.55f;
        if (gain1 >= 0.0f && gain2 >= 0.0f) {
            float cascade = 1.0f - (1.0f - gain1 * 0.85f) * (1.0f - gain2 * 0.85f);
            gain = clampVal(0.45f * (gain1 + gain2) * 0.5f + 0.55f * cascade, 0.0f, 1.0f);
            tube = clampVal(tube + gain2 * 0.25f, 0.0f, 1.0f);
        } else if (gain1 >= 0.0f) {
            gain = gain1;
        } else if (gain2 >= 0.0f) {
            gain = gain2;
        }

        if (in1 >= 0.0f && in2 >= 0.0f) {
            float sumIn = clampVal(in1 * 0.75f + in2 * 0.85f, 0.0f, 1.5f);
            fInputTrim = 0.35f + sumIn * 1.35f;
            treble = clampVal(treble + (in2 - in1) * 0.18f, 0.0f, 1.0f);
        } else if (in1 >= 0.0f) {
            fInputTrim = 0.45f + in1 * 1.25f;
        } else if (in2 >= 0.0f) {
            fInputTrim = 0.45f + in2 * 1.25f;
        } else {
            fInputTrim = 1.0f;
        }

        // Szélesített gain-görbe: alacsony állásban tiszta/crunch, feljebb tekerve fokozatos telítés
        float shapedGain = std::pow(gain, 1.35f);

        switch (subModel) {
            case MOD_DZ_HERBERT:
                bass = clampVal(bass + (deepVal - 0.5f) * 0.55f, 0.0f, 1.0f);
                mid  = clampVal(mid - midCutVal * 0.65f, 0.0f, 1.0f);
                gain = clampVal(0.06f + shapedGain * 0.94f, 0.0f, 1.0f); break;
            case MOD_RECTO_ORG:
                gain = clampVal(0.05f + modeVal * 0.14f + shapedGain * 0.86f, 0.0f, 1.0f);
                pres = clampVal(pres + modeVal * 0.20f, 0.0f, 1.0f);
                mid  = clampVal(mid - modeVal * 0.18f, 0.0f, 1.0f); break;
            case MOD_BOOGIE_MK1:
            case MOD_BOOGIE_MK3:
                gain = clampVal(0.04f + shapedGain * 0.96f, 0.0f, 1.0f);
                mid  = clampVal(mid + 0.12f, 0.0f, 1.0f); break;
            case MOD_XTASY_BLUE:
                gain = clampVal(0.05f + structVal * 0.12f + shapedGain * 0.88f, 0.0f, 1.0f);
                tube = clampVal(0.50f + structVal * 0.30f, 0.0f, 1.0f); break;
            case MOD_JCM800:
                gain = clampVal(0.04f + shapedGain * 0.96f, 0.0f, 1.0f); break;
            case MOD_JTM45:
                gain = clampVal(0.03f + shapedGain * 0.85f, 0.0f, 1.0f);
                bass = clampVal(bass + 0.10f, 0.0f, 1.0f);
                tube = 0.65f; break;
            case MOD_7TH_HEAVEN:
                gain = clampVal(0.08f + shapedGain * 0.92f, 0.0f, 1.0f);
                bass = clampVal(bass * 0.88f, 0.0f, 1.0f);
                pres = clampVal(pres + 0.14f, 0.0f, 1.0f); break;
            case MOD_KRAMPUS:
                gain = clampVal(0.10f + shapedGain * 0.90f, 0.0f, 1.0f); break;
            case MOD_RED_LOOM:
                gain = clampVal(0.06f + shapedGain * 0.94f, 0.0f, 1.0f);
                mid  = clampVal(mid + 0.15f, 0.0f, 1.0f); tube = 0.72f; break;
            case MOD_POLLEX:
                gain = clampVal(0.06f + shapedGain * 0.94f, 0.0f, 1.0f);
                bass = clampVal(bass + 0.12f, 0.0f, 1.0f);
                mid  = clampVal(mid - 0.14f, 0.0f, 1.0f); break;
            case MOD_VELVET:
                gain = clampVal(0.06f + shapedGain * 0.94f, 0.0f, 1.0f);
                treble = clampVal(treble * 0.78f, 0.0f, 1.0f); tube = 0.80f; break;
            case MOD_MUDDY:
                gain = clampVal(0.08f + shapedGain * 0.92f, 0.0f, 1.0f);
                bass = clampVal(bass + 0.22f, 0.0f, 1.0f);
                treble = clampVal(treble * 0.72f, 0.0f, 1.0f); break;
            default:
                gain = clampVal(0.03f + shapedGain * 0.97f, 0.0f, 1.0f); break;
        }
        fCurrentGain = gain;
        dsp.setParams(gain, treble, bass, mid, pres, tube, blend, lvl, hasBlend);
    }
};
