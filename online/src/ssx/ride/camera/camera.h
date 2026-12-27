// Copied from SSX (2000)'s decomp (camera/camera.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE1_CAMERA_CAMERA_H
#define RIDE1_CAMERA_CAMERA_H

#include "riding.h"
#include "math/vector.h"

namespace ssx::online::ssx1::ride {
// The classes follow the SSX Tricky decomp (GlitcherOG/SSXTrickyDecomp); this game's matching functions check the
// members they use. The words in quotation marks are EA's own: the course's camera files are on the disc as text, too
// (data/camera/*.cam), beside the compiled ones (*.cm2) that the game loads.

class cBoarder;
struct tCamDirectorCue;

// The camera's classes. Their names come from the RTTI; the file's name is SSX 3's. The classes that derive from
// cOfflineObject have implicit destructors: retail has a copy of each in several files, all just a jump to the base's.
// The order of the classes is retail's: the type names in the files that include this header stand in the reverse of it.
// CamRegion and CamDirector aren't among them and have headers of their own.
// Only 37 of retail's files have those type names, so ai/ai.h doesn't include this header: the files that use cBxCamera do.

// The kinds of records in a camera file (EA's words for them; tCamFileHeader has a list of each).
enum tCamRecordKind {
    kCamRecord_Camera = 0,
    kCamRecord_Anim = 1,
    kCamRecord_Director = 2, // a script
    kCamRecord_Path = 3,
    kCamRecord_Region = 4,
    kCamRecord_Scene = 5
};

// How a blend or a path goes from its start to its end ("Linear_Speed", "Acceleration", "Accel_&_Decel" and
// "Deceleration").
enum tCamEase { kCamEase_Linear = 0, kCamEase_Accel = 1, kCamEase_AccelDecel = 2, kCamEase_Decel = 3 };

// Which rider an actor of a scene is ("Primary Boarder", "Secondary Boarder", "Left of Primary" and so on).
enum tCamActor {
    kCamActor_Primary = 0,
    kCamActor_Secondary = 10,
    kCamActor_LeftOfPrimary = 11,
    kCamActor_RightOfPrimary = 12,
    kCamActor_Extra = 13 // any other
};

// The places in cBxCamera's list of targets. The riders come first, the followed one ("Primary Boarder") at 0.
enum {
    kCamTarget_Primary = 0,
    kCamTarget_LandPosition = 8, // "Land Position": where the followed rider will come down
    kNumCamTargets = 14
};

// What moveReplayCamera changes (descriptive names).
enum tReplayCameraMove {
    kReplayMove_YawLess = 0,
    kReplayMove_YawMore = 1,
    kReplayMove_PitchLess = 2,
    kReplayMove_PitchMore = 3,
    kReplayMove_NextRider = 4,
    kReplayMove_PreviousRider = 5,
    kReplayMove_ZoomIn = 6, // a smaller field of view
    kReplayMove_ZoomOut = 7,
    kReplayMove_Closer = 8,
    kReplayMove_Farther = 9
};

// What the camera code reads from the camera files (RTTI name; type-info function 0x16DCE8, vtable 0x37F350).
class cOfflineObject {
public:
    virtual ~cOfflineObject() {}
    // The record with this name and kind of the first camera file that has it; the second adds a suffix to the name.
    // This game (camera/camfile): the two files to search are arguments.
    void* find(const char* name, void** file, void** fallback, int kind);
    void* findOfNode(const char* name, const char* suffix, void** file, void** fallback, int kind);
};
// Descriptive names: a number of frames. An enum, as retail copies the member out of its order among the ints (it doesn't alias with them)
// and compares it as signed.
enum tCamFrames {
    kCamFrames_None = -1
};
// Descriptive names: whether parts of a shot are set. An enum, as the stores to these move across those to ints in
// retail (placeShot). Restart has the same type: its store stays in order with that of HasTargetDirection (blendCameras).
enum tCamBool {
    kCamFalse,
    kCamTrue
};
// Where and how a camera looks (unnamed, 0x58 bytes).
struct tCamShot {
    /* 0x00 */ t3Vector Position;
    /* 0x0C */ float Yaw;
    /* 0x10 */ float Pitch;
    /* 0x14 */ float Roll;
    /* 0x18 */ float FieldOfView;
    /* 0x1C */ float NearPlane;
    /* 0x20 */ float LastPicture; // how much of the last picture is mixed in, 0 to 1
    /* 0x24 */ t3Vector TargetDirection;
    /* 0x30 */ tCamBool HasTargetDirection; // whether 0x24 is set
    /* 0x34 */ tCamBool Unknown34; // moveView clears it, and nothing reads it
    /* 0x38 */ tCamBool HasPositionSmoothing; // whether 0x3C is set
    /* 0x3C */ tCamFrames PositionSmoothing; // how many of the last frames' places it is averaged with
    /* 0x40 */ tCamBool HasPositionDivisor; // whether 0x44 is set
    /* 0x44 */ float PositionDivisor; // the part of the way it moves each frame, as a divisor (L_PostDamp_Seek)
    /* 0x48 */ float TurnFrames; // the part of the way it turns each frame, as a divisor
    /* 0x4C */ float PlaceYaw; // the angles at which it stood behind the target last
    /* 0x50 */ float PlacePitch;
    /* 0x54 */ tCamBool Restart;

