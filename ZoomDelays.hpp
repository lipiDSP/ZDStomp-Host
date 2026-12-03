#pragma once
#include <vector>
#include <cmath>
#include <algorithm>

class ZoomStandardDelay {
    std::vector<float> bufL, bufR; 
    int writePtr = 0; 
    float currentDelay = 0.0f, targetDelay = 0.0f;
    float feedback = 0.0f, mix = 0.5f, outLevel = 1.0f, dampL = 0.0f, dampR = 0.0f, dampAlpha = 1.0f;
    bool pingPong = false; 
    const int MASK = 262143; 
    const float SR = 44100.0f;
public:
    ZoomStandardDelay() { bufL.assign(262144, 0.0f); bufR.assign(262144, 0.0f); }
    void setParams(float timeNorm, float fbNorm, float mixNorm, float dampNorm, float ppNorm, float lvlNorm, float maxTimeMs) {
        float ms = 10.0f + timeNorm * (maxTimeMs - 10.0f);
        targetDelay = ms * (SR / 1000.0f);
        if (currentDelay == 0.0f) currentDelay = targetDelay;
        feedback = fbNorm * 0.95f; mix = mixNorm; outLevel = 1.0f + (lvlNorm * 0.5f);
        dampAlpha = 1.0f - (dampNorm * 0.8f); pingPong = (ppNorm > 0.5f);
    }
    void process(float* inL, float* inR, int frames) {
        for (int i = 0; i < frames; ++i) {
            currentDelay = currentDelay * 0.999f + targetDelay * 0.001f;
            float readL = (float)writePtr - currentDelay; 
            float readR = (float)writePtr - (pingPong ? currentDelay * 0.5f : currentDelay);
            while (readL < 0.0f) { readL += 262144.0f; } 
            while (readR < 0.0f) { readR += 262144.0f; }
            int p1L = ((int)readL) & MASK; float dOutL = bufL[p1L] + (bufL[(p1L + 1) & MASK] - bufL[p1L]) * (readL - (float)(int)readL);
            int p1R = ((int)readR) & MASK; float dOutR = bufR[p1R] + (bufR[(p1R + 1) & MASK] - bufR[p1R]) * (readR - (float)(int)readR);
            dampL = dampL + dampAlpha * (dOutL - dampL); dampR = dampR + dampAlpha * (dOutR - dampR);
            float inputL = inL[i] + 1e-9f; float inputR = inR[i] + 1e-9f;
            if (pingPong) { 
                bufL[writePtr] = std::max(-1.5f, std::min(1.5f, inputL + dampR * feedback)); 
                bufR[writePtr] = std::max(-1.5f, std::min(1.5f, inputR + dampL * feedback)); 
            } else { 
                bufL[writePtr] = std::max(-1.5f, std::min(1.5f, inputL + dampL * feedback)); 
                bufR[writePtr] = std::max(-1.5f, std::min(1.5f, inputR + dampR * feedback)); 
            }
            inL[i] = (inputL + (dampL * mix * 1.5f)) * outLevel; inR[i] = (inputR + (dampR * mix * 1.5f)) * outLevel;
            writePtr = (writePtr + 1) & MASK;
        }
    }
};

class ZoomTapeEcho {
    std::vector<float> bufL, bufR; 
    int writePtr = 0; 
    float currentDelay = 0.0f, targetDelay = 0.0f;
    float feedback = 0.0f, mix = 0.5f, outLevel = 1.0f, dampL = 0.0f, dampR = 0.0f, dampAlpha = 1.0f;
    float lfoPhase = 0.0f; 
    const int MASK = 262143; const float SR = 44100.0f;
public:
    ZoomTapeEcho() { bufL.assign(262144, 0.0f); bufR.assign(262144, 0.0f); }
    void setParams(float timeNorm, float fbNorm, float mixNorm, float dampNorm, float lvlNorm, float maxTimeMs) {
        float ms = 10.0f + timeNorm * (maxTimeMs - 10.0f);
        targetDelay = ms * (SR / 1000.0f);
        if (currentDelay == 0.0f) currentDelay = targetDelay;
        feedback = fbNorm * 0.95f; mix = mixNorm; outLevel = 1.0f + (lvlNorm * 0.5f);
        dampAlpha = 1.0f - (dampNorm * 0.95f);
    }
    void process(float* inL, float* inR, int frames) {
        for (int i = 0; i < frames; ++i) {
            float wowOffset = std::sin(lfoPhase * 2.0f * 3.14159265f) * 15.0f; 
            currentDelay = currentDelay * 0.999f + targetDelay * 0.001f;
            float readL = (float)writePtr - (currentDelay + wowOffset); 
            float readR = (float)writePtr - (currentDelay + wowOffset);
            while (readL < 0.0f) { readL += 262144.0f; }
            while (readR < 0.0f) { readR += 262144.0f; }
            int p1L = ((int)readL) & MASK; float dOutL = bufL[p1L] + (bufL[(p1L + 1) & MASK] - bufL[p1L]) * (readL - (float)(int)readL);
            int p1R = ((int)readR) & MASK; float dOutR = bufR[p1R] + (bufR[(p1R + 1) & MASK] - bufR[p1R]) * (readR - (float)(int)readR);
            dampL = dampL + dampAlpha * (dOutL - dampL); dampR = dampR + dampAlpha * (dOutR - dampR);
            float inputL = inL[i] + 1e-9f; float inputR = inR[i] + 1e-9f;
            bufL[writePtr] = std::max(-1.5f, std::min(1.5f, inputL + dampL * feedback)); 
            bufR[writePtr] = std::max(-1.5f, std::min(1.5f, inputR + dampR * feedback)); 
            inL[i] = (inputL + (dampL * mix * 1.5f)) * outLevel; inR[i] = (inputR + (dampR * mix * 1.5f)) * outLevel;
            writePtr = (writePtr + 1) & MASK;
            lfoPhase += (1.5f / SR); if (lfoPhase >= 1.0f) lfoPhase -= 1.0f;
        }
    }
};

class ZoomAnalogDelay {
    std::vector<float> bufL, bufR; 
    int writePtr = 0; 
    float currentDelay = 0.0f, targetDelay = 0.0f;
    float feedback = 0.0f, mix = 0.5f, outLevel = 1.0f;
    float dampAlpha = 0.1f; float filterL = 0.0f, filterR = 0.0f; 
    bool pingPong = false; 
    const int MASK = 262143; const float SR = 44100.0f;
public:
    ZoomAnalogDelay() { bufL.assign(262144, 0.0f); bufR.assign(262144, 0.0f); }
    void setParams(float timeNorm, float fbNorm, float mixNorm, float dampNorm, float ppNorm, float lvlNorm, float maxTimeMs) {
        float ms = 10.0f + timeNorm * (maxTimeMs - 10.0f);
        targetDelay = ms * (SR / 1000.0f);
        if (currentDelay == 0.0f) currentDelay = targetDelay;
        feedback = fbNorm * 1.05f; mix = mixNorm; outLevel = 1.0f + (lvlNorm * 0.5f);
        dampAlpha = 0.05f + (1.0f - dampNorm) * 0.3f; pingPong = (ppNorm > 0.5f);
    }
    void process(float* inL, float* inR, int frames) {
        for (int i = 0; i < frames; ++i) {
            currentDelay = currentDelay * 0.999f + targetDelay * 0.001f;
            float readL = (float)writePtr - currentDelay; 
            float readR = (float)writePtr - (pingPong ? currentDelay * 0.5f : currentDelay);
            while (readL < 0.0f) { readL += 262144.0f; } 
            while (readR < 0.0f) { readR += 262144.0f; }
            int p1L = ((int)readL) & MASK; float rawL = bufL[p1L] + (bufL[(p1L + 1) & MASK] - bufL[p1L]) * (readL - (float)(int)readL);
            int p1R = ((int)readR) & MASK; float rawR = bufR[p1R] + (bufR[(p1R + 1) & MASK] - bufR[p1R]) * (readR - (float)(int)readR);
            filterL = filterL + dampAlpha * (rawL - filterL); filterR = filterR + dampAlpha * (rawR - filterR);
            float dOutL = std::tanh(filterL); float dOutR = std::tanh(filterR);
            float inputL = inL[i] + 1e-9f; float inputR = inR[i] + 1e-9f;
            if (pingPong) { 
                bufL[writePtr] = std::tanh(inputL + dOutR * feedback); bufR[writePtr] = std::tanh(inputR + dOutL * feedback); 
            } else { 
                bufL[writePtr] = std::tanh(inputL + dOutL * feedback); bufR[writePtr] = std::tanh(inputR + dOutR * feedback); 
            }
            float dryVol = (mix <= 0.8f) ? 1.0f : (1.0f - ((mix - 0.8f) * 5.0f));
            float wetVol = (mix <= 0.8f) ? (mix * 1.25f) : 1.0f;
            inL[i] = (inputL * dryVol + dOutL * wetVol * 1.5f) * outLevel; 
            inR[i] = (inputR * dryVol + dOutR * wetVol * 1.5f) * outLevel;
            writePtr = (writePtr + 1) & MASK;
        }
    }
};

