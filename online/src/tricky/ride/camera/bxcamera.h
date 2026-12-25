// Copied from SSX Tricky's decomp (camera/bxcamera.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE_CAMERA_BXCAMERA_H
#define RIDE_CAMERA_BXCAMERA_H

#include "riding.h"
#include "camera/camera.h"

namespace ssx::online::tricky::ride {
// Descriptive file name.


// Descriptive name: how far a script has got.
struct tCamProgress {
    /* 0x00 */ float Time;
    /* 0x04 */ char Name[16];
    /* 0x14 */ int Index;
};
// ONLINE: what the game's camera code keeps in variables of its own, for a race: the loaded camera files (each a copy, which the
// code writes into), and where the fades and shakes are.
#define NUM_SHAKE_OFFSETS 189 // descriptive name

struct tCameraWorld {
    float ShakeOffsets[NUM_SHAKE_OFFSETS] = {}; // how far a shaking camera is off, frame by frame, from the player's own disc
    void* Track = 0; // descriptive names: the camera data of the current track,
    void* Common = 0; // that all tracks share,
    void* Scripts = 0; // and the camera scripts
    int HoldFrames = 0;
    bool FadeRunning = false;
    float FadeTime = 0.0f;
    int ShakeIndexX = 1;
    int ShakeIndexZ = 1;
    float LastTargetX = 0.0f;
    float LastTargetY = 0.0f;
};

// What a camera shows. The names are EA's texts for them (kOVCameraReverse and so on); ManualTarget, the camera "manual target",
// and the end mark of kCameraModeNames are descriptive.
enum tCameraMode {
    kCameraMode_Reverse = 1,
    kCameraMode_Board = 2,
    kCameraMode_ChaseEyes = 3,
    kCameraMode_ChaseNear = 4,
    kCameraMode_ChaseFar = 5,
    kCameraMode_ChaseOverHead = 6,
    kCameraMode_Demo = 7,
    kCameraMode_Manual = 8,
    kCameraMode_ManualTarget = 10,
    kCameraMode_End = 13,
};

// The view a player chooses in the menu, with the names of the modes it stands for.
enum tCameraView {
    kCameraView_Board = 0,
    kCameraView_ChaseNear = 1,
    kCameraView_ChaseFar = 2,
    kCameraView_ChaseOverHead = 3,
    kNumCameraViews = 4,
};

// Descriptive names. The targets are the riders in order, the place player 1 lands at, and from 10 on those of tCamActorKind.
#define NUM_CAMERA_TARGETS 26
enum { kCamTarget_Landing = 8 };

// Descriptive name: from how many frames on a camera that stands still only turns.
#define MAX_STILL_FRAMES 3

// The camera in each player view.
class cBxCamera {
public:
    cBxCamera();
    // ONLINE: the game makes its cameras in memory of zeroes (MEMF_ZERO), and goes by it.
    static void* operator new(size_t size)
    {
        void* memory = ::operator new(size);
        memset(memory, 0, size);
        return memory;
    }
    static void operator delete(void* memory) { ::operator delete(memory); }
    // Descriptive name: the present mode.
    int getMode() { return Mode; }
    // Descriptive name: makes the view start anew instead of moving smoothly.
    void restartView()
    {
        Restart = 1;
        RestartTwice = 1;
    }
    // Descriptive name: whether the script waits at a cue.
    int isWaiting() { return IsWaiting; }
    // Descriptive name: moves the camera on by a frame: its targets, regions, script and view.
    void update();
    // Descriptive name: sets the targets up for a rider: themselves, the others and those before and after them.
    void setRider(cBoarder* rider);
    // Descriptive name: the rider the camera follows.
    cBoarder* getRider();
    // Descriptive name: stops the path of cameras.
    void stopPath();
    // Descriptive name: puts a script at its first cue.
    void setScript(const char* name);
    // Descriptive name: stops the script, its scene and its path.
    void stopScript(int stopsNarrator);
    // Descriptive name: uses a camera for this frame.
    void useCamera(const char* name);
    // Descriptive name: moves the script on by a frame and does what its cues say.
    void updateScript();
    // Descriptive name: starts a script of the camera, unless enabled is 0.
    void startScript(const char* name, int enabled);
    // Descriptive name: whether a script holds the camera.
    int isScriptPlaying();
    // Descriptive name: puts the view at the start of the course's first path.
    void setAtStart();
    // Descriptive name: starts the view anew, of the replay camera when it is on.
    void restartActiveView();
    // Descriptive name: resets the camera, with the second of the player's views.
    void resetToDefault();
    // Descriptive name: resets the camera and keeps the view the player chose.
    void reset();
    // Descriptive name: the shot to draw with, the shared camera's if that is in use.
    const tCamShot* getSharedShot();
    // Descriptive name: this camera's own shot.
    const tCamShot* getShot();
    // Descriptive name: the number of the present view among the player's four.
    int getViewNumber();
    // Descriptive name: goes to the next or the previous of the player's four views.
    void changeView(int back);
    // Descriptive name: goes to one of the player's four views.
    void setView(int view);
    // Descriptive name: goes to the mode of the view the player chose.
    void applyView();
    // Descriptive name: the number of a target's rider.
    int getTargetRider(int target);
    // Descriptive name: sets the mode.
    void setMode(int mode);
    // Descriptive name: goes to the view through the rider's eyes, or back to the mode before it.
    void setEyesView(int on);
    // Descriptive name: keeps the targets of the last frame and makes the targets follow their riders.
    void updateTargets();
    // Descriptive name: moves the view towards where the camera wants it, or puts it there.
    void moveView();
    // Descriptive name: works out where a camera wants the view, and moves the view.
    void updateCamera(const char* name);
    // Descriptive name: works out how much of the last picture stays during a fade.
    void updateFade();
    // Descriptive name: takes the near plane of the camera and moves the fade on.
    void finishShot(CamCamera& camera);
    // Descriptive name: uses a camera unless a script or a path has the view.
    void useCameraIfFree(const char* name);
    // Descriptive name: moves the view from one camera to another.
    int blendCameras(const char* from, const char* to, float amount);
    // Descriptive name: moves the view between two cameras by blending their values, the short or the long way round.
    int blendValues(const char* from, const char* to, int longWayRound, float amount);
    // Descriptive name: moves the view from one camera to another between two times; type is a tCamEase.
    int blendTimed(const char* from, const char* to, float start, float time, float end, int type, int blendsValues,
                   int longWayRound);
    // Descriptive name: starts a path of cameras.
    void startPath(const char* name, float speed, int easeMode);
    // Descriptive name: moves the view along the path of cameras, and stops at its end.
    void updatePath();
    // Descriptive name: goes to the next or the previous mode the player can choose.
    void changeMode(int back);
    // Descriptive name: shakes the camera for a time, by a part of its distance.
    void startShake(float time, float strength);

