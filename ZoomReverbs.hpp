#pragma once
#include <vector>
#include <cmath>
#include <algorithm>

class ZoomUniversalReverbDSP {
public:
    enum Mode {
        MODE_SPACE = 0,   // Hall, Room, Plate, Church, Chamber, Arena, Ambience, EarlyRef, Cave
        MODE_SPRING = 1,  // Spring, Spring63
        MODE_MODSHIM = 2, // ModRev, Shimmer, SpaceHole, TremRev, Particle, Galactic, Hydra
        MODE_GATEREV = 3, // GateRev, RvsRev
        MODE_DYNDUAL = 4  // DynaRev, DualRev
    };

private:
    double sr = 44100.0;
    Mode mode = MODE_SPACE;
    bool isReverseEnv = false;
    bool isShimmer = false;
    float roomScale = 1.0f;

    std::vector<float> preL, preR;
    int preIdx = 0;

    static constexpr int kNumCombs = 4;
    std::vector<float> combL[kNumCombs], combR[kNumCombs];
    int combIdxL[kNumCombs] = {0}, combIdxR[kNumCombs] = {0};
    float combLpL[kNumCombs] = {0.0f}, combLpR[kNumCombs] = {0.0f};

    static constexpr int kNumAp = 4;
    std::vector<float> apL[kNumAp], apR[kNumAp];
    int apIdxL[kNumAp] = {0}, apIdxR[kNumAp] = {0};

    // Dual octave shimmer buffers (H8 = +1 oct, L8 = -1 oct)
    std::vector<float> shimBufL, shimBufR;
    float shimHiPhase = 0.0f;
    float shimLoPhase = 0.0f;
    int shimWrite = 0;

    float lfoPhase = 0.0f;
    float envFollower = 0.0f;
    float gateGain = 1.0f;

    float postLpL = 0.0f, postLpR = 0.0f;
    float postHpL = 0.0f, postHpR = 0.0f;

    // Parameters (normalized 0..1)
    float decayNorm  = 0.50f;
    float preDlyNorm = 0.15f;
    float toneNorm   = 0.65f; // High-frequency brightness (inverted HiDmp)
    float loDampNorm = 0.15f; // Low-frequency damping / HPF
    float modNorm    = 0.35f; // Mod depth / H8 high octave
    float shimLoNorm = 0.00f; // L8 sub-octave shimmer
    float senseNorm  = 0.50f;
    float mixNorm    = 0.45f;
    float lvlNorm    = 1.00f;

    void allocBuffers() {
        double scale = sr / 44100.0;
        int preLen = static_cast<int>(0.30 * sr) + 16;
        preL.assign(preLen, 0.0f);
        preR.assign(preLen, 0.0f);
        preIdx = 0;

        const int baseCombsL[kNumCombs] = {1557, 1617, 1491, 1422};
        const int baseCombsR[kNumCombs] = {1583, 1643, 1517, 1448};
        for (int c = 0; c < kNumCombs; ++c) {
            int lenL = std::max(64, static_cast<int>(baseCombsL[c] * scale * roomScale) + 32);
            int lenR = std::max(64, static_cast<int>(baseCombsR[c] * scale * roomScale) + 32);
            combL[c].assign(lenL, 0.0f);
            combR[c].assign(lenR, 0.0f);
            combIdxL[c] = combIdxR[c] = 0;
            combLpL[c] = combLpR[c] = 0.0f;
        }

        const int baseApL[kNumAp] = {225, 341, 441, 556};
        const int baseApR[kNumAp] = {248, 364, 464, 579};
        for (int a = 0; a < kNumAp; ++a) {
            int lenL = std::max(32, static_cast<int>(baseApL[a] * scale));
            int lenR = std::max(32, static_cast<int>(baseApR[a] * scale));
            apL[a].assign(lenL, 0.0f);
            apR[a].assign(lenR, 0.0f);
            apIdxL[a] = apIdxR[a] = 0;
        }

        int shimLen = std::max(512, static_cast<int>(0.090 * sr));
        shimBufL.assign(shimLen, 0.0f);
        shimBufR.assign(shimLen, 0.0f);
        shimWrite = 0;
        shimHiPhase = 0.0f;
        shimLoPhase = 0.0f;
    }

public:
    ZoomUniversalReverbDSP() { allocBuffers(); }

