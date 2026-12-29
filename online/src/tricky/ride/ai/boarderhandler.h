// Copied from SSX Tricky's decomp (ai/boarderhandler.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE_AI_BOARDERHANDLER_H
#define RIDE_AI_BOARDERHANDLER_H

#include "riding.h"

#include <new>
#include "ai/motionstates.h"
#include "ai/boarder.h"
#include "ai/boardercmd.h"
#include "ai/boardspray.h"
#include "render/graphicstypes.h"
#include "render/valuetimeline.h"
#include "math/quat.h"
#include "object/rigidbody.h"

namespace ssx::online::tricky::ride {
// Descriptive file name (the real one isn't known).
// No #pragma interface here: in retail the units that include this header keep the name strings of its classes (for
// ai/ai those before cAIState's at 0x365040). They give the order of the classes: the motions and
// controls stand in the reverse of their declaration, their states in the order of theirs.

class cBoardSpray;
struct tSurfData;
struct tIntersectInfo;
class cPlayerShadow;
class cPlayerIndicator;
class cVisualAnger;

// The rider's motion and control classes (all RTTI names, from the type-info functions at 0x120998-0x1239D0).
// cBoarderHandler derives from every one of them, and each has the rider as a virtual base, as SSX 3's motion and
// control classes have cRider: the pointer to the shared rider comes after the class's own state. The offsets in the
// comments are the ones in the class; the handler's offset of each is in its type-info record at 0x3677D8.

// The rider's drawing side (RTTI name). ONLINE: what they throw up and trail; the engine draws the rest, and whoever watches
// has signs of their own over the riders.
class cBoarderRender : virtual public cBoarder {
public:
    cBoarderRender();
    virtual ~cBoarderRender();
    virtual void update();
    // Descriptive name: takes the light at the rider from the world: the ambient colour, three lights and their sum.
    void updateLights();
    // Descriptive name: adds a point to the streamers behind the hands and the board, or takes one away.
    void updateStreamers();
    // Descriptive name: the points past both hands and at both elbows, for the streamer.
    void getHandPoints(tBoarderRenderMatrix* out);
    // Descriptive name: the four points of the board's streamer.
    void getBoardPoints(tBoarderRenderMatrix* out);

    // Descriptive name: clears both streamers.
    void clearStreamers()
    {
        HandStreamer.clear();
        BoardStreamer.clear();
    }

