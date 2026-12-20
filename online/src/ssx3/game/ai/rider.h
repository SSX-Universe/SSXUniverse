// What the files copied from SSX 3 ask of a rider and of the course: the members of the game's cRider, cAirPredictor
// and cRiderHandler they use, by the game's names. Riding (../../riding.cpp) fills them in on every step.
#ifndef AI_RIDER_H
#define AI_RIDER_H

#include "common.h"
#include "ai/riderstates.h"
#include "util/surfprop.h"
#include "vector.h"

namespace ssx::online::ssx3::game {

inline float cps2kph(float cps) { return cps * 0.036f; }
inline float kph2cps(float kph) { return kph * (100.0f / 3.6f); }

struct tIntersectInfo {
    t4Vector Inorm;
};

struct cWorldLine {
    cWorldLine(const t4Vector& start, const t4Vector& end, float wanted) : Start(start), End(end), Wanted(wanted) {}
    t4Vector Start, End;
    float Wanted;
};

// The course (cBXNash).
class cGroundTest {
public:
    virtual ~cGroundTest() {}
    // How far along the line it meets the ground, 0 to 1, where that is nearest to Wanted. Less than 0 if it does not.
    virtual float terrainIntersect(const cWorldLine& line, tIntersectInfo& info) const = 0;
};

class cAirPredictor {
public:
    bool isSimDone() const { return SimDone; }
    float getAirTimeLeft() const { return TotalAirTime - CurAirTime; }
    const t4Vector& getLandNormal() const { return GuessLandNormal; }
    const t4Vector& getLandVelocity() const { return GuessLandVelocity; }

    t4Vector GuessLandVelocity = t4Vector::Zero;
    t4Vector GuessLandNormal = t4Vector::Zero;
    t4Vector ApexPos = t4Vector::Zero;
    float ApexTime = 0.0f;
    float TotalAirTime = 0.0f;
    float CurAirTime = 0.0f;
    bool SimDone = false;
};

struct cRiderHandler {
    t4Vector SplineDir = t4Vector::Zero;
    t4Vector SplinePos = t4Vector::Zero;
};

struct cSliderValue {
    float Value = 0.0f;
};

class cRider {
public:
    t4Vector getPosition() const { return Position; }
    t4Vector getRotation() const { return Orientation.Q; }
    t4Vector getHipPosition() const { return HipPosition; }
    t4Vector getVelocity() const { return Velocity; }
    t4Vector getFront() const { return Front; }
    t4Vector getSide() const { return Side; }
    t4Vector getUp() const { return Up; }
    t4Vector getGroundNormal() const { return GroundNormal; }
    cRiderHandler* getRiderHandler() { return &Handler; }
    cAirPredictor* getAirPredictor() { return &Predictor; }
    eMotionState getMotionState() const { return MotionState; }
    float getVerticalJump() { return VerticalJump; }
    bool didPop() { return DidPop; }
    bool isRidingFlexRail() { return RidingFlexRail; }
    bool isOnHalfPipeCourse() { return OnHalfPipeCourse; }
    int getAIIndex() const { return 0; }
    int getViewIndex() const { return 0; }

    tPose Orientation = tPose::Identity;
    t4Vector Position = t4Vector::Origin;
    t4Vector HipPosition = t4Vector::Origin;
    t4Vector Velocity = t4Vector::Zero;
    t4Vector Front = t4Vector::YAxis;
    t4Vector Side = t4Vector::XAxis;
    t4Vector Up = t4Vector::ZAxis;
    t4Vector GroundNormal = t4Vector::ZAxis;
    t4Vector LastGroundNormal = t4Vector::ZAxis;
    t4Vector HalfPipeNormal = t4Vector::XAxis;
    cAirPredictor Predictor;
    cRiderHandler Handler;
    cSliderValue Lean;
    cSliderValue Crouch;
    float BoostWarp = 0.0f;
    float VerticalJump = 0.0f;
    eMotionState MotionState = MS_Ground;
    eSurfaceType SurfaceType = eST_Default;
    bool DidPop = false;
    bool RidingFlexRail = false;
    bool OnHalfPipeCourse = false;
    int Tick = 0;      // AITick()
    int NumRiders = 1; // in the race
    cGroundTest* World = 0;
};

} // namespace ssx::online::ssx3::game

#endif // AI_RIDER_H
