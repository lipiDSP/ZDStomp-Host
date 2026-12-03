#pragma once
#include <cmath>
#include <vector>
#include <algorithm>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

const float DC_OFFSET = 1e-9f;

class ZoomChorus {
    std::vector<float> delayBuffer;
    int writePtr = 0;
    float lfoPhase = 0.0f, lfoPhaseInc = 0.0f;
    float depthSamples = 0.0f, mixLevel = 0.5f;
    const float SR = 44100.0f;
public:
    ZoomChorus() { delayBuffer.resize(2048, 0.0f); }
    void setParams(float rate, float depth, float mix) {
        depthSamples = 264.0f + (depth * (423.0f - 264.0f));
        lfoPhaseInc = (0.1f + (rate * 9.9f)) / SR;
        mixLevel = std::max(0.0f, std::min(1.0f, mix));
    }
    void process(float* inL, float* inR, int frames) {
        for (int i = 0; i < frames; ++i) {
            float monoIn = (inL[i] + inR[i]) * 0.5f + DC_OFFSET;
            delayBuffer[writePtr] = monoIn;
            float lfoVal = std::sin(lfoPhase * 2.0f * (float)M_PI);
            float currentDelay = depthSamples + (lfoVal * (depthSamples * 0.5f));
            float readPtr = (float)writePtr - currentDelay;
            while (readPtr < 0.0f) readPtr += 2048.0f;
            int p1 = ((int)readPtr) % 2048;
            float frac = readPtr - (float)(int)readPtr;
            int p2 = (p1 + 1) % 2048;
            float dOut = delayBuffer[p1] + (delayBuffer[p2] - delayBuffer[p1]) * frac;
            
            inL[i] = inL[i] + (dOut * mixLevel * 1.5f);
            inR[i] = inR[i] + (dOut * mixLevel * 1.5f);
            
            writePtr = (writePtr + 1) % 2048;
            lfoPhase += lfoPhaseInc;
            if (lfoPhase >= 1.0f) lfoPhase -= 1.0f;
        }
    }
};

class ZoomTriChorus {
    std::vector<float> delayBuffer;
    int writePtr = 0;
    float lfoPhase = 0.0f, lfoPhaseInc = 0.0f;
    float depthSamples = 0.0f, mixLevel = 0.5f;
    const float SR = 44100.0f;
public:
    ZoomTriChorus() { delayBuffer.resize(2048, 0.0f); }
    void setParams(float rate, float depth, float mix) {
        depthSamples = 264.0f + (depth * (423.0f - 264.0f));
        lfoPhaseInc = (0.1f + (rate * 9.9f)) / SR;
        mixLevel = std::max(0.0f, std::min(1.0f, mix));
    }
    void process(float* inL, float* inR, int frames) {
        for (int i = 0; i < frames; ++i) {
            float monoIn = (inL[i] + inR[i]) * 0.5f + DC_OFFSET;
            delayBuffer[writePtr] = monoIn;
            auto getD = [&](float offset) {
                float phase = lfoPhase + offset;
                if (phase > 1.0f) phase -= 1.0f;
                float lfoVal = std::sin(phase * 2.0f * (float)M_PI);
                float curD = depthSamples + (lfoVal * (depthSamples * 0.5f));
                float rPtr = (float)writePtr - curD;
                while (rPtr < 0.0f) rPtr += 2048.0f;
                int p1 = ((int)rPtr) % 2048;
                float frac = rPtr - (float)(int)rPtr;
                return delayBuffer[p1] + (delayBuffer[(p1 + 1) % 2048] - delayBuffer[p1]) * frac;
            };
            
            float outL = (getD(0.0f) + getD(0.3333f)) * 0.5f;
            float outR = (getD(0.3333f) + getD(0.6666f)) * 0.5f;
            
            inL[i] = inL[i] + (outL * mixLevel * 1.5f);
            inR[i] = inR[i] + (outR * mixLevel * 1.5f);
            
            writePtr = (writePtr + 1) % 2048;
            lfoPhase += lfoPhaseInc;
            if (lfoPhase >= 1.0f) lfoPhase -= 1.0f;
        }
    }
};

class ZoomFlanger {
    std::vector<float> delayBuffer; int writePtr = 0; float lfoPhase = 0.0f, lfoPhaseInc = 0.0f, depthSamples = 0.0f, feedback = 0.0f, mixLevel = 0.5f; const float SR = 44100.0f;
public:
    ZoomFlanger() { delayBuffer.resize(512, 0.0f); }
    void setParams(float rate, float depth, float reso, float mix) { depthSamples = depth * 150.0f; lfoPhaseInc = (0.05f + (rate * 4.95f)) / SR; feedback = (reso * 1.96f) - 0.98f; mixLevel = std::max(0.0f, std::min(1.0f, mix)); }
    void process(float* inL, float* inR, int frames) {
        for (int i = 0; i < frames; ++i) {
            float monoIn = (inL[i] + inR[i]) * 0.5f + DC_OFFSET; float lfoVal = std::sin(lfoPhase * 2.0f * (float)M_PI); float currentDelay = 44.1f + (lfoVal * depthSamples); float readPtr = (float)writePtr - currentDelay; while (readPtr < 0.0f) readPtr += 512.0f; int p1 = ((int)readPtr) % 512; float frac = readPtr - (float)(int)readPtr; float dOut = delayBuffer[p1] + (delayBuffer[(p1 + 1) % 512] - delayBuffer[p1]) * frac;
            delayBuffer[writePtr] = std::max(-1.5f, std::min(1.5f, monoIn + (dOut * feedback)));
            inL[i] = (inL[i] * (1.0f - mixLevel)) + (dOut * mixLevel); inR[i] = (inR[i] * (1.0f - mixLevel)) + (dOut * mixLevel);
            writePtr = (writePtr + 1) % 512; lfoPhase += lfoPhaseInc; if (lfoPhase >= 1.0f) lfoPhase -= 1.0f;
        }
    }
};

