#pragma once
#include <cmath>
#include <algorithm>

class ZoomUniversalDriveAmpDSP {
public:
    enum CircuitType {
        TYPE_TS_OD = 0, TYPE_KLON_BOOST, TYPE_DISTORTION, TYPE_METAL, TYPE_FUZZ,
        TYPE_AMP_FENDER, TYPE_AMP_VOX, TYPE_AMP_MARSHALL, TYPE_AMP_ENGL,
        TYPE_AMP_RECTO, TYPE_AMP_HIGAIN, TYPE_AMP_BASS, TYPE_CABINET
    };

private:
    double sampleRate = 44100.0;
    CircuitType type = TYPE_TS_OD;
    bool isOctaveFuzz = false, isRatFilter = false, isWaveFold = false, isBassModel = false, isAlienRazor = false, isKrampus = false, builtInCab = false;
    int voiceProfile = 0; // 0=default, 1=7thHeaven, 2=Boogie, 3=RedLoom, 4=Pollex, 5=Velvet, 6=Muddy, 7=DZ_Herbert, 8=Krampus

    float gainNorm = 0.55f, toneNorm = 0.55f, bassNorm = 0.50f, midNorm = 0.50f;
    float presNorm = 0.50f, tubeNorm = 0.40f, blendNorm = 0.0f, lvlNorm = 0.80f;

    float dcInL = 0.0f, dcInR = 0.0f, dcOutL = 0.0f, dcOutR = 0.0f;
    float preHpL = 0.0f, preHpR = 0.0f, midLpL = 0.0f, midLpR = 0.0f, interHpL = 0.0f, interHpR = 0.0f;
    float charLoL = 0.0f, charLoR = 0.0f, charHiL = 0.0f, charHiR = 0.0f;
    float toneLpL = 0.0f, toneLpR = 0.0f, toneLp2L = 0.0f, toneLp2R = 0.0f;
    float bassLpL = 0.0f, bassLpR = 0.0f, presHpL = 0.0f, presHpR = 0.0f;
    float cabLp1L = 0.0f, cabLp1R = 0.0f, cabLp2L = 0.0f, cabLp2R = 0.0f;
    float cabResL = 0.0f, cabResR = 0.0f, cabNotchL = 0.0f, cabNotchR = 0.0f, envSag = 0.0f;

