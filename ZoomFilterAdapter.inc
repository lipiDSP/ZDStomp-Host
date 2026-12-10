#include "ZoomFilters.hpp"
#include <vector>
#include <string>
#include <cctype>
#include <algorithm>

class ZdlFilterAdapterDSP : public IZoomEffectDSP {
private:
    int filterType = 0; // 0 = AutoWah/Env, 1 = Cry/Formant, 2 = EQ, 3 = Seq/Random
    ZoomAutoWah autoWah;
    ZoomCry cry;
    ZoomGEQ geq;
    ZoomSeqFilter seqFltr;

    std::vector<ZdlParameter> paramsMeta;

    int awSense = 17;
    float awReso = 0.8f;
    float awLvl = 1.0f;

    float cryRange = 0.88f;
    float cryReso = 0.9f;
    int crySense = 16;
    float cryBal = 0.7f;
    float cryLvl = 1.0f;

    int seqStep = 6;
    int seqPttrn = 6;
    int seqSpeed = 25;
    int seqShape = 10;
    int seqReso = 10;
    float seqLvl = 1.0f;

    int eqBandCount = 0;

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

public:
    explicit ZdlFilterAdapterDSP(const ZdlEffectMetadata& meta) : paramsMeta(meta.parameters) {
        std::string en = toUpper(meta.effectName);

        if (hasAny(en, {"CRY", "SYNTLK", "TALK", "PPD", "PEDAL", "DJF", "COMB"})) {
            filterType = 1;
        } else if (hasAny(en, {"GEQ", "PEQ", "6BAND", "GRAPHIC", "PARA", "EXCIT"})) {
            filterType = 2;
        } else if (hasAny(en, {"SEQ", "RNDM", "RANDOM", "STEP"})) {
            filterType = 3;
        } else {
            filterType = 0;
        }

        // Count EQ band sliders dynamically for 5/6/7-band GEQ or PEQ
        for (const auto& p : paramsMeta) {
            std::string pn = toUpper(p.name);
            if (!pn.empty() && std::isdigit(static_cast<unsigned char>(pn[0]))) {
                eqBandCount++;
            }
        }
        if (eqBandCount == 0) eqBandCount = 6;
    }

    void prepare(double sampleRate) override {
        autoWah.prepare(sampleRate);
        cry.prepare(sampleRate);
        geq.prepare(sampleRate);
        seqFltr.prepare(sampleRate);
    }