    void configure(Mode m, float rScale, bool revEnv, bool shim) {
        mode = m;
        roomScale = rScale;
        isReverseEnv = revEnv;
        isShimmer = shim;
        allocBuffers();
    }

    void prepare(double sampleRate) {
        if (sampleRate > 1000.0) sr = sampleRate;
        allocBuffers();
        reset();
    }

    void reset() {
        for (int c = 0; c < kNumCombs; ++c) {
            std::fill(combL[c].begin(), combL[c].end(), 0.0f);
            std::fill(combR[c].begin(), combR[c].end(), 0.0f);
            combLpL[c] = combLpR[c] = 0.0f;
        }
        for (int a = 0; a < kNumAp; ++a) {
            std::fill(apL[a].begin(), apL[a].end(), 0.0f);
            std::fill(apR[a].begin(), apR[a].end(), 0.0f);
        }
        std::fill(preL.begin(), preL.end(), 0.0f);
        std::fill(preR.begin(), preR.end(), 0.0f);
        std::fill(shimBufL.begin(), shimBufL.end(), 0.0f);
        std::fill(shimBufR.begin(), shimBufR.end(), 0.0f);
        postLpL = postLpR = postHpL = postHpR = 0.0f;
        envFollower = 0.0f;
        gateGain = 1.0f;
    }

    void setParams(float decay, float preDly, float tone, float loDamp, float modHi, float shimLo, float sense, float mix, float lvl) {
        decayNorm  = std::max(0.0f, std::min(1.0f, decay));
        preDlyNorm = std::max(0.0f, std::min(1.0f, preDly));
        toneNorm   = std::max(0.0f, std::min(1.0f, tone));
        loDampNorm = std::max(0.0f, std::min(1.0f, loDamp));
        modNorm    = std::max(0.0f, std::min(1.0f, modHi));
        shimLoNorm = std::max(0.0f, std::min(1.0f, shimLo));
        senseNorm  = std::max(0.0f, std::min(1.0f, sense));
        mixNorm    = std::max(0.0f, std::min(1.0f, mix));
        lvlNorm    = std::max(0.0f, std::min(1.5f, lvl));
    }

