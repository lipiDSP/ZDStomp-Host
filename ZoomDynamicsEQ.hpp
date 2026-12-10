#pragma once
#include <cmath>
#include <algorithm>
#include <array>

class ZoomUniversalDynamicsEQDSP {
public:
    enum Mode {
        MODE_COMP_CLASSIC = 0, // Comp, D_Comp, OptComp (Sense, Tone, Level, Attack)
        MODE_COMP_GRAY    = 1, // GrayComp (MXR DynaComp / Ross: Sustain, Output)
        MODE_COMP_160     = 2, // 160_Comp (dbx 160 VCA: Thresh, Ratio, Gain, Knee, Level)
        MODE_COMP_RACK    = 3, // RackComp, M_Comp (Studio VCA: Thresh, Ratio, Level, Attack)
        MODE_LIMITER      = 4, // Limiter (Fast peak limiter: Thresh, Ratio, Level, Release)
        MODE_GATE_ZNR     = 5, // ZNR, NoiseGte (Threshold, Decay/Detect, Level)
        MODE_GEQ_GUITAR   = 6, // GraphicEQ, St Gt GEQ (160, 400, 800, 3.2k, 6.4k, 12k + Level)
        MODE_GEQ_BASS     = 7, // Ba GEQ, St Bs GEQ (50, 120, 400, 500, 800, 4.5k, 10k + Level)
        MODE_PEQ          = 8, // ParaEQ, Ba PEQ (Freq1, Q1, Gain1, Freq2, Q2, Gain2 + Level)
        MODE_EXCITER      = 9  // Exciter (Bass harmonic/sub boost, Treble harmonic/air boost + Level)
    };

private:
    struct Biquad {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
        float z1L = 0.0f, z2L = 0.0f, z1R = 0.0f, z2R = 0.0f;

        void reset() { z1L = z2L = z1R = z2R = 0.0f; }

        void setPeaking(double sr, float freq, float q, float gainDb) {
            freq = std::max(20.0f, std::min(static_cast<float>(sr * 0.45), freq));
            q = std::max(0.25f, std::min(16.0f, q));
            float A = std::pow(10.0f, gainDb / 40.0f);
            float w0 = static_cast<float>(2.0 * 3.14159265358979323846 * freq / sr);
            float cosW = std::cos(w0);
            float sinW = std::sin(w0);
            float alpha = sinW / (2.0f * q);

            float a0 = 1.0f + alpha / A;
            b0 = (1.0f + alpha * A) / a0;
            b1 = (-2.0f * cosW) / a0;
            b2 = (1.0f - alpha * A) / a0;
            a1 = (-2.0f * cosW) / a0;
            a2 = (1.0f - alpha / A) / a0;
        }

        inline void process(float& L, float& R) {
            float outL = b0 * L + z1L;
            z1L = b1 * L - a1 * outL + z2L;
            z2L = b2 * L - a2 * outL;
            L = outL;

            float outR = b0 * R + z1R;
            z1R = b1 * R - a1 * outR + z2R;
            z2R = b2 * R - a2 * outR;
            R = outR;
        }
    };

    double sr = 44100.0;
    Mode mode = MODE_COMP_CLASSIC;
    bool isBass = false;

    std::array<Biquad, 8> eqBands;
    float envL = 0.0f, envR = 0.0f;
    float gateGain = 1.0f;
    float toneLpL = 0.0f, toneLpR = 0.0f;
    float excSubLpL = 0.0f, excSubLpR = 0.0f;
    float excAirHpL = 0.0f, excAirHpR = 0.0f;

    // Normalized parameters [0..1]
    float pSenseOrThresh = 0.50f;
    float pRatioOrKnee   = 0.50f;
    float pAttack        = 0.30f;
    float pRelease       = 0.40f;
    float pTone          = 0.50f;
    float pMakeupGain    = 0.50f;
    float pLevel         = 0.80f;

    std::array<float, 8> bandGainDb{};
    float peqFreq1 = 400.0f, peqQ1 = 1.4f, peqGain1Db = 0.0f;
    float peqFreq2 = 2500.0f, peqQ2 = 1.4f, peqGain2Db = 0.0f;
public:
    void configure(Mode m, bool bassFlag = false) {
        mode = m;
        isBass = bassFlag;
        bandGainDb.fill(0.0f);
        rebuildFilters();
    }

    void prepare(double sampleRate) {
        if (sampleRate > 1000.0) sr = sampleRate;
        reset();
        rebuildFilters();
    }

    void reset() {
        for (auto& b : eqBands) b.reset();
        envL = envR = 0.0f;
        gateGain = 1.0f;
        toneLpL = toneLpR = excSubLpL = excSubLpR = excAirHpL = excAirHpR = 0.0f;
    }

