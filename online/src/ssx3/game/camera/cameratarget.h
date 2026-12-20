// Copied from SSX 3 (the decomp's src/camera/cameratarget.h).
#ifndef CAMERA_CAMERATARGET_H
#define CAMERA_CAMERATARGET_H

#include "common.h"
#include "vector.h"
#include "util/surfprop.h"

namespace ssx::online::ssx3::game {

class cRider;

// What a camera follows. Names and virtual order from the PSP build.
class cCameraTarget {
public:
    virtual t4Vector getPosition() const = 0;
    virtual t4Vector getRotation() const = 0;
    virtual t4Vector getVelocity() const = 0;
    virtual t4Vector getFront() const = 0; // slot 4
    virtual t4Vector getSide() const = 0;
    virtual t4Vector getUp() const = 0;
    virtual float getLean() const = 0;
    virtual t4Vector getNormal() const = 0;
    virtual t4Vector getLastGroundNormal() const = 0;
    virtual const t4Vector& getHandplantSplineTangent() const = 0; // slot 10
    virtual const t4Vector& getHandplantTarget() const = 0;
    virtual float getTotalAirTime() const = 0; // slot 12
    virtual float getRemainingAirTime() const = 0;
    virtual const t4Vector& getApexPos() const = 0;
    virtual float getApexTime() const = 0;
    virtual const t4Vector& getHalfPipeNormal() const = 0; // slot 16
    virtual float getBoostWarp() const = 0; // slot 17
    virtual float getCrouch() const = 0;
    virtual bool isAirPredictorDone() const = 0;
    virtual eSurfaceType getSurfaceType() const = 0; // slot 20
    virtual float getVerticalJump() const = 0;
    virtual bool didPop() const = 0;
    virtual float getLandingAngle() const = 0;
    virtual bool isRidingFlexRail() const = 0; // slot 24
    virtual const t4Vector& getLandingNormal() const = 0;
    virtual const t4Vector& getLandingVelocity() const = 0;
    // vtable pointer at 0x0
};

// What a rider camera follows: answers each query from its rider. The overrides are defined in camera.cpp,
// whose data holds the vtable.
class cRiderCameraTarget : public cCameraTarget {
public:
    void setRider(cRider* rider) { Rider = rider; }
    cRider* getRider() { return Rider; }
    t4Vector getPosition() const;
    t4Vector getRotation() const;
    t4Vector getVelocity() const;
    t4Vector getFront() const;
    t4Vector getSide() const;
    t4Vector getUp() const;
    float getLean() const;
    t4Vector getNormal() const;
    t4Vector getLastGroundNormal() const;
    const t4Vector& getHandplantSplineTangent() const;
    const t4Vector& getHandplantTarget() const;
    float getTotalAirTime() const;
    float getRemainingAirTime() const;
    float getApexTime() const;
    const t4Vector& getApexPos() const;
    const t4Vector& getHalfPipeNormal() const;
    float getBoostWarp() const;
    float getCrouch() const;
    bool isAirPredictorDone() const;
    eSurfaceType getSurfaceType() const;
    float getVerticalJump() const;
    bool didPop() const;
    float getLandingAngle() const;
    bool isRidingFlexRail() const;
    const t4Vector& getLandingNormal() const;
    const t4Vector& getLandingVelocity() const;

    /* 0x04 */ cRider* Rider;
};

} // namespace ssx::online::ssx3::game

#endif /* CAMERA_CAMERATARGET_H */
