#pragma once
#include <cmath>
#include <vector>
#include <algorithm>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// ============================================================================
// 1. ZOOM AUTOWAH (Fx_FLT_AutoWah)
// ============================================================================
class ZoomAutoWah {
private:
    float sampleRate = 44100.0f;

    bool isUp = true;     // false = Down (0..9), true = Up (10..19)
    float sense = 0.7f;   // 0..1
    float reso = 0.8f;    // 0..1
    float level = 1.0f;   // 0..1.5

    float envPeak = 0.0f;
    float envSmooth1 = 0.0f;
    float envSmooth2 = 0.0f;
    float preLp = 0.0f;

    float lp1L = 0.0f, bp1L = 0.0f;
    float lp2L = 0.0f, bp2L = 0.0f;
    float lp1R = 0.0f, bp1R = 0.0f;
    float lp2R = 0.0f, bp2R = 0.0f;

public:
    void prepare(double sr) {
        sampleRate = (sr > 1000.0) ? static_cast<float>(sr) : 44100.0f;
        reset();
    }

    void reset() {
        envPeak = envSmooth1 = envSmooth2 = preLp = 0.0f;
        lp1L = bp1L = lp2L = bp2L = 0.0f;
        lp1R = bp1R = lp2R = bp2R = 0.0f;
    }

    void setParams(int sense0to19, float resoVal, float lvlVal) {
        int s = std::max(0, std::min(19, sense0to19));
        isUp = (s >= 10);
        int step = s % 10;
        sense = static_cast<float>(step) / 9.0f;
        reso = std::max(0.0f, std::min(1.0f, resoVal));
        level = std::max(0.0f, std::min(1.5f, lvlVal));
    }

    void process(float* left, float* right, int frames) {
        float preAlpha = 1.0f - std::exp(-2.0f * static_cast<float>(M_PI) * 1200.0f / sampleRate);
        float releaseCoeff = std::exp(-1.0f / (sampleRate * 0.065f));
        float smoothAlpha = 1.0f - std::exp(-2.0f * static_cast<float>(M_PI) * 35.0f / sampleRate);

        float detGain = 1.5f + sense * sense * 16.5f;
        float qDamp = 0.65f - reso * 0.53f;

        for (int i = 0; i < frames; ++i) {
            float inL = left[i];
            float inR = right[i];

            float monoDet = 0.5f * (inL + inR);
            preLp += preAlpha * (monoDet - preLp);

            float rect = std::min(1.0f, std::abs(preLp) * detGain);
            if (rect > envPeak) envPeak = rect;
            else envPeak *= releaseCoeff;

            envSmooth1 += smoothAlpha * (envPeak - envSmooth1);
            envSmooth2 += smoothAlpha * (envSmooth1 - envSmooth2);
            float cv = isUp ? (envSmooth2 * envSmooth2) : envSmooth2;
            cv = std::max(0.0f, std::min(1.0f, cv));

            float cutoffHz = isUp ? (320.0f + cv * 2080.0f) : (2100.0f - cv * 1750.0f);
            float f = 2.0f * std::sin(static_cast<float>(M_PI) * std::min(cutoffHz, sampleRate * 0.42f) / sampleRate);

            float hp1L = inL - lp1L - qDamp * bp1L;
            bp1L += f * hp1L;
            lp1L += f * bp1L;
            float stage1L = lp1L * 0.75f + bp1L * 0.55f;
            float hp2L = stage1L - lp2L - (qDamp * 1.2f) * bp2L;
            bp2L += f * hp2L;
            lp2L += f * bp2L;
            float outL = lp2L * 0.7f + bp2L * 0.6f;

            float hp1R = inR - lp1R - qDamp * bp1R;
            bp1R += f * hp1R;
            lp1R += f * bp1R;
            float stage1R = lp1R * 0.75f + bp1R * 0.55f;
            float hp2R = stage1R - lp2R - (qDamp * 1.2f) * bp2R;
            bp2R += f * hp2R;
            lp2R += f * bp2R;
            float outR = lp2R * 0.7f + bp2R * 0.6f;

            left[i]  = std::tanh(outL * 1.25f) * level;
            right[i] = std::tanh(outR * 1.25f) * level;
        }
    }
};

// ============================================================================
// 2. ZOOM CRY (Fx_FLT_Cry - Dual-Formant Vocal Talking Wah + Phase Notch)
// ============================================================================
class ZoomCry {
private:
    float sampleRate = 44100.0f;