class ZoomReverseDelay {
    std::vector<float> bufL, bufR; 
    int writePtr = 0; 
    float targetDelay = 0.0f, currentW = 22050.0f;
    float feedback = 0.0f, mix = 0.5f, outLevel = 1.0f, dampAlpha = 1.0f;
    float filterL = 0.0f, filterR = 0.0f;
    float phase1 = 0.0f, phase2 = 0.0f;
    int startPtr1 = 0, startPtr2 = 0;
    const int MASK = 262143; const float SR = 44100.0f;
public:
    ZoomReverseDelay() { 
        bufL.assign(262144, 0.0f); bufR.assign(262144, 0.0f); phase2 = currentW * 0.5f; 
    }
    void setParams(float timeNorm, float fbNorm, float mixNorm, float dampNorm, float lvlNorm, float maxTimeMs) {
        float ms = 10.0f + timeNorm * (maxTimeMs - 10.0f);
        targetDelay = std::max(500.0f, ms * (SR / 1000.0f));
        feedback = fbNorm * 0.95f; mix = mixNorm; outLevel = 1.0f + (lvlNorm * 0.5f);
        dampAlpha = 1.0f - (dampNorm * 0.9f);
    }
    void process(float* inL, float* inR, int frames) {
        for (int i = 0; i < frames; ++i) {
            currentW = currentW * 0.999f + targetDelay * 0.001f;
            phase1 += 1.0f; if (phase1 >= currentW) { phase1 -= currentW; startPtr1 = writePtr; }
            phase2 += 1.0f; if (phase2 >= currentW) { phase2 -= currentW; startPtr2 = writePtr; }
            float read1 = (float)startPtr1 - phase1; 
            while (read1 < 0.0f) { read1 += 262144.0f; }
            int p1 = ((int)read1) & MASK; float out1L = bufL[p1]; float out1R = bufR[p1];
            float env1 = std::sin(3.14159265f * (phase1 / currentW)); 
            float read2 = (float)startPtr2 - phase2; 
            while (read2 < 0.0f) { read2 += 262144.0f; }
            int p2 = ((int)read2) & MASK; float out2L = bufL[p2]; float out2R = bufR[p2];
            float env2 = std::sin(3.14159265f * (phase2 / currentW));
            float dOutL = out1L * env1 + out2L * env2; float dOutR = out1R * env1 + out2R * env2;
            filterL = filterL + dampAlpha * (dOutL - filterL); filterR = filterR + dampAlpha * (dOutR - filterR);
            float inputL = inL[i] + 1e-9f; float inputR = inR[i] + 1e-9f;
            bufL[writePtr] = std::max(-1.5f, std::min(1.5f, inputL + filterL * feedback)); 
            bufR[writePtr] = std::max(-1.5f, std::min(1.5f, inputR + filterR * feedback)); 
            float dryVol = (mix <= 0.8f) ? 1.0f : (1.0f - ((mix - 0.8f) * 5.0f));
            float wetVol = (mix <= 0.8f) ? (mix * 1.25f) : 1.0f;
            inL[i] = (inputL * dryVol + filterL * wetVol * 1.5f) * outLevel; 
            inR[i] = (inputR * dryVol + filterR * wetVol * 1.5f) * outLevel;
            writePtr = (writePtr + 1) & MASK;
        }
    }
};

class ZoomDualDelay {
    std::vector<float> bufL, bufR; 
    int writePtr = 0; 
    float tarDelayL = 0.0f, tarDelayR = 0.0f;
    float fbL = 0.0f, fbR = 0.0f;
    float mix = 0.5f;
    float filterAlpha = 1.0f, filterStateL = 0.0f, filterStateR = 0.0f;
    float lfoPhase = 0.0f, lfoSpeed = 0.0f, lfoDepth = 0.0f;
    const int MASK = 262143; const float SR = 44100.0f;
public:
    ZoomDualDelay() { bufL.assign(262144, 0.0f); bufR.assign(262144, 0.0f); }
    void setParams(float tL, float tR, float filt, float m, float spd, float dep, float fL, float fR, float maxTimeMs) {
        tarDelayL = (10.0f + tL * (maxTimeMs - 10.0f)) * (SR / 1000.0f);
        tarDelayR = (10.0f + tR * (maxTimeMs - 10.0f)) * (SR / 1000.0f);
        filterAlpha = 0.05f + (filt * 0.95f);
        mix = m;
        lfoSpeed = 0.1f + (spd * 5.0f);
        lfoDepth = dep * 50.0f;
        fbL = fL * 0.95f; fbR = fR * 0.95f;
    }
    void process(float* inL, float* inR, int frames) {
        for (int i = 0; i < frames; ++i) {
            float lfo = std::sin(lfoPhase * 2.0f * 3.14159265f);
            lfoPhase += (lfoSpeed / SR);
            if (lfoPhase >= 1.0f) lfoPhase -= 1.0f;
            
            float curL = tarDelayL + lfo * lfoDepth;
            float curR = tarDelayR + lfo * lfoDepth;
            
            float readL = (float)writePtr - curL; 
            float readR = (float)writePtr - curR;
            while (readL < 0.0f) { readL += 262144.0f; }
            while (readR < 0.0f) { readR += 262144.0f; }
            
            int p1L = ((int)readL) & MASK; 
            float rawL = bufL[p1L] + (bufL[(p1L + 1) & MASK] - bufL[p1L]) * (readL - (float)(int)readL);
            
            int p1R = ((int)readR) & MASK; 
            float rawR = bufR[p1R] + (bufR[(p1R + 1) & MASK] - bufR[p1R]) * (readR - (float)(int)readR);
            
            filterStateL += filterAlpha * (rawL - filterStateL);
            filterStateR += filterAlpha * (rawR - filterStateR);
            float dOutL = filterStateL; float dOutR = filterStateR;
            
            float inputL = inL[i] + 1e-9f; float inputR = inR[i] + 1e-9f;
            bufL[writePtr] = std::max(-1.5f, std::min(1.5f, inputL + dOutL * fbL)); 
            bufR[writePtr] = std::max(-1.5f, std::min(1.5f, inputR + dOutR * fbR)); 
            
            float dry = (mix <= 0.8f) ? 1.0f : (1.0f - ((mix - 0.8f) * 5.0f));
            float wet = (mix <= 0.8f) ? (mix * 1.25f) : 1.0f;
            inL[i] = inputL * dry + dOutL * wet * 1.5f; 
            inR[i] = inputR * dry + dOutR * wet * 1.5f;
            
            writePtr = (writePtr + 1) & MASK;
        }
    }
};

class ZoomDynamicDelay {
    std::vector<float> bufL, bufR; 
    int writePtr = 0; 
    float currentDelay = 0.0f, targetDelay = 0.0f;
    float feedback = 0.0f, outLevel = 1.0f;
    float sense = 0.5f, amount = 0.5f;
    float envFollower = 0.0f;
    const int MASK = 262143; 
    const float SR = 44100.0f;
public:
    ZoomDynamicDelay() { bufL.assign(262144, 0.0f); bufR.assign(262144, 0.0f); }
    
    void setParams(float timeNorm, float fbNorm, float senseNorm, float amountNorm, float lvlNorm, float maxTimeMs) {
        float ms = 10.0f + timeNorm * (maxTimeMs - 10.0f);
        targetDelay = ms * (SR / 1000.0f);
        if (currentDelay == 0.0f) currentDelay = targetDelay;
        
        feedback = fbNorm * 0.95f; 
        sense = senseNorm * 10.0f; // Bemeneti jelszint-érzékenység
        amount = amountNorm;       // Mennyire nyomja el a visszhangot
        outLevel = 1.0f + (lvlNorm * 0.5f);
    }
    
    void process(float* inL, float* inR, int frames) {
        for (int i = 0; i < frames; ++i) {
            currentDelay = currentDelay * 0.999f + targetDelay * 0.001f;
            
            float readL = (float)writePtr - currentDelay; 
            float readR = (float)writePtr - currentDelay;
            while (readL < 0.0f) { readL += 262144.0f; } 
            while (readR < 0.0f) { readR += 262144.0f; }
            
            int p1L = ((int)readL) & MASK; 
            float dOutL = bufL[p1L] + (bufL[(p1L + 1) & MASK] - bufL[p1L]) * (readL - (float)(int)readL);
            int p1R = ((int)readR) & MASK; 
            float dOutR = bufR[p1R] + (bufR[(p1R + 1) & MASK] - bufR[p1R]) * (readR - (float)(int)readR);
            
            float inputL = inL[i] + 1e-9f; float inputR = inR[i] + 1e-9f;
            
            // ENVELOPE FOLLOWER (Burkológörbe-követő): Figyeli a gitárod hangerejét
            float inputMono = std::abs(inputL + inputR) * 0.5f * sense;
            if (inputMono > envFollower) {
                envFollower += 0.01f * (inputMono - envFollower);   // Gyors Attack (pengetéskor)
            } else {
                envFollower += 0.0001f * (inputMono - envFollower); // Lassú Release (kitartáskor)
            }
            
            // DUCKING SZORZÓ: Ha pengetsz (envFollower magas), lehalkítja a visszhangot!
            float duck = 1.0f - std::min(1.0f, envFollower * amount * 2.0f);
            
            bufL[writePtr] = std::max(-1.5f, std::min(1.5f, inputL + dOutL * feedback)); 
            bufR[writePtr] = std::max(-1.5f, std::min(1.5f, inputR + dOutR * feedback)); 
            
            // Csak akkor halljuk a visszhangot, ha a 'duck' szorzó visszaengedi
            inL[i] = (inputL + dOutL * duck * 1.5f) * outLevel; 
            inR[i] = (inputR + dOutR * duck * 1.5f) * outLevel;
            
            writePtr = (writePtr + 1) & MASK;
        }
    }
};