    tCamShot()
    {
        Yaw = 0.0f;
        Pitch = 0.0f;
        Roll = 0.0f;
        FieldOfView = 1.6f;
        NearPlane = 100.0f;
        LastPicture = 0.0f;
        HasTargetDirection = kCamFalse;
        Restart = kCamFalse;
        Position = t3Vector(0.0f, 0.0f, 0.0f);
    }
    // Retail makes a copy with the assignment's order of loads and stores (the statics of blendCameras).
    tCamShot(const tCamShot& shot) { *this = shot; }
};
// What a camera can follow (unnamed): a rider and a position.
struct tCamTarget {
    tCamTarget() : Boarder(0), Direction(0.0f, 0.0f, 0.0f) {}

    void followRider(int restart);

    /* 0x00 */ cBoarder* Boarder;
    /* 0x04 */ float Heading; // the rider's; nothing reads it (descriptive names)
    /* 0x08 */ t3Vector Direction; // of length 1, or 0
    /* 0x14 */ t3Vector Position;
};
// Descriptive name: where a camera looks. EA's words, in the order of the members: "T_Primary_Box", "T_Primary_Ref",
// "T_Offset_X" to "Z", "T_Offset_Yaw", "Pitch", "Roll" and "Zoom", "T_Dampen", "T_TerrainRoll", "T_TerrainRollOnOff",
// "T_BoneBox", "T_BoneRef", "T_ZoomRelBox", "T_ZoomRelDist" and "T_NegAnglesBox".
struct tCamLookValues {
    /* 0x00 */ int LooksAtTarget; // whether it looks at a target; the three angles below are the camera's own if not
    /* 0x04 */ int Target; // descriptive name: an index into the targets
    /* 0x08 */ t3vect Offset; // added to the point it looks at
    /* 0x14 */ float Yaw; // added to the shot's three angles
    /* 0x18 */ float Pitch;
    /* 0x1C */ float Roll;
    /* 0x20 */ float FieldOfView;
    /* 0x24 */ float TurnFrames; // the shot's, at least 1
    /* 0x28 */ float LeanDivisor; // divides the angle the camera leans by
    /* 0x2C */ tCamBool LeansWithRider; // whether the camera leans with the rider
    /* 0x30 */ tCamBool LooksAtBone;
    /* 0x34 */ int Bone; // the rider's bone it looks at: 0 is "Waist", 4 "Head"; -1 ("Feet") is the board
    /* 0x38 */ tCamBool ZoomsWithDistance; // whether FieldOfView depends on the distance
    /* 0x3C */ float ZoomDistance;
    /* 0x40 */ tCamBool LooksBack; // whether it looks the other way
};

// The look half of a camera (unnamed). It reaches its values through the pointer.
struct tCamLook {
    void aimShot(tCamShot* shot, tCamTarget* targets, int restart, float* sinceLanding, int leansFully, int isChase);
    void setAngles(float yaw, float pitch, float roll, float fieldOfView);

