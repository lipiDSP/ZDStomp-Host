#include "ZoomDelays.hpp"
#include <string>
#include <algorithm>
#include <cctype>

class ZdlDelayAdapterDSP : public IZoomEffectDSP {
    ZdlEffectMetadata fMeta;
    float mangleTrem = 0.0f, manglePitch = 0.5f, mangleCrush = 0.0f;
    float mangleLfo = 0.0f, manglePitchPhase = 0.0f;
    std::vector<float> mangleBufL = std::vector<float>(4096, 0.0f);
    std::vector<float> mangleBufR = std::vector<float>(4096, 0.0f);
    int mangleWrite = 0;
    ZoomStandardDelay standardDelay;
    ZoomTapeEcho tapeEcho;
    ZoomAnalogDelay analogDelay;
    ZoomReverseDelay reverseDelay;
    ZoomDualDelay dualDelay;
    ZoomDynamicDelay dynaDelay;
    ZoomIceDelay iceDelay;
    ZoomTriggerHoldDelay trgHldDelay;
    ZoomLoFiDelay lofiDelay;
    ZoomSlapbackDelay slapbackDelay;
    ZoomStereoDelay stereoDelay;
    ZoomModDelay modDelay;
    ZoomTremoloDelay tremDelay;
    ZoomFilterDelay filterDelay;
    ZoomPitchDelay pitchDelay;
    ZoomMultiTapDelay multiTapDelay;
    ZoomStompDelay stompDelay;
    
    int effectType = 0;
    float pTime = 350.0f, pTimeR = 0.5f;
    float pFb = 40.0f, pFbL = 0.4f, pFbR = 0.4f;
    float pMix = 50.0f, pMixL = 0.5f, pMixR = 0.5f;
    float pDamp = 0.0f, pPP = 0.0f, pLvl = 100.0f;
    float pSens = 0.5f, pAmount = 0.5f;
    float pSize = 1.0f, pBlend = 0.5f, pHiPass = 0.0f;
    float pIntvl = 0.0f, pSlice = 0.0f, pSmear = 0.5f; 
    float pDuty = 1.0f, pThrsh = 0.5f; 
    float pSmpl = 0.0f, pBits = 0.0f, pFilter = 0.0f, pVinyl = 0.0f;
    float pDecay = 0.5f, pTone = 0.7f;
    float pRate = 0.5f, pDepth = 0.5f, pReso = 0.5f;
    float pLfo = 0.0f, pSpeed = 0.0f, pHpf = 0.0f, pGrit = 0.0f;
    float pShiftSemis = 0.0f;
    float pPtrn = 0.0f;
    float pMode = 0.0f;
    
public:
    explicit ZdlDelayAdapterDSP(const ZdlEffectMetadata& meta) : fMeta(meta) {
        std::string effectNameStr = meta.effectName;
        for (auto& c : effectNameStr) c = std::toupper(static_cast<unsigned char>(c));
        
        if (effectNameStr.find("TAPE") != std::string::npos) effectType = 1;
        else if (effectNameStr.find("ANLG") != std::string::npos || effectNameStr.find("ANALOG") != std::string::npos || effectNameStr.find("CARBON") != std::string::npos) effectType = 2;
        else if (effectNameStr.find("REV") != std::string::npos || effectNameStr.find("RVRS") != std::string::npos) effectType = 3;
        else if (effectNameStr.find("DUAL") != std::string::npos) effectType = 4;
        else if (effectNameStr.find("DYNA") != std::string::npos) effectType = 5;
        else if (effectNameStr.find("ICE") != std::string::npos) effectType = 6;
        else if (effectNameStr.find("TGHLDDLY") != std::string::npos || effectNameStr.find("HLD") != std::string::npos) effectType = 7;
        else if (effectNameStr.find("MANGLE") != std::string::npos) effectType = 17;
        else if (effectNameStr.find("LOFI") != std::string::npos || effectNameStr.find("LO-FI") != std::string::npos) effectType = 8;
        else if (effectNameStr.find("SLAP") != std::string::npos) effectType = 9;
        else if (effectNameStr.find("STEREO") != std::string::npos || effectNameStr.find("ST DLY") != std::string::npos) effectType = 10;
        else if (effectNameStr.find("MOD") != std::string::npos) effectType = 11;
        else if (effectNameStr.find("TREMDLY") != std::string::npos) effectType = 12;
        else if (effectNameStr.find("FLTRDLY") != std::string::npos) effectType = 13;
        else if (effectNameStr.find("PITCH") != std::string::npos) effectType = 14;
        else if (effectNameStr.find("MULTI") != std::string::npos || effectNameStr.find("MTAP") != std::string::npos || effectNameStr.find("MLTTP") != std::string::npos) effectType = 15;
        else if (effectNameStr.find("STOMP") != std::string::npos || effectNameStr.find("STMP") != std::string::npos) effectType = 16;
        else if (effectNameStr.find("STOMP") != std::string::npos || effectNameStr.find("STMP") != std::string::npos) effectType = 16;
        else effectType = 0;
        if (effectNameStr.find("STOMP") != std::string::npos || effectNameStr.find("STMP") != std::string::npos) effectType = 16; 
    }