class ZoomIceDelay {
    std::vector<float> bufL, bufR; 
    int writePtr = 0; 
    float currentDelay = 0.0f, targetDelay = 0.0f;
    float feedback = 0.0f, mix = 0.5f;
    
    // Új paraméterek a kép alapján
    float pRate = 2.0f; // Lejátszási sebesség (Pitch Shift)
    float pWindow = 3000.0f; // Slice méret
    float blend = 0.5f; 
    
    // Szűrők
    float smearAlpha = 1.0f;
    float smear1L = 0.0f, smear2L = 0.0f, smear1R = 0.0f, smear2R = 0.0f;
    float dampAlpha = 1.0f;
    float damp1L = 0.0f, damp2L = 0.0f, damp1R = 0.0f, damp2R = 0.0f;
    float hpAlpha = 0.0f;
    float hp1L = 0.0f, hp2L = 0.0f, hp1R = 0.0f, hp2R = 0.0f;
    
    float pPhase1 = 0.0f, pPhase2 = 0.0f;
    const int MASK = 262143; 
    const float SR = 44100.0f;
public:
    ZoomIceDelay() { 
        bufL.assign(262144, 0.0f); bufR.assign(262144, 0.0f); 
    }
    
    void setParams(float t, float fb, float m, float intvl, float slice, float bld, float smr, float dmp, float hpf) {
        targetDelay = std::max(4000.0f, t * (SR / 1000.0f));
        if (currentDelay == 0.0f) currentDelay = targetDelay;
        
        feedback = (fb / 100.0f) * 0.95f; 
        mix = (m / 100.0f); 
        
        // INTVL (0-30): Félhangok. (pl. 12 = 1 oktáv fel) Matek: 2 ^ (félhang / 12)
        pRate = std::pow(2.0f, intvl / 12.0f);
        
        // SLICE (0-1): Rövid (0) vagy hosszú (1) ablak
        pWindow = (slice > 0.5f) ? 3500.0f : 1500.0f;
        
        // BLEND (0-20) skálázása 0.0 - 1.0 közé
        blend = bld / 20.0f;
        
        // SMEAR (0-20)
        smearAlpha = 0.02f + (1.0f - (smr / 20.0f)) * 0.98f; 
        
        // DAMP (0-10) -> LowPass szűrő
        dampAlpha = 0.01f + (1.0f - (dmp / 10.0f)) * 0.99f; 
        
        // HPF (0-20) -> HighPass szűrő
        hpAlpha = (hpf / 20.0f) * 0.3f; 
    }
    
    void process(float* inL, float* inR, int frames) {
        for (int i = 0; i < frames; ++i) {
            currentDelay = currentDelay * 0.999f + targetDelay * 0.001f;
            
            float readM = (float)writePtr - currentDelay;
            while(readM < 0.0f) { readM += 262144.0f; }
            int pM = (int)readM & MASK;
            float outL = bufL[pM]; float outR = bufR[pM];
            
            // Granuláris Pitch Shifter (pRate sebességgel olvas)
            pPhase1 += pRate; if(pPhase1 >= pWindow) pPhase1 -= pWindow;
            pPhase2 += pRate; if(pPhase2 >= pWindow) pPhase2 -= pWindow;
            
            float pr1 = (float)writePtr - currentDelay + pPhase1; 
            while(pr1 < 0.0f) { pr1 += 262144.0f; } while(pr1 >= 262144.0f) { pr1 -= 262144.0f; }
            
            float pr2 = (float)writePtr - currentDelay + pPhase2; 
            while(pr2 < 0.0f) { pr2 += 262144.0f; } while(pr2 >= 262144.0f) { pr2 -= 262144.0f; }
            
            // Hanning ablak
            float env1 = 0.5f - 0.5f * std::cos(6.2831853f * (pPhase1 / pWindow));
            float env2 = 0.5f - 0.5f * std::cos(6.2831853f * (pPhase2 / pWindow));
            
            float pitchL = bufL[(int)pr1 & MASK] * env1 + bufL[(int)pr2 & MASK] * env2;
            float pitchR = bufR[(int)pr1 & MASK] * env1 + bufR[(int)pr2 & MASK] * env2;
            
            // Keverés (Sima delay vs Pitch shift delay)
            float blendedL = outL * (1.0f - blend) + pitchL * blend * 2.0f;
            float blendedR = outR * (1.0f - blend) + pitchR * blend * 2.0f;
            
            // Smear
            smear1L += smearAlpha * (blendedL - smear1L); smear2L += smearAlpha * (smear1L - smear2L);
            smear1R += smearAlpha * (blendedR - smear1R); smear2R += smearAlpha * (smear1R - smear2R);
            
            // Damp
            damp1L += dampAlpha * (smear2L - damp1L); damp2L += dampAlpha * (damp1L - damp2L);
            damp1R += dampAlpha * (smear2R - damp1R); damp2R += dampAlpha * (damp1R - damp2R);
            
            // HPF
            hp1L += hpAlpha * (damp2L - hp1L); hp2L += hpAlpha * (hp1L - hp2L);
            hp1R += hpAlpha * (damp2R - hp1R); hp2R += hpAlpha * (hp1R - hp2R);
            
            float finalL = damp2L - hp2L;
            float finalR = damp2R - hp2R;
            
            float in_L = inL[i] + 1e-9f; float in_R = inR[i] + 1e-9f;
            
            bufL[writePtr] = std::max(-1.5f, std::min(1.5f, in_L + finalL * feedback));
            bufR[writePtr] = std::max(-1.5f, std::min(1.5f, in_R + finalR * feedback));
            
            float dry = (mix <= 0.8f) ? 1.0f : (1.0f - ((mix - 0.8f) * 5.0f));
            float wet = (mix <= 0.8f) ? (mix * 1.25f) : 1.0f;
            
            inL[i] = in_L * dry + finalL * wet * 1.5f;
            inR[i] = in_R * dry + finalR * wet * 1.5f;
            
            writePtr = (writePtr + 1) & MASK;
        }
    }
};

class ZoomTriggerHoldDelay {
    std::vector<float> holdBufL, holdBufR; 
    int writePtr = 0, readPtr = 0;
    int holdLengthSamples = 0;
    
    float mix = 0.5f, outLevel = 1.0f;
    float dutyCycle = 1.0f; 
    float threshold = 0.1f;
    
    float envFollower = 0.0f;
    bool isRecording = false;
    int recordCounter = 0;
    
    const float SR = 44100.0f;
public:
    ZoomTriggerHoldDelay() { 
        holdBufL.assign(176400, 0.0f); // Max ~4 masodperc
        holdBufR.assign(176400, 0.0f); 
    }
    
    void setParams(float timeNorm, float dutyNorm, float mixNorm, float thrshNorm, float lvlNorm, float maxTimeMs) {
        float ms = 10.0f + timeNorm * (maxTimeMs - 10.0f);
        holdLengthSamples = (int)(ms * (SR / 1000.0f));
        if(holdLengthSamples < 10) holdLengthSamples = 10;
        
        dutyCycle = 0.25f + (dutyNorm * 0.75f);
        mix = mixNorm; 
        outLevel = 1.0f + (lvlNorm * 0.5f);
        threshold = 0.001f + (1.0f - thrshNorm) * 0.05f; 
    }
    
    void process(float* inL, float* inR, int frames) {
        for (int i = 0; i < frames; ++i) {
            float inputL = inL[i] + 1e-9f; float inputR = inR[i] + 1e-9f;
            float inputMono = std::abs(inputL + inputR) * 0.5f;
            
            if (inputMono > envFollower) {
                envFollower += 0.05f * (inputMono - envFollower); 
            } else {
                envFollower += 0.001f * (inputMono - envFollower); 
            }
            
            if (envFollower > threshold && !isRecording && recordCounter == 0) {
                isRecording = true;
                writePtr = 0;
                readPtr = 0;
            }
            
            float outL = 0.0f;
            float outR = 0.0f;
            
            if (isRecording) {
                holdBufL[writePtr] = inputL;
                holdBufR[writePtr] = inputR;
                
                writePtr++;
                if (writePtr >= holdLengthSamples) {
                    isRecording = false; 
                    recordCounter = (int)(SR * 0.1f); // Vakidő a duplán indulás ellen
                }
            } else {
                if (recordCounter > 0) recordCounter--; 
                
                int dutyLimit = (int)(holdLengthSamples * dutyCycle);
                
                // --- KATTOGÁS (CLICK) ELIMINÁLÁSA ---
                // Nagyon rövid (kb. 5 ms) fade-in és fade-out a loop végein
                int fadeSamples = 220; 
                float fadeEnv = 1.0f;
                
                if (readPtr < fadeSamples) {
                    fadeEnv = (float)readPtr / fadeSamples; // Gyors felkeverés az elején
                } else if (readPtr > dutyLimit - fadeSamples) {
                    fadeEnv = (float)(dutyLimit - readPtr) / fadeSamples; // Gyors lekeverés a végén
                    if (fadeEnv < 0.0f) fadeEnv = 0.0f;
                }
                
                if (readPtr < dutyLimit) {
                    outL = holdBufL[readPtr] * fadeEnv;
                    outR = holdBufR[readPtr] * fadeEnv;
                }
                
                readPtr++;
                if (readPtr >= holdLengthSamples) {
                    readPtr = 0; 
                }
            }
            
            float dry = (mix <= 0.8f) ? 1.0f : (1.0f - ((mix - 0.8f) * 5.0f));
            float wet = (mix <= 0.8f) ? (mix * 1.25f) : 1.0f;
            
            inL[i] = (inputL * dry + outL * wet) * outLevel;
            inR[i] = (inputR * dry + outR * wet) * outLevel;
        }
    }
};