class ZoomPhaser {
    float lfoPhase = 0.0f, lfoPhaseInc = 0.0f, outLevel = 1.0f; int colorMode = 1; float apf1_in = 0.0f, apf1_out = 0.0f, apf2_in = 0.0f, apf2_out = 0.0f, apf3_in = 0.0f, apf3_out = 0.0f, apf4_in = 0.0f, apf4_out = 0.0f, apf5_in = 0.0f, apf5_out = 0.0f, apf6_in = 0.0f, apf6_out = 0.0f, apf7_in = 0.0f, apf7_out = 0.0f, apf8_in = 0.0f, apf8_out = 0.0f; const float SR = 44100.0f;
    float processAPF(float in, float& pIn, float& pOut, float c) { float out = (c * in) + pIn - (c * pOut); pIn = in; pOut = out; return out; }
public:
    void setParams(float rate, float colorNorm, float lvl) { lfoPhaseInc = (0.05f + (rate * 4.95f)) / SR; outLevel = 1.0f + (lvl * 1.0f); if (colorNorm < 0.25f) colorMode = 1; else if (colorNorm < 0.5f) colorMode = 2; else if (colorNorm < 0.75f) colorMode = 3; else colorMode = 4; }
    void process(float* inL, float* inR, int frames) {
        for (int i = 0; i < frames; ++i) {
            float monoIn = (inL[i] + inR[i]) * 0.5f + DC_OFFSET; float lfoVal = 1.0f - std::fabs(2.0f * lfoPhase - 1.0f); float coeff = -0.95f + (lfoVal * 0.75f); float feedback = (colorMode == 2 || colorMode == 4) ? 0.75f : 0.0f; float pIn = monoIn; float phaserOut = 0.0f;
            if (colorMode <= 2) { pIn = std::max(-1.5f, std::min(1.5f, pIn + (apf4_out * feedback))); phaserOut = processAPF(processAPF(processAPF(processAPF(pIn, apf1_in, apf1_out, coeff), apf2_in, apf2_out, coeff), apf3_in, apf3_out, coeff), apf4_in, apf4_out, coeff); }
            else { pIn = std::max(-1.5f, std::min(1.5f, pIn + (apf8_out * feedback))); phaserOut = processAPF(processAPF(processAPF(processAPF(processAPF(processAPF(processAPF(processAPF(pIn, apf1_in, apf1_out, coeff), apf2_in, apf2_out, coeff), apf3_in, apf3_out, coeff), apf4_in, apf4_out, coeff), apf5_in, apf5_out, coeff), apf6_in, apf6_out, coeff), apf7_in, apf7_out, coeff), apf8_in, apf8_out, coeff); }
            inL[i] = ((inL[i] * 0.5f) + (phaserOut * 0.5f)) * outLevel; inR[i] = ((inR[i] * 0.5f) + (phaserOut * 0.5f)) * outLevel; lfoPhase += lfoPhaseInc; if (lfoPhase >= 1.0f) lfoPhase -= 1.0f;
        }
    }
};

class ZoomTremolo {
    float lfoPhase = 0.0f, lfoPhaseInc = 0.0f, depth = 1.0f, outLevel = 1.0f, intensity = 0.0f; int waveType = 0; const float SR = 44100.0f;
public:
    void setParams(float rate, float dpt, float wave, float lvl) { lfoPhaseInc = (1.0f + (rate * 14.0f)) / SR; depth = std::max(0.0f, std::min(1.0f, dpt)); outLevel = 1.0f + (lvl * 0.5f); float wRaw = std::max(0.0f, std::min(1.0f, wave)) * 29.99f; waveType = static_cast<int>(wRaw) / 10; intensity = static_cast<float>(static_cast<int>(wRaw) % 10) / 9.0f; }
    void process(float* inL, float* inR, int frames) {
        float drive = 1.0f + (intensity * 14.0f); float maxV = std::tanh(drive);
        for (int i = 0; i < frames; ++i) {
            float rawLfo = (waveType == 0) ? lfoPhase : (waveType == 1) ? (1.0f - lfoPhase) : (1.0f - std::fabs(2.0f * lfoPhase - 1.0f));
            float mod = 1.0f - (depth * (1.0f - ((std::tanh(((rawLfo * 2.0f) - 1.0f) * drive) / maxV + 1.0f) * 0.5f)));
            inL[i] = inL[i] * mod * outLevel; inR[i] = inR[i] * mod * outLevel; lfoPhase += lfoPhaseInc; if (lfoPhase >= 1.0f) lfoPhase -= 1.0f;
        }
    }
};