    void setCompParams(float senseThresh, float ratioKnee, float att, float rel, float tone, float makeup, float lvl) {
        pSenseOrThresh = std::max(0.0f, std::min(1.0f, senseThresh));
        pRatioOrKnee   = std::max(0.0f, std::min(1.0f, ratioKnee));
        pAttack        = std::max(0.0f, std::min(1.0f, att));
        pRelease       = std::max(0.0f, std::min(1.0f, rel));
        pTone          = std::max(0.0f, std::min(1.0f, tone));
        pMakeupGain    = std::max(0.0f, std::min(1.0f, makeup));
        pLevel         = std::max(0.0f, std::min(2.0f, lvl));
    }

    void setGeqBand(int bandIdx, float dbVal, float lvl) {
        if (bandIdx >= 0 && bandIdx < 8) bandGainDb[bandIdx] = std::max(-15.0f, std::min(15.0f, dbVal));
        pLevel = std::max(0.0f, std::min(2.0f, lvl));
        rebuildFilters();
    }

    void setPeqParams(float f1, float q1, float g1Db, float f2, float q2, float g2Db, float lvl) {
        peqFreq1 = f1; peqQ1 = q1; peqGain1Db = g1Db;
        peqFreq2 = f2; peqQ2 = q2; peqGain2Db = g2Db;
        pLevel = std::max(0.0f, std::min(2.0f, lvl));
        rebuildFilters();
    }

    void rebuildFilters() {
        if (mode == MODE_GEQ_GUITAR) {
            static constexpr float freqs[6] = {160.0f, 400.0f, 800.0f, 3200.0f, 6400.0f, 12000.0f};
            static constexpr float freqs7[7] = {100.0f, 200.0f, 400.0f, 800.0f, 1600.0f, 3200.0f, 6400.0f};
            if (isBass) { for (int i = 0; i < 7; ++i) eqBands[i].setPeaking(sr, freqs7[i], 1.7f, bandGainDb[i]); }
            else { for (int i = 0; i < 6; ++i) eqBands[i].setPeaking(sr, freqs[i], 1.6f, bandGainDb[i]); }
        } else if (mode == MODE_GEQ_BASS) {
            static constexpr float freqs[7] = {50.0f, 120.0f, 400.0f, 500.0f, 800.0f, 4500.0f, 10000.0f};
            for (int i = 0; i < 7; ++i) eqBands[i].setPeaking(sr, freqs[i], 1.8f, bandGainDb[i]);
        } else if (mode == MODE_PEQ) {
            eqBands[0].setPeaking(sr, peqFreq1, peqQ1, peqGain1Db);
            eqBands[1].setPeaking(sr, peqFreq2, peqQ2, peqGain2Db);
        }
    }