    void prepare(double) override {}
    void reset() override {}

    void setParameter(int index, int32_t value) override {
        float norm = std::max(0.0f, std::min(1.0f, static_cast<float>(value) / 100.0f));

        if (effectType == 17) {
            std::string pName = "";
            float pNorm = norm;
            if (index >= 0 && index < static_cast<int>(fMeta.parameters.size())) {
                pName = fMeta.parameters[index].name;
                for (auto& c : pName) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
                float span = static_cast<float>(fMeta.parameters[index].maxVal - fMeta.parameters[index].minVal);
                if (span > 0.0f) pNorm = std::max(0.0f, std::min(1.0f, (value - fMeta.parameters[index].minVal) / span));
            }
            if (pName.find("TIME") != std::string::npos || pName.find("DLY") != std::string::npos) pTime = pNorm;
            else if (pName.find("FB") != std::string::npos || pName.find("FEED") != std::string::npos) pFb = pNorm;
            else if (pName.find("MIX") != std::string::npos || pName.find("BAL") != std::string::npos) pMix = pNorm;
            else if (pName.find("TREM") != std::string::npos || pName.find("MOD") != std::string::npos) mangleTrem = pNorm;
            else if (pName.find("PITCH") != std::string::npos || pName.find("DET") != std::string::npos) manglePitch = pNorm;
            else if (pName.find("CRUSH") != std::string::npos || pName.find("BIT") != std::string::npos || pName.find("LOFI") != std::string::npos) mangleCrush = pNorm;
            else if (pName.find("LVL") != std::string::npos || pName.find("LEVEL") != std::string::npos) pLvl = pNorm;
            else {
                if (index == 0) pTime = pNorm;
                else if (index == 1) pFb = pNorm;
                else if (index == 2) pMix = pNorm;
                else if (index == 3) mangleTrem = pNorm;
                else if (index == 4) manglePitch = pNorm;
                else if (index == 5) mangleCrush = pNorm;
                else if (index >= 6) pLvl = pNorm;
            }
            standardDelay.setParams(pTime, pFb, pMix, 0.25f, 0.0f, pLvl, 2000.0f);
            return;
        }
        if (effectType == 16) {
            if (index == 0) pMix = std::max(0.0f, std::min(100.0f, (static_cast<float>(value) / 120.0f) * 100.0f));
            else if (index == 1) pFb = static_cast<float>(value);
            else if (index == 2) pTime = static_cast<float>(value) + 1.0f;
            else if (index == 4) pMode = static_cast<float>(value);
            else if (index == 6) pDamp = std::max(0.0f, std::min(1.0f, static_cast<float>(value) / 10.0f));
            stompDelay.setParams(pTime, pFb, pMix, pDamp, pMode, 100.0f);
        }
        else if (effectType == 15) {
            if (index == 0) pTime = 20.0f + (static_cast<float>(value) / 100.0f) * 1980.0f;
            else if (index == 1) pPtrn = static_cast<float>(value);
            else if (index == 2) pMix = static_cast<float>(value);
            else if (index == 3) pTone = std::max(0.0f, std::min(1.0f, static_cast<float>(value) / 10.0f));
            else if (index == 4) pLvl = static_cast<float>(value);
            else if (index == 8) pFb = static_cast<float>(value);
            multiTapDelay.setParams(pTime, pFb, pMix, pPtrn, pTone, pLvl);
        }
        else if (effectType == 14) {
            if (index == 0) pTime = static_cast<float>(value);
            else if (index == 1) pMix = std::max(0.0f, std::min(100.0f, static_cast<float>(value)));
            else if (index == 2) pFb = std::max(0.0f, std::min(100.0f, static_cast<float>(value)));
            else if (index == 3) pTone = std::max(0.0f, std::min(1.0f, static_cast<float>(value) / 10.0f));
            else if (index == 4) pLvl = std::max(0.0f, std::min(150.0f, static_cast<float>(value)));
            else if (index == 8) {
                float tblNorm = (std::max(0.0f, std::min(100.0f, static_cast<float>(value))) - 50.0f) / 50.0f;
                pShiftSemis = tblNorm * 12.0f;
            }
            pitchDelay.setParams(pTime, pFb, pShiftSemis, pMix, pTone, pLvl, 2000.0f);
        }
        else if (effectType == 13) {
            if (index == 0) pTime = static_cast<float>(value);    
            else if (index == 1) pFb = static_cast<float>(value); 
            else if (index == 2) pMix = static_cast<float>(value);
            else if (index == 3) pRate = static_cast<float>(value);
            else if (index == 4) pDepth = static_cast<float>(value);
            else if (index == 5) pReso = static_cast<float>(value);
            else if (index >= 6) pLvl = static_cast<float>(value);
            filterDelay.setParams(pTime, pFb, pMix, pRate, pDepth, pReso, pLvl, 2000.0f);
        }
        else if (effectType == 12) {
            if (index == 0) pTime = static_cast<float>(value);    
            else if (index == 1) pFb = static_cast<float>(value); 
            else if (index == 2) pMix = static_cast<float>(value);
            else if (index == 3) pLfo = static_cast<float>(value);
            else if (index == 4) pDepth = static_cast<float>(value);
            else if (index == 5) pSpeed = static_cast<float>(value);
            else if (index == 6) pDamp = static_cast<float>(value);
            else if (index == 7) pHpf = static_cast<float>(value);
            else if (index == 8) pGrit = static_cast<float>(value);
            tremDelay.setParams(pTime, pFb, pMix, pLfo, pDepth, pSpeed, pDamp, pHpf, pGrit);
        }
        else if (effectType == 11) {
            if (index == 0) pDepth = static_cast<float>(value); 
            else if (index == 1) pTime = static_cast<float>(value);
            else if (index == 2) pFb = static_cast<float>(value); 
            else if (index == 3) pMix = static_cast<float>(value); 
            else if (index == 4) pRate = static_cast<float>(value); 
            else if (index == 5) pLvl = static_cast<float>(value); 
            modDelay.setParams(pDepth, pTime, pFb, pMix, pRate, pLvl);
        }
        else if (effectType == 10) {
            if (index == 0) pTime = norm;         
            else if (index == 1) pTimeR = norm;   
            else if (index == 2) pFbL = norm;     
            else if (index == 3) pFbR = norm;     
            else if (index == 4) pMixL = norm;    
            else if (index == 5) pMixR = norm;    
            else if (index >= 6) pLvl = norm;     
            stereoDelay.setParams(pTime, pTimeR, pFbL, pFbR, pMixL, pMixR, pLvl, 2000.0f);
        }
        else if (effectType == 9) {
            if (index == 0) pTime = norm;         
            else if (index == 1) pFb = norm;      
            else if (index == 2) pMix = norm;     
            else if (index == 3) pDecay = norm;   
            else if (index == 4) pTone = norm;    
            else if (index >= 5) pLvl = norm;     
            slapbackDelay.setParams(pTime, pFb, pMix, pDecay, pTone, pLvl, 300.0f);
        }
        else if (effectType == 8) {
            std::string pName = "";
            // Mangle & LoFi Delay: map Time, FB, Mix, Crush/Bits, Pitch/Smpl, Trem/Vinyl
            if (index == 0) pTime = static_cast<float>(value);
            else if (index == 1) pFb = static_cast<float>(value);
            else if (index == 2) pMix = static_cast<float>(value);
            else if (index == 3) { pSmpl = static_cast<float>(value); pBits = static_cast<float>(value) * 0.25f; }
            else if (index == 4) { pBits = static_cast<float>(value); pVinyl = static_cast<float>(value); }
            else if (index == 5) { pBlend = static_cast<float>(value); pVinyl = static_cast<float>(value); }
            else if (index == 6) pDamp = static_cast<float>(value);
            else if (index == 7) pFilter = static_cast<float>(value);
            else if (index >= 8) pVinyl = static_cast<float>(value);
            lofiDelay.setParams(pTime, pFb, pMix, pSmpl, pBits, pBlend, pDamp, pFilter, pVinyl);
        }
        else if (effectType == 7) {
            if (index == 0) pTime = norm;
            else if (index == 1) pDuty = norm;
            else if (index == 2) pMix = norm;
            else if (index == 3) pThrsh = norm;
            else if (index >= 4) pLvl = norm;
            trgHldDelay.setParams(pTime, pDuty, pMix, pThrsh, pLvl, 1000.0f);
        }
        else if (effectType == 6) {
            if (index == 0) pTime = static_cast<float>(value);
            else if (index == 1) pFb = static_cast<float>(value);
            else if (index == 2) pMix = static_cast<float>(value);
            else if (index == 3) pIntvl = static_cast<float>(value);
            else if (index == 4) pSlice = static_cast<float>(value);
            else if (index == 5) pBlend = static_cast<float>(value);
            else if (index == 6) pSmear = static_cast<float>(value);
            else if (index == 7) pDamp = static_cast<float>(value) / 10.0f;
            else if (index == 8) pHiPass = static_cast<float>(value) / 10.0f;
            iceDelay.setParams(pTime, pFb, pMix, pIntvl, pSlice, pBlend, pSmear, pDamp, pHiPass);
        }
        else if (effectType == 5) {
            if (index == 0) pTime = norm;         
            else if (index == 1) pFb = norm;      
            else if (index == 2) pSens = norm;    
            else if (index == 3) pAmount = norm;  
            else if (index >= 4) pLvl = norm;     
            dynaDelay.setParams(pTime, pFb, pSens, pAmount, pLvl, 2000.0f);
        }
        else if (effectType == 4) {
            if (index == 0) pTime = norm;         
            else if (index == 1) pTimeR = norm;   
            else if (index == 2) pDamp = norm;    
            else if (index == 3) pMix = norm;     
            else if (index == 4) pPP = norm;      
            else if (index == 5) pLvl = norm;     
            else if (index == 6) pFbL = norm;     
            else if (index >= 7) pFbR = norm;     
            dualDelay.setParams(pTime, pTimeR, pDamp, pMix, pPP, pLvl, pFbL, pFbR, 2000.0f);
        } else {
            if (index == 0) pTime = norm;
            else if (index == 1) pFb = norm;
            else if (index == 2) pMix = norm;
            else if (index == 3) pDamp = std::max(0.0f, std::min(1.0f, static_cast<float>(value) / 10.0f));
            else if (index == 4) pPP = (value > 0) ? 1.0f : 0.0f;
            else if (index >= 5) pLvl = std::max(0.0f, std::min(1.0f, static_cast<float>(value) / 150.0f));

            if (effectType == 1) tapeEcho.setParams(pTime, pFb, pMix, pDamp, pLvl, 2000.0f);
            else if (effectType == 2) analogDelay.setParams(pTime, pFb, pMix, pDamp, pPP, pLvl, 1200.0f);
            else if (effectType == 3) reverseDelay.setParams(pTime, pFb, pMix, pDamp, pLvl, 2500.0f);
            else standardDelay.setParams(pTime, pFb, pMix, pDamp, pPP, pLvl, 4000.0f);
        }
    }