class ZoomLoFiDelay {
    std::vector<float> bufL, bufR; 
    int writePtr = 0; 
    float currentDelay = 0.0f, targetDelay = 0.0f;
    float feedback = 0.0f, mix = 0.5f;
    
    // Lo-Fi Specifikus változók
    float sampleRateFactor = 1.0f; 
    float sampleHoldL = 0.0f, sampleHoldR = 0.0f;
    float sampleCounter = 0.0f;
    float bitSteps = 65536.0f;
    float lofiBlend = 1.0f;
    
    // Szűrők és Zaj
    float dampAlpha = 1.0f, dampL = 0.0f, dampR = 0.0f;
    float filterAlpha = 1.0f, filterL = 0.0f, filterR = 0.0f;
    float vinylNoiseLevel = 0.0f;
    
    const int MASK = 262143; 
    const float SR = 44100.0f;
public:
    ZoomLoFiDelay() { 
        bufL.assign(262144, 0.0f); bufR.assign(262144, 0.0f); 
    }
    
    void setParams(float timeVal, float fbVal, float mixVal, float smplVal, float bitsVal, float blendVal, float dampVal, float fltVal, float vinylVal) {
        // TIME (0-1913 ms)
        targetDelay = std::max(10.0f, timeVal) * (SR / 1000.0f);
        if (currentDelay == 0.0f) currentDelay = targetDelay;
        
        // F.B & MIX (0-100)
        feedback = (fbVal / 100.0f) * 0.95f; 
        mix = mixVal / 100.0f; 
        
        // SMPL (0-14) -> 1-től 15-szörös mintavételi ritkítás (decimáció)
        sampleRateFactor = 1.0f + smplVal; 
        
        // BITS (0-20) -> Minél jobban feltekered, annál kevesebb a bit (erősebb a roncsolás, pl. 16 bittől 4 bitig)
        float bitDepth = 16.0f - (bitsVal / 20.0f) * 12.0f; 
        if (bitDepth < 2.0f) bitDepth = 2.0f;
        bitSteps = std::pow(2.0f, bitDepth);
        
        // BLEND (0-100)
        lofiBlend = blendVal / 100.0f; 
        
        // DAMP (0-10) -> Visszacsatolás szűrő
        dampAlpha = 0.05f + (1.0f - (dampVal / 10.0f)) * 0.95f; 
        
        // FLT (0-8) -> Kimeneti szűrő
        filterAlpha = 0.05f + (1.0f - (fltVal / 8.0f)) * 0.95f; 
        
        // VINYL (0-18) -> Zajgenerátor
        vinylNoiseLevel = (vinylVal / 18.0f) * 0.05f;
    }
    
    float randomNoise() {
        return ((float)(rand() % 10000) / 5000.0f) - 1.0f;
    }
    
    void process(float* inL, float* inR, int frames) {
        for (int i = 0; i < frames; ++i) {
            currentDelay = currentDelay * 0.999f + targetDelay * 0.001f;
            
            float readM = (float)writePtr - currentDelay;
            while(readM < 0.0f) { readM += 262144.0f; }
            int pM = (int)readM & MASK;
            float rawL = bufL[pM]; float rawR = bufR[pM];
            
            // 1. Decimátor (Sample Rate Reduction)
            sampleCounter += 1.0f;
            if (sampleCounter >= sampleRateFactor) {
                sampleHoldL = rawL;
                sampleHoldR = rawR;
                sampleCounter -= sampleRateFactor;
            }
            
            // 2. Bitcrusher
            float crushL = std::round(sampleHoldL * bitSteps) / bitSteps;
            float crushR = std::round(sampleHoldR * bitSteps) / bitSteps;
            
            // 3. Blend
            float procL = rawL * (1.0f - lofiBlend) + crushL * lofiBlend;
            float procR = rawR * (1.0f - lofiBlend) + crushR * lofiBlend;
            
            // 4. Bakelit Zaj (Vinyl)
            if (vinylNoiseLevel > 0.0001f) {
                if ((rand() % 1000) > 990) { 
                    float crackle = randomNoise() * vinylNoiseLevel;
                    procL += crackle;
                    procR += crackle;
                }
            }
            
            // 5. Kimeneti Szűrő (FLT)
            filterL += filterAlpha * (procL - filterL);
            filterR += filterAlpha * (procR - filterR);
            
            // 6. Visszacsatolás Szűrő (DAMP)
            dampL += dampAlpha * (filterL - dampL);
            dampR += dampAlpha * (filterR - dampR);
            
            float inputL = inL[i] + 1e-9f; float inputR = inR[i] + 1e-9f;
            
            // Puffer írás
            bufL[writePtr] = std::max(-1.5f, std::min(1.5f, inputL + dampL * feedback));
            bufR[writePtr] = std::max(-1.5f, std::min(1.5f, inputR + dampR * feedback));
            
            float dry = (mix <= 0.8f) ? 1.0f : (1.0f - ((mix - 0.8f) * 5.0f));
            float wet = (mix <= 0.8f) ? (mix * 1.25f) : 1.0f;
            
            inL[i] = inputL * dry + filterL * wet * 1.5f;
            inR[i] = inputR * dry + filterR * wet * 1.5f;
            
            writePtr = (writePtr + 1) & MASK;
        }
    }
};

class ZoomSlapbackDelay {
    // Slapback Delay Vonal
    std::vector<float> dlyBufL, dlyBufR; 
    int dlyWritePtr = 0; 
    float currentDelay = 0.0f, targetDelay = 0.0f;
    float feedback = 0.0f, mix = 0.5f, outLevel = 1.0f;
    
    // Hall Reverb Tank (Zengető)
    float revDecay = 0.5f, revTone = 0.5f;
    std::vector<float> combL[4], combR[4];
    std::vector<float> apfL[2], apfR[2];
    int cPtr[4] = {0}, aPtr[2] = {0};
    
    // Prímszámokra épülő szűrő-hosszok a telt zengetésért
    const int cSizes[4] = {1557, 1617, 1491, 1422}; 
    const int aSizes[2] = {225, 556};
    float cFilterL[4] = {0}, cFilterR[4] = {0};
    
    const int MASK = 262143; 
    const float SR = 44100.0f;
    
public:
    ZoomSlapbackDelay() { 
        dlyBufL.assign(262144, 0.0f); dlyBufR.assign(262144, 0.0f); 
        for(int i = 0; i < 4; i++) {
            combL[i].assign(cSizes[i], 0.0f);
            combR[i].assign(cSizes[i], 0.0f);
        }
        for(int i = 0; i < 2; i++) {
            apfL[i].assign(aSizes[i], 0.0f);
            apfR[i].assign(aSizes[i], 0.0f);
        }
    }
    
    void setParams(float timeNorm, float fbNorm, float mixNorm, float decayNorm, float toneNorm, float lvlNorm, float maxTimeMs) {
        // A Slapback jellemzően rövid (max 200-300ms)
        targetDelay = std::max(10.0f, timeNorm * maxTimeMs) * (SR / 1000.0f);
        if (currentDelay == 0.0f) currentDelay = targetDelay;
        
        feedback = fbNorm * 0.85f; 
        mix = mixNorm; 
        outLevel = 1.0f + (lvlNorm * 0.5f);
        
        // Reverb paraméterek (A Ghidra kód alapján: Hall Decay és Tone)
        revDecay = 0.7f + (decayNorm * 0.28f); 
        revTone = 0.05f + (1.0f - toneNorm) * 0.8f; // Lowpass filter
    }
    