    /* 0x00C */ tBoarderValue HandGlow; // of the hands with the trick boost; it never leaves 0, see cBoardEmitters::update
    /* 0x020 */ tBoarderRenderRecord HandStreamer; // from the hands, with the boost
    /* 0x200 */ tBoarderRenderRecord BoardStreamer; // from the board, while it spins
    /* 0x3E0 */ cBoardSpray* Spray;
    /* 0x3E4 */ cPlayerIndicator* Indicator; // over a player, for the other ones here
    /* 0x3E8 */ cVisualAnger* VisualAnger; // over a computer rider
    /* 0x3EC */ int HasHandParticles;
    /* 0x3F0 */ int HandParticles[2]; // their numbers in the particle manager
    // Descriptive name: The ambient light on the rider.
    /* 0x400 */ tARGB Ambient;
    // Descriptive name: The colours of the three lights on the rider.
    /* 0x410 */ tARGB LightColours[3];
    // Descriptive name: The directions of the three lights on the rider.
    /* 0x440 */ t4Vector LightDirections[3];
    /* 0x470 */ tARGB TotalLight; // their sum
};

// Descriptive name: forgets the rider's sprays, trails and streamers.
void resetHandlerEffects(cBoarderHandler* rider);

// Descriptive name: a vector times scale.
inline t4Vector scaled(const t4Vector& v, float scale) { return scale * v; }

// Handler offset 0x480 (motion state 1). Size 0x30.
class cAirMotion : virtual public cBoarder, private cAirMotionState {
public:
    // Descriptive name: starts the landing: the animation goes by how far the rider is turned and leans, and by
    // how fast they fall.
    void playLandAnim(float turn, float lean, float fall);
    void gainFocus(int previous);
    void loseFocus(int next);
    void resolve();
};

// 0x4B0 (motion state 2). Size 0x10.
class cGroundMotion : virtual public cBoarder, private cGroundMotionState {
public:
    void gainFocus(int previous);
    void loseFocus(int next);
    void resolve();
    // SSX 3's names for the four.
    float getSnowForce(const tSurfData* surface, float depth, float depthSpeed, float time);
    float getBoostForce(const tSurfData* surface);
    float getSlipForce(const tSurfData* surface, float slipSpeed, float grip);
    float getDigForce(const tSurfData* surface, float speed, float slipSpeed, float lean);
};

// 0x4C0 (motion state 3). Size 0x20.
class cRailSlideMotion : virtual public cBoarder, private cRailSlideMotionState {
public:
    void gainFocus(int previous);
    void loseFocus(int next);
    void resolve();
};

// 0x4E0 (motion state 4). Size 0x10.
class cStaticMotion : virtual public cBoarder {
public:
    void resolve();
};

// 0x4F0 (motion state 5). Size 0x100.
// The state is a private base in retail (its type info), and cBoarder::flagEventWipeout and cBXAudio::HandleWipeoutSlide use it
// from outside. Retail has no copy of an accessor for it, so the two classes are friends here (inferred).
class cWipeOutMotion : virtual public cBoarder, private cWipeoutMotionState {
    friend class cBoarder;
    friend class cBXAudio;

public:
    float getInAirSec() const { return InAirSec; } // ONLINE: for the sounds
    void setInAirSec(float seconds) { InAirSec = seconds; } // ONLINE: of one whom another machine moves
    void setBodyV(const t4Vector& velocity) { Body.setV(velocity); } // ONLINE: for what a course does to them
    void moveBody(const t4Vector& offset) { Body.move(offset); } // ONLINE: for Riders::Correct
    void gainFocus(int previous);
    void loseFocus(int next);
    void resolve();
    // Descriptive name: gives the body the rider's mass and inertia, and returns its centre.
    t4Vector setupMass();
    // Descriptive name: gives the body the rider's place and motion.
    void setupBody();
    // Descriptive name: starts the animation for getting up, by how the rider lies to the point they are to face.
    void playGetUpAnim();
    // Descriptive name: starts the animation for the way the rider falls.
    void playFallAnim();
    // Descriptive name: moves the body, and the rider with it.
    void stepBody(float time, tIntersectInfo* info);
    // Descriptive name: moves the body out of the ground and off the objects it hits.
    void resolveBody(float time, tIntersectInfo* result);
    // Descriptive name: the snow's push on the body at a depth.
    float getSnowForce(const tSurfData* surface, float depth, float depthSpeed);
    // Descriptive name: looks for the ground under the body and keeps its surface, normal and height.
    bool findGround();
    // Descriptive name: The rigid body that tumbles in the rider's place.
    /* 0x70 */ cRigidBody Body;
};

// 0x5F0 (motion state 6). Size 0x10.
class cWipeOutRecoverMotion : virtual public cBoarder, private cWipeOutRecoverMotionState {
public:
    void gainFocus(int previous);
    void loseFocus(int next);
    void resolve();
};

// 0x600 (control state 1). Size 0x10.
class cVoidControl : virtual public cBoarder {
public:
    void update(const tControlCmd& cmd);
};

// 0x610 (control state 2). Size 0x20.
class cBumpControl : virtual public cBoarder, private cBumpControlState {
public:
    // Descriptive name.
    void setSpin(float angle, float done)
    {
        BumpAngle = angle;
        BumpAngleDone = done;
    }