    float range = 0.88f;  // 0..1 (Index 0: 0..9)
    float reso = 0.9f;    // 0..1 (Index 1: 0..10)
    bool isUp = true;     // Index 2: 0..9 Down, 10..19 Up
    float sense = 0.66f;  // 0..1
    float balance = 0.7f; // 0..1 (Index 3: 0..100)
    float level = 1.0f;   // 0..1.5 (Index 4: 0..150)

    std::vector<float> combBufL, combBufR;
    int writePos = 0;

    float preLp = 0.0f;
    float envPeak = 0.0f;
    float envSmooth1 = 0.0f;
    float envSmooth2 = 0.0f;

    float f1LpL = 0.0f, f1BpL = 0.0f;
    float f2LpL = 0.0f, f2BpL = 0.0f;
    float f1LpR = 0.0f, f1BpR = 0.0f;
    float f2LpR = 0.0f, f2BpR = 0.0f;

public:
    void prepare(double sr) {
        sampleRate = (sr > 1000.0) ? static_cast<float>(sr) : 44100.0f;
        size_t sz = static_cast<size_t>(sampleRate * 0.025f) + 64;
        combBufL.assign(sz, 0.0f);
        combBufR.assign(sz, 0.0f);
        reset();
    }

    void reset() {
        std::fill(combBufL.begin(), combBufL.end(), 0.0f);
        std::fill(combBufR.begin(), combBufR.end(), 0.0f);
        writePos = 0;
        preLp = envPeak = envSmooth1 = envSmooth2 = 0.0f;
        f1LpL = f1BpL = f2LpL = f2BpL = 0.0f;
        f1LpR = f1BpR = f2LpR = f2BpR = 0.0f;
    }

    void setParams(float rangeVal, float resoVal, int sense0to19, float balVal, float lvlVal) {
        range = std::max(0.0f, std::min(1.0f, rangeVal));
        reso = std::max(0.0f, std::min(1.0f, resoVal));
        int s = std::max(0, std::min(19, sense0to19));
        isUp = (s >= 10);
        int step = isUp ? (s - 10) : (9 - s);
        sense = static_cast<float>(step) / 9.0f;
        balance = std::max(0.0f, std::min(1.0f, balVal));
        level = std::max(0.0f, std::min(1.5f, lvlVal));
    }

    void process(float* left, float* right, int frames) {
        if (combBufL.empty()) return;
        int bufSize = static_cast<int>(combBufL.size());

        float preAlpha = 1.0f - std::exp(-2.0f * static_cast<float>(M_PI) * 1000.0f / sampleRate);
        float releaseCoeff = std::exp(-1.0f / (sampleRate * 0.070f));
        float smoothAlpha = 1.0f - std::exp(-2.0f * static_cast<float>(M_PI) * 32.0f / sampleRate);

        float detGain = 2.0f + sense * sense * 18.0f;
        float qDamp1 = 0.42f - reso * 0.30f;
        float qDamp2 = 0.35f - reso * 0.25f;
        float baseShift = 0.65f + range * 0.65f;

        for (int i = 0; i < frames; ++i) {
            float inL = left[i];
            float inR = right[i];

            float mono = 0.5f * (inL + inR);
            preLp += preAlpha * (mono - preLp);
            float rect = std::min(1.0f, std::abs(preLp) * detGain);
            if (rect > envPeak) envPeak = rect;
            else envPeak *= releaseCoeff;

            envSmooth1 += smoothAlpha * (envPeak - envSmooth1);
            envSmooth2 += smoothAlpha * (envSmooth1 - envSmooth2);
            float cv = envSmooth2 * envSmooth2;
            cv = std::max(0.0f, std::min(1.0f, cv));

            float sweep = isUp ? cv : (1.0f - cv);

            float f1Hz = (300.0f + sweep * 520.0f) * baseShift;
            float f2Hz = (720.0f + sweep * 1550.0f) * baseShift;

            float f1 = 2.0f * std::sin(static_cast<float>(M_PI) * std::min(f1Hz, sampleRate * 0.42f) / sampleRate);
            float f2 = 2.0f * std::sin(static_cast<float>(M_PI) * std::min(f2Hz, sampleRate * 0.42f) / sampleRate);

            combBufL[writePos] = inL;
            combBufR[writePos] = inR;

            float combDelaySamples = (0.45f + (1.0f - sweep) * 1.15f) * 0.001f * sampleRate;
            float readPos = static_cast<float>(writePos) - combDelaySamples;
            while (readPos < 0.0f) readPos += static_cast<float>(bufSize);
            int idx0 = static_cast<int>(readPos) % bufSize;
            int idx1 = (idx0 + 1) % bufSize;
            float frac = readPos - std::floor(readPos);

            float combL = combBufL[idx0] + frac * (combBufL[idx1] - combBufL[idx0]);
            float combR = combBufR[idx0] + frac * (combBufR[idx1] - combBufR[idx0]);
            writePos = (writePos + 1) % bufSize;

            float notchInL = inL - 0.55f * reso * combL;
            float notchInR = inR - 0.55f * reso * combR;

            float hp1L = notchInL - f1LpL - qDamp1 * f1BpL;
            f1BpL += f1 * hp1L;
            f1LpL += f1 * f1BpL;

            float hp2L = notchInL - f2LpL - qDamp2 * f2BpL;
            f2BpL += f2 * hp2L;
            f2LpL += f2 * f2BpL;

            float wetL = (f1BpL * 0.95f + f2BpL * 1.15f) * 1.35f;

            float hp1R = notchInR - f1LpR - qDamp1 * f1BpR;
            f1BpR += f1 * hp1R;
            f1LpR += f1 * f1BpR;

            float hp2R = notchInR - f2LpR - qDamp2 * f2BpR;
            f2BpR += f2 * hp2R;
            f2LpR += f2 * f2BpR;

            float wetR = (f1BpR * 0.95f + f2BpR * 1.15f) * 1.35f;

            float outL = inL * (1.0f - balance) + std::tanh(wetL) * balance;
            float outR = inR * (1.0f - balance) + std::tanh(wetR) * balance;

            left[i]  = outL * level;
            right[i] = outR * level;
        }
    }
};

