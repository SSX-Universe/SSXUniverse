// Copied from SSX Tricky's decomp (camera/camera.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE_CAMERA_CAMERA_H
#define RIDE_CAMERA_CAMERA_H

#include "riding.h"
#include "math/vector.h"
#include "camera/offlineobject.h"

namespace ssx::online::tricky::ride {
class cBoarder;
struct tCamDirectorCue;

// What the camera files hold: a camera says where the view stands and what it looks at, a path goes through several cameras,
// and a scene places riders. Order matters for the match.

// How a shot smooths its position: anything over 0 does (descriptive names).
enum tCamShotKind {
    CAM_SHOT_KIND_NONE = -1
};
// Whether parts of a shot are set (descriptive names).
enum tCamShotValue {
    CAMSHOT_UNSET,
    CAMSHOT_SET
};
// What a camera follows or looks at when it isn't one of the rider's bones (descriptive names). The two parts of a camera
// count differently.
enum tCamFollowPoint {
    kCamFollow_Board = -1,
    kCamFollow_Root = -2, // the model's root
};
enum tCamLookPoint {
    kCamLook_Root = -1,
    kCamLook_AboveBoard = -2,
};
// Where and how a camera looks (descriptive name).
struct tCamShot {
    /* 0x00 */ t3Vector Position; // where the camera is
    /* 0x0C */ float Yaw; // the camera's turn about the vertical axis, in radians
    /* 0x10 */ float Pitch; // how far the camera looks up or down, in radians
    /* 0x14 */ float Roll; // the camera's turn about its own direction, in radians
    /* 0x18 */ float FieldOfView; // in radians
    /* 0x1C */ float NearPlane; // the distance of the near plane, at least 1
    /* 0x20 */ float LastPicture; // how much of the last picture stays on the screen, 0 to 1
    /* 0x24 */ t3Vector TargetDirection;
    /* 0x30 */ tCamShotValue HasTargetDirection;
    /* 0x34 */ tCamShotValue Unknown34; // nothing reads it
    /* 0x38 */ tCamShotValue HasPositionSmoothing; // whether the next one is set
    /* 0x3C */ tCamShotKind PositionSmoothing; // over 0, the position follows more slowly
    /* 0x40 */ tCamShotValue Unknown40; // whether 0x44 is set; nothing reads the two
    /* 0x44 */ float Unknown44; // the camera's 0x24
    /* 0x48 */ float TurnFrames; // how many frames a turn takes, at least 1
    /* 0x4C */ float PlaceYaw; // the turn of the camera's place about its target
    /* 0x50 */ float PlacePitch; // and how far it is tipped
    /* 0x54 */ tCamShotValue Restart; // whether the view jumps here instead of moving

    tCamShot()
    {
        Yaw = 0.0f;
        Pitch = 0.0f;
        Roll = 0.0f;
        FieldOfView = 1.6f;
        NearPlane = 100.0f;
        LastPicture = 0.0f;
        HasTargetDirection = CAMSHOT_UNSET;
        Restart = CAMSHOT_UNSET;
        Position = t3Vector(0.0f, 0.0f, 0.0f);
    }
};
// The models that a place can be relative to (our names).
enum tCamStageArea {
    kCamStageArea_None = 0,
    kCamStageArea_Start = 1,
    kCamStageArea_Finish = 2,
};

// Descriptive name: what a camera can follow, a rider and a position.
struct tCamTarget {
    tCamTarget() : Boarder(0), Direction(0.0f, 0.0f, 0.0f) {}

    // Descriptive name: takes the rider's position and heading.
    void updatePosition();
    // Descriptive name: follows the rider: position, heading and the direction they go in, smoothed.
    void update(int restart);

