#pragma once
#include <vector>
#include <string>
#include <cmath>
#include <memory>
#include <algorithm>
#include <filesystem>
#include "ZDLparser.hpp"
#include "get_dsp.h"
#include "dsp.h"
#ifndef DEFAULT_BLOCK_SIZE
#define DEFAULT_BLOCK_SIZE 4096
#endif
namespace iplug { static constexpr double PI = 3.14159265358979323846; }
#include "ResamplingContainer.h"

class ZdlNamCoreAdapterDSP : public IZoomEffectDSP {
    std::unique_ptr<nam::DSP> namDsp;
    std::unique_ptr<dsp::ResamplingContainer<NAM_SAMPLE, 1, 12>> resampler;
    bool useResampler = false;
    double hostSampleRate = 48000.0;
    double modelSampleRate = 48000.0;
    int maxBlockSize = 4096;

    std::vector<NAM_SAMPLE> inBuf;
    std::vector<NAM_SAMPLE> outBuf;

    float inGainDb = 0.0f;
    float gateThresh = 0.0f;
    float bassNorm = 0.5f, midNorm = 0.5f, trebNorm = 0.5f, presNorm = 0.5f;
    float outGainDb = 0.0f;
    float wetMix = 1.0f;

    float gateEnv = 0.0f, gateGain = 1.0f;
    float dcIn = 0.0f, dcOut = 0.0f;
    float bassLp = 0.0f, midLp1 = 0.0f, midLp2 = 0.0f, trebHp = 0.0f, presHp = 0.0f;

    void setupResamplerAndReset() {
        if (!namDsp) return;
        double expSr = namDsp->GetExpectedSampleRate();
        modelSampleRate = (expSr > 8000.0) ? expSr : hostSampleRate;

        if (!namDsp->SupportsArbitrarySampleRate() && std::fabs(modelSampleRate - hostSampleRate) > 1.0) {
            useResampler = true;
            namDsp->Reset(modelSampleRate, maxBlockSize);
            resampler = std::make_unique<dsp::ResamplingContainer<NAM_SAMPLE, 1, 12>>(modelSampleRate);
            resampler->Reset(hostSampleRate, maxBlockSize);
        } else {
            useResampler = false;
            resampler.reset();
            namDsp->Reset(hostSampleRate, maxBlockSize);
        }
    }

public:
    ZdlNamCoreAdapterDSP() {
        inBuf.assign(maxBlockSize, 0.0f);
        outBuf.assign(maxBlockSize, 0.0f);
    }

    bool loadNam(const std::string& utf8Path, double currentSampleRate) {
        if (utf8Path.empty()) return false;
        hostSampleRate = (currentSampleRate > 8000.0) ? currentSampleRate : 48000.0;
        try {
            std::filesystem::path fsPath = std::filesystem::u8path(utf8Path);
            auto loaded = nam::get_dsp(fsPath);
            if (!loaded) return false;
            namDsp = std::move(loaded);
            setupResamplerAndReset();
            resetFilterStates();
            return true;
        } catch (...) {
            namDsp.reset();
            resampler.reset();
            return false;
        }
    }

    void resetFilterStates() {
        gateEnv = 0.0f; gateGain = 1.0f;
        dcIn = 0.0f; dcOut = 0.0f;
        bassLp = 0.0f; midLp1 = 0.0f; midLp2 = 0.0f;
        trebHp = 0.0f; presHp = 0.0f;
    }

    void prepare(double sampleRate) override {
        double sr = (sampleRate > 8000.0) ? sampleRate : 48000.0;
        if (std::fabs(sr - hostSampleRate) > 0.5) {
            hostSampleRate = sr;
            setupResamplerAndReset();
        }
        resetFilterStates();
    }

    void reset() override {
        if (namDsp) setupResamplerAndReset();
        resetFilterStates();
    }

    void setParameter(int index, int32_t value) override {
        float norm = std::max(0.0f, std::min(1.0f, static_cast<float>(value) / 100.0f));
        switch (index) {
            case 0: inGainDb = (norm - 0.5f) * 48.0f; break;
            case 1: gateThresh = (norm <= 0.02f) ? 0.0f : std::pow(norm, 3.0f) * 0.015f; break;
            case 2: bassNorm = norm; break;
            case 3: midNorm = norm; break;
            case 4: trebNorm = norm; break;
            case 5: presNorm = norm; break;
            case 6: outGainDb = (norm - 0.5f) * 48.0f; break;
            case 7: wetMix = norm; break;
            default: break;
        }
    }

