#include "ZoomModulations.hpp"
#include <string>
#include <algorithm>
#include <cctype>

class ZdlModulationAdapterDSP : public IZoomEffectDSP {
    ZoomChorus chorus; ZoomFlanger flanger; ZoomPhaser phaser; ZoomTremolo tremolo; ZoomTriChorus triChorus;
    int effectType = 0; float pRate = 0.5f, pDepth = 0.5f, pExtra = 0.5f, pMix = 0.5f;
    ZdlEffectMetadata fMeta; std::string effectNameStr;

    float normalize(int index, int32_t val) {
        if (index < 0 || index >= (int)fMeta.parameters.size()) return 0.5f;
        auto& p = fMeta.parameters[index];
        float span = static_cast<float>(p.maxVal - p.minVal);
        return (span > 0.0f) ? std::max(0.0f, std::min(1.0f, (val - p.minVal) / span)) : 0.5f;
    }

public:
    explicit ZdlModulationAdapterDSP(const ZdlEffectMetadata& meta) : fMeta(meta) {
        effectNameStr = meta.effectName;
        for (auto& c : effectNameStr) c = std::toupper(static_cast<unsigned char>(c));

        if (effectNameStr.find("FLANG") != std::string::npos || effectNameStr.find("FLNGR") != std::string::npos || effectNameStr.find("FLG") != std::string::npos) effectType = 1;
        else if (effectNameStr.find("PHAS") != std::string::npos || effectNameStr.find("PHS") != std::string::npos) effectType = 2;
        else if (effectNameStr.find("TREM") != std::string::npos || effectNameStr.find("TRM") != std::string::npos || effectNameStr.find("VIBR") != std::string::npos) effectType = 3;
        else if (effectNameStr.find("CRN_TRI") != std::string::npos) effectType = 4;
        else effectType = 0;
    }
    void prepare(double) override {}
    void reset() override {}

    void setParameter(int index, int32_t value) override {
        float norm = normalize(index, value);
        
        if (effectType == 0 || effectType == 4) { 
            if (effectNameStr.find("CLONE") != std::string::npos) {
                if (index == 0) pDepth = norm; else if (index == 1) pRate = norm; else if (index == 3) pMix = norm;
            } else if (effectNameStr.find("CRN_") != std::string::npos) {
                if (index == 0) pRate = norm; else if (index == 1) pDepth = norm; else if (index == 3) pMix = norm;
            } else {
                if (index == 0) pDepth = norm; else if (index == 1) pRate = norm; else if (index == 2) pMix = norm;
            }
            
            if (effectType == 0) chorus.setParams(pRate, pDepth, pMix);
            else triChorus.setParams(pRate, pDepth, pMix);
            
        } else if (effectType == 1) { 
            if (index == 0) pDepth = norm; else if (index == 1) pRate = norm; else if (index == 2) pExtra = norm; else if (index == 3) pMix = norm;
            flanger.setParams(pRate, pDepth, pExtra, pMix);
        } else if (effectType == 2) { 
            if (index == 0) pRate = norm; else if (index == 1) pExtra = norm; else if (index == 2) pMix = norm;
            phaser.setParams(pRate, pExtra, pMix);
        } else if (effectType == 3) { 
            if (index == 0) pDepth = norm; else if (index == 1) pRate = norm; else if (index == 2) pMix = norm; else if (index == 3) pExtra = norm;
            tremolo.setParams(pRate, pDepth, pExtra, pMix);
        }
    }
    void process(float* left, float* right, int frames) override {
        if (effectType == 0) chorus.process(left, right, frames);
        else if (effectType == 1) flanger.process(left, right, frames);
        else if (effectType == 2) phaser.process(left, right, frames);
        else if (effectType == 3) tremolo.process(left, right, frames);
        else if (effectType == 4) triChorus.process(left, right, frames);
    }
};