    void process(float* inL, float* inR, int frames) {
        for (int i = 0; i < frames; ++i) {
            float inputL = inL[i] + 1e-9f; float inputR = inR[i] + 1e-9f;
            
            // 1. SLAPBACK DELAY
            currentDelay = currentDelay * 0.999f + targetDelay * 0.001f;
            float readM = (float)dlyWritePtr - currentDelay;
            while(readM < 0.0f) { readM += 262144.0f; }
            int pM = (int)readM & MASK;
            
            float dlyOutL = dlyBufL[pM]; 
            float dlyOutR = dlyBufR[pM];
            
            dlyBufL[dlyWritePtr] = std::max(-1.5f, std::min(1.5f, inputL + dlyOutL * feedback));
            dlyBufR[dlyWritePtr] = std::max(-1.5f, std::min(1.5f, inputR + dlyOutR * feedback));
            dlyWritePtr = (dlyWritePtr + 1) & MASK;
            
            // A delay kimenete bemegy a Hall Reverb tankba
            float revInL = dlyOutL * 0.6f + inputL * 0.4f;
            float revInR = dlyOutR * 0.6f + inputR * 0.4f;
            
            // 2. HALL REVERB (Comb Filters)
            float revOutL = 0.0f, revOutR = 0.0f;
            for(int c = 0; c < 4; c++) {
                float cOutL = combL[c][cPtr[c]];
                float cOutR = combR[c][cPtr[c]];
                
                cFilterL[c] += revTone * (cOutL - cFilterL[c]);
                cFilterR[c] += revTone * (cOutR - cFilterR[c]);
                
                combL[c][cPtr[c]] = revInL + cFilterL[c] * revDecay;
                combR[c][cPtr[c]] = revInR + cFilterR[c] * revDecay;
                
                revOutL += cOutL; revOutR += cOutR;
                
                cPtr[c]++; if(cPtr[c] >= cSizes[c]) cPtr[c] = 0;
            }
            
            // 3. HALL REVERB (All-Pass Filters - Diffúzió)
            for(int a = 0; a < 2; a++) {
                float aOutL = apfL[a][aPtr[a]];
                float aInL = revOutL + aOutL * 0.5f;
                apfL[a][aPtr[a]] = aInL;
                revOutL = -aInL + aOutL;
                
                float aOutR = apfR[a][aPtr[a]];
                float aInR = revOutR + aOutR * 0.5f;
                apfR[a][aPtr[a]] = aInR;
                revOutR = -aInR + aOutR;
                
                aPtr[a]++; if(aPtr[a] >= aSizes[a]) aPtr[a] = 0;
            }
            
            // 4. MIXING
            float dry = (mix <= 0.8f) ? 1.0f : (1.0f - ((mix - 0.8f) * 5.0f));
            float wet = (mix <= 0.8f) ? (mix * 1.25f) : 1.0f;
            
            // Keverjük a Slapback visszhangot és a Zengetést
            float totalWetL = dlyOutL + revOutL * 0.25f;
            float totalWetR = dlyOutR + revOutR * 0.25f;
            
            inL[i] = (inputL * dry + totalWetL * wet) * outLevel;
            inR[i] = (inputR * dry + totalWetR * wet) * outLevel;
        }
    }
};

class ZoomStereoDelay {
    std::vector<float> bufL, bufR; 
    int writePtr = 0; 
    
    // Különálló Bal és Jobb memóriacímzés
    float currentDelayL = 0.0f, targetDelayL = 0.0f;
    float currentDelayR = 0.0f, targetDelayR = 0.0f;
    
    // Független paraméterek
    float fbL = 0.0f, fbR = 0.0f;
    float mixL = 0.5f, mixR = 0.5f;
    float outLevel = 1.0f;
    
    const int MASK = 262143; 
    const float SR = 44100.0f;
    
public:
    ZoomStereoDelay() { 
        bufL.assign(262144, 0.0f); bufR.assign(262144, 0.0f); 
    }
    
    void setParams(float timeNormL, float timeNormR, float fbNormL, float fbNormR, float mixNormL, float mixNormR, float lvlNorm, float maxTimeMs) {
        // Bal csatorna (Time és Feedback)
        targetDelayL = std::max(10.0f, timeNormL * maxTimeMs) * (SR / 1000.0f);
        if (currentDelayL == 0.0f) currentDelayL = targetDelayL;
        fbL = fbNormL * 0.95f;
        
        // Jobb csatorna (Time és Feedback)
        targetDelayR = std::max(10.0f, timeNormR * maxTimeMs) * (SR / 1000.0f);
        if (currentDelayR == 0.0f) currentDelayR = targetDelayR;
        fbR = fbNormR * 0.95f;
        
        mixL = mixNormL; 
        mixR = mixNormR;
        outLevel = 1.0f + (lvlNorm * 0.5f);
    }
    
    void process(float* inL, float* inR, int frames) {
        for (int i = 0; i < frames; ++i) {
            float inputL = inL[i] + 1e-9f; 
            float inputR = inR[i] + 1e-9f;
            
            // Csúszásmentesítő (Smoothing) a két oldalra külön
            currentDelayL = currentDelayL * 0.999f + targetDelayL * 0.001f;
            currentDelayR = currentDelayR * 0.999f + targetDelayR * 0.001f;
            
            // Bal olvasófej
            float readL = (float)writePtr - currentDelayL;
            while(readL < 0.0f) { readL += 262144.0f; }
            float outL = bufL[(int)readL & MASK];
            
            // Jobb olvasófej
            float readR = (float)writePtr - currentDelayR;
            while(readR < 0.0f) { readR += 262144.0f; }
            float outR = bufR[(int)readR & MASK];
            
            // Visszacsatolás külön a bal és jobb sávon
            bufL[writePtr] = std::max(-1.5f, std::min(1.5f, inputL + outL * fbL));
            bufR[writePtr] = std::max(-1.5f, std::min(1.5f, inputR + outR * fbR));
            
            // Külön Mix számítás
            float dryL = (mixL <= 0.8f) ? 1.0f : (1.0f - ((mixL - 0.8f) * 5.0f));
            float wetL = (mixL <= 0.8f) ? (mixL * 1.25f) : 1.0f;
            
            float dryR = (mixR <= 0.8f) ? 1.0f : (1.0f - ((mixR - 0.8f) * 5.0f));
            float wetR = (mixR <= 0.8f) ? (mixR * 1.25f) : 1.0f;
            
            // Kimenet
            inL[i] = (inputL * dryL + outL * wetL) * outLevel;
            inR[i] = (inputR * dryR + outR * wetR) * outLevel;
            
            writePtr = (writePtr + 1) & MASK;
        }
    }
};

class ZoomModDelay {
    std::vector<float> bufL, bufR; 
    int writePtr = 0; 
    float currentDelay = 0.0f, targetDelay = 0.0f;
    float feedback = 0.0f, mix = 0.5f, outLevel = 1.0f;
    
    // Modulációs LFO
    float lfoPhase = 0.0f;
    float lfoRate = 0.0f, lfoDepth = 0.0f;
    
    const int MASK = 262143; 
    const float SR = 44100.0f;
    
    // 4-pontos Hermite Interpoláció
    float hermiteInterpolation(float y0, float y1, float y2, float y3, float mu) {
        float mu2 = mu * mu;
        float a0 = -0.5f * y0 + 1.5f * y1 - 1.5f * y2 + 0.5f * y3;
        float a1 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        float a2 = -0.5f * y0 + 0.5f * y2;
        float a3 = y1;
        return (a0 * mu * mu2) + (a1 * mu2) + (a2 * mu) + a3;
    }
    
public:
    ZoomModDelay() { 
        bufL.assign(262144, 0.0f); bufR.assign(262144, 0.0f); 
    }
    
    void setParams(float depthVal, float timeVal, float fbVal, float mixVal, float rateVal, float lvlVal) {
        // TIME: Közvetlenül milliszekundum (0 - 2014 ms a kép alapján)
        targetDelay = std::max(10.0f, timeVal) * (SR / 1000.0f);
        if (currentDelay == 0.0f) currentDelay = targetDelay;
        
        feedback = (fbVal / 100.0f) * 0.95f; 
        mix = mixVal / 100.0f; 
        
        // LEVEL: 100 a normál (1.0), 150 a kiemelt (1.5)
        outLevel = lvlVal / 100.0f; 
        
        // RATE: 0-49-es skála a képről (kb. 0.1Hz - 8Hz)
        lfoRate = 0.1f + (rateVal / 49.0f) * 7.9f;
        
        // DEPTH ("ModDelay" paraméter): 0-100-as skála
        lfoDepth = (depthVal / 100.0f) * 500.0f; 
    }
    
    void process(float* inL, float* inR, int frames) {
        for (int i = 0; i < frames; ++i) {
            float inputL = inL[i] + 1e-9f; 
            float inputR = inR[i] + 1e-9f;
            
            float lfoTriangle = std::abs(2.0f * lfoPhase - 1.0f) * 2.0f - 1.0f;
            float lfoOffset = lfoTriangle * lfoDepth;
            
            lfoPhase += (lfoRate / SR);
            if (lfoPhase >= 1.0f) lfoPhase -= 1.0f;
            
            currentDelay = currentDelay * 0.999f + targetDelay * 0.001f;
            
            // Biztonsági limit, hogy a moduláció ne olvasson a "jövőből" (NaN védelem)
            float totalDelay = currentDelay + lfoOffset;
            if (totalDelay < 1.0f) totalDelay = 1.0f; 
            
            float readM = (float)writePtr - totalDelay;
            
            // Maszkolás
            while(readM < 0.0f) { readM += 262144.0f; }
            while(readM >= 262144.0f) { readM -= 262144.0f; }
            
            int pM = (int)readM & MASK;
            float mu = readM - (float)pM; 
            
            float y0L = bufL[(pM - 1) & MASK];
            float y1L = bufL[pM];
            float y2L = bufL[(pM + 1) & MASK];
            float y3L = bufL[(pM + 2) & MASK];
            float outL = hermiteInterpolation(y0L, y1L, y2L, y3L, mu);
            
            float y0R = bufR[(pM - 1) & MASK];
            float y1R = bufR[pM];
            float y2R = bufR[(pM + 1) & MASK];
            float y3R = bufR[(pM + 2) & MASK];
            float outR = hermiteInterpolation(y0R, y1R, y2R, y3R, mu);
            
            bufL[writePtr] = std::max(-1.5f, std::min(1.5f, inputL + outL * feedback));
            bufR[writePtr] = std::max(-1.5f, std::min(1.5f, inputR + outR * feedback));
            
            float dry = (mix <= 0.8f) ? 1.0f : (1.0f - ((mix - 0.8f) * 5.0f));
            float wet = (mix <= 0.8f) ? (mix * 1.25f) : 1.0f;
            
            inL[i] = (inputL * dry + outL * wet) * outLevel;
            inR[i] = (inputR * dry + outR * wet) * outLevel;
            
            writePtr = (writePtr + 1) & MASK;
        }
    }
};