    void gainFocus(int previous);
    void loseFocus(int next);
    void update(const tControlCmd& cmd);
};

// 0x630 (control state 3). Size 0x20.
class cCruiseControl : virtual public cBoarder, private cCruiseControlState {
public:
    void gainFocus(int previous);
    void loseFocus(int next);
    void update(const tControlCmd& cmd);
    // Descriptive name: once a second, turns the head to a rider close behind.
    void lookBehind();
    // Descriptive name: now and then, taunts the rider they are angry at when that one is close behind or beside them.
    void tauntRider();
    // Descriptive name: now and then, moves the arms while the rider leans far into a turn.
    void playLeanAnim();
};

// 0x650 (control state 4). Size 0x10.
class cChangeFakieControl : virtual public cBoarder {
public:
    void gainFocus(int previous);
    void loseFocus(int next);
    void update(const tControlCmd& cmd);
};

// 0x660 (control state 5). Size 0x10.
class cFakieCruiseControl : virtual public cBoarder {
public:
    void loseFocus(int next);
    void update(const tControlCmd& cmd);
};

// 0x670 (control state 6). Size 0x20.
class cFinishLineControl : virtual public cBoarder, private cFinishLineControlState {
public:
    void gainFocus(int previous);
    void update(const tControlCmd& cmd);
    // Descriptive name: whether the rider has stood behind the finish line for four seconds.
    int isFinishWaitOver();
    // Descriptive name: whether the rider's reaction to the result is over.
    int isReactionDone();
};

// 0x810 (control state 22). Size 0x20.
class cResetWaitControl : virtual public cBoarder, public cResetWaitControlState {
public:
    void gainFocus(int previous);
    void loseFocus(int next);
    void update(const tControlCmd& cmd);
};

// 0x690 (control state 7). Size 0x10.
class cGate2BaseControl : virtual public cBoarder {
public:
    void gainFocus(int previous);
    void update(const tControlCmd& cmd);
};

// 0x800 (control state 21). Size 0x10.
class cLessonWaitControl : virtual public cBoarder, private cLessonWaitControlState {
public:
    void gainFocus(int previous);
    void update(const tControlCmd& cmd);
};

// 0x6A0 (control state 8). Size 0x20.
class cGateAnticipateControl : virtual public cBoarder, private cGateAnticipateControlState {
public:
    void gainFocus(int previous);
    void loseFocus(int next);
    void update(const tControlCmd& cmd);
};

// 0x6C0 (control state 9). Size 0x10.
class cGateLaunchControl : virtual public cBoarder {
public:
    void gainFocus(int previous);
    void update(const tControlCmd& cmd);
};

// 0x6D0 (control state 10). Size 0x10.
class cJumpControl : virtual public cBoarder {
public:
    void loseFocus(int next);
    void update(const tControlCmd& cmd);
};

// 0x6E0 (control state 11). Size 0x10.
class cLandHardControl : virtual public cBoarder {
public:
    void gainFocus(int previous);
    void loseFocus(int next);
    void update(const tControlCmd& cmd);
};

// 0x6F0 (control state 12). Size 0x10.
class cLandNormalControl : virtual public cBoarder, private cLandNormalControlState {
public:
    void gainFocus(int previous);
    void loseFocus(int next);
    void update(const tControlCmd& cmd);
    // Descriptive name: how deep to go down for a landing, by the speed into the ground.
    void setLandCrouch(float speed);
};

// 0x700 (control state 13). Size 0x10.
class cNaturalAirControl : virtual public cBoarder, private cNaturalAirControlState {
public:
    void gainFocus(int previous);
    void update(const tControlCmd& cmd);
};

// 0x710 (control state 14). Size 0x10.
class cPrewindControl : virtual public cBoarder, private cPrewindControlState {
public:
    // Descriptive names: the state is a private base in retail, and the riders' code reads it.
    int isAborted() const { return IsAborted; }
    void setAborted(int value) { IsAborted = value; }