    static inline float softClip(float x) {
        if (x > 3.0f) return 1.0f;
        if (x < -3.0f) return -1.0f;
        float x2 = x * x;
        return x * (27.0f + x2) / (27.0f + 9.0f * x2);
    }
    static inline float hardClip(float x, float thresh) {
        if (x > thresh) return thresh + 0.12f * std::tanh((x - thresh) * 4.0f);
        if (x < -thresh) return -thresh + 0.12f * std::tanh((x + thresh) * 4.0f);
        return x;
    }
    static inline float asymClip(float x) {
        return (x >= 0.0f) ? softClip(x * 1.15f) : 0.78f * softClip(x * 0.85f);
    }
    static inline float tubeStage(float x, float bias) {
        return softClip(x + bias) - softClip(bias);
    }
    static inline float coldClipper(float x) {
        return softClip((x - 0.36f) * 1.45f) + 0.345f;
    }

public:
    void configure(CircuitType t, bool octFuzz, bool ratFilt, bool wFold, bool bassMod, bool alien = false, bool kramp = false, int profile = 0) {
        type = t; isOctaveFuzz = octFuzz; isRatFilter = ratFilt; isWaveFold = wFold;
        isBassModel = bassMod || (t == TYPE_AMP_BASS); isAlienRazor = alien; isKrampus = kramp;
        voiceProfile = (kramp && profile == 0) ? 8 : profile;
        blendNorm = (t == TYPE_KLON_BOOST) ? 0.35f : (isBassModel ? 0.20f : 0.0f);
    }
    void setBuiltInCab(bool enabled) { builtInCab = enabled; }
    void prepare(double sr) { sampleRate = (sr > 1000.0) ? sr : 44100.0; reset(); }
    void reset() {
        dcInL = dcInR = dcOutL = dcOutR = preHpL = preHpR = midLpL = midLpR = interHpL = interHpR = 0.0f;
        charLoL = charLoR = charHiL = charHiR = 0.0f;
        toneLpL = toneLpR = toneLp2L = toneLp2R = bassLpL = bassLpR = presHpL = presHpR = 0.0f;
        cabLp1L = cabLp1R = cabLp2L = cabLp2R = cabResL = cabResR = cabNotchL = cabNotchR = envSag = 0.0f;
    }
    void setParams(float gain, float tone, float bass, float mid, float pres, float tube, float blend, float lvl, bool hasExplicitBlend) {
        gainNorm = std::max(0.0f, std::min(1.0f, gain)); toneNorm = std::max(0.0f, std::min(1.0f, tone));
        bassNorm = std::max(0.0f, std::min(1.0f, bass)); midNorm = std::max(0.0f, std::min(1.0f, mid));
        presNorm = std::max(0.0f, std::min(1.0f, pres)); tubeNorm = std::max(0.0f, std::min(1.0f, tube));
        if (hasExplicitBlend) blendNorm = std::max(0.0f, std::min(1.0f, blend));
        lvlNorm = std::max(0.0f, std::min(2.0f, lvl));
    }
    void process(float* left, float* right, int frames) {
        float sr = static_cast<float>(sampleRate);
        float preHz = 85.0f;
        if (type == TYPE_TS_OD) preHz = 180.0f;
        else if (type == TYPE_KLON_BOOST) preHz = 110.0f;
        else if (type == TYPE_METAL) preHz = 145.0f;
        else if (voiceProfile == 8 || isKrampus) preHz = 160.0f; // Krampus: feszes, száraz mélyvágás
        else if (voiceProfile == 7) preHz = 95.0f;               // DZ Herbert: mély, testes alap
        else if (type == TYPE_AMP_ENGL) preHz = 115.0f;
        else if (type == TYPE_AMP_RECTO) preHz = (voiceProfile == 4) ? 105.0f : 72.0f;
        else if (type == TYPE_AMP_HIGAIN) {
            if (voiceProfile == 1) preHz = 185.0f;      // 7th Heaven: ultra-feszes djent
            else if (voiceProfile == 2) preHz = 90.0f;  // Boogie: vastag, meleg
            else if (voiceProfile == 3) preHz = 145.0f; // Red Loom: feszes harapás
            else if (voiceProfile == 5) preHz = 105.0f; // Velvet: krémes
            else if (voiceProfile == 6) preHz = 50.0f;  // Muddy: doom mélyek
            else preHz = 115.0f;
        }
        else if (type == TYPE_AMP_MARSHALL) preHz = 105.0f;
        else if (type == TYPE_AMP_VOX) preHz = 115.0f;
        else if (type == TYPE_AMP_FENDER) preHz = 75.0f;
        else if (isBassModel) preHz = 35.0f;

        float preHpAlpha = 1.0f - std::exp(-6.2831853f * preHz / sr);
        float midHz = (type == TYPE_TS_OD || type == TYPE_KLON_BOOST) ? 720.0f :
                      (voiceProfile == 8 || isKrampus) ? 1150.0f :
                      (voiceProfile == 7) ? 520.0f :
                      (type == TYPE_AMP_ENGL) ? 560.0f :
                      (type == TYPE_AMP_VOX) ? 1050.0f :
                      (type == TYPE_AMP_FENDER) ? 450.0f :
                      (type == TYPE_AMP_RECTO) ? 620.0f :
                      (type == TYPE_AMP_HIGAIN) ? (voiceProfile == 1 ? 1350.0f : (voiceProfile == 2 ? 780.0f : (voiceProfile == 3 ? 950.0f : (voiceProfile == 6 ? 430.0f : 680.0f)))) : 820.0f;
        float midLpAlpha = 1.0f - std::exp(-6.2831853f * midHz / sr);

        // Karakter-formáló sávszűrő határfrekvenciák (charLo -> charHi közötti sáv)
        float cLoHz = 350.0f, cHiHz = 900.0f, charBandGain = 0.0f, subPunchGain = 0.0f;
        if (voiceProfile == 7) { cLoHz = 360.0f; cHiHz = 760.0f; charBandGain = -0.68f; subPunchGain = 0.45f; }      // DZ Herbert: mélyközép scoop + szub ütés
        else if (voiceProfile == 8) { cLoHz = 850.0f; cHiHz = 1650.0f; charBandGain = 0.72f; subPunchGain = -0.25f; } // Krampus: agresszív fűrész-közép
        else if (voiceProfile == 1) { cLoHz = 1100.0f; cHiHz = 2200.0f; charBandGain = 0.62f; subPunchGain = -0.20f; } // 7th Heaven: pengető-attack
        else if (voiceProfile == 2) { cLoHz = 580.0f; cHiHz = 1050.0f; charBandGain = 0.58f; subPunchGain = 0.15f; }  // Boogie: éneklő vocal mid
        else if (voiceProfile == 3) { cLoHz = 750.0f; cHiHz = 1400.0f; charBandGain = 0.45f; subPunchGain = 0.05f; }  // Red Loom: harapós brit-modern
        else if (voiceProfile == 4) { cLoHz = 320.0f; cHiHz = 680.0f; charBandGain = -0.55f; subPunchGain = 0.38f; }  // Pollex: mély scoop
        else if (voiceProfile == 5) { cLoHz = 480.0f; cHiHz = 920.0f; charBandGain = 0.35f; subPunchGain = 0.10f; }   // Velvet: meleg szóló
        else if (voiceProfile == 6) { cLoHz = 240.0f; cHiHz = 520.0f; charBandGain = 0.48f; subPunchGain = 0.52f; }   // Muddy: vastag doom
        else if (type == TYPE_AMP_RECTO) { cLoHz = 420.0f; cHiHz = 880.0f; charBandGain = -0.52f; subPunchGain = 0.32f; } // Recto: klasszikus V-scoop

        float charLoAlpha = 1.0f - std::exp(-6.2831853f * cLoHz / sr);
        float charHiAlpha = 1.0f - std::exp(-6.2831853f * cHiHz / sr);
        float interHz = (voiceProfile == 8 || isKrampus) ? 280.0f :
                        (voiceProfile == 7) ? 160.0f :
                        (type == TYPE_AMP_ENGL) ? 190.0f :
                        (type == TYPE_AMP_HIGAIN) ? (voiceProfile == 1 ? 340.0f : (voiceProfile == 6 ? 110.0f : 230.0f)) :
                        (type == TYPE_AMP_MARSHALL) ? 175.0f : 140.0f;
        float interHpAlpha = 1.0f - std::exp(-6.2831853f * interHz / sr);

        float minToneHz = (type == TYPE_FUZZ) ? 650.0f : (voiceProfile == 5 ? 620.0f : 850.0f);
        float maxToneHz = isRatFilter ? 6800.0f : (voiceProfile == 5 ? 4400.0f : (voiceProfile == 8 ? 8200.0f : ((type == TYPE_AMP_FENDER || type == TYPE_AMP_VOX) ? 8800.0f : 7400.0f)));
        float toneHz = minToneHz + std::pow(toneNorm, 1.4f) * (maxToneHz - minToneHz);
        float toneLpAlpha = 1.0f - std::exp(-6.2831853f * toneHz / sr);

        float bassHz = isBassModel ? 110.0f : ((voiceProfile == 7) ? 92.0f : 145.0f);
        float bassLpAlpha = 1.0f - std::exp(-6.2831853f * bassHz / sr);
        float presHpAlpha = 1.0f - std::exp(-6.2831853f * 3200.0f / sr);

        float cabCutHz = isBassModel ? 3100.0f : ((type == TYPE_CABINET) ? (3400.0f + toneNorm * 2200.0f) : 4500.0f);
        float cabLpAlpha = 1.0f - std::exp(-6.2831853f * cabCutHz / sr);
        float cabResAlpha = 1.0f - std::exp(-6.2831853f * (isBassModel ? 85.0f : 115.0f) / sr);
        float cabNotchAlpha = 1.0f - std::exp(-6.2831853f * 2350.0f / sr);

        float preDrive = 1.0f;
        if (type == TYPE_KLON_BOOST)        preDrive = 1.5f + std::pow(gainNorm, 1.3f) * 18.0f;
        else if (type == TYPE_TS_OD)        preDrive = 2.8f + std::pow(gainNorm, 1.35f) * 32.0f;
        else if (type == TYPE_DISTORTION)   preDrive = 4.5f + std::pow(gainNorm, 1.25f) * 65.0f;
        else if (type == TYPE_METAL)        preDrive = 8.0f + std::pow(gainNorm, 1.15f) * 145.0f;
        else if (type == TYPE_FUZZ)         preDrive = 10.0f + std::pow(gainNorm, 1.10f) * 190.0f;
        else if (type == TYPE_AMP_FENDER)   preDrive = 1.35f + std::pow(gainNorm, 1.50f) * 20.0f;
        else if (type == TYPE_AMP_VOX)      preDrive = 1.9f + std::pow(gainNorm, 1.40f) * 34.0f;
        else if (type == TYPE_AMP_MARSHALL) preDrive = 3.6f + std::pow(gainNorm, 1.25f) * 72.0f;
        else if (type == TYPE_AMP_ENGL)     preDrive = (voiceProfile == 8 || isKrampus) ? (2.4f + std::pow(gainNorm, 1.25f) * 230.0f) : (1.9f + std::pow(gainNorm, 1.25f) * 175.0f);
        else if (type == TYPE_AMP_RECTO)    preDrive = 1.7f + std::pow(gainNorm, 1.25f) * 155.0f;
        else if (type == TYPE_AMP_HIGAIN)   preDrive = 1.8f + std::pow(gainNorm, 1.25f) * 170.0f;
        else if (type == TYPE_AMP_BASS)     preDrive = 1.6f + std::pow(gainNorm, 1.45f) * 28.0f;
        else if (type == TYPE_CABINET)      preDrive = 1.05f;

        bool isAmpModel = (type >= TYPE_AMP_FENDER && type <= TYPE_AMP_BASS);
        bool applyCab = (type == TYPE_CABINET) || (isAmpModel && builtInCab);
        for (int i = 0; i < frames; ++i) {
            float inL = left[i], inR = right[i];
            float hpInL = inL - dcInL; dcInL += 0.002f * hpInL;
            float hpInR = inR - dcInR; dcInR += 0.002f * hpInR;
            float dryL = hpInL, dryR = hpInR;

            preHpL += preHpAlpha * (hpInL - preHpL);
            preHpR += preHpAlpha * (hpInR - preHpR);
            float xL = hpInL - preHpL, xR = hpInR - preHpR;

            if (isOctaveFuzz) {
                xL = std::fabs(xL) * 1.45f - preHpL * 0.35f;
                xR = std::fabs(xR) * 1.45f - preHpR * 0.35f;
            }

            midLpL += midLpAlpha * (xL - midLpL);
            midLpR += midLpAlpha * (xR - midLpR);
            float yL = xL, yR = xR;
            if (type == TYPE_CABINET) {
                yL = softClip(xL * 1.05f); yR = softClip(xR * 1.05f);
            } else if (type == TYPE_TS_OD || type == TYPE_KLON_BOOST) {
                float boostMid = (type == TYPE_TS_OD) ? 1.45f : 1.15f;
                yL = asymClip((xL + midLpL * boostMid) * preDrive);
                yR = asymClip((xR + midLpR * boostMid) * preDrive);
            } else if (type == TYPE_DISTORTION) {
                yL = hardClip(xL * preDrive, 0.58f);
                yR = hardClip(xR * preDrive, 0.58f);
            } else if (type == TYPE_METAL) {
                float stg1L = hardClip((xL - midLpL * 0.45f) * preDrive * 0.65f, 0.65f);
                float stg1R = hardClip((xR - midLpR * 0.45f) * preDrive * 0.65f, 0.65f);
                yL = softClip(stg1L * 2.4f); yR = softClip(stg1R * 2.4f);
            } else if (type == TYPE_FUZZ) {
                if (isWaveFold) {
                    yL = std::sin(softClip(xL * preDrive * 0.5f) * 3.1415926f);
                    yR = std::sin(softClip(xR * preDrive * 0.5f) * 3.1415926f);
                } else {
                    yL = softClip(hardClip(xL * preDrive * 0.6f, 0.50f) * 3.2f);
                    yR = softClip(hardClip(xR * preDrive * 0.6f, 0.50f) * 3.2f);
                }
            } else if (type == TYPE_AMP_FENDER) {
                yL = softClip((tubeStage(xL * (preDrive * 0.65f), 0.10f) - midLpL * 0.28f) * 1.45f);
                yR = softClip((tubeStage(xR * (preDrive * 0.65f), 0.10f) - midLpR * 0.28f) * 1.45f);
            } else if (type == TYPE_AMP_VOX) {
                yL = asymClip(tubeStage((xL + midLpL * 0.42f) * (preDrive * 0.62f), 0.24f) * 1.65f) + (xL - midLpL) * 0.35f;
                yR = asymClip(tubeStage((xR + midLpR * 0.42f) * (preDrive * 0.62f), 0.24f) * 1.65f) + (xR - midLpR) * 0.35f;
            } else if (type == TYPE_AMP_MARSHALL) {
                float brightL = (xL - midLpL) * (0.45f * (1.0f - gainNorm * 0.65f));
                float brightR = (xR - midLpR) * (0.45f * (1.0f - gainNorm * 0.65f));
                float s1L = tubeStage((xL + brightL + midLpL * 0.42f) * (preDrive * 0.55f), 0.14f);
                float s1R = tubeStage((xR + brightR + midLpR * 0.42f) * (preDrive * 0.55f), 0.14f);
                interHpL += interHpAlpha * (s1L - interHpL); interHpR += interHpAlpha * (s1R - interHpR);
                yL = softClip(asymClip((s1L - interHpL * 0.55f) * 2.25f) * 1.42f);
                yR = softClip(asymClip((s1R - interHpR * 0.55f) * 2.25f) * 1.42f);
            } else if (type == TYPE_AMP_ENGL) {
                if (voiceProfile == 8 || isKrampus) {
                    // Krampus: száraz, agresszív fűrész-karakter (hardClip + coldClipper)
                    float s1L = hardClip((xL + (xL - midLpL) * 0.55f) * (preDrive * 0.68f), 0.62f);
                    float s1R = hardClip((xR + (xR - midLpR) * 0.55f) * (preDrive * 0.68f), 0.62f);
                    interHpL += interHpAlpha * (s1L - interHpL); interHpR += interHpAlpha * (s1R - interHpR);
                    float s2L = coldClipper((s1L - interHpL * 0.78f) * 3.6f);
                    float s2R = coldClipper((s1R - interHpR * 0.78f) * 3.6f);
                    yL = softClip(s2L * 2.45f);
                    yR = softClip(s2R * 2.45f);
                } else {
                    // DZ Herbert: sűrű, hi-fi csöves kaszkád (tubeStage -> coldClipper -> asymClip)
                    float s1L = tubeStage((xL + midLpL * 0.35f) * (preDrive * 0.56f), 0.18f);
                    float s1R = tubeStage((xR + midLpR * 0.35f) * (preDrive * 0.56f), 0.18f);
                    interHpL += interHpAlpha * (s1L - interHpL); interHpR += interHpAlpha * (s1R - interHpR);
                    float s2L = coldClipper((s1L - interHpL * 0.85f) * 3.05f);
                    float s2R = coldClipper((s1R - interHpR * 0.85f) * 3.05f);
                    yL = softClip(asymClip(s2L * 2.35f) * 1.52f);
                    yR = softClip(asymClip(s2R * 2.35f) * 1.52f);
                }
            } else if (type == TYPE_AMP_RECTO) {
                float s1L = tubeStage(xL * (preDrive * 0.52f), 0.26f);
                float s1R = tubeStage(xR * (preDrive * 0.52f), 0.26f);
                interHpL += interHpAlpha * (s1L - interHpL); interHpR += interHpAlpha * (s1R - interHpR);
                float scoop = (voiceProfile == 4) ? 0.35f : 0.62f;
                yL = softClip(asymClip((s1L - interHpL * 0.62f) * 2.95f) * 1.70f) - midLpL * scoop;
                yR = softClip(asymClip((s1R - interHpR * 0.62f) * 2.95f) * 1.70f) - midLpR * scoop;
            } else if (type == TYPE_AMP_HIGAIN) {
                float midPre = (voiceProfile == 2) ? 0.58f : ((voiceProfile == 6) ? 0.35f : 0.15f);
                float s1L = tubeStage((xL + midLpL * midPre) * (preDrive * 0.48f), (voiceProfile == 5) ? 0.12f : 0.20f);
                float s1R = tubeStage((xR + midLpR * midPre) * (preDrive * 0.48f), (voiceProfile == 5) ? 0.12f : 0.20f);
                interHpL += interHpAlpha * (s1L - interHpL); interHpR += interHpAlpha * (s1R - interHpR);
                float s2L = (voiceProfile == 6) ? hardClip((s1L - interHpL * 0.45f) * 2.4f, 0.55f) : coldClipper((s1L - interHpL * 0.72f) * 2.75f);
                float s2R = (voiceProfile == 6) ? hardClip((s1R - interHpR * 0.45f) * 2.4f, 0.55f) : coldClipper((s1R - interHpR * 0.72f) * 2.75f);
                yL = softClip(asymClip(s2L * 2.40f) * 1.50f);
                yR = softClip(asymClip(s2R * 2.40f) * 1.50f);
            } else {
                yL = softClip(tubeStage(xL * (preDrive * 0.90f), 0.15f) * 1.95f);
                yR = softClip(tubeStage(xR * (preDrive * 0.90f), 0.15f) * 1.95f);
            }

            // Egyedi modell-karakter sávszűrő (scoop vagy mid-hump)
            if (std::fabs(charBandGain) > 0.01f) {
                charLoL += charLoAlpha * (yL - charLoL); charLoR += charLoAlpha * (yR - charLoR);
                charHiL += charHiAlpha * (yL - charHiL); charHiR += charHiAlpha * (yR - charHiR);
                yL += (charHiL - charLoL) * charBandGain;
                yR += (charHiR - charLoR) * charBandGain;
            }
            toneLpL += toneLpAlpha * (yL - toneLpL); toneLpR += toneLpAlpha * (yR - toneLpR);
            float wetL = toneLpL, wetR = toneLpR;
            if (isRatFilter) {
                toneLp2L += toneLpAlpha * (wetL - toneLp2L); toneLp2R += toneLpAlpha * (wetR - toneLp2R);
                wetL = toneLp2L; wetR = toneLp2R;
            }

            bassLpL += bassLpAlpha * (wetL - bassLpL); bassLpR += bassLpAlpha * (wetR - bassLpR);
            presHpL += presHpAlpha * (wetL - presHpL); presHpR += presHpAlpha * (wetR - presHpR);

            float bassGain = (bassNorm - 0.5f) * (isAmpModel ? 2.1f : 1.4f) + subPunchGain;
            float midGain  = (midNorm  - 0.5f) * (isAmpModel ? 1.8f : 1.2f);
            float presGain = (presNorm - 0.5f) * (isAmpModel ? 2.1f : 1.3f);
            wetL += bassLpL * bassGain + midLpL * midGain + (wetL - presHpL) * presGain;
            wetR += bassLpR * bassGain + midLpR * midGain + (wetR - presHpR) * presGain;

            if (isAmpModel && tubeNorm > 0.01f) {
                float pwrL = wetL * (1.0f + tubeNorm * 0.95f), pwrR = wetR * (1.0f + tubeNorm * 0.95f);
                float sigMag = 0.5f * (std::fabs(pwrL) + std::fabs(pwrR));
                envSag += ((sigMag > envSag) ? 0.025f : 0.0008f) * (sigMag - envSag);
                float sagScale = 1.0f / (1.0f + envSag * tubeNorm * 0.55f);
                wetL = softClip(pwrL * sagScale); wetR = softClip(pwrR * sagScale);
            }

            float finalL = wetL * (1.0f - blendNorm * 0.5f) + dryL * blendNorm;
            float finalR = wetR * (1.0f - blendNorm * 0.5f) + dryR * blendNorm;

            if (applyCab) {
                cabResL += cabResAlpha * (finalL - cabResL); cabResR += cabResAlpha * (finalR - cabResR);
                cabNotchL += cabNotchAlpha * (finalL - cabNotchL); cabNotchR += cabNotchAlpha * (finalR - cabNotchR);
                float cL = finalL + cabResL * 0.42f - (cabNotchL - cabResL) * 0.28f;
                float cR = finalR + cabResR * 0.42f - (cabNotchR - cabResR) * 0.28f;
                cabLp1L += cabLpAlpha * (cL - cabLp1L); cabLp1R += cabLpAlpha * (cR - cabLp1R);
                cabLp2L += cabLpAlpha * (cabLp1L - cabLp2L); cabLp2R += cabLpAlpha * (cabLp1R - cabLp2R);
                finalL = cabLp2L * 1.15f; finalR = cabLp2R * 1.15f;
            }

            float outL = finalL - dcOutL; dcOutL += 0.002f * outL;
            float outR = finalR - dcOutR; dcOutR += 0.002f * outR;
            left[i]  = outL * (lvlNorm * 1.35f);
            right[i] = outR * (lvlNorm * 1.35f);
        }
    }
};