    void process(float* left, float* right, int frames) override {
        if (effectType == 17) {
            std::vector<float> dryL(left, left + frames);
            std::vector<float> dryR(right, right + frames);
            standardDelay.process(left, right, frames);
            int bLen = static_cast<int>(mangleBufL.size());
            int halfB = bLen / 2;
            float pitchOffset = (manglePitch - 0.5f) * 2.0f; // -1 .. +1
            float pInc = std::abs(pitchOffset) * (1.2f / static_cast<float>(halfB));
            float steps = 256.0f - mangleCrush * 246.0f; // 256 steps (clean) down to 10 steps (heavy bitcrush)
            for (int i = 0; i < frames; ++i) {
                float wetL = left[i] - dryL[i];
                float wetR = right[i] - dryR[i];
                // 1. Pitch shift on delayed echoes
                if (std::abs(pitchOffset) > 0.03f) {
                    mangleBufL[mangleWrite] = wetL;
                    mangleBufR[mangleWrite] = wetR;
                    float p1 = manglePitchPhase;
                    float p2 = (p1 + 0.5f >= 1.0f) ? (p1 - 0.5f) : (p1 + 0.5f);
                    float d1 = (pitchOffset > 0.0f) ? (1.0f - p1) : p1;
                    float d2 = (pitchOffset > 0.0f) ? (1.0f - p2) : p2;
                    int i1 = (mangleWrite - static_cast<int>(d1 * halfB) + bLen) % bLen;
                    int i2 = (mangleWrite - static_cast<int>(d2 * halfB) + bLen) % bLen;
                    float w1 = 1.0f - std::abs(2.0f * p1 - 1.0f);
                    float w2 = 1.0f - std::abs(2.0f * p2 - 1.0f);
                    wetL = mangleBufL[i1] * w1 + mangleBufL[i2] * w2;
                    wetR = mangleBufR[i1] * w1 + mangleBufR[i2] * w2;
                    mangleWrite = (mangleWrite + 1) % bLen;
                    manglePitchPhase += pInc;
                    if (manglePitchPhase >= 1.0f) manglePitchPhase -= 1.0f;
                }
                // 2. True signal bitcrushing (quantization on wet signal, zero vinyl noise)
                if (mangleCrush > 0.02f) {
                    wetL = std::round(wetL * steps) / steps;
                    wetR = std::round(wetR * steps) / steps;
                }
                // 3. Tremolo chop on wet signal
                if (mangleTrem > 0.02f) {
                    mangleLfo += 5.5f / 44100.0f;
                    if (mangleLfo >= 1.0f) mangleLfo -= 1.0f;
                    float mod = 1.0f - mangleTrem * (0.5f + 0.5f * std::sin(mangleLfo * 6.2831853f));
                    wetL *= mod;
                    wetR *= mod;
                }
                left[i]  = dryL[i] + wetL;
                right[i] = dryR[i] + wetR;
            }
            return;
        }
        if (effectType == 1) tapeEcho.process(left, right, frames);
        else if (effectType == 2) analogDelay.process(left, right, frames);
        else if (effectType == 3) reverseDelay.process(left, right, frames);
        else if (effectType == 4) dualDelay.process(left, right, frames);
        else if (effectType == 5) dynaDelay.process(left, right, frames);
        else if (effectType == 6) iceDelay.process(left, right, frames);
        else if (effectType == 7) trgHldDelay.process(left, right, frames);
        else if (effectType == 8) lofiDelay.process(left, right, frames);
        else if (effectType == 9) slapbackDelay.process(left, right, frames);
        else if (effectType == 10) stereoDelay.process(left, right, frames);
        else if (effectType == 11) modDelay.process(left, right, frames);
        else if (effectType == 12) tremDelay.process(left, right, frames);
        else if (effectType == 13) filterDelay.process(left, right, frames);
        else if (effectType == 14) pitchDelay.process(left, right, frames);
        else if (effectType == 15) multiTapDelay.process(left, right, frames);
        else if (effectType == 16) stompDelay.process(left, right, frames);
        else standardDelay.process(left, right, frames);
    }
};