class ZoomTremoloDelay {
    std::vector<float> bufL, bufR; 
    int writePtr = 0; 
    float currentDelay = 0.0f, targetDelay = 0.0f;
    float feedback = 0.0f, mix = 0.5f;
    
    // Tremolo LFO
    float lfoPhase = 0.0f, smoothedLfo = 0.0f;
    float tremRate = 0.0f, tremDepth = 0.0f;
    int tremWave = 0; 
    
    // Szűrők és Grit
    float dampAlpha = 1.0f, damp1L = 0.0f, damp2L = 0.0f, damp1R = 0.0f, damp2R = 0.0f;
    float hpAlpha = 0.0f, hp1L = 0.0f, hp2L = 0.0f, hp1R = 0.0f, hp2R = 0.0f;
    float gritLevel = 0.0f;
    
    const int MASK = 262143; 
    const float SR = 44100.0f;
    
public:
    ZoomTremoloDelay() { 
        bufL.assign(262144, 0.0f); bufR.assign(262144, 0.0f); 
    }
    
    void setParams(float t, float fb, float m, float lfo, float dep, float spd, float dmp, float hpf, float grt) {
        targetDelay = std::max(10.0f, t) * (SR / 1000.0f);
        if (currentDelay == 0.0f) currentDelay = targetDelay;
        
        feedback = (fb / 100.0f) * 0.95f; 
        mix = m / 100.0f; 
        tremWave = (int)lfo; 
        tremDepth = dep / 100.0f; 
        tremRate = 0.1f + (spd / 34.0f) * 9.9f;
        
        dampAlpha = 0.05f + (1.0f - (dmp / 10.0f)) * 0.95f; 
        hpAlpha = (hpf / 20.0f) * 0.3f; 
        gritLevel = grt / 10.0f; 
    }
    
    float randomNoise() {
        return ((float)(rand() % 10000) / 5000.0f) - 1.0f;
    }
    
    void process(float* inL, float* inR, int frames) {
        for (int i = 0; i < frames; ++i) {
            float inputL = inL[i] + 1e-9f; 
            float inputR = inR[i] + 1e-9f;
            
            // Tremolo LFO Hullámforma (0-4)
            float rawLfo = 0.0f;
            if (tremWave == 0) rawLfo = (std::sin(lfoPhase * 6.2831853f) + 1.0f) * 0.5f; // Szinusz
            else if (tremWave == 1) rawLfo = std::abs(2.0f * lfoPhase - 1.0f); // Háromszög
            else if (tremWave == 2) rawLfo = (lfoPhase < 0.5f) ? 1.0f : 0.0f; // Négyszög
            else if (tremWave == 3) rawLfo = lfoPhase; // Fűrészfog fel
            else rawLfo = 1.0f - lfoPhase; // Fűrészfog le
            
            // Simítás a pattogás elkerülésére (négyszögjel esetén)
            smoothedLfo += 0.005f * (rawLfo - smoothedLfo);
            
            lfoPhase += (tremRate / SR);
            if (lfoPhase >= 1.0f) lfoPhase -= 1.0f;
            
            currentDelay = currentDelay * 0.999f + targetDelay * 0.001f;
            float readM = (float)writePtr - currentDelay;
            while(readM < 0.0f) { readM += 262144.0f; }
            int pM = (int)readM & MASK;
            
            float delayedL = bufL[pM];
            float delayedR = bufR[pM];
            
            damp1L += dampAlpha * (delayedL - damp1L); damp2L += dampAlpha * (damp1L - damp2L);
            damp1R += dampAlpha * (delayedR - damp1R); damp2R += dampAlpha * (damp1R - damp2R);
            
            hp1L += hpAlpha * (damp2L - hp1L); hp2L += hpAlpha * (hp1L - hp2L);
            hp1R += hpAlpha * (damp2R - hp1R); hp2R += hpAlpha * (hp1R - hp2R);
            
            float procL = damp2L - hp2L;
            float procR = damp2R - hp2R;
            
            if (gritLevel > 0.001f) {
                float env = std::min(1.0f, (std::abs(procL) + std::abs(procR)) * 4.0f); float crackle = randomNoise() * gritLevel * 0.025f * env;
                procL = std::tanh(procL * (1.0f + gritLevel * 2.0f)) + crackle;
                procR = std::tanh(procR * (1.0f + gritLevel * 2.0f)) + crackle;
            }
            
            // Tiszta Feedback írása a memóriába (Tremolo nélkül!)
            bufL[writePtr] = std::max(-1.5f, std::min(1.5f, inputL + procL * feedback));
            bufR[writePtr] = std::max(-1.5f, std::min(1.5f, inputR + procR * feedback));
            
            // Tremolo szaggatás alkalmazása a visszhang kimenetre
            float tremGain = 1.0f - tremDepth + (tremDepth * smoothedLfo);
            float wetOutL = procL * tremGain;
            float wetOutR = procR * tremGain;
            
            float dry = (mix <= 0.8f) ? 1.0f : (1.0f - ((mix - 0.8f) * 5.0f));
            float wet = (mix <= 0.8f) ? (mix * 1.25f) : 1.0f;
            
            inL[i] = inputL * dry + wetOutL * wet * 1.5f;
            inR[i] = inputR * dry + wetOutR * wet * 1.5f;
            
            writePtr = (writePtr + 1) & MASK;
        }
    }
};
class ZoomFilterDelay {
    std::vector<float> bufL, bufR; 
    int writePtr = 0; 
    float currentDelay = 0.0f, targetDelay = 0.0f;
    float feedback = 0.0f, mix = 0.5f, outLevel = 1.0f;
    
    // Szűrő és LFO változók
    float lfoPhase = 0.0f;
    float lfoRate = 0.0f, lfoDepth = 0.0f;
    float resonance = 0.0f;
    
    // SVF (State Variable Filter) belső állapotai
    float lpL = 0.0f, bpL = 0.0f;
    float lpR = 0.0f, bpR = 0.0f;
    
    const int MASK = 262143; 
    const float SR = 44100.0f;
    
public:
    ZoomFilterDelay() { 
        bufL.assign(262144, 0.0f); bufR.assign(262144, 0.0f); 
    }
    
     void setParams(float t, float fb, float m, float rate, float dep, float reso, float lvl, float maxTimeMs) {
        (void)maxTimeMs; 
        
        targetDelay = std::max(10.0f, t) * (SR / 1000.0f);
        if (currentDelay == 0.0f) currentDelay = targetDelay;
        
        feedback = (fb / 100.0f) * 0.95f; 
        mix = m / 100.0f; 
        outLevel = 1.0f + ((lvl - 100.0f) / 100.0f); 
        
        // RATE: a képernyő szerint 0-49-es skála
        lfoRate = 0.1f + (rate / 49.0f) * 7.9f; 
        
        lfoDepth = dep / 100.0f; 
        
        // RESO: a képernyő szerint 0-10-es skála
        resonance = 0.1f + (1.0f - (reso / 10.0f)) * 0.9f; 
    }
   
