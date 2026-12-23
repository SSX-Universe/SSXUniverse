// Copied from SSX 3 (the decomp's src/camera/race/fromfrontchasealgo.h).
#ifndef CAMERA_RACE_FROMFRONTCHASEALGO_H
#define CAMERA_RACE_FROMFRONTCHASEALGO_H

#include "common.h"

#include "camera/cameraalgorithms.h"

namespace ssx::online::ssx3::game {

class cDEFAULT_2ChaseAlgorithm : public cLookAtChaseAlgorithm {
public:
    cDEFAULT_2ChaseAlgorithm();
    virtual void snap(int viewIndex);
    virtual void update();
    virtual void getRaceCamFinalPhaseData(cRaceCamFinalPhaseData* data_outArg);
    virtual ~cDEFAULT_2ChaseAlgorithm();
    virtual float getRestDrop();
};

// The default chase camera number 3 (from the front).
class cDEFAULT_3ChaseAlgorithm : public cLookAtChaseAlgorithm {
public:
    cDEFAULT_3ChaseAlgorithm();
    virtual ~cDEFAULT_3ChaseAlgorithm();
    virtual void snap(int viewIndex);
    virtual void update();
    virtual float getRestDrop();
    virtual void getRaceCamFinalPhaseData(cRaceCamFinalPhaseData* data);
};

class cDEFAULT_4ChaseAlgorithm : public cLookAtChaseAlgorithm {
public:
    cDEFAULT_4ChaseAlgorithm();
    virtual void snap(int viewIndex);
    virtual void update();
    virtual void getRaceCamFinalPhaseData(cRaceCamFinalPhaseData* data_outArg);
    virtual ~cDEFAULT_4ChaseAlgorithm();
    virtual float getRestDrop();
};

} // namespace ssx::online::ssx3::game

#endif /* CAMERA_RACE_FROMFRONTCHASEALGO_H */
