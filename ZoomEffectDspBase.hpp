#pragma once
#include <cctype>
#include <cstdint>
#include <string>

template <typename T>
static inline T clampVal(T v, T lo, T hi) {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

static inline std::string toUpperStr(std::string s) {
    for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

class IZoomEffectDSP {
public:
    virtual ~IZoomEffectDSP() = default;
    virtual void prepare(double sampleRate) = 0;
    virtual void reset() = 0;
    virtual void setParameter(int index, int32_t value) = 0;
    virtual void setTempoBpm(float) {}
    virtual void process(float* left, float* right, int numSamples) = 0;
};

class BypassEffectDSP : public IZoomEffectDSP {
public:
    void prepare(double) override {}
    void reset() override {}
    void setParameter(int, int32_t) override {}
    void process(float*, float*, int) override {}
};