    /* 0x00 */ tCamLookValues OwnValues;
    /* 0x44 */ int Values; // ONLINE: always a reference to the values above, which are used directly
};

// Descriptive name: where a camera is. EA's words, in the order of the members: "L_Primary_Box", "L_Primary_Ref",
// "L_PreDamp_AverageBox" and "Average", "L_PreDamp_SeekBox" and "Seek", "L_PostDamp_AverageBox" and "Average",
// "L_PostDamp_SeekBox" and "Seek", "L_BoneOnOff", "L_BoneRef"; "L_X_Offset", "L_Y_Offset", "L_Z_Offset";
// "L_PoleMode_Box", "L_PoleMode_Length", "L_SpeedLen", "L_PoleMode_YawRel_Box", "L_YawRelBone_Box",
// "L_PoleMode_Yaw_Offset", "L_PoleMode_Yaw_Goofy"; "L_PoleMode_PitchRel_Box", "L_PitchRelBone_Box",
// "L_PoleMode_Pitch_Offset", "L_PoleMode_LimitBox", "L_PoleMode_Pitch_Min" and "Max", "L_PoleMode_DownPitch_Div" and
// "L_PoleMode_UpPitch_Div". A camera "on a pole" stays behind what it follows.
struct tCamDataValues {
    /* 0x000 */ tCamBool FollowsTarget; // whether the camera follows a target
    /* 0x004 */ int Target; // which one
    /* 0x008 */ char Unknown008[8]; // "L_PreDamp_AverageBox" and "Average"; nothing reads them
    /* 0x010 */ tCamBool IsSmooth; // whether it turns smoothly
    /* 0x014 */ float SmoothFrames; // the part of the way it turns each frame, as a divisor
    /* 0x018 */ tCamBool HasPositionSmoothing;
    /* 0x01C */ tCamFrames PositionSmoothing; // the shot's 0x3C, when 0x18 is set
    /* 0x020 */ tCamBool HasPositionDivisor;
    /* 0x024 */ float PositionDivisor; // the shot's 0x44, when 0x20 is set
    /* 0x028 */ tCamBool FollowsBone; // whether it is the place of the bone it follows
    /* 0x02C */ int Bone; // as tCamLookValues::Bone
    /* 0x030 */ int StageArea; // the stage area the position is relative to; nothing reads it here
    /* 0x034 */ char Unknown034[4]; // nothing reads it
    /* 0x038 */ float X; // the position: x
    /* 0x03C */ char Unknown03C[0x28]; // nothing reads it
    /* 0x064 */ float Y; // y
    /* 0x068 */ char Unknown068[0x28]; // nothing reads it
    /* 0x090 */ float Z; // z
    /* 0x094 */ char Unknown094[0x20]; // nothing reads it
    /* 0x0B4 */ float ShakeTime; // the seconds left of a shake
    /* 0x0B8 */ char Unknown0B8[8]; // nothing reads it
    /* 0x0C0 */ float ShakeStrength; // how strong it is
    /* 0x0C4 */ tCamBool StaysBehind; // whether the camera stays behind the position
    /* 0x0C8 */ float Distance; // how far
    /* 0x0CC */ float BoostDistance; // how much farther, times the rider's BoostWarp
    /* 0x0D0 */ tCamBool TurnsWithTarget; // whether it turns with the target's direction
    /* 0x0D4 */ tCamBool TurnsWithBone; // whether it turns with the bone
    /* 0x0D8 */ float Yaw; // the turn about z
    /* 0x0DC */ tCamBool MirrorsForGoofy;
    /* 0x0E0 */ char Unknown0E0[0x14]; // nothing reads it
    /* 0x0F4 */ tCamBool TipsWithTarget; // whether it takes the slope of the target's direction
    /* 0x0F8 */ tCamBool TipsWithBone; // whether it takes the bone's
    /* 0x0FC */ float Pitch; // the turn about x
    /* 0x100 */ char Unknown100[4]; // nothing reads it
    /* 0x104 */ tCamBool LimitsPitch; // whether that one has limits
    /* 0x108 */ float MinPitch;
    /* 0x10C */ float MaxPitch;
    /* 0x110 */ float DownhillDivisor; // the divisor of the target's slope when it goes down
    /* 0x114 */ float UphillDivisor; // and up
};

// The first part of a camera's data (unnamed): it reaches its values through the pointer.
struct tCamData {
    void getInput();
    int placeShot(tCamShot* shot, tCamTarget* targets, int snap);
    void setPosition(float x, float y, float z); // descriptive name