    void reset() override {
        autoWah.reset();
        cry.reset();
        geq.reset();
        seqFltr.reset();
    }
    void setParameter(int index, int32_t value) override {
        std::string pName = "";
        int32_t maxV = 100;
        int32_t minV = 0;
        if (index >= 0 && index < static_cast<int>(paramsMeta.size())) {
            pName = toUpper(paramsMeta[index].name);
            maxV = std::max(1, paramsMeta[index].maxVal);
            minV = paramsMeta[index].minVal;
        }
        float norm01 = std::max(0.0f, std::min(1.0f, static_cast<float>(value - minV) / static_cast<float>(maxV - minV)));

        if (filterType == 0) {
            // AutoWah / Z-Tron / Resonance / SlowFilter / M-Filter / A-Filter
            if (hasAny(pName, {"SENS", "TRIG", "ATK", "ATTACK"})) {
                awSense = static_cast<int>(std::round(norm01 * 19.0f));
            } else if (hasAny(pName, {"RESO", "Q", "PEAK"})) {
                awReso = norm01;
            } else if (hasAny(pName, {"LVL", "LEVEL", "VOL", "OUT"})) {
                awLvl = (maxV >= 120) ? (static_cast<float>(value) / 100.0f) : (norm01 * 1.2f);
            } else if (hasAny(pName, {"FREQ", "RANGE", "DEPTH", "CUT", "MAN", "MODE", "TYPE", "DIR", "UP"})) {
                // Map secondary frequency/direction knobs into sense/reso sweet spots
                if (maxV <= 4) {
                    // Direction/Mode switch (e.g. Up/Down/Band): shift sense between Down (2..8) and Up (12..19)
                    bool isUp = (value > 0);
                    int base = awSense % 10;
                    awSense = isUp ? (10 + base) : base;
                } else {
                    awReso = std::max(awReso, 0.35f + norm01 * 0.6f);
                }
            } else {
                // Fallback positional only if name is unrecognized
                if (index == 0) awSense = static_cast<int>(std::round(norm01 * 19.0f));
                else if (index == 1) awReso = norm01;
                else if (index == 2) awLvl = norm01 * 1.2f;
            }
            autoWah.setParams(awSense, awReso, awLvl);

        } else if (filterType == 1) {
            // Cry / Bass Cry / SynthTalk / CombFltr / DJFilter / FilterPedal
            if (hasAny(pName, {"RANGE", "FREQ", "PEDAL", "POS", "CUT", "MAN", "VOX", "FORM"})) {
                cryRange = norm01;
            } else if (hasAny(pName, {"RESO", "Q", "PEAK", "FB", "FEED"})) {
                cryReso = norm01;
            } else if (hasAny(pName, {"SENS", "TRIG", "SPEED", "RATE"})) {
                crySense = static_cast<int>(std::round(norm01 * 19.0f));
            } else if (hasAny(pName, {"BAL", "MIX", "DRY", "WET", "BLEND"})) {
                cryBal = norm01;
            } else if (hasAny(pName, {"LVL", "LEVEL", "VOL", "OUT"})) {
                cryLvl = (maxV >= 120) ? (static_cast<float>(value) / 100.0f) : (norm01 * 1.2f);
            } else {
                if (index == 0) cryRange = norm01;
                else if (index == 1) cryReso = norm01;
                else if (index == 2) crySense = static_cast<int>(std::round(norm01 * 19.0f));
                else if (index == 3) cryBal = norm01;
                else if (index == 4) cryLvl = norm01 * 1.2f;
            }
            cry.setParams(cryRange, cryReso, crySense, cryBal, cryLvl);

        } else if (filterType == 2) {
            // GEQ / Bass GEQ / Stereo GEQ / PEQ / Exciter
            if (hasAny(pName, {"LVL", "LEVEL", "VOL", "OUT"})) {
                geq.setLevel((maxV >= 120) ? (static_cast<float>(value) / 100.0f) : (norm01 * 1.2f));
            } else if (!pName.empty() && std::isdigit(static_cast<unsigned char>(pName[0]))) {
                // Frequency band slider (e.g. 50Hz, 160Hz, 400Hz, 800Hz, 3.2kHz, 6.4kHz, 12kHz)
                int mid = maxV / 2;
                float db = (static_cast<float>(value - mid) / std::max(1, mid)) * 12.0f;
                int mappedBand = std::min(5, (index * 6) / std::max(1, eqBandCount));
                geq.setBandDb(mappedBand, db);
            } else if (hasAny(pName, {"GAIN", "LOW", "MID", "HIGH", "BASS", "TREB", "PRES", "HARM", "EXCIT"})) {
                int mid = maxV / 2;
                float db = (maxV >= 16)
                    ? ((static_cast<float>(value - mid) / std::max(1, mid)) * 12.0f)
                    : (norm01 * 12.0f);
                int mappedBand = index % 6;
                if (hasAny(pName, {"LOW", "BASS"})) mappedBand = 0;
                else if (hasAny(pName, {"MID"})) mappedBand = 2;
                else if (hasAny(pName, {"HIGH", "TREB", "HARM", "EXCIT"})) mappedBand = 4;
                geq.setBandDb(mappedBand, db);
            } else if (index >= 0 && index < 6) {
                int mid = maxV / 2;
                float db = (static_cast<float>(value - mid) / std::max(1, mid)) * 12.0f;
                geq.setBandDb(index, db);
            } else {
                geq.setLevel(norm01 * 1.2f);
            }

        } else if (filterType == 3) {
            // SeqFLTR / RndmFLTR / Step
            if (hasAny(pName, {"STEP"})) {
                seqStep = static_cast<int>(value);
            } else if (hasAny(pName, {"PTTRN", "PAT", "TYPE", "MODE"})) {
                seqPttrn = static_cast<int>(value) % 8;
            } else if (hasAny(pName, {"SPEED", "RATE", "TIME"})) {
                seqSpeed = static_cast<int>(std::round(norm01 * 77.0f));
            } else if (hasAny(pName, {"SHAPE", "SLOPE", "CURVE", "SMOOTH", "DEPTH"})) {
                seqShape = static_cast<int>(std::round(norm01 * 10.0f));
            } else if (hasAny(pName, {"RESO", "Q", "PEAK"})) {
                seqReso = static_cast<int>(std::round(norm01 * 10.0f));
            } else if (hasAny(pName, {"LVL", "LEVEL", "VOL", "OUT"})) {
                seqLvl = (maxV >= 120) ? (static_cast<float>(value) / 100.0f) : (norm01 * 1.2f);
            } else {
                if (index == 0) seqStep = static_cast<int>(value);
                else if (index == 1) seqPttrn = static_cast<int>(value) % 8;
                else if (index == 2) seqSpeed = static_cast<int>(std::round(norm01 * 77.0f));
                else if (index == 3) seqShape = static_cast<int>(std::round(norm01 * 10.0f));
                else if (index == 4) seqReso = static_cast<int>(std::round(norm01 * 10.0f));
                else if (index == 5) seqLvl = norm01 * 1.2f;
            }
            seqFltr.setParams(seqStep, seqPttrn, seqSpeed, seqShape, seqReso, seqLvl);
        }
    }

    void process(float* left, float* right, int frames) override {
        if (filterType == 0) autoWah.process(left, right, frames);
        else if (filterType == 1) cry.process(left, right, frames);
        else if (filterType == 2) geq.process(left, right, frames);
        else if (filterType == 3) seqFltr.process(left, right, frames);
    }
};