    void process(float* inL, float* inR, int frames) {
        for (int i = 0; i < frames; ++i) {
            float inputL = inL[i] + 1e-9f; 
            float inputR = inR[i] + 1e-9f;
            
            // LFO Szinusz generátor
            float lfoVal = (std::sin(lfoPhase * 6.2831853f) + 1.0f) * 0.5f; 
            lfoPhase += (lfoRate / SR);
            if (lfoPhase >= 1.0f) lfoPhase -= 1.0f;
            
            // Cutoff (vágási) frekvencia folyamatos modulálása
            float minFreq = 300.0f;
            float maxFreq = minFreq + 4000.0f * lfoDepth;
            float cutoff = minFreq + (maxFreq - minFreq) * lfoVal;
            
            // SVF szűrő együttható
            float f = 2.0f * std::sin(3.1415926f * cutoff / SR);
            
            currentDelay = currentDelay * 0.999f + targetDelay * 0.001f;
            float readM = (float)writePtr - currentDelay;
            while(readM < 0.0f) { readM += 262144.0f; }
            int pM = (int)readM & MASK;
            
            float rawOutL = bufL[pM];
            float rawOutR = bufR[pM];
            
            // --- STATE VARIABLE FILTER alkalmazása a visszhangra ---
            float hpL = rawOutL - lpL - resonance * bpL;
            bpL += f * hpL;
            lpL += f * bpL;
            
            float hpR = rawOutR - lpR - resonance * bpR;
            bpR += f * hpR;
            lpR += f * bpR;
            
            float filteredL = lpL; // A szűrt (wah-szerű) visszhang
            float filteredR = lpR;
            
            // A memóriába a szűrt visszhang megy vissza
            bufL[writePtr] = std::max(-1.5f, std::min(1.5f, inputL + filteredL * feedback));
            bufR[writePtr] = std::max(-1.5f, std::min(1.5f, inputR + filteredR * feedback));
            
            // Keverés
            float dry = (mix <= 0.8f) ? 1.0f : (1.0f - ((mix - 0.8f) * 5.0f));
            float wet = (mix <= 0.8f) ? (mix * 1.25f) : 1.0f;
            
            inL[i] = (inputL * dry + filteredL * wet * 1.5f) * outLevel;
            inR[i] = (inputR * dry + filteredR * wet * 1.5f) * outLevel;
            
            writePtr = (writePtr + 1) & MASK;
        }
    }
};

class ZoomPitchDelay {
    std::vector<float> bufL, bufR;
    int writePtr = 0;

    float currentDelay = 0.0f, targetDelay = 0.0f;
    float feedback = 0.0f, mix = 0.5f, outLevel = 1.0f;

    float grainPhaseA = 0.0f, grainPhaseB = 0.5f;
    float pitchRatio = 1.0f;

    float toneLpL = 0.0f, toneLpR = 0.0f;
    float toneAlpha = 0.6f;

    const int MASK = 262143;
    const float SR = 44100.0f;
    const float GRAIN_SAMPLES = 900.0f;

    static float sanitize(float x) {
        return std::isfinite(x) ? std::max(-2.5f, std::min(2.5f, x)) : 0.0f;
    }

    float readDelayedSample(const std::vector<float>& buf, float delaySamples) const {
        float safeDelay = std::isfinite(delaySamples) ? std::max(1.0f, std::min(260000.0f, delaySamples)) : 1.0f;
        float readPos = static_cast<float>(writePtr) - safeDelay;
        while (readPos < 0.0f) { readPos += 262144.0f; }
        while (readPos >= 262144.0f) { readPos -= 262144.0f; }

        int idx0 = static_cast<int>(readPos) & MASK;
        int idx1 = (idx0 + 1) & MASK;
        float frac = readPos - static_cast<float>(static_cast<int>(readPos));
        return buf[idx0] + frac * (buf[idx1] - buf[idx0]);
    }

public:
    ZoomPitchDelay() {
        bufL.assign(262144, 0.0f);
        bufR.assign(262144, 0.0f);
    }

    // shiftSemitones: pl. -12.0 .. +12.0 félhang (vagy -1.0 .. +1.0 normalizálva)
    void setParams(float t, float fb, float shiftSemitones, float m, float toneNorm, float lvl, float maxTimeMs) {
        (void)maxTimeMs;

        float safeTime = std::isfinite(t) ? std::max(10.0f, std::min(5000.0f, t)) : 200.0f;
        targetDelay = safeTime * (SR / 1000.0f);
        if (currentDelay <= 0.0f || !std::isfinite(currentDelay)) currentDelay = targetDelay;

        feedback = std::isfinite(fb) ? std::max(0.0f, std::min(0.95f, (fb / 100.0f) * 0.92f)) : 0.4f;
        mix = std::isfinite(m) ? std::max(0.0f, std::min(1.0f, m / 100.0f)) : 0.5f;

        float lvlNorm = std::isfinite(lvl) ? std::max(0.0f, std::min(2.0f, lvl / 100.0f)) : 1.0f;
        outLevel = (lvlNorm < 0.05f) ? 1.15f : (lvlNorm * 1.15f);

        float clampedSemi = std::isfinite(shiftSemitones) ? std::max(-24.0f, std::min(24.0f, shiftSemitones)) : 0.0f;
        pitchRatio = std::pow(2.0f, clampedSemi / 12.0f);

        float clampedTone = std::isfinite(toneNorm) ? std::max(0.0f, std::min(1.0f, toneNorm)) : 0.6f;
        toneAlpha = 0.20f + clampedTone * 0.78f;
    }

    void process(float* inL, float* inR, int frames) {
        if (!inL || !inR || frames <= 0) return;

        for (int i = 0; i < frames; ++i) {
            float inputL = sanitize(inL[i]) + 1e-9f;
            float inputR = sanitize(inR[i]) + 1e-9f;

            currentDelay = currentDelay * 0.999f + targetDelay * 0.001f;

            float rateDelta = (1.0f - pitchRatio) / GRAIN_SAMPLES;
            grainPhaseA += rateDelta;
            grainPhaseB += rateDelta;
            if (grainPhaseA >= 1.0f) grainPhaseA -= 1.0f;
            if (grainPhaseA < 0.0f)  grainPhaseA += 1.0f;
            if (grainPhaseB >= 1.0f) grainPhaseB -= 1.0f;
            if (grainPhaseB < 0.0f)  grainPhaseB += 1.0f;

            float winA = 0.5f * (1.0f - std::cos(6.2831853f * grainPhaseA));
            float winB = 0.5f * (1.0f - std::cos(6.2831853f * grainPhaseB));
            float winSum = winA + winB;
            if (winSum > 1e-6f) {
                winA /= winSum;
                winB /= winSum;
            } else {
                winA = 1.0f;
                winB = 0.0f;
            }

            float offsetA = grainPhaseA * GRAIN_SAMPLES;
            float offsetB = grainPhaseB * GRAIN_SAMPLES;

            float pitL = readDelayedSample(bufL, currentDelay + offsetA) * winA +
                         readDelayedSample(bufL, currentDelay + offsetB) * winB;
            float pitR = readDelayedSample(bufR, currentDelay + offsetA) * winA +
                         readDelayedSample(bufR, currentDelay + offsetB) * winB;

            toneLpL = sanitize(toneLpL + toneAlpha * (pitL - toneLpL));
            toneLpR = sanitize(toneLpR + toneAlpha * (pitR - toneLpR));

            bufL[writePtr] = sanitize(inputL + toneLpL * feedback);
            bufR[writePtr] = sanitize(inputR + toneLpR * feedback);

            float dry = (mix <= 0.8f) ? 1.0f : (1.0f - ((mix - 0.8f) * 5.0f));
            float wet = (mix <= 0.8f) ? (mix * 1.25f) : 1.0f;

            inL[i] = sanitize((inputL * dry + toneLpL * wet * 1.8f) * outLevel);
            inR[i] = sanitize((inputR * dry + toneLpR * wet * 1.8f) * outLevel);

            writePtr = (writePtr + 1) & MASK;
        }
    }
};

class ZoomMultiTapDelay {
private:
    std::vector<float> bufL;
    std::vector<float> bufR;
    int writePos = 0;
    int maxSamples = 176400; // 4 mp @ 44.1kHz

    float delayTimeMs = 400.0f;
    float feedback = 0.35f;
    float mix = 0.5f;
    int patternIdx = 0;
    float toneNorm = 0.7f;
    float level = 1.0f;

    // 2-pólusú IIR Tone szűrő állapotok
    float lp1L = 0.0f, lp2L = 0.0f;
    float lp1R = 0.0f, lp2R = 0.0f;

    // 8 tap időzítési arányai (0.0 .. 1.0 a fő Time-hoz képest) és L/R súlyai
    struct TapConfig {
        float timeRatio[8];
        float gainL[8];
        float gainR[8];
    };