    tCamShot BlendFirst, BlendSecond; // ONLINE: statics of blendCameras in the game
    bool IsReplay; // ONLINE: whether it watches as the camera of a replay does (gReplayCameraOn)
    int Depth; // ONLINE: how many scripts have called each other in this step
    /* 0x000 */ int View; // the player's choice, a tCameraView
    /* 0x004 */ int Restart; // whether the view jumps to its new place instead of moving
    /* 0x008 */ int RestartTwice; // whether it does so in the next frame too
    /* 0x00C */ int StillFrames; // how long a camera that stands still has been used, up to MAX_STILL_FRAMES
    /* 0x010 */ float SinceLanding; // seconds
    /* 0x014 */ int PreviousMode;
    /* 0x018 */ int HasBlended; // whether a blend has just ended
    /* 0x01C */ int HasMoved; // whether the view was moved in this frame
    /* 0x020 */ float WipeoutAmount; // how much the camera hangs back during a wipeout, 0 to 1
    /* 0x024 */ char Name[16];
    /* 0x034 */ int IsScripted;
    /* 0x038 */ bool KeepsCamera; // whether a kCue_UseCamera leaves the camera alone
    /* 0x03C */ int IsWaiting;
    /* 0x040 */ int IsHolding; // and does so until it is stopped
    /* 0x044 */ bool WaitsForNarrator;
    /* 0x048 */ int NumCallers;
    /* 0x04C */ tCamProgress Script;
    /* 0x064 */ tCamProgress Callers[16]; // the scripts to return to
    /* 0x1E4 */ int IsOnPath;
    /* 0x1E8 */ CamPath Path;
    /* 0x420 */ bool HasUnusedValue; // set by a kCue_UnusedValue; nothing reads the two
    /* 0x424 */ float UnusedValue;
    /* 0x428 */ int Mode;
    /* 0x42C */ tCamShot Shot; // the shot the camera shows, moved a little to the wanted one each frame
    /* 0x484 */ tCamShot WantedShot; // the shot the camera moves to
    /* 0x4DC */ t3Vector SmoothPosition;
    /* 0x4E8 */ tCamTarget Targets[NUM_CAMERA_TARGETS]; // what the camera can follow: the riders first
    /* 0x828 */ tCamTarget LastTargets[NUM_CAMERA_TARGETS]; // the targets a frame ago
    /* 0xB68 */ tCamTarget ViewTargets[NUM_CAMERA_TARGETS]; // what the cameras use, kept while one stands still
    /* 0xEA8 */ int HasTargets;
    /* 0xEAC */ bool LeansFully;
    /* 0xEB0 */ bool IgnoresRegions;
    /* 0xEB4 */ int IsBlocked; // whether the course was in the camera's way
    /* 0xEB8 */ // vtable pointer
};

// The name of a camera mode. The table ends with kCameraMode_End.
struct tCamModeName {
    int Mode;
    const char* Name;
};
// Descriptive name: the camera of each camera mode.
extern tCamModeName kCameraModeNames[8];

} // namespace ssx::online::tricky::ride

#endif /* RIDE_CAMERA_BXCAMERA_H */
