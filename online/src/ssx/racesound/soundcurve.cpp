// Copied from SSX (2000)'s decomp (sound/soundcurve.cpp): changed only to run in SSX Online (// ONLINE:).
#include "soundcurve.h"

namespace ssx::online::ssx1::sound {
// A curve of four points, in rising order of input.
struct tSoundCurve {
    /* 0x0 */ short In[4];
    /* 0x8 */ short Out[4];
};
extern tSoundCurve kSoundCurves[];

// The curve's output for an input, interpolated between its points and held beyond the ends. An input of exactly the last
// point's gives 0, a slip of the original.
int interpolateSoundCurve(int curve, int input)
{
    tSoundCurve* points = &kSoundCurves[curve];
    for (int i = 1; i < 4; i++) {
        if (input >= points->In[i - 1] && input < points->In[i]) {
            int range = points->In[i] - points->In[i - 1];
            int height = points->Out[i] - points->Out[i - 1];
            return points->Out[i - 1] + (input - points->In[i - 1]) * height / range;
        }
    }
    if (input < points->In[0]) {
        return points->Out[0];
    }
    if (input > points->In[3]) {
        return points->Out[3];
    }
    return 0;
}

// The unit's initialised data (retail's values; scripts/check_data.py compares them).
tSoundCurve kSoundCurves[7] = {
    { { 100, 300, 800, 1200 }, { 22, 60, 100, 127 } }, { { 100, 300, 800, 2000 }, { 11, 30, 60, 120 } },
    { { 200, 400, 550, 800 }, { 33, 70, 100, 127 } }, { { 100, 1000, 2000, 4000 }, { 20, 70, 100, 127 } },
    { { 2000, 3000, 4000, 5000 }, { 0, 20, 25, 30 } }, { { 10, 60, 200, 300 }, { 0, 127, 100, 0 } },
    { { 10, 30, 500, 900 }, { 0, 30, 80, 127 } },
};

} // namespace ssx::online::ssx1::sound