    /* 0x00 */ cBoarder* Boarder;
    /* 0x04 */ float Heading; // the way the rider faces in the ground plane
    /* 0x08 */ t3Vector Direction; // of length 1, or 0
    /* 0x14 */ t3Vector Position;
};
// What a camera looks at (our names).
struct tCamLookValues {
    /* 0x00 */ int LooksAtTarget; // if not, the three angles below are the camera's own
    /* 0x04 */ int Target; // descriptive name: an index into the targets
    /* 0x08 */ t3vect Offset; // added to the point it looks at
    /* 0x14 */ float Yaw; // added to the shot's three angles
    /* 0x18 */ float Pitch;
    /* 0x1C */ float Roll;
    /* 0x20 */ float FieldOfView;
    /* 0x24 */ float TurnFrames;
    /* 0x28 */ float LeanDivisor; // divides the angle the camera leans by
    /* 0x2C */ int LeansWithRider;
    /* 0x30 */ int LooksAtBone;
    /* 0x34 */ int Bone; // descriptive name: the rider's bone it looks at, or a tCamLookPoint
    /* 0x38 */ int ZoomsWithDistance;
    /* 0x3C */ float ZoomDistance; // the field of view is this over the distance and FieldOfView then
    /* 0x40 */ int LooksBack;
};

// Descriptive name: what a camera looks at, reached through a pointer.
struct tCamLook {
    // Descriptive name: turns the shot to what the camera looks at.
    void aimShot(tCamShot* shot, tCamTarget* targets, int snap, float* sinceLanding, int leansFully, int dipsOnLanding,
                 float yaw);
    void setAngles(float yaw, float pitch, float roll, float fieldOfView); // descriptive name
    void func_001730D8(); // empty; only CamCamera::func_0016DDD0 calls it

    /* 0x00 */ tCamLookValues OwnValues;
    /* 0x44 */ int Values; // ONLINE: always a reference to the values above, which are used directly
};

// Where a camera stands (our names).
struct tCamDataValues {
    /* 0x000 */ int FollowsTarget; // whether the camera follows a target
    /* 0x004 */ int Target; // which target the camera follows
    /* 0x008 */ char Unknown008[8]; // nothing reads it; nearly always 0 in the files
    /* 0x010 */ int IsSmooth;
    /* 0x014 */ float SmoothFrames; // how many frames a turn takes then
    /* 0x018 */ int HasPositionSmoothing;
    /* 0x01C */ tCamShotKind PositionSmoothing; // the shot takes it, when it is set
    /* 0x020 */ int Unknown020; // whether the shot's 0x44 is set
    /* 0x024 */ float Unknown024; // the shot's 0x44, when 0x20 is set
    /* 0x028 */ int FollowsBone;
    /* 0x02C */ int Bone; // the rider's bone it follows, or a tCamFollowPoint
    /* 0x030 */ int StageArea; // what the position is relative to, a tCamStageArea
    /* 0x034 */ char Unknown034[8]; // nothing reads it, and the files leave it unset
    /* 0x03C */ float X; // the position
    /* 0x040 */ char Unknown040[0x28]; // nothing reads it, and the files leave it unset
    /* 0x068 */ float Y;
    /* 0x06C */ char Unknown06C[0x28]; // nothing reads it, and the files leave it unset
    /* 0x094 */ float Z;
    /* 0x098 */ char Unknown098[0x20]; // nothing reads it, and the files leave it unset
    /* 0x0B8 */ float ShakeTime; // the seconds left of the shake
    /* 0x0BC */ char Unknown0BC[8]; // nothing reads it, and the files leave it unset
    /* 0x0C4 */ float ShakeStrength; // how strong the shake is
    /* 0x0C8 */ int StaysBehind; // whether the camera keeps a distance from the position
    /* 0x0CC */ float Distance; // how far the camera stays behind its position
    /* 0x0D0 */ float BoostDistance; // how much farther, times the rider's BoostWarp
    /* 0x0D4 */ int TurnsWithTarget;
    /* 0x0D8 */ int TurnsWithBone;
    /* 0x0DC */ float Yaw; // the turn about the vertical axis
    /* 0x0E0 */ int MirrorsForGoofy;
    /* 0x0E4 */ char Unknown0E4[0x14]; // nothing reads it
    /* 0x0F8 */ int TipsWithTarget; // whether it takes the slope of the target's direction
    /* 0x0FC */ int TipsWithBone;
    /* 0x100 */ float Pitch; // the turn up or down
    /* 0x104 */ char Unknown104[4]; // nothing reads it, and the files leave it unset
    /* 0x108 */ int LimitsPitch;
    /* 0x10C */ float MinPitch; // the least the pitch may be
    /* 0x110 */ float MaxPitch; // the most the pitch may be
    /* 0x114 */ float DownhillDivisor; // of the slope when the target goes down
    /* 0x118 */ float UphillDivisor; // and up
};

// Descriptive name: where a camera stands, reached through a pointer.
struct tCamData {
    // Descriptive name: sets how long and how strongly the camera shakes.
    void setShake(float time, float strength);
    // Descriptive name: sets where the camera stands.
    void setPosition(float x, float y, float z);
    void func_001703B8(); // empty; only CamCamera::func_0016DDD0 and CamRegion::func_00171ED8 call it
    // Descriptive name: places the shot's camera: behind the target it follows, or where the file says.
    int placeShot(tCamShot* shot, tCamTarget* targets, int snap, float* angle);