    /* 0x000 */ tCamDataValues OwnValues;
    /* 0x118 */ int Values; // ONLINE: as that of tCamLook
};
// The two halves a CamCamera points to (unnamed).
struct tCamDataPair : tCamData {
    /* 0x11C */ tCamLook Look;
    /* 0x164 */ float NearPlane; // "ZNear"
    /* 0x168 */ float Blur; // nothing reads it
    /* 0x16C */ int StandsStill; // "Freeze": it stays where the riders were when it began
};
// The camera of a name (RTTI name; vtable 0x37F558).
class CamCamera : public cOfflineObject {
public:
    CamCamera(const char* name);
    CamCamera(const char* name, void** file, void** fallback);
    tCamData* getPosition();
    tCamLook* getLook();
    void findObjectNode();

    /* 0x4 */ tCamDataPair* Data;
};
// ONLINE: the scenes, which move riders and animate them (CamScene, CamAnimation), are left out: a view changes nothing about a ride.

// A camera path (unnamed): the names of the cameras it goes through.
struct tCamPathData {
    /* 0x000 */ char Names[20][15];
    /* 0x12C */ int Count;
    /* 0x130 */ float Speed; // the speed, unless the path has its own
};
// The camera path of a name (RTTI name; type-info function 0x171388, vtable 0x3814C0).
class CamPath : public cOfflineObject {
public:
    CamPath() {}
    CamPath(const char* name);
    CamPath(const char* name, void** file, void** fallback);
    void start(tCamTarget* targets);
    t3Vector getPosition(const tCamShot& before, const tCamShot& from, const tCamShot& to, const tCamShot& after,
                           float amount, float* first, float* last);
    tCamShot getShot(const tCamShot& before, const tCamShot& from, const tCamShot& to, const tCamShot& after,
                           float amount);
    tCamShot update(tCamTarget* targets, int* ended);

    /* 0x04 */ int Index;      // the camera it is at
    /* 0x08 */ float Amount;    // how far it is to the next one, 0 to 1
    /* 0x0C */ float LastStep;    // the last step of that
    /* 0x10 */ t3Vector Position; // the position
    /* 0x1C */ float Speed;    // the speed, 0 for the path's own
    /* 0x20 */ int EaseMode;      // tCamEase
    /* 0x24 */ tCamPathData* Data;
};
// How far the camera has got in a director's list (unnamed).
struct tCamProgress {
    /* 0x00 */ float Time;
    /* 0x04 */ char Name[16];
    /* 0x14 */ int Index;
};
// The camera's modes. Descriptive names, after the cameras of kCameraModeNames.
enum {
    kCamMode_ChaseReverse = 1, // looks back while the button is held
    kCamMode_ChaseBoard = 2,
    kCamMode_ChaseEyes = 3, // changeMode leaves it out
    kCamMode_ChaseNear = 4,
    kCamMode_ChaseFar = 5,
    kCamMode_ChaseOver = 6,
    kCamMode_Replay = 7, // the regions with ReplayOnOff work
    kCamMode_ReplayStart = 8,
    kCamMode_ManualTarget = 10,
    kNumCamModes = 13 // ends kCameraModeNames
};

// A mode and the name of its camera in the camera files (descriptive name).
struct tCamModeName {
    /* 0x0 */ int Mode;
    /* 0x4 */ const char* Name;
};
extern tCamModeName kCameraModeNames[];

// The camera in each player view (camera/bxcamera), 0xFA0 bytes here; the vtable pointer is at 0xF9C. The camera
// director of that unit and this class are one. The
// members are SSX Tricky's. This game has no choice of player and a few members less; its targets are 14 to a list (Tricky: 26) and it keeps 16 shots.
class cBxCamera {
public:
    // ONLINE: the game's cameras are in its static memory, which is zero, and it goes by it.
    static void* operator new(size_t size)
    {
        void* memory = ::operator new(size);
        memset(memory, 0, size);
        return memory;
    }
    static void operator delete(void* memory) { ::operator delete(memory); }