// ============================================================================
// 3. ZOOM GEQ (Fx_FLT_GEQ - 6-Band Graphic EQ: 160, 400, 800, 3.2k, 6.4k, 12k)
// ============================================================================
class ZoomGEQ {
private:
    float sampleRate = 44100.0f;

    struct Biquad {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
        float a1 = 0.0f, a2 = 0.0f;
        float z1L = 0.0f, z2L = 0.0f;
        float z1R = 0.0f, z2R = 0.0f;

        void reset() {
            z1L = z2L = z1R = z2R = 0.0f;
        }

        void setPeaking(float sr, float freq, float q, float gainDb) {
            float f = std::min(freq, sr * 0.45f);
            float A = std::pow(10.0f, gainDb / 40.0f);
            float w0 = 2.0f * static_cast<float>(M_PI) * f / sr;
            float cosW0 = std::cos(w0);
            float sinW0 = std::sin(w0);
            float alpha = sinW0 / (2.0f * q);

            float a0 = 1.0f + alpha / A;
            b0 = (1.0f + alpha * A) / a0;
            b1 = (-2.0f * cosW0) / a0;
            b2 = (1.0f - alpha * A) / a0;
            a1 = (-2.0f * cosW0) / a0;
            a2 = (1.0f - alpha / A) / a0;
        }

        void setHighShelf(float sr, float freq, float slope, float gainDb) {
            float f = std::min(freq, sr * 0.45f);
            float A = std::pow(10.0f, gainDb / 40.0f);
            float w0 = 2.0f * static_cast<float>(M_PI) * f / sr;
            float cosW0 = std::cos(w0);
            float sinW0 = std::sin(w0);
            float alpha = (sinW0 / 2.0f) * std::sqrt((A + 1.0f / A) * (1.0f / slope - 1.0f) + 2.0f);
            float twoSqrtAAlpha = 2.0f * std::sqrt(A) * alpha;

            float a0 = (A + 1.0f) - (A - 1.0f) * cosW0 + twoSqrtAAlpha;
            b0 = (A * ((A + 1.0f) + (A - 1.0f) * cosW0 + twoSqrtAAlpha)) / a0;
            b1 = (-2.0f * A * ((A - 1.0f) + (A + 1.0f) * cosW0)) / a0;
            b2 = (A * ((A + 1.0f) + (A - 1.0f) * cosW0 - twoSqrtAAlpha)) / a0;
            a1 = (2.0f * ((A - 1.0f) - (A + 1.0f) * cosW0)) / a0;
            a2 = ((A + 1.0f) - (A - 1.0f) * cosW0 - twoSqrtAAlpha) / a0;
        }

        inline float processL(float in) {
            float out = b0 * in + z1L;
            z1L = b1 * in - a1 * out + z2L;
            z2L = b2 * in - a2 * out;
            return out;
        }

        inline float processR(float in) {
            float out = b0 * in + z1R;
            z1R = b1 * in - a1 * out + z2R;
            z2R = b2 * in - a2 * out;
            return out;
        }
    };

    Biquad bands[6];
    float bandGainsDb[6] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    float level = 1.0f;