    void process(float* left, float* right, int numSamples) override {
        if (!namDsp || numSamples <= 0) return;

        float calOut = 1.0f;
        if (namDsp->HasInputLevel() && namDsp->HasOutputLevel()) {
            double deltaDb = namDsp->GetOutputLevel() - namDsp->GetInputLevel();
            calOut = static_cast<float>(std::pow(10.0, std::max(-18.0, std::min(18.0, deltaDb)) / 20.0));
        }
        const float inLin  = std::pow(10.0f, (inGainDb + 6.0f) / 20.0f);
        const float outLin = std::pow(10.0f, outGainDb / 20.0f) * calOut;

        const float sr = static_cast<float>(hostSampleRate);
        const float bassAlpha  = 1.0f - std::exp(-6.2831853f * 110.0f / sr);
        const float midLoAlpha = 1.0f - std::exp(-6.2831853f * 420.0f / sr);
        const float midHiAlpha = 1.0f - std::exp(-6.2831853f * 1350.0f / sr);
        const float trebAlpha  = 1.0f - std::exp(-6.2831853f * 3200.0f / sr);
        const float presAlpha  = 1.0f - std::exp(-6.2831853f * 5800.0f / sr);
        const float bassG = (bassNorm - 0.5f) * 2.2f;
        const float midG  = (midNorm  - 0.5f) * 2.0f;
        const float trebG = (trebNorm - 0.5f) * 2.2f;
        const float presG = (presNorm - 0.5f) * 2.0f;

        int offset = 0;
        while (offset < numSamples) {
            int chunk = std::min(maxBlockSize, numSamples - offset);

            for (int i = 0; i < chunk; ++i) {
                float mono = 0.5f * (left[offset + i] + right[offset + i]);
                float hp = mono - dcIn;
                dcIn += 0.0015f * hp;
                float envIn = std::fabs(hp);
                gateEnv += ((envIn > gateEnv) ? 0.05f : 0.0006f) * (envIn - gateEnv);
                float targetGate = (gateThresh <= 0.0f || gateEnv >= gateThresh)
                    ? 1.0f : (gateEnv / gateThresh) * (gateEnv / gateThresh);
                gateGain += ((targetGate < gateGain) ? 0.02f : 0.003f) * (targetGate - gateGain);
                inBuf[i] = hp * gateGain * inLin;
            }

            NAM_SAMPLE* inPtrs[1]  = { inBuf.data() };
            NAM_SAMPLE* outPtrs[1] = { outBuf.data() };

            if (useResampler && resampler) {
                resampler->ProcessBlock(inPtrs, outPtrs, chunk, [this](NAM_SAMPLE** in, NAM_SAMPLE** out, int frames) {
                    namDsp->process(in, out, frames);
                });
            } else {
                namDsp->process(inPtrs, outPtrs, chunk);
            }

            for (int i = 0; i < chunk; ++i) {
                float y = outBuf[i];
                if (!std::isfinite(y)) y = 0.0f;
                float yClean = y - dcOut;
                dcOut += 0.0015f * yClean;

                bassLp += bassAlpha * (yClean - bassLp);
                midLp1 += midLoAlpha * (yClean - midLp1);
                midLp2 += midHiAlpha * (yClean - midLp2);
                trebHp += trebAlpha * (yClean - trebHp);
                presHp += presAlpha * (yClean - presHp);

                float eqOut = yClean
                    + bassLp * bassG
                    + (midLp2 - midLp1) * midG
                    + (yClean - trebHp) * trebG
                    + (yClean - presHp) * presG;

                float wet = std::max(-4.0f, std::min(4.0f, eqOut * outLin));
                const float dryMakeup = 4.0f;
                const float dryG = std::cos(wetMix * 1.5707963f) * dryMakeup;
                const float wetG = std::sin(wetMix * 1.5707963f);
                float dryL = left[offset + i];
                float dryR = right[offset + i];
                left[offset + i]  = dryL * dryG + wet * wetG;
                right[offset + i] = dryR * dryG + wet * wetG;
            }
            offset += chunk;
        }
    }
};