    cBxCamera();
    virtual ~cBxCamera();
    virtual void update(); // a frame
    void setAtStart();
    void reset();
    int getTargetRider(int target);
    cBoarder* getRider();
    void updateTargets();
    void moveView();
    void updateShot(const char* name);
    void updateFade();
    void finishShot(CamCamera& camera);
    void useCameraIfFree(const char* name);
    void useCamera(const char* name);
    void blendCameras(const char* from, const char* to, float amount);
    void blendValues(const char* from, const char* to, float amount, int far);
    void blendTimed(const char* from, const char* to, float start, float time, float end, int ease, int onPole,
                       int far);
    void startPath(const char* name, float speed, int ease);
    void stopPath();
    void updatePath();
    void startScript(const char* name); // starts the camera script of the name
    void setScript(const char* name);
    void updateScript();
    void changeMode();
    void setMode(int mode);
    void setReverseView(int back);
    const tCamShot* getShot();
    int isWaiting();
    int getMode();

    /* 0x000 */ int Restart;
    /* 0x004 */ int RestartTwice;
    /* 0x008 */ int StillFrames;
    /* 0x00C */ float SinceLanding;
    /* 0x010 */ int PreviousMode;
    /* 0x014 */ float WipeoutAmount;
    /* 0x018 */ char Name[16];
    /* 0x028 */ tBool IsScripted;
    /* 0x02C */ int KeepsCamera;
    /* 0x030 */ int IsWaiting;
    /* 0x034 */ int IsHolding;
    /* 0x038 */ int NumCallers;
    /* 0x03C */ tCamProgress Script;
    /* 0x054 */ tCamProgress Callers[16]; // the ones to return to; NumCallers is their count
    /* 0x1D4 */ int IsOnPath;
    /* 0x1D8 */ CamPath Path;
    tCamShot BlendFirst, BlendSecond; // ONLINE: statics of blendCameras in the game
    bool IsReplay; // ONLINE: whether it watches as the camera of a replay does (gReplayCameraOn)
    int Depth; // ONLINE: how many scripts have called each other in this step
    /* 0x410 */ int HasUnusedValue;
    /* 0x414 */ float UnusedValue;
    /* 0x418 */ int Mode;
    /* 0x41C */ tCamShot Shot;
    /* 0x474 */ tCamShot WantedShot;
    enum { kLastShots = 16 * 4 }; // PORT: 16 frames of 1/60 s at up to 240 updates a second (ps2/tick.h)
    /* 0x4CC */ tCamShot LastWantedShots[kLastShots];
    /* 0xA4C */ tCamTarget Targets[kNumCamTargets];
    /* 0xC0C */ tCamTarget LastTargets[kNumCamTargets];
    /* 0xDCC */ tCamTarget ViewTargets[kNumCamTargets];
    /* 0xF8C */ int HasTargets;
    /* 0xF90 */ int LeansFully;
    /* 0xF94 */ int IgnoresRegions;
    /* 0xF98 */ int IsBlocked;
    /* 0xF9C */ // vtable pointer
};

// The camera's functions that the rider and AI code calls by name.
void restartView(cBxCamera* camera);
int isScriptPlaying(cBxCamera* camera);
void stopScript(cBxCamera* camera);
void setCameraRider(cBxCamera* camera, cBoarder* rider);
void holdPicture();

// ONLINE: what the game's camera code keeps in variables of its own, for a race: the loaded camera files (each a copy, which the
// code writes into), and where the fade is.
struct tCameraWorld {
    void* Track = 0;
    void* Common = 0;
    int HoldFrames = 0;
    int FadeRunning = 0;
    float FadeTime = 0.0f;
    float UnusedFadeValue = 0.0f;
    float LastTargetDirX = 0.0f; // the last direction to the target in the ground plane
    float LastTargetDirY = 0.0f;
};
#define gpTrackCameraFile (cRace::Now->Cameras.Track)
#define gpCommonCameraFile (cRace::Now->Cameras.Common)
#define gHoldFrames (cRace::Now->Cameras.HoldFrames)
#define gFadeRunning (cRace::Now->Cameras.FadeRunning)
#define gFadeTime (cRace::Now->Cameras.FadeTime)
#define gUnusedFadeValue (cRace::Now->Cameras.UnusedFadeValue)
#define gLastTargetDirX (cRace::Now->Cameras.LastTargetDirX)
#define gLastTargetDirY (cRace::Now->Cameras.LastTargetDirY)
} // namespace ssx::online::ssx1::ride

#endif /* RIDE1_CAMERA_CAMERA_H */