    void updateCoeffs() {
        // Ghidra-ból kinyert frekvenciák: 160 Hz, 400 Hz, 800 Hz, 3.2 kHz, 6.4 kHz, 12 kHz
        bands[0].setPeaking(sampleRate, 160.0f,   1.41f, bandGainsDb[0]);
        bands[1].setPeaking(sampleRate, 400.0f,   1.41f, bandGainsDb[1]);
        bands[2].setPeaking(sampleRate, 800.0f,   1.41f, bandGainsDb[2]);
        bands[3].setPeaking(sampleRate, 3200.0f,  1.41f, bandGainsDb[3]);
        bands[4].setPeaking(sampleRate, 6400.0f,  0.95f, bandGainsDb[4]);
        bands[5].setPeaking(sampleRate, 12000.0f, 0.707f, bandGainsDb[5]);
    }

public:
    void prepare(double sr) {
        sampleRate = (sr > 1000.0) ? static_cast<float>(sr) : 44100.0f;
        updateCoeffs();
        reset();
    }

    void reset() {
        for (int i = 0; i < 6; ++i) bands[i].reset();
    }

    void setBandDb(int bandIdx, float db) {
        if (bandIdx >= 0 && bandIdx < 6) {
            bandGainsDb[bandIdx] = std::max(-12.0f, std::min(12.0f, db));
            updateCoeffs();
        }
    }

    void setLevel(float lvl) {
        level = std::max(0.0f, std::min(1.5f, lvl));
    }

    void process(float* left, float* right, int frames) {
        for (int i = 0; i < frames; ++i) {
            float l = left[i];
            float r = right[i];

            for (int b = 0; b < 6; ++b) {
                l = bands[b].processL(l);
                r = bands[b].processR(r);
            }

            left[i]  = std::tanh(l * level);
            right[i] = std::tanh(r * level);
        }
    }
};

// ============================================================================
// Fx_FLT_SeqFLTR (8-Step Resonant Sequencer Filter - ZDL reverse engineered)
// ============================================================================
class ZoomSeqFilter {
private:
    float sampleRate = 44100.0f;

    int numSteps = 8;      // 2..8
    int patternIdx = 6;    // 0..7
    int speedParam = 25;   // 0..77
    float shapeSmooth = 0.85f; // 0.0 .. 0.90 (Ghidra 0x3f666666)
    int resoParam = 10;    // 0..10
    float level = 1.0f;    // 0.0 .. 1.5

    uint32_t phaseAcc = 0;
    uint32_t phaseInc = 0;
    int currentStep = 0;
    float smoothedCutoff = 800.0f;

    // 2x 2-pole State-Variable Filter states (4-pole cascade on high Reso, matching Ghidra bVar4)
    float lp1L = 0.0f, bp1L = 0.0f, lp2L = 0.0f, bp2L = 0.0f;
    float lp1R = 0.0f, bp1R = 0.0f, lp2R = 0.0f, bp2R = 0.0f;

    void updateStepRate() {
        // Speed 0..77 -> ~0.6 Hz to ~18 Hz step rate (with musical subdivision feel in upper range)
        float norm = static_cast<float>(std::max(0, std::min(77, speedParam))) / 77.0f;
        float stepHz = 0.65f * std::pow(28.0f, norm);
        double inc = (static_cast<double>(stepHz) / static_cast<double>(sampleRate)) * 4294967296.0;
        phaseInc = static_cast<uint32_t>(std::max(1.0, std::min(4294967295.0, inc)));
    }

    float getStepTargetHz(int pat, int step) const {
        // 8 factory patterns x 8 cutoff steps (Hz) modeled after Zoom SeqFLTR tables
        static const float kPatterns[8][8] = {
            { 180.0f,  320.0f,  550.0f,  950.0f, 1600.0f, 2600.0f, 3800.0f, 5200.0f }, // 0: Up Stair
            { 5200.0f, 3800.0f, 2600.0f, 1600.0f,  950.0f,  550.0f,  320.0f,  180.0f }, // 1: Down Stair
            { 200.0f,  650.0f, 1900.0f, 4500.0f, 2800.0f, 1200.0f,  420.0f,  180.0f }, // 2: Pyramid
            { 4200.0f, 1400.0f,  450.0f,  190.0f,  380.0f, 1100.0f, 2900.0f, 4800.0f }, // 3: Valley
            { 220.0f, 3400.0f,  280.0f, 4200.0f,  240.0f, 3600.0f,  320.0f, 4800.0f }, // 4: Trance Gate
            { 190.0f,  480.0f,  260.0f, 1800.0f,  350.0f, 3200.0f,  750.0f, 4600.0f }, // 5: Acid Arp
            { 240.0f, 1500.0f,  520.0f, 3900.0f,  300.0f, 2200.0f,  850.0f, 4900.0f }, // 6: Random Groove (Default)
            { 170.0f,  240.0f,  360.0f, 4400.0f, 3100.0f,  420.0f,  260.0f, 5100.0f }  // 7: Funk Sync
        };
        int p = std::max(0, std::min(7, pat));
        int s = std::max(0, std::min(7, step));
        return kPatterns[p][s];
    }