    /* 0x000 */ tCamDataValues OwnValues;
    /* 0x11C */ int Values; // ONLINE: as that of tCamLook
};
// Descriptive name: a camera's record in a file.
struct tCamDataPair : tCamData {
    /* 0x120 */ tCamLook Look;
    /* 0x168 */ float NearPlane;
    /* 0x16C */ char Unknown16C[4]; // nothing reads it; a float, 0 or 0.2 in most of the files' cameras
    /* 0x170 */ int StandsStill; // whether it keeps its place after three frames and only turns
};
// The camera of a name.
class CamCamera : public cOfflineObject {
public:
    CamCamera(const char* name);
    // Descriptive name: the part of the camera that says where it stands.
    tCamData* getPosition();
    // Descriptive name: the part of the camera that says what it looks at.
    tCamLook* getLook();
    void func_0016DDD0(); // calls two empty functions; no caller found

    /* 0x4 */ tCamDataPair* Data;
};

// Descriptive name: a camera path, the names of the cameras it goes through.
struct tCamPathData {
    /* 0x000 */ char Names[20][15];
    /* 0x12C */ int Count;
    /* 0x130 */ float Speed; // unless the path has its own
};
// The camera path of a name.
class CamPath : public cOfflineObject {
public:
    CamPath() {}
    CamPath(const char* name);
    // Descriptive name: puts the path at its first camera.
    void start(tCamTarget* targets);
    // Descriptive name: the position between two cameras of the path.
    t3Vector getPosition(const tCamShot& before, const tCamShot& from, const tCamShot& to, const tCamShot& after,
                           float amount, float* fromScale, float* toScale);
    // Descriptive name: the shot between two cameras of the path: position, angles and field of view.
    tCamShot getShot(const tCamShot& before, const tCamShot& from, const tCamShot& to, const tCamShot& after,
                           float amount);
    // Descriptive name: moves along the path by a frame's distance and returns the shot there.
    tCamShot update(tCamTarget* targets, bool* ended);

    /* 0x04 */ int Index; // the camera of the path it is at
    /* 0x08 */ float Amount; // how far it is to the next camera, 0 to 1
    /* 0x0C */ float LastStep; // the last change of the amount
    /* 0x10 */ t3Vector Position; // the position on the path
    /* 0x1C */ float Speed; // the speed, 0 for the path's own
    /* 0x20 */ int EaseMode; // a tCamEase
    /* 0x24 */ tCamPathData* Data;
};
// Descriptive name.
#define MAX_CAMERA_ACTORS 8

// One of the riders a camera scene places (descriptive name).
struct tCamSceneActor {
    /* 0x00 */ char Name[16]; // of its animation
    /* 0x10 */ int IsUsed;
    /* 0x14 */ int Who; // descriptive name: which rider it is
    /* 0x18 */ int IsPlaced; // whether the rider is put at the position
    /* 0x1C */ int StageArea; // what the position is relative to, a tCamStageArea
    /* 0x20 */ t3vect Position;
    /* 0x2C */ float Angle;
};

// Descriptive name: a scene's record in a file.
struct tCamSceneData {
    tCamSceneActor Actors[MAX_CAMERA_ACTORS];
};

// ONLINE: the scenes, which move riders and animate them (CamScene, CamAnimation), are left out: a view changes nothing about a ride.

// Functions of the camera files that others of them call. They stand here and not in camera/bxcamera.h because the files that use
// them don't have cBxCamera's type name.
// Descriptive name: how far one angle is from another, less than half a turn (camera/bxcamera).
float angleDifference(float angle, float centre);
// Descriptive name: the position and the angle of one of the course's stage areas in the world (camera/bxcamera).
int stageAreaToWorld(int area, t4Vector* position, float* angle);
// Descriptive name: moves a camera off the ground or wall it is too near to (camera/camdata).
int pushOffGround(t3Vector* position, const t3Vector* target, float size);
// Descriptive name: the value between two others with a slope at each end (camera/campath).
float hermite(float from, float to, float fromSlope, float toSlope, float amount);

} // namespace ssx::online::tricky::ride

#endif /* RIDE_CAMERA_CAMERA_H */