    void process(float* left, float* right, int frames) {
        const float twoPi = 6.28318530717958647692f;

        if (mode == MODE_GEQ_GUITAR || mode == MODE_GEQ_BASS || mode == MODE_PEQ) {
            int numBands = (mode == MODE_GEQ_GUITAR) ? (isBass ? 7 : 6) : (mode == MODE_GEQ_BASS ? 7 : 2);
            float outScale = pLevel * 1.25f;
            for (int i = 0; i < frames; ++i) {
                float L = left[i], R = right[i];
                for (int b = 0; b < numBands; ++b) eqBands[b].process(L, R);
                left[i]  = L * outScale;
                right[i] = R * outScale;
            }
            return;
        }

        if (mode == MODE_EXCITER) {
            float subAlpha = 1.0f - std::exp(-twoPi * 110.0f / static_cast<float>(sr));
            float airAlpha = 1.0f - std::exp(-twoPi * 3200.0f / static_cast<float>(sr));
            float bassDrive = pSenseOrThresh * 1.45f;
            float trebDrive = pTone * 1.65f;
            float outScale  = pLevel * 1.25f;

            for (int i = 0; i < frames; ++i) {
                float L = left[i], R = right[i];
                excSubLpL += subAlpha * (L - excSubLpL);
                excSubLpR += subAlpha * (R - excSubLpR);
                float subHarmL = std::tanh(excSubLpL * (1.0f + bassDrive * 2.5f)) * bassDrive;
                float subHarmR = std::tanh(excSubLpR * (1.0f + bassDrive * 2.5f)) * bassDrive;

                excAirHpL += airAlpha * (L - excAirHpL);
                excAirHpR += airAlpha * (R - excAirHpR);
                float hiL = L - excAirHpL;
                float hiR = R - excAirHpR;
                float airHarmL = (std::tanh(hiL * (1.5f + trebDrive * 4.0f)) - hiL * 0.4f) * trebDrive;
                float airHarmR = (std::tanh(hiR * (1.5f + trebDrive * 4.0f)) - hiR * 0.4f) * trebDrive;

                left[i]  = (L + subHarmL + airHarmL) * outScale;
                right[i] = (R + subHarmR + airHarmR) * outScale;
            }
            return;
        }

        if (mode == MODE_GATE_ZNR) {
            float threshLin = 0.0005f + std::pow(pSenseOrThresh, 2.2f) * 0.14f;
            float attCoeff  = std::exp(-1.0f / (0.0015f * static_cast<float>(sr)));
            float relMs     = 25.0f + pRelease * 350.0f;
            float relCoeff  = std::exp(-1.0f / ((relMs * 0.001f) * static_cast<float>(sr)));
            float outScale  = pLevel * 1.25f;

            for (int i = 0; i < frames; ++i) {
                float L = left[i], R = right[i];
                float pk = std::max(std::abs(L), std::abs(R));
                float env = std::max(envL, envR);
                if (pk > env) env = attCoeff * env + (1.0f - attCoeff) * pk;
                else          env = relCoeff * env + (1.0f - relCoeff) * pk;
                envL = envR = env;

                float target = (env >= threshLin) ? 1.0f : std::max(0.0f, (env / std::max(1e-6f, threshLin)) * 0.12f);
                float gCoeff = (target > gateGain) ? attCoeff : relCoeff;
                gateGain = gCoeff * gateGain + (1.0f - gCoeff) * target;

                left[i]  = L * gateGain * outScale;
                right[i] = R * gateGain * outScale;
            }
            return;
        }

        // --- COMPRESSORS & LIMITER ---
        float threshDb = -6.0f;
        float ratio    = 4.0f;
        float attMs    = 10.0f;
        float relMs    = 120.0f;
        float autoMakeup = 1.0f;

        if (mode == MODE_COMP_CLASSIC || mode == MODE_COMP_GRAY) {
            threshDb = -8.0f - pSenseOrThresh * 32.0f;
            ratio    = (mode == MODE_COMP_GRAY) ? 5.5f : (3.5f + pSenseOrThresh * 4.5f);
            attMs    = (mode == MODE_COMP_GRAY) ? 4.0f : (2.0f + pAttack * 48.0f);
            relMs    = 90.0f + pSenseOrThresh * 160.0f;
            autoMakeup = 1.0f + pSenseOrThresh * 2.1f;
        } else if (mode == MODE_COMP_160) {
            threshDb = -40.0f + pSenseOrThresh * 36.0f;
            ratio    = 1.2f + std::pow(pRatioOrKnee, 1.4f) * 14.0f;
            attMs    = 3.0f;
            relMs    = 75.0f;
            autoMakeup = 0.85f + pMakeupGain * 2.4f;
        } else if (mode == MODE_COMP_RACK) {
            threshDb = -42.0f + pSenseOrThresh * 38.0f;
            ratio    = 1.5f + std::pow(pRatioOrKnee, 1.3f) * 12.0f;
            attMs    = 1.5f + pAttack * 55.0f;
            relMs    = 110.0f;
            autoMakeup = 1.0f + (1.0f - pSenseOrThresh) * 1.4f;
        } else if (mode == MODE_LIMITER) {
            threshDb = -34.0f + pSenseOrThresh * 32.0f;
            ratio    = 6.0f + pRatioOrKnee * 14.0f;
            attMs    = 0.4f;
            relMs    = 25.0f + pRelease * 280.0f;
            autoMakeup = 1.0f + (1.0f - pSenseOrThresh) * 1.35f;
        }

        float attCoeff = std::exp(-1.0f / (std::max(0.0002f, attMs * 0.001f) * static_cast<float>(sr)));
        float relCoeff = std::exp(-1.0f / (std::max(0.005f,  relMs * 0.001f) * static_cast<float>(sr)));
        float toneCutHz = 1800.0f + pTone * 14000.0f;
        float toneAlpha = 1.0f - std::exp(-twoPi * toneCutHz / static_cast<float>(sr));
        float outScale  = autoMakeup * (pLevel * 1.25f);

        for (int i = 0; i < frames; ++i) {
            float L = left[i], R = right[i];
            float det = std::max(std::abs(L), std::abs(R));
            float env = std::max(envL, envR);
            if (det > env) env = attCoeff * env + (1.0f - attCoeff) * det;
            else           env = relCoeff * env + (1.0f - relCoeff) * det;
            envL = envR = env;

            float envDb = 20.0f * std::log10(std::max(1e-6f, env));
            float gainRedDb = 0.0f;
            if (envDb > threshDb) {
                gainRedDb = (threshDb - envDb) * (1.0f - 1.0f / ratio);
            }
            float compGain = std::pow(10.0f, gainRedDb / 20.0f);

            float yL = L * compGain;
            float yR = R * compGain;

            if (mode == MODE_COMP_CLASSIC) {
                toneLpL += toneAlpha * (yL - toneLpL);
                toneLpR += toneAlpha * (yR - toneLpR);
                yL = toneLpL * (1.0f - pTone * 0.35f) + yL * (pTone * 0.35f);
                yR = toneLpR * (1.0f - pTone * 0.35f) + yR * (pTone * 0.35f);
            }

            left[i]  = yL * outScale;
            right[i] = yR * outScale;
        }
    }
};