    void gainFocus(int previous);
    void loseFocus(int next);
    void update(const tControlCmd& cmd);
    // Descriptive name: starts the animation for the direction of the prewind.
    void playPrewindAnim();
    // Descriptive name: moves one of the two prewind values towards its target, faster for a better rider.
    void slidePrewind(float target, int isReversed, tBoarderValue* value, float rate);
};

// 0x720 (control state 15). Size 0x20.
class cRailSlideControl : virtual public cBoarder, private cRailSlideControlState {
public:
    void gainFocus(int previous);
    void loseFocus(int next);
    void update(const tControlCmd& cmd);
    // Descriptive name: starts the animation for the way the rider now stands on the rail, when a turn is done.
    void updateTurn();
    // Descriptive name: turns the rider a quarter on the rail to one side, with its animation.
    void turnOnRail(int side);
    // Descriptive name: turns the rider's front to the back: flips the rider, the heading and the stick values.
    void changeFakie();
};

// 0x740 (control state 16). Size 0x80.
class cSpinControl : virtual public cBoarder, public cSpinControlState {
public:
    void gainFocus(int previous);
    void loseFocus(int next);
    void update(const tControlCmd& cmd);
    // Descriptive name: starts the animation that ends the present one of a spin or flip.
    void playOutOfSpinAnim();
    // Descriptive name: starts a spin during a grab in the direction of the stick, if there is one.
    int startGrabSpin(const tControlCmd& cmd);
};

// 0x7C0 (control state 17). Size 0x10.
class cSitAndWaitControl : virtual public cBoarder {
public:
    void update(const tControlCmd& cmd);
};

// 0x7D0 (control state 18). Size 0x10.
class cGetupFromSitControl : virtual public cBoarder {
public:
    void update(const tControlCmd& cmd);
};

// 0x7E0 (control state 19). Size 0x10.
class cWipeOutControl : virtual public cBoarder {
public:
    void gainFocus(int previous);
    void loseFocus(int next);
    void update(const tControlCmd& cmd);
};

// 0x7F0 (control state 20). Size 0x10.
class cWipeOutRecoverControl : virtual public cBoarder {
public:
    void loseFocus(int next);
    void update(const tControlCmd& cmd);
};

// The rider's handler (RTTI name; type-info function 0x11F628, vtable 0x3661F0; cPlayer and cComputer derive from it).
// Its type-info record at 0x3677D8 lists the bases with their offsets; the last one, the bucket node, is at 0x82C.
// Its counterpart in SSX 3 is cRiderHandler. Size 0x860 without the rider.
class cBoarderHandler : virtual public cBoarder,
                        public cBoarderRender,
                        public cAirMotion,
                        public cGroundMotion,
                        public cRailSlideMotion,
                        public cStaticMotion,
                        public cWipeOutMotion,
                        public cWipeOutRecoverMotion,
                        public cVoidControl,
                        public cBumpControl,
                        public cCruiseControl,
                        public cChangeFakieControl,
                        public cFakieCruiseControl,
                        public cFinishLineControl,
                        public cGate2BaseControl,
                        public cGateAnticipateControl,
                        public cGateLaunchControl,
                        public cJumpControl,
                        public cLandHardControl,
                        public cLandNormalControl,
                        public cNaturalAirControl,
                        public cPrewindControl,
                        public cRailSlideControl,
                        public cSpinControl,
                        public cSitAndWaitControl,
                        public cGetupFromSitControl,
                        public cWipeOutControl,
                        public cWipeOutRecoverControl,
                        public cLessonWaitControl,
                        public cResetWaitControl {
public:
    // ONLINE: the game makes its riders in memory of zeroes (MEMF_ZERO), and goes by it.
    static void* operator new(size_t size)
    {
        void* memory = ::operator new(size, std::align_val_t(16));
        memset(memory, 0, size);
        return memory;
    }
    static void operator delete(void* memory) { ::operator delete(memory, std::align_val_t(16)); }

    cBoarderHandler();
    virtual void render() { renderEffects(); }
    virtual void update()
    {
        cBoarder::update();
    }
    void _setMotionState(int state);
    void _setControlState(eControlState state);
    void loseMotionState(int next);
    void gainMotionState(int previous);
    void loseControlState(eControlState next);
    void gainControlState(eControlState previous);
    void resolveMotion();
    void updateControl(const tControlCmd& cmd);
    // Descriptive name: draws what goes with the rider: the trails, the displays above the rider and the shadow.
    void renderEffects();
    // Descriptive name: hands a trail to the rider's sprays.
    void addTrail(const t4Vector& position, const t4Vector& velocity, const t4Vector& normal);
    // Descriptive name: hands a landing to the rider's sprays.
    void addLanding(float speed);
};

// The rider's members that need the whole of cBoarderHandler.
inline void cBoarder::setMotionState(int state)
{
    Handler->_setMotionState(state);
}

inline void cBoarder::setControlState(eControlState state)
{
    Handler->_setControlState(state);
}

// Descriptive name: What a surface's gravity is divided by for the force of the snow.
extern float kSnowForceDivisor;

} // namespace ssx::online::tricky::ride

#endif /* RIDE_AI_BOARDERHANDLER_H */
