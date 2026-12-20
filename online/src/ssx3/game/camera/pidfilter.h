// Copied from SSX 3 (the decomp's src/camera/pidfilter.h).
#ifndef CAMERA_PIDFILTER_H
#define CAMERA_PIDFILTER_H

#include "common.h"

namespace ssx::online::ssx3::game {

// The filter that smooths the chase camera's turning (PSP names and layout). Size 0x4C.
class cPIDFilter {
public:
    enum { kHistorySize = 5 };

    cPIDFilter()
    {
        ProportionFactor = getDefaultProportionFactor();
        ErrorHistoryFactor = getDefaultErrorHistoryFactor();
        DerrivativeFactor = getDefaultDerrivativeFactor();
        reset(0.0f);
    }
    void setProportionFactor(float factor) { ProportionFactor = factor; }
    void setErrorHistoryFactor(float factor) { ErrorHistoryFactor = factor; }
    void setDerrivativeFactor(float factor) { DerrivativeFactor = factor; }
    // Inlines whose out-of-line copies retail keeps in camera/race/racealgorithms (#pragma implementation there):
    // the constructor calls them, while cLookAtChaseAlgorithm::snap expands reset.
    static float getDefaultProportionFactor() { return 0.1f; }
    static float getDefaultErrorHistoryFactor() { return 0.1f; }
    static float getDefaultDerrivativeFactor() { return 0.1f; }
    void reset(float value)
    {
        NextFreeIndex = 0;
        for (int i = 0; i < kHistorySize; i++) {
            InputHistory[i] = value;
            ResultHistory[i] = value;
            Difference[i] = 0.0f;
        }
    }

    // PSP methods, inline on the PS2 (cLookAtChaseAlgorithm::setupCamDirection expands update). The helpers come
    // first so that GCC can expand them inside update.
    float getLastInput() const { return InputHistory[(NextFreeIndex + kHistorySize - 1) % kHistorySize]; }
    float getLastResult() const { return ResultHistory[(NextFreeIndex + kHistorySize - 1) % kHistorySize]; }
    float getErrorSum() const
    {
        float sum = 0.0f;
        for (int i = 0; i < kHistorySize; i++) {
            sum += Difference[i];
        }
        return sum;
    }
    void updateHistory(float input, float result)
    {
        InputHistory[NextFreeIndex] = input;
        ResultHistory[NextFreeIndex] = result;
        Difference[NextFreeIndex] = input - result;
        NextFreeIndex = (NextFreeIndex + 1) % kHistorySize;
    }
    float update(float input)
    {
        float error = input - getLastResult();
        float result = getLastResult() + error * ProportionFactor + getErrorSum() * ErrorHistoryFactor +
                       (getLastInput() - input) * DerrivativeFactor;
        updateHistory(input, result);
        return result;
    }

    /* 0x00 */ float InputHistory[kHistorySize];
    /* 0x14 */ float ResultHistory[kHistorySize];
    /* 0x28 */ float Difference[kHistorySize];
    /* 0x3C */ int NextFreeIndex;
    /* 0x40 */ float ProportionFactor;
    /* 0x44 */ float ErrorHistoryFactor;
    /* 0x48 */ float DerrivativeFactor;
};

} // namespace ssx::online::ssx3::game

#endif /* CAMERA_PIDFILTER_H */