    void process(float* left, float* right, int frames) {
        if (preL.empty() || combL[0].empty()) return;

        float fb = 0.70f + std::pow(decayNorm, 0.65f) * 0.265f;
        if (mode == MODE_SPRING) fb = 0.68f + decayNorm * 0.24f;
        if (mode == MODE_GATEREV) fb = 0.86f + decayNorm * 0.09f;

        // Distinct High-Frequency Tone/HiDamp and Low-Frequency LoDamp filters
        float damp = 0.78f - toneNorm * 0.70f; // 0.78 (dark) down to 0.08 (bright)
        float postCutoff = (mode == MODE_SPRING) ? (1400.0f + toneNorm * 3400.0f) : (900.0f + toneNorm * 9500.0f);
        float postAlpha = static_cast<float>(1.0 - std::exp(-2.0 * 3.14159265358979323846 * postCutoff / sr));

        float hpCutoff = (mode == MODE_SPRING) ? (140.0f + loDampNorm * 850.0f) : (40.0f + loDampNorm * 1350.0f);
        float hpAlpha = static_cast<float>(1.0 - std::exp(-2.0 * 3.14159265358979323846 * hpCutoff / sr));

        int preLen = static_cast<int>(preL.size());
        int preSamples = std::max(1, std::min(preLen - 2, static_cast<int>(preDlyNorm * 0.200 * sr)));

        float lfoInc = static_cast<float>((0.35 + modNorm * 2.2) / sr);
        int shimLen = static_cast<int>(shimBufL.size());
        int halfShim = std::max(64, shimLen / 2);
        float shimHiInc = 1.0f / static_cast<float>(halfShim);
        float shimLoInc = 0.5f / static_cast<float>(halfShim);

        float envAtt = static_cast<float>(1.0 - std::exp(-1.0 / (0.005 * sr)));
        float envRel = static_cast<float>(1.0 - std::exp(-1.0 / ((0.08 + decayNorm * 0.65) * sr)));

        for (int i = 0; i < frames; ++i) {
            float inL = left[i];
            float inR = right[i];

            float absIn = std::max(std::abs(inL), std::abs(inR));
            if (absIn > envFollower) envFollower += envAtt * (absIn - envFollower);
            else envFollower += envRel * (absIn - envFollower);

            preL[preIdx] = inL;
            preR[preIdx] = inR;
            int rIdx = (preIdx - preSamples + preLen) % preLen;
            float dInL = preL[rIdx];
            float dInR = preR[rIdx];
            preIdx = (preIdx + 1) % preLen;

            // Dual Octave Shimmer: H8 (+1 octave) & L8 (-1 octave)
            if (mode == MODE_MODSHIM && isShimmer && (modNorm > 0.01f || shimLoNorm > 0.01f)) {
                shimBufL[shimWrite] = dInL;
                shimBufR[shimWrite] = dInR;

                if (modNorm > 0.01f) {
                    // +1 Octave (2x read speed -> delay shrinks from halfShim to 0)
                    float p1 = shimHiPhase;
                    float p2 = shimHiPhase + 0.5f;
                    if (p2 >= 1.0f) p2 -= 1.0f;
                    int idx1 = (shimWrite - static_cast<int>((1.0f - p1) * halfShim) + shimLen) % shimLen;
                    int idx2 = (shimWrite - static_cast<int>((1.0f - p2) * halfShim) + shimLen) % shimLen;
                    float w1 = 1.0f - std::abs(2.0f * p1 - 1.0f);
                    float w2 = 1.0f - std::abs(2.0f * p2 - 1.0f);
                    float hiL = shimBufL[idx1] * w1 + shimBufL[idx2] * w2;
                    float hiR = shimBufR[idx1] * w1 + shimBufR[idx2] * w2;
                    dInL += hiL * (modNorm * 0.90f);
                    dInR += hiR * (modNorm * 0.90f);
                }

                if (shimLoNorm > 0.01f) {
                    // -1 Octave (0.5x read speed -> delay grows from 0 to halfShim)
                    float p1 = shimLoPhase;
                    float p2 = shimLoPhase + 0.5f;
                    if (p2 >= 1.0f) p2 -= 1.0f;
                    int idx1 = (shimWrite - static_cast<int>(p1 * halfShim) + shimLen) % shimLen;
                    int idx2 = (shimWrite - static_cast<int>(p2 * halfShim) + shimLen) % shimLen;
                    float w1 = 1.0f - std::abs(2.0f * p1 - 1.0f);
                    float w2 = 1.0f - std::abs(2.0f * p2 - 1.0f);
                    float loL = shimBufL[idx1] * w1 + shimBufL[idx2] * w2;
                    float loR = shimBufR[idx1] * w1 + shimBufR[idx2] * w2;
                    dInL += loL * (shimLoNorm * 0.90f);
                    dInR += loR * (shimLoNorm * 0.90f);
                }

                shimWrite = (shimWrite + 1) % shimLen;
                shimHiPhase += shimHiInc;
                if (shimHiPhase >= 1.0f) shimHiPhase -= 1.0f;
                shimLoPhase += shimLoInc;
                if (shimLoPhase >= 1.0f) shimLoPhase -= 1.0f;
            }

            lfoPhase += lfoInc;
            if (lfoPhase >= 1.0f) lfoPhase -= 1.0f;
            float lfoVal = std::sin(lfoPhase * 6.28318530718f);
            int modOffset = (mode == MODE_MODSHIM && !isShimmer) ? static_cast<int>(lfoVal * (2.0f + modNorm * 10.0f)) : 0;

            float sumL = 0.0f, sumR = 0.0f;
            for (int c = 0; c < kNumCombs; ++c) {
                int lenL = static_cast<int>(combL[c].size());
                int lenR = static_cast<int>(combR[c].size());
                int tapL = (combIdxL[c] + modOffset + lenL) % lenL;
                int tapR = (combIdxR[c] - modOffset + lenR) % lenR;

                float yL = combL[c][tapL];
                float yR = combR[c][tapR];

                combLpL[c] = yL * (1.0f - damp) + combLpL[c] * damp;
                combLpR[c] = yR * (1.0f - damp) + combLpR[c] * damp;

                combL[c][combIdxL[c]] = dInL + combLpL[c] * fb;
                combR[c][combIdxR[c]] = dInR + combLpR[c] * fb;

                combIdxL[c] = (combIdxL[c] + 1) % lenL;
                combIdxR[c] = (combIdxR[c] + 1) % lenR;

                sumL += yL;
                sumR += yR;
            }
            float wetL = sumL * 0.25f;
            float wetR = sumR * 0.25f;

            int activeAp = (mode == MODE_SPRING) ? 4 : 2;
            float apG = (mode == MODE_SPRING) ? 0.62f : 0.50f;
            for (int a = 0; a < activeAp; ++a) {
                int lenL = static_cast<int>(apL[a].size());
                int lenR = static_cast<int>(apR[a].size());
                float bufOutL = apL[a][apIdxL[a]];
                float bufOutR = apR[a][apIdxR[a]];

                float newL = wetL + bufOutL * apG;
                float newR = wetR + bufOutR * apG;

                apL[a][apIdxL[a]] = newL;
                apR[a][apIdxR[a]] = newR;

                wetL = bufOutL - newL * apG;
                wetR = bufOutR - newR * apG;

                apIdxL[a] = (apIdxL[a] + 1) % lenL;
                apIdxR[a] = (apIdxR[a] + 1) % lenR;
            }

            postLpL += postAlpha * (wetL - postLpL);
            postLpR += postAlpha * (wetR - postLpR);
            postHpL += hpAlpha * (postLpL - postHpL);
            postHpR += hpAlpha * (postLpR - postHpR);
            wetL = postLpL - postHpL;
            wetR = postLpR - postHpR;

            if (mode == MODE_GATEREV) {
                float thresh = 0.004f + (1.0f - senseNorm) * 0.06f;
                float targetGate = (envFollower > thresh) ? 1.0f : 0.0f;
                if (isReverseEnv) {
                    float swell = std::max(0.0f, std::min(1.0f, 1.0f - (envFollower * 6.0f)));
                    gateGain += 0.002f * (swell - gateGain);
                } else {
                    float gRate = (targetGate > gateGain) ? 0.02f : (0.0005f + (1.0f - decayNorm) * 0.004f);
                    gateGain += gRate * (targetGate - gateGain);
                }
                wetL *= gateGain;
                wetR *= gateGain;
            } else if (mode == MODE_DYNDUAL) {
                float duck = 1.0f / (1.0f + envFollower * (4.0f + senseNorm * 28.0f));
                wetL *= duck;
                wetR *= duck;
            }

            float wetGain = std::sin(mixNorm * 1.5707963f) * 1.35f;
            float dryGain = (mixNorm > 0.85f) ? std::cos(mixNorm * 1.5707963f) : 1.0f;

            left[i]  = (inL * dryGain + wetL * wetGain) * lvlNorm;
            right[i] = (inR * dryGain + wetR * wetGain) * lvlNorm;
        }
    }
};