    static inline float clampUnit(float v) {
        return (v < -1.0f) ? -1.0f : ((v > 1.0f) ? 1.0f : v);
    }

public:
    void prepare(double sr) {
        sampleRate = (sr > 1000.0) ? static_cast<float>(sr) : 44100.0f;
        updateStepRate();
        reset();
    }

    void reset() {
        phaseAcc = 0;
        currentStep = 0;
        smoothedCutoff = getStepTargetHz(patternIdx, 0);
        lp1L = bp1L = lp2L = bp2L = 0.0f;
        lp1R = bp1R = lp2R = bp2R = 0.0f;
    }

    void setParams(int stepVal, int pttrnVal, int speedVal, int shapeVal, int resoVal, float lvl) {
        numSteps = std::max(2, std::min(8, stepVal + 2));
        if (currentStep >= numSteps) currentStep = 0;
        patternIdx = std::max(0, std::min(7, pttrnVal));
        speedParam = std::max(0, std::min(77, speedVal));
        // Ghidra Shape_edit: max 0.90f (0x3f666666)
        shapeSmooth = (std::max(0, std::min(10, shapeVal)) / 10.0f) * 0.90f;
        resoParam = std::max(0, std::min(10, resoVal));
        level = std::max(0.0f, std::min(1.5f, lvl));
        updateStepRate();
    }

    void process(float* left, float* right, int frames) {
        // Resonance damping & 4-pole activation when Reso >= 5 (Ghidra bVar4 = (iVar26 == 1))
        float rNorm = static_cast<float>(resoParam) / 10.0f;
        float damp = std::max(0.06f, 1.15f - rNorm * 1.09f);
        bool fourPole = (resoParam >= 4);
        float outGain = 1.0f + rNorm * 0.65f;

        // Per-sample smoothing coefficient derived from Shape (0.0 -> crisp jump, 0.90 -> smooth glide)
        // Shape 0..10: 0 = instant step (~1.5 ms), 10 = musical glide (~28 ms, never blurs steps)
        float glideMs = 1.5f + (shapeSmooth / 0.90f) * 26.5f;
        float alpha = 1.0f - std::exp(-1.0f / (glideMs * 0.001f * sampleRate));

        for (int i = 0; i < frames; ++i) {
            uint32_t prevAcc = phaseAcc;
            phaseAcc += phaseInc;
            if (phaseAcc < prevAcc) {
                currentStep++;
                if (currentStep >= numSteps) currentStep = 0;
            }

            float targetHz = getStepTargetHz(patternIdx, currentStep);
            smoothedCutoff += (targetHz - smoothedCutoff) * alpha;

            float f = 2.0f * std::sin(static_cast<float>(M_PI) * std::min(smoothedCutoff, sampleRate * 0.42f) / sampleRate);
            f = std::max(0.01f, std::min(0.95f, f));

            // Stage 1 (2-pole SVF with C6000 [-1..+1] saturation)
            float hp1L = clampUnit(left[i] - lp1L - damp * bp1L);
            bp1L = clampUnit(bp1L + f * hp1L);
            lp1L = clampUnit(lp1L + f * bp1L);

            float hp1R = clampUnit(right[i] - lp1R - damp * bp1R);
            bp1R = clampUnit(bp1R + f * hp1R);
            lp1R = clampUnit(lp1R + f * bp1R);

            float outL = lp1L;
            float outR = lp1R;

            // Stage 2 (4-pole 24dB/oct cascade on high resonance)
            if (fourPole) {
                float hp2L = clampUnit(lp1L - lp2L - (damp * 1.15f) * bp2L);
                bp2L = clampUnit(bp2L + f * hp2L);
                lp2L = clampUnit(lp2L + f * bp2L);

                float hp2R = clampUnit(lp1R - lp2R - (damp * 1.15f) * bp2R);
                bp2R = clampUnit(bp2R + f * hp2R);
                lp2R = clampUnit(lp2R + f * bp2R);

                outL = lp2L;
                outR = lp2R;
            }

            left[i]  = std::tanh(outL * outGain * level);
            right[i] = std::tanh(outR * outGain * level);
        }
    }
};