    // 8 klasszikus Zoom Multi-Tap ritmusminta
    const TapConfig patterns[8] = {
        // 0: Egyenletes sztereó ping-pong (8 lépés)
        { {0.125f, 0.25f, 0.375f, 0.50f, 0.625f, 0.75f, 0.875f, 1.00f},
          {0.90f,  0.20f, 0.85f,  0.20f, 0.80f,  0.20f, 0.75f,  0.20f},
          {0.20f,  0.90f, 0.20f,  0.85f, 0.20f,  0.80f, 0.20f,  0.75f} },
        // 1: Pontozott nyolcad + negyed groove
        { {0.1875f, 0.25f, 0.4375f, 0.50f, 0.6875f, 0.75f, 0.9375f, 1.00f},
          {0.95f,   0.30f, 0.85f,   0.30f, 0.75f,   0.30f, 0.65f,   0.30f},
          {0.30f,   0.95f, 0.30f,   0.85f, 0.30f,   0.75f, 0.30f,   0.65f} },
        // 2: Gyorsuló (Accelerando)
        { {0.30f, 0.52f, 0.68f, 0.80f, 0.88f, 0.94f, 0.98f, 1.00f},
          {0.85f, 0.40f, 0.80f, 0.45f, 0.75f, 0.50f, 0.70f, 0.60f},
          {0.40f, 0.85f, 0.45f, 0.80f, 0.50f, 0.75f, 0.60f, 0.70f} },
        // 3: Lassuló (Ritardando)
        { {0.04f, 0.10f, 0.18f, 0.28f, 0.41f, 0.57f, 0.76f, 1.00f},
          {0.90f, 0.35f, 0.85f, 0.35f, 0.80f, 0.35f, 0.75f, 0.35f},
          {0.35f, 0.90f, 0.35f, 0.85f, 0.35f, 0.80f, 0.35f, 0.75f} },
        // 4: Triolás sztereó hullám
        { {0.166f, 0.333f, 0.50f, 0.666f, 0.833f, 1.00f, 0.50f, 1.00f},
          {0.90f,  0.15f,  0.85f, 0.15f,  0.80f,  0.15f, 0.50f, 0.50f},
          {0.15f,  0.90f,  0.15f, 0.85f,  0.15f,  0.80f, 0.50f, 0.50f} },
        // 5: Szinkópás funk/ambient
        { {0.125f, 0.3125f, 0.375f, 0.5625f, 0.625f, 0.8125f, 0.875f, 1.00f},
          {0.95f,  0.25f,   0.70f,  0.85f,   0.25f,  0.70f,   0.80f,  0.30f},
          {0.25f,  0.90f,   0.70f,  0.25f,   0.85f,  0.70f,   0.30f,  0.80f} },
        // 6: Sűrű diffúz cluster (reverb-szerű)
        { {0.11f, 0.23f, 0.37f, 0.49f, 0.61f, 0.73f, 0.89f, 1.00f},
          {0.75f, 0.65f, 0.80f, 0.55f, 0.70f, 0.60f, 0.75f, 0.50f},
          {0.65f, 0.75f, 0.55f, 0.80f, 0.60f, 0.70f, 0.50f, 0.75f} },
        // 7: Széles duális + visszhang
        { {0.25f, 0.50f, 0.75f, 1.00f, 0.375f, 0.625f, 0.875f, 1.00f},
          {0.95f, 0.85f, 0.75f, 0.65f, 0.20f,  0.20f,  0.20f,  0.20f},
          {0.20f, 0.20f, 0.20f, 0.20f, 0.95f,  0.85f,  0.75f,  0.65f} }
    };

public:
    ZoomMultiTapDelay() {
        bufL.assign(maxSamples, 0.0f);
        bufR.assign(maxSamples, 0.0f);
    }

    void setParams(float timeMs, float fbVal, float mixVal, float ptrnVal, float toneVal, float lvlVal) {
        delayTimeMs = std::max(10.0f, std::min(3000.0f, timeMs));
        feedback = std::max(0.0f, std::min(0.95f, fbVal / 100.0f));
        mix = std::max(0.0f, std::min(1.0f, mixVal / 100.0f));
        patternIdx = std::max(0, std::min(7, static_cast<int>(ptrnVal) % 8));
        toneNorm = std::max(0.0f, std::min(1.0f, toneVal));
        level = std::max(0.0f, std::min(1.5f, lvlVal / 100.0f));
    }

    void process(float* left, float* right, int frames) {
        const float sr = 44100.0f;
        float baseDelaySamples = std::max(8.0f, std::min(static_cast<float>(maxSamples - 8), (delayTimeMs / 1000.0f) * sr));
        const TapConfig& pat = patterns[patternIdx];

        // Tone 2-pólusú aluláteresztő együttható (0.08 = sötét, 0.92 = fényes)
        float alpha = 0.08f + toneNorm * 0.84f;

        for (int i = 0; i < frames; ++i) {
            float inL = left[i];
            float inR = right[i];

            float sumL = 0.0f;
            float sumR = 0.0f;
            float fbTapL = 0.0f;
            float fbTapR = 0.0f;

            // 8 tap kiolvasása lineáris interpolációval
            for (int t = 0; t < 8; ++t) {
                float dSamp = baseDelaySamples * pat.timeRatio[t];
                float rPos = static_cast<float>(writePos) - dSamp;
                while (rPos < 0.0f) rPos += static_cast<float>(maxSamples);

                int idx0 = static_cast<int>(rPos) % maxSamples;
                int idx1 = (idx0 + 1) % maxSamples;
                float frac = rPos - std::floor(rPos);

                float sL = bufL[idx0] * (1.0f - frac) + bufL[idx1] * frac;
                float sR = bufR[idx0] * (1.0f - frac) + bufR[idx1] * frac;

                sumL += sL * pat.gainL[t];
                sumR += sR * pat.gainR[t];

                if (t == 7) {
                    fbTapL = sL;
                    fbTapR = sR;
                }
            }

            // Kimenet normalizálása, hogy a 8 tap ne torzítson túl
            sumL *= 0.45f;
            sumR *= 0.45f;

            // 2-pólusú IIR Tone szűrő
            lp1L += alpha * (sumL - lp1L);
            lp2L += alpha * (lp1L - lp2L);
            lp1R += alpha * (sumR - lp1R);
            lp2R += alpha * (lp1R - lp2R);

            // Visszacsatolás írása a delay vonalba (a leghosszabb tapből + szűrt jelből)
            float nextL = inL + (fbTapL * 0.6f + lp2L * 0.4f) * feedback;
            float nextR = inR + (fbTapR * 0.6f + lp2R * 0.4f) * feedback;

            // Lágy telítés a feedback körben
            bufL[writePos] = std::tanh(nextL);
            bufR[writePos] = std::tanh(nextR);

            writePos = (writePos + 1) % maxSamples;

            // Dry/Wet keverés + OutLevel (0..150%)
            left[i]  = (inL * (1.0f - mix) + lp2L * mix) * level;
            right[i] = (inR * (1.0f - mix) + lp2R * mix) * level;
        }
    }
};

class ZoomStompDelay {
private:
    std::vector<float> bufL;
    std::vector<float> bufR;
    int writePos = 0;
    int maxSamples = 176400;
    float delayTimeMs = 350.0f;
    float feedback = 0.45f;
    float mix = 0.5f;
    float hiDamp = 0.5f;
    int mode = 0;
    float level = 1.0f;
    float damp1L = 0.0f, damp2L = 0.0f;
    float damp1R = 0.0f, damp2R = 0.0f;
public:
    ZoomStompDelay() {
        bufL.assign(maxSamples, 0.0f);
        bufR.assign(maxSamples, 0.0f);
    }
    void setParams(float timeMs, float fbVal, float mixVal, float dampVal, float modeVal, float lvlVal) {
        delayTimeMs = std::max(1.0f, std::min(4000.0f, timeMs));
        float fbScale = (static_cast<int>(modeVal) == 0) ? 0.80f : 0.95f;
        feedback = std::max(0.0f, std::min(0.95f, (fbVal / 100.0f) * fbScale));
        mix = std::max(0.0f, std::min(1.0f, mixVal / 100.0f));
        hiDamp = std::max(0.0f, std::min(1.0f, dampVal));
        mode = (static_cast<int>(modeVal) > 0) ? 1 : 0;
        level = std::max(0.0f, std::min(1.5f, lvlVal / 100.0f));
    }
    void process(float* left, float* right, int frames) {
        const float sr = 44100.0f;
        float dSampL = std::max(4.0f, std::min(static_cast<float>(maxSamples - 8), (delayTimeMs / 1000.0f) * sr));
        float dSampR = (mode == 0) ? dSampL : std::min(static_cast<float>(maxSamples - 8), dSampL * 0.75f);
        float alpha = 0.92f - hiDamp * 0.78f;
        for (int i = 0; i < frames; ++i) {
            float inL = left[i];
            float inR = right[i];
            float clipInL = std::max(-1.0f, std::min(1.0f, inL));
            float clipInR = std::max(-1.0f, std::min(1.0f, inR));
            float rPosL = static_cast<float>(writePos) - dSampL;
            while (rPosL < 0.0f) rPosL += static_cast<float>(maxSamples);
            int idx0L = static_cast<int>(rPosL) % maxSamples;
            int idx1L = (idx0L + 1) % maxSamples;
            float fracL = rPosL - std::floor(rPosL);
            float tapL = bufL[idx0L] + fracL * (bufL[idx1L] - bufL[idx0L]);
            float rPosR = static_cast<float>(writePos) - dSampR;
            while (rPosR < 0.0f) rPosR += static_cast<float>(maxSamples);
            int idx0R = static_cast<int>(rPosR) % maxSamples;
            int idx1R = (idx0R + 1) % maxSamples;
            float fracR = rPosR - std::floor(rPosR);
            float tapR = bufR[idx0R] + fracR * (bufR[idx1R] - bufR[idx0R]);
            damp1L += alpha * (tapL - damp1L);
            damp2L += alpha * (damp1L - damp2L);
            damp1R += alpha * (tapR - damp1R);
            damp2R += alpha * (damp1R - damp2R);
            float fbSignalL = (mode == 0) ? damp2L : damp2R;
            float fbSignalR = (mode == 0) ? damp2R : damp2L;
            bufL[writePos] = std::tanh(clipInL + fbSignalL * feedback);
            bufR[writePos] = std::tanh(clipInR + fbSignalR * feedback);
            writePos = (writePos + 1) % maxSamples;
            left[i]  = (inL * (1.0f - mix) + damp2L * mix) * level;
            right[i] = (inR * (1.0f - mix) + damp2R * mix) * level;
        }
    }
};
