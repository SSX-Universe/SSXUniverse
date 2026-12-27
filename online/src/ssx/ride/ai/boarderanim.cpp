// Copied from SSX (2000)'s decomp (ai/boarderanim.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "animation/animbank.h"
#include "ai/boarderanim.h"
#include "ai/boarderhandler.h"
#include "math/vector.h"
#include "math/eamath.h"
#include "math/matrix3.h"
#include "math/quat.h"
#include "outside.h"

namespace ssx::online::ssx1::ride {
// Descriptive file name (the real one isn't known): what drives the riders' animations.

// The hair's clips, by what the hair does (descriptive names, after the functions that start them).
enum eHairClip {
    kHairClip_BackwardSlow = 0,
    kHairClip_BackwardFast = 1,
    kHairClip_ForwardSlow = 2,
    kHairClip_ForwardFast = 3,
    kHairClip_SideNegative = 4,
    kHairClip_SidePositive = 5,
    kHairClip_Falling = 6,
    kHairClip_Rising = 7,
    kHairClip_Idle = 8,
    kNumHairClips = 9
};
struct tHairClips {
    /* 0x00 */ int Clips[kNumHairClips];
};
extern tHairClips kHairClips[];
extern tRiderSequenceInfo gHairSequenceDefault; // what a hair sequence's description starts as

extern const int kStartRandomOf3Clips[];
extern const int kStartRandom2By3Clips[][3];
extern const int kStartRandom3By2Clips[][2];
extern const int kStartRandomOf5Clips[];
extern const int kTurnClips[3][4];
extern const int kTurnAlpineClips[][6];
extern const int kRailClips[6][5];
extern const int kPrewindClips[10][5];

static inline void setBlendWeight(cBoarderSequence* state, int layer, float weight)
{
    state->Weights[layer] = weight;
}

// Puts a layer's clip the given part of the way through.
static inline void setClipPosition(cBoarderSequence* state, int layer, float part)
{
    float frame = part * static_cast<float>(static_cast<int>(state->Anims[layer]->Frames->Count) - 1);
    state->Frames[layer] = frame < 0.0f ? 0.0f : frame;
}

void setStateClip(cBoarderSequence* state, int layer, int clip);
void advanceClipState(cBoarderSequence* state, float weight);
extern float gPortAnimStep; // PORT: the step of the update that is running (animation/animblend)

unsigned int _AIrand(); // a random number

static tJointAngles gBlendJointAngles[22];

// The mesh of the rider's model that a clip's part poses, -1 for none: cBoarderModel::getPartMesh in line.
static inline int findPartMesh(const cBoarder* rider, int part)
{
    ASSERT(part < 0x11);
    return rider->Model.PartMeshes[part];
}

// What updateBoarderPose hands the pose blend: a state and its layers' clips.
static inline int getPart(tSequenceAnim* clip)
{
    ASSERT(clip->Frames->PartId < 0x11);
    return clip->Frames->PartId;
}
struct tPoseBlend {
    /* 0x00 */ cSkelSequence* State; // a cBoarderSequence
    /* 0x04 */ cBoarderSequence* Previous;
    /* 0x08 */ cBoarderSequence* Next;
    /* 0x0C */ int Count;
    /* 0x10 */ tSequenceAnim* Entries[3];

    cBoarderSequence* sequence() const { return static_cast<cBoarderSequence*>(State); }
    void add(tSequenceAnim* clip)
    {
        ASSERT(Count < 3);
        Entries[Count] = clip;
        Count++;
    }
};

// Fills a new sequence in: its one clip, the frame it starts at and the frame it stops at (a clip point each), and
// whether it loops.
int cSequenceStart::initSequence(cBoarderSequence* state, cSkelSequenceList* list, int id, int offset, int start,
                                 const tRiderSequenceInfo* desc)
{
    state->HasExpireRule = 1;
    state->Id = id;
    state->IsPlaying = 1;
    state->Category = desc->AnimCategory;
    setStateClip(state, 0, desc->Anim);
    state->Count = 1;
    state->Variant = 0;
    if (desc->Flags & kSequence_HasUpdateRule) {
        state->HasUpdateRule = 1;
    }
    if (desc->Flags & kSequence_Loops) {
        state->IsLooping = 1;
    }
    cAnimPlayer* player = state->Rider->RiderAnim;
    state->IsFlipped = player->IsFlipped;
    state->HeadingOffset = player->HeadingOffset;
    state->GraftingMask = player->GraftingMask;
    int frame = 0;
    switch (start) {
    case kClipPoint_Event3:
        frame = state->Anims[0]->Frames->EventFrames[3];
        break;
    case kClipPoint_Event4:
        frame = state->Anims[0]->Frames->EventFrames[4];
        break;
    case kClipPoint_Event5:
        frame = state->Anims[0]->Frames->EventFrames[5];
        break;
    case kClipPoint_Event6:
        frame = state->Anims[0]->Frames->EventFrames[6];
        break;
    case kClipPoint_Start:
        break;
    case kClipPoint_End:
        frame = static_cast<int>(state->Anims[0]->Frames->Count) - 1;
        break;
    case kClipPoint_Event1:
        frame = state->Anims[0]->Frames->EventFrames[1];
        break;
    }
    frame += offset;
    float first = frame;
    if (first < 0.0f) {
        state->Frames[0] = 0.0f;
    } else {
        state->Frames[0] = first;
    }
    state->FrameRateFactor = player->FrameRateFactor;
    ASSERT(player);
    switch (desc->Flags >> kSequence_HoldShift & kSequence_HoldMask) {
    case kClipPoint_Event3:
        state->HoldFrame = state->Anims[0]->Frames->EventFrames[3];
        break;
    case kClipPoint_Event4:
        state->HoldFrame = state->Anims[0]->Frames->EventFrames[4];
        break;
    case kClipPoint_Event5:
        state->HoldFrame = state->Anims[0]->Frames->EventFrames[5];
        break;
    case kClipPoint_Event6:
        state->HoldFrame = state->Anims[0]->Frames->EventFrames[6];
        break;
    case kClipPoint_Start:
        state->HoldFrame = 0;
        break;
    case kClipPoint_End:
        state->HoldFrame = static_cast<int>(state->Anims[0]->Frames->Count) - 1;
        break;
    case kClipPoint_Event1:
        state->HoldFrame = state->Anims[0]->Frames->EventFrames[1];
        break;
    }
    return id;
}

// Puts the sequence in the list and fades the others out, as its flags say. One on top of the others
// (kAnimCategory_Extra) leaves them alone. Every caller passes 1 for insert; with 0 it isn't put in. Returns the id,
// or kAID_None when it can't be played now.
int cSequenceStart::addSequence(cBoarderSequence* state, cSkelSequenceList* list, int id,
                                const tRiderSequenceInfo* desc, int insert)
{
    int frames = 0;
    if (desc->AnimCategory == kAnimCategory_Extra) {
        crossFadeClipState(list, state, 0);
        int left = getClipStateFramesLeft(state);
        state->Weight = 0.0f;
        fadeInClipState(state, left);
        return id;
    }
    switch (desc->Flags >> kSequence_FadeShift & kSequence_FadeMask) {
    case 0:
        list->ring()->removeAll();
        break;
    case kSequence_Fades >> kSequence_FadeShift:
        list->clearAllExpireRules();
        frames = getClipStateFramesLeft(state);
        ASSERT(frames);
        state->Weight = 0.0f;
        break;
    case kSequence_FadesIfFree >> kSequence_FadeShift:
        if (getMinFramesLeft(list) < 0) {
            state->release();
            return kAID_None;
        }
        list->clearAllExpireRules();
        frames = getClipStateFramesLeft(state);
        if (frames < 0) {
            list->ring()->removeAll();
            crossFadeClipState(list, state, 0);
            return id;
        }
        state->Weight = 0.0f;
        break;
    }
    if (insert) {
        cBoarderSequence* previous = list->findState(state->Id);
        if (previous && desc->AnimCategory != kAnimCategory_Grab) {
            list->fadeOutAll(3);
            fadeInClipState(previous, 3);
            state->release();
        } else {
            crossFadeClipState(list, state, frames);
        }
    }
    return id;
}

int cStartGateStart::start(cBoarderSequence* state, cSkelSequenceList* list, int id, int offset, int start,
                       const tRiderSequenceInfo* desc)
{
    initSequence(state, list, id, offset, start, desc);
    return addSequence(state, list, id, desc, 1);
}

int cStartCruise::start(cBoarderSequence* state, cSkelSequenceList* list, int id, int offset, int start,
                        const tRiderSequenceInfo* desc)
{
    initSequence(state, list, id, offset, start, desc);
    return addSequence(state, list, id, desc, 1);
}

// Goes on with the gate start's clip from the frame that was reached.
int cStartFromFrame::start(cBoarderSequence* state, cSkelSequenceList* list, int id, int offset, int start,
                           const tRiderSequenceInfo* desc)
{
    float frame = 0.0f;
    cBoarderSequence* current = list->findState(0);
    if (current) {
        frame = current->Frames[0];
        list->ring()->removeNode(current->ring());
    }
    initSequence(state, list, id, offset, start, desc);
    setStateClip(state, 0, 0x3A);
    state->Count = 1;
    if (frame < 0.0f) {
        state->Frames[0] = 0.0f;
    } else {
        state->Frames[0] = frame;
    }
    return addSequence(state, list, id, desc, 1);
}

// One of three landings.
int cStartRandomOf3::start(cBoarderSequence* state, cSkelSequenceList* list, int id, int offset, int start,
                           const tRiderSequenceInfo* desc)
{
    initSequence(state, list, id, offset, start, desc);
    int choice = _AIrand() % 3;
    state->Variant = choice;
    setStateClip(state, 0, kStartRandomOf3Clips[choice]);
    return addSequence(state, list, id, desc, 1);
}

// A small, middle or large bobble: one of two each (the two large ones are the same).
int cStartRandom2By3::start(cBoarderSequence* state, cSkelSequenceList* list, int id, int offset, int start,
                            const tRiderSequenceInfo* desc)
{
    initSequence(state, list, id, offset, start, desc);
    int choice = state->Variant = _AIrand() % 2;
    if (id == kAID_R_BOBBLESM) {
        setStateClip(state, 0, kStartRandom2By3Clips[choice][0]);
    } else if (id == kAID_R_BOBBLEM) {
        setStateClip(state, 0, kStartRandom2By3Clips[choice][1]);
    } else {
        setStateClip(state, 0, kStartRandom2By3Clips[choice][2]);
    }
    return addSequence(state, list, id, desc, 1);
}

// A push or an elbow: one of three each.
int cStartRandom3By2::start(cBoarderSequence* state, cSkelSequenceList* list, int id, int offset, int start,
                            const tRiderSequenceInfo* desc)
{
    initSequence(state, list, id, offset, start, desc);
    int choice = _AIrand() % 3;
    state->Variant = choice;
    if (id == kAID_R_PUSHTS) {
        setStateClip(state, 0, kStartRandom3By2Clips[choice][0]);
    } else {
        setStateClip(state, 0, kStartRandom3By2Clips[choice][1]);
    }
    return addSequence(state, list, id, desc, 1);
}

// One of five cheers.
int cStartRandomOf5::start(cBoarderSequence* state, cSkelSequenceList* list, int id, int offset, int start,
                           const tRiderSequenceInfo* desc)
{
    initSequence(state, list, id, offset, start, desc);
    int choice = _AIrand() % 5;
    state->Variant = choice;
    setStateClip(state, 0, kStartRandomOf5Clips[choice]);
    return addSequence(state, list, id, desc, 1);
}

// The alpine board has a clip of its own for riding a rail in fakie.
int cStartByBoard::start(cBoarderSequence* state, cSkelSequenceList* list, int id, int offset, int start,
                         const tRiderSequenceInfo* desc)
{
    initSequence(state, list, id, offset, start, desc);
    if (state->Rider->BoardKind == kBoard_Alpine) {
        setStateClip(state, 0, 0x95);
    } else {
        setStateClip(state, 0, 0x92);
    }
    return addSequence(state, list, id, desc, 1);
}

int cStartPlain::start(cBoarderSequence* state, cSkelSequenceList* list, int id, int offset, int start,
                       const tRiderSequenceInfo* desc)
{
    initSequence(state, list, id, offset, start, desc);
    return addSequence(state, list, id, desc, 1);
}

int cStartHair::start(cBoarderSequence* state, cSkelSequenceList* list, int id, int offset, int start,
                      const tRiderSequenceInfo* desc)
{
    initSequence(state, list, id, offset, start, desc);
    return addSequence(state, list, id, desc, 1);
}

// The frame goes by the rider's AirCycle, not by the time.
void cUpdateAirCycle::update(cBoarderSequence* state)
{
    float amount = state->Rider->AirCycle.X;
    setStateClip(state, 0, 0x42);
    float frame = static_cast<float>(static_cast<int>(state->Anims[0]->Frames->Count) - 1) * amount;
    if (frame < 0.0f) {
        state->Frames[0] = 0.0f;
    } else {
        state->Frames[0] = frame;
    }
    state->Count = 1;
    state->Weights[0] = 1.0f;
}

// Mixes a clip of turning in the air with one of tilting, by how much of each the player asks for; how far on each
// clip is goes by the same.
void cUpdateAirAdjust::update(cBoarderSequence* state)
{
    cBoarder* rider = state->Rider;
    float x = rider->AirTurn.X;
    float y = rider->AirTilt.X;
    float weight;
    float across;
    if (x == 0.0f && y == 0.0f) {
        weight = 1.0f;
        across = EA::Math::fAbs(y);
    } else {
        float absX = EA::Math::fAbs(x);
        float absY = EA::Math::fAbs(y);
        weight = absX / (absX + absY);
        across = absY;
    }
    if (rider->IsRidingFakie != 0) {
        x = -x;
    }
    if (x < 0.0f) {
        setStateClip(state, 0, 0x1D);
    } else {
        setStateClip(state, 0, 0x1E);
    }
    if (y < 0.0f) {
        setStateClip(state, 1, 0x1B);
    } else {
        setStateClip(state, 1, 0x1C);
    }
    float frame = fabsf(x) * static_cast<float>(static_cast<int>(state->Anims[0]->Frames->Count) - 1);
    if (frame < 0.0f) {
        state->Frames[0] = 0.0f;
    } else {
        state->Frames[0] = frame;
    }
    frame = across * static_cast<float>(static_cast<int>(state->Anims[1]->Frames->Count) - 1);
    if (frame < 0.0f) {
        state->Frames[1] = 0.0f;
    } else {
        state->Frames[1] = frame;
    }
    state->Weights[0] = weight;
    state->Weights[1] = 1.0f - weight;
    state->Count = 2;
}

// Mixes the upright and the crouched clip by the crouch, and keeps them equally far on.
void cUpdateSwitch::update(cBoarderSequence* state)
{
    float amount = state->Rider->Crouch.X;
    setStateClip(state, 0, 0x65);
    state->Count = 1;
    state->Weights[0] = 1.0f - amount;
    advanceClipState(state, gPortAnimStep);
    setStateClip(state, 1, 0x8B);
    state->Weights[1] = amount;
    int count = state->Anims[1]->Frames->Count;
    float progress = getClipStateProgress(state);
    float frame = static_cast<float>(count - 1) * progress;
    if (frame < 0.0f) {
        state->Frames[1] = 0.0f;
    } else {
        state->Frames[1] = frame;
    }
    state->Count = 2;
}

// Mixes the riding clips by the lean, the crouch and the brake. Whenever the rider goes over to the other side, he
// picks one of three styles again.
void cUpdateTurn::update(cBoarderSequence* state)
{
    cBoarder* rider = state->Rider;
    float x = rider->Lean.X;
    float y = rider->Brake.X;
    float across = EA::Math::fAbs(x);
    float along = EA::Math::fAbs(y);
    float blend = rider->Crouch.X;
    if (rider->IsRidingFakie != 0) {
        y = -y;
        x = -x;
    }
    float margin = -rider->Lean.Y * TICK_DT;
    float target = rider->Lean.Z;
    float near;
    if (target + margin < x) {
        near = x - margin;
    } else if (x < target - margin) {
        near = x + margin;
    } else {
        near = target;
    }
    if (near * x < 0.0f) {
        state->Variant = _AIrand() % 3;
    }
    int choice = state->Variant;
    if (x == 0.0f && along == 0.0f) {
        state->Weights[0] = 1.0f - blend;
        state->Weights[1] = blend;
        state->Count = 2;
        setStateClip(state, 0, 0x6A);
        setStateClip(state, 1, 0x6B);
        state->IsLooping = 1;
        advanceClipState(state, gPortAnimStep);
        return;
    }
    if (along == 0.0f) {
        state->Weights[0] = 1.0f - blend;
        state->Weights[1] = blend;
        state->Count = 2;
        if (0.0f < x) {
            setStateClip(state, 0, kTurnClips[choice][1]);
            setStateClip(state, 1, kTurnClips[choice][3]);
        } else {
            setStateClip(state, 0, kTurnClips[choice][0]);
            setStateClip(state, 1, kTurnClips[choice][2]);
        }
        setClipPosition(state, 0, across);
        setClipPosition(state, 1, across);
    } else {
        ASSERT(blend == 0.0f);
        state->Weights[0] = 1.0f - along;
        state->Weights[1] = along;
        state->Count = 2;
        if (0.0f < x) {
            setStateClip(state, 0, kTurnClips[choice][1]);
        } else {
            setStateClip(state, 0, kTurnClips[choice][0]);
        }
        if (0.0f < y) {
            setStateClip(state, 1, 0x64);
        } else {
            setStateClip(state, 1, 0x63);
        }
        setClipPosition(state, 0, across);
        setClipPosition(state, 1, along);
    }
}

// The same for the alpine board. The crouch is in two halves with a clip between the upright and the crouched one,
// so it has six clips for each style.
void cUpdateTurnAlpine::update(cBoarderSequence* state)
{
    cBoarder* rider = state->Rider;
    float x = rider->Lean.X;
    float y = rider->Brake.X;
    float across = EA::Math::fAbs(x);
    float along = EA::Math::fAbs(y);
    float blend = rider->Crouch.X;
    if (rider->IsRidingFakie != 0) {
        y = -y;
        x = -x;
    }
    float margin = -rider->Lean.Y * TICK_DT;
    float target = rider->Lean.Z;
    float near;
    if (target + margin < x) {
        near = x - margin;
    } else if (x < target - margin) {
        near = x + margin;
    } else {
        near = target;
    }
    if (near * x < 0.0f) {
        state->Variant = _AIrand() % 3;
    }
    int choice = state->Variant;
    if (x == 0.0f && along == 0.0f && (blend == 1.0f || blend == 0.0f)) {
        state->Weights[0] = 1.0f;
        if (blend == 0.0f) {
            setStateClip(state, 0, 0x6A);
        } else {
            setStateClip(state, 0, 0x6B);
        }
        state->Count = 1;
        state->IsLooping = 1;
        advanceClipState(state, gPortAnimStep);
        return;
    }
    if (along == 0.0f) {
        float amount = blend + blend;
        if (blend < 0.5f) {
            state->Weights[0] = 1.0f - amount;
            state->Weights[1] = amount;
            if (0.0f < x) {
                setStateClip(state, 0, kTurnAlpineClips[choice][1]);
                setStateClip(state, 1, kTurnAlpineClips[choice][5]);
            } else {
                setStateClip(state, 0, kTurnAlpineClips[choice][0]);
                setStateClip(state, 1, kTurnAlpineClips[choice][4]);
            }
        } else {
            float amount = blend + blend;
            state->Weights[0] = 2.0f - amount;
            state->Weights[1] = amount - 1.0f;
            if (0.0f < x) {
                setStateClip(state, 0, kTurnAlpineClips[choice][5]);
                setStateClip(state, 1, kTurnAlpineClips[choice][3]);
            } else {
                setStateClip(state, 0, kTurnAlpineClips[choice][4]);
                setStateClip(state, 1, kTurnAlpineClips[choice][2]);
            }
        }
        state->Count = 2;
        setClipPosition(state, 0, across);
        setClipPosition(state, 1, across);
    } else {
        ASSERT(blend == 0.0f);
        state->Weights[0] = 1.0f - along;
        state->Weights[1] = along;
        state->Count = 2;
        if (0.0f < x) {
            setStateClip(state, 0, kTurnAlpineClips[choice][1]);
        } else {
            setStateClip(state, 0, kTurnAlpineClips[choice][0]);
        }
        if (0.0f < y) {
            setStateClip(state, 1, 0x64);
        } else {
            setStateClip(state, 1, 0x63);
        }
        setClipPosition(state, 0, across);
        setClipPosition(state, 1, along);
    }
}

void cUpdateNoneAlpine::update(cBoarderSequence* state)
{
}

// Plays at the usual speed again once the clip is past its event 1.
void cUpdateHoldMark::update(cBoarderSequence* state)
{
    advanceClipState(state, gPortAnimStep);
    if (state->Anims[0]->Frames->EventFrames[1] < state->Frames[0]) {
        state->FrameRateFactor = 1.0f;
    }
}

// The frame goes by how far he rocks in the start gate.
void cUpdateGateRock::update(cBoarderSequence* state)
{
    float frame = (1.0f - state->Rider->GateRock.X) *
                  static_cast<float>(state->Anims[0]->Frames->EventFrames[1] - 1);
    if (frame < 0.0f) {
        state->Frames[0] = 0.0f;
    } else {
        state->Frames[0] = frame;
    }
}

// The frame goes by the crouch.
void cUpdateCrouch::update(cBoarderSequence* state)
{
    float frame = state->Rider->Crouch.X *
                  static_cast<float>(static_cast<int>(state->Anims[0]->Frames->Count) - 1);
    if (frame < 0.0f) {
        state->Frames[0] = 0.0f;
    } else {
        state->Frames[0] = frame;
    }
}

// Adds one direction's clip to the blend: its share falls off over an eighth of a turn.
#define ADD_BLEND_LAYER(clip, offset)                                                                              \
    setStateClip(state, layer, clip);                                                                             \
    setClipPosition(state, layer, weight);                                                                         \
    setBlendWeight(state, layer++, (0.785398185f - EA::Math::fAbs(offset)) / 0.785398185f);

// Blends the clips of the two directions, of eight, that the rider's stick is between.
void cUpdatePrewind::update(cBoarderSequence* state)
{
    cBoarder* rider = state->Rider;
    float x = rider->PrewindSpin.X;
    int surface = rider->RailslideMode;
    float blend = rider->Crouch.X;
    float y = rider->PrewindFlip.X;
    if (x == 0.0f && y == 0.0f) {
        setStateClip(state, 0, kPrewindClips[0][surface]);
        state->Weights[0] = 1.0f - blend;
        setStateClip(state, 1, kPrewindClips[1][surface]);
        state->Weights[1] = blend;
        setClipPosition(state, 1, blend);
        state->Count = 2;
        return;
    }
    float angle;
    if (rider->IsRidingFakie != 0) {
        angle = EA::Math::fATan2(-y, -x);
    } else {
        angle = EA::Math::fATan2(y, x);
    }
    float folded = EA::Math::fATan2(EA::Math::fAbs(y), EA::Math::fAbs(x));
    float scale;
    if (folded > 0.785398185f) {
        scale = fCos(1.57079637f - folded);
    } else {
        scale = fCos(folded);
    }
    float weight = 0.0f;
    if (scale > 0.0f) {
        weight = EA::Math::fSqrt(y * y + x * x) * scale;
    }
    int layer = 0;
    if (angle > 2.35619450f) {
        ADD_BLEND_LAYER(kPrewindClips[2][surface], angle - 3.14159274f)
    }
    if (angle < -2.35619450f) {
        ADD_BLEND_LAYER(kPrewindClips[2][surface], angle + 3.14159274f)
    }
    if (angle > 1.57079637f && angle < 3.14159274f) {
        ADD_BLEND_LAYER(kPrewindClips[3][surface], angle - 2.35619450f)
    }
    if (angle > 0.785398185f && angle < 2.35619450f) {
        ADD_BLEND_LAYER(kPrewindClips[4][surface], angle - 1.57079637f)
    }
    if (angle > 0.0f && angle < 1.57079637f) {
        ADD_BLEND_LAYER(kPrewindClips[5][surface], angle - 0.785398185f)
    }
    if (angle > -0.785398185f && angle < 0.785398185f) {
        ADD_BLEND_LAYER(kPrewindClips[6][surface], angle)
    }
    if (angle > -1.57079637f && angle < 0.0f) {
        ADD_BLEND_LAYER(kPrewindClips[7][surface], angle + 0.785398185f)
    }
    if (angle > -2.35619450f && angle < -0.785398185f) {
        ADD_BLEND_LAYER(kPrewindClips[8][surface], angle + 1.57079637f)
    }
    if (angle > -3.14159274f && angle < -1.57079637f) {
        ADD_BLEND_LAYER(kPrewindClips[9][surface], angle + 2.35619450f)
    }
    ASSERT(layer < 4);
    state->Count = layer;
}

// Mixes the upright and the crouched clip of the rail by the crouch, for the side he leans to.
void cUpdateRail::update(cBoarderSequence* state)
{
    cBoarder* rider = state->Rider;
    int board = rider->BoardKind;
    int surface = rider->RailslideMode;
    if (board == kBoard_Alpine && surface == board) { // that is kRSM_Fakie: both are 2
        state->Weights[0] = 1.0f;
        setStateClip(state, 0, 0x95);
        state->Count = 1;
        state->IsLooping = 1;
        advanceClipState(state, gPortAnimStep);
        return;
    }
    float x = rider->Lean.X;
    float across = EA::Math::fAbs(x);
    float crouch = rider->Crouch.X;
    state->Weights[0] = 1.0f - crouch;
    state->Weights[1] = crouch;
    state->Count = 2;
    if (across == 0.0f || surface == kRSM_Riding || surface == kRSM_Fakie) {
        setStateClip(state, 0, kRailClips[4][surface]);
        setStateClip(state, 1, kRailClips[5][surface]);
        state->IsLooping = 1;
        advanceClipState(state, gPortAnimStep);
    } else {
        if (0.0f < x) {
            setStateClip(state, 0, kRailClips[0][surface]);
            setStateClip(state, 1, kRailClips[1][surface]);
        } else {
            setStateClip(state, 0, kRailClips[2][surface]);
            setStateClip(state, 1, kRailClips[3][surface]);
        }
        setClipPosition(state, 0, across);
        setClipPosition(state, 1, across);
    }
}

void cUpdateNone::update(cBoarderSequence* state)
{
}

// The frame goes by how far he has straightened up from the crouch.
void cUpdateTakeoff::update(cBoarderSequence* state)
{
    float frame = (1.0f - state->Rider->Crouch.X) *
                  static_cast<float>(static_cast<int>(state->Anims[0]->Frames->Count) - 1);
    if (frame < 0.0f) {
        state->Frames[0] = 0.0f;
    } else {
        state->Frames[0] = frame;
    }
}

int cExpireIntoFakieCruise::expire(cBoarderSequence* state, cSkelSequenceList* list, int id)
{
    list->ring()->removeNode(state->ring());
    return state->Rider->RiderAnim->play(kAID_R_FAKIECRUISE, 0, kClipPoint_Start);
}

int cExpireIntoGateBreathe::expire(cBoarderSequence* state, cSkelSequenceList* list, int id)
{
    list->ring()->removeNode(state->ring());
    return state->Rider->RiderAnim->play(kAID_StartGateBreatheCycle, 0, kClipPoint_Start);
}

int cExpireIntoGateReady::expire(cBoarderSequence* state, cSkelSequenceList* list, int id)
{
    list->ring()->removeNode(state->ring());
    return state->Rider->RiderAnim->play(kAID_StartGateReadyCycle, 0, kClipPoint_Start);
}

int cExpireIntoGate2Base::expire(cBoarderSequence* state, cSkelSequenceList* list, int id)
{
    list->ring()->removeNode(state->ring());
    return state->Rider->RiderAnim->play(kAID_G_GATE2BASE, 0, kClipPoint_Start);
}

// The clip is taken out of the list and the rider goes back to his riding, with no lean, brake or crouch left.
int cExpireIntoCruiseReset::expire(cBoarderSequence* state, cSkelSequenceList* list, int id)
{
    list->ring()->removeNode(state->ring());
    cBoarder* rider = state->Rider;
    rider->Lean.clear();
    rider->Brake.clear();
    rider->Crouch.clear();
    return rider->RiderAnim->play(kAID_RL_BASECYCLEFAST, 0, kClipPoint_Start);
}

int cExpireIntoJump2Go::expire(cBoarderSequence* state, cSkelSequenceList* list, int id)
{
    list->ring()->removeNode(state->ring());
    return state->Rider->RiderAnim->play(kAID_J_2GO, 0, kClipPoint_Start);
}

// Descriptive name: plays the animation that follows one. In line: written in place, GCC merges the equal calls.
static inline int startNext(cBoarderSequence* state, int clip) { return state->Rider->RiderAnim->play(clip, 0, kClipPoint_Start); }

int cExpireIntoSpinCycle::expire(cBoarderSequence* state, cSkelSequenceList* list, int current)
{
    int id = state->Id;
    list->ring()->removeNode(state->ring());
    if (id == kAID_A_INTOFLIPBWD) {
        id = startNext(state, kAID_A_FLIPCYCLEBWD);
    } else if (id == kAID_A_INTOFLIPFWD) {
        id = startNext(state, kAID_A_FLIPCYCLEFWD);
    } else if (id == kAID_A_INTOMISTYBS) {
        id = startNext(state, kAID_A_MISTYCYCLEBS);
    } else if (id == kAID_A_INTOMISTYFS) {
        id = startNext(state, kAID_A_MISTYCYCLEFS);
    } else if (id == kAID_A_INTORODEOBS) {
        id = startNext(state, kAID_A_RODEOCYCLEBS);
    } else if (id == kAID_A_INTORODEOFS) {
        id = startNext(state, kAID_A_RODEOCYCLEFS);
    } else if (id == kAID_A_INTOSPINBS) {
        id = startNext(state, kAID_A_SPINCYCLEBS);
    } else if (id == kAID_A_INTOSPINFS) {
        id = startNext(state, kAID_A_SPINCYCLEFS);
    } else if (id == kAID_RSA_FS_INTOBSROT) {
        id = startNext(state, kAID_A_SPINCYCLEBS);
    } else if (id == kAID_RSA_FS_INTOFSROT) {
        id = startNext(state, kAID_A_SPINCYCLEFS);
    } else if (id == kAID_RSA_FS_INTOFLIPFWD) {
        id = startNext(state, kAID_A_FLIPCYCLEFWD);
    } else if (id == kAID_RSA_FS_INTOFLIPBWD) {
        id = startNext(state, kAID_A_FLIPCYCLEBWD);
    } else if (id == kAID_RSA_BS_INTOBSROT) {
        id = startNext(state, kAID_A_SPINCYCLEBS);
    } else if (id == kAID_RSA_BS_INTOFSROT) {
        id = startNext(state, kAID_A_SPINCYCLEFS);
    } else if (id == kAID_RSA_BS_INTOFLIPFWD) {
        id = startNext(state, kAID_A_FLIPCYCLEFWD);
    } else if (id == kAID_RSA_BS_INTOFLIPBWD) {
        id = startNext(state, kAID_A_FLIPCYCLEBWD);
    } else if (id == kAID_RSA_INTOFSAIR) {
        id = startNext(state, kAID_J_AIRT2S);
    } else if (id == kAID_RSA_INTOBSAIR) {
        id = startNext(state, kAID_J_AIRT2S);
    }
    return id;
}

int cExpireIntoAir::expire(cBoarderSequence* state, cSkelSequenceList* list, int id)
{
    list->ring()->removeNode(state->ring());
    int result = state->Rider->RiderAnim->play(kAID_J_AIRT2S, 0, kClipPoint_Start);
    ASSERT(result != kAID_None);
    return result;
}

// After a tweak its grab again, from the event 1 of its clip on.
int cExpireUber::expire(cBoarderSequence* state, cSkelSequenceList* list, int id)
{
    cBoarder* rider = state->Rider;
    list->ring()->removeNode(state->ring());
    rider->RiderAnim->FrameRateFactor = state->FrameRateFactor;
    switch (id) {
    case kAID_TW_CANADIAN:
        return rider->RiderAnim->play(kAID_T_CANADIAN, 0, kClipPoint_Event1);
    case kAID_TW_CHICKENSALAD:
        return rider->RiderAnim->play(kAID_T_CHICKENSALAD, 0, kClipPoint_Event1);
    case kAID_TW_CRAIL:
        return rider->RiderAnim->play(kAID_T_CRAIL, 0, kClipPoint_Event1);
    case kAID_TW_CROSS:
        return rider->RiderAnim->play(kAID_T_CROSS, 0, kClipPoint_Event1);
    case kAID_TW_EXPERIMENT:
        return rider->RiderAnim->play(kAID_T_EXPERIMENT, 0, kClipPoint_Event1);
    case kAID_TW_FLYINGSQUIRREL:
        return rider->RiderAnim->play(kAID_T_FLYINGSQUIRREL, 0, kClipPoint_Event1);
    case kAID_TW_IGUANA:
        return rider->RiderAnim->play(kAID_T_IGUANA, 0, kClipPoint_Event1);
    case kAID_TW_INDY:
        return rider->RiderAnim->play(kAID_T_INDY, 0, kClipPoint_Event1);
    case kAID_TW_JAPAN:
        return rider->RiderAnim->play(kAID_T_JAPAN, 0, kClipPoint_Event1);
    case kAID_TW_LEIN:
        return rider->RiderAnim->play(kAID_T_LEIN, 0, kClipPoint_Event1);
    case kAID_TW_MELANCHOLY:
        return rider->RiderAnim->play(kAID_T_MELANCHOLY, 0, kClipPoint_Event1);
    case kAID_TW_METHOD:
        return rider->RiderAnim->play(kAID_T_METHOD, 0, kClipPoint_Event1);
    case kAID_TW_MUTE:
        return rider->RiderAnim->play(kAID_T_MUTE, 0, kClipPoint_Event1);
    case kAID_TW_NOSEGRAB:
        return rider->RiderAnim->play(kAID_T_NOSEGRAB, 0, kClipPoint_Event1);
    case kAID_TW_NUCLEAR:
        return rider->RiderAnim->play(kAID_T_NUCLEAR, 0, kClipPoint_Event1);
    case kAID_TW_ROASTBEEF:
        return rider->RiderAnim->play(kAID_T_ROASTBEEF, 0, kClipPoint_Event1);
    case kAID_TW_ROCKET:
        return rider->RiderAnim->play(kAID_T_ROCKET, 0, kClipPoint_Event1);
    case kAID_TW_SEATBELTAIR:
        return rider->RiderAnim->play(kAID_T_SEATBELTAIR, 0, kClipPoint_Event1);
    case kAID_TW_SKUNK:
        return rider->RiderAnim->play(kAID_T_SKUNK, 0, kClipPoint_Event1);
    case kAID_TW_SLOBAIR:
        return rider->RiderAnim->play(kAID_T_SLOBAIR, 0, kClipPoint_Event1);
    case kAID_TW_SPAGHETTI:
        return rider->RiderAnim->play(kAID_T_SPAGHETTI, 0, kClipPoint_Event1);
    case kAID_TW_STIFFY:
        return rider->RiderAnim->play(kAID_T_STIFFY, 0, kClipPoint_Event1);
    case kAID_TW_STALEFISH:
        return rider->RiderAnim->play(kAID_T_STALEFISH, 0, kClipPoint_Event1);
    case kAID_TW_STALEMASKY:
        return rider->RiderAnim->play(kAID_T_STALEMASKY, 0, kClipPoint_Event1);
    case kAID_TW_SWISSCHEESE:
        return rider->RiderAnim->play(kAID_T_SWISSCHEESE, 0, kClipPoint_Event1);
    case kAID_TW_TAILGRAB:
        return rider->RiderAnim->play(kAID_T_TAILGRAB, 0, kClipPoint_Event1);
    default:
        rider->RiderAnim->FrameRateFactor = 1.0f;
        return kAID_None;
    }
}

// Fades out over ten frames; when it is gone, returns the id of the first one left in the list.
int cExpireFade::expire(cBoarderSequence* state, cSkelSequenceList* list, int fallback)
{
    float amount = state->Weight;
    if (amount == 0.0f) {
        list->ring()->removeNode(state->ring());
        for (int i = 0; i < 10; i++) {
            cBoarderSequence* other = list->getNode(i);
            if (other) {
                return other->Id;
            }
        }
    }
    if (amount == 1.0f) {
        state->fadeOut(10);
    }
    return fallback;
}

// Rides on, with the alpine board in fakie.
int cExpireIntoCruiseByBoard::expire(cBoarderSequence* state, cSkelSequenceList* list, int id)
{
    cBoarder* rider = state->Rider;
    list->ring()->removeNode(state->ring());
    if (rider->BoardKind == kBoard_Alpine) {
        return rider->RiderAnim->play(kAID_R_FAKIECRUISE, 0, kClipPoint_Start);
    }
    return rider->RiderAnim->play(kAID_RL_BASECYCLEFAST, 0, kClipPoint_Start);
}

int cExpireIntoCrunchCycle::expire(cBoarderSequence* state, cSkelSequenceList* list, int id)
{
    list->ring()->removeNode(state->ring());
    return state->Rider->RiderAnim->play(kAID_CC_CRUNCHCYCLE, 0, kClipPoint_Start);
}

int cExpireIntoFallingCycle::expire(cBoarderSequence* state, cSkelSequenceList* list, int id)
{
    list->ring()->removeNode(state->ring());
    return state->Rider->RiderAnim->play(kAID_F_FALLINGCYCLE, 0, kClipPoint_Start);
}

// Takes the sequence out; nothing follows it. Another one that is the player's current one stays that.
int cExpireNop::expire(cBoarderSequence* state, cSkelSequenceList* list, int current)
{
    int result = kAID_None;
    if (current != state->Id) {
        result = current;
    }
    list->ring()->removeNode(state->ring());
    return result;
}

// Writes its state to a frame of the replay.

// Reads its state back from a frame of the replay.

// A sequence of the pool, for this rider.
cBoarderSequence* cAnimPlayer::newSequence()
{
    cAnimBankMan* banks = &gAnimBankMan;
    cBoarderSequence* state = static_cast<cBoarderSequence*>(banks->Sequences.allocStateNode());
    state->Rider = Rider;
    return state;
}

// A frame: moves every sequence on, by its update object or by the time, and poses the model.
void cAnimPlayer::updateAnimation(float timeWarp)
{
    gPortAnimStep = timeWarp;
    cSkelSequenceList* list = &List;
    if (list->getCount()) {
        cBoarderSequence* end = List.end();
        for (cBoarderSequence* state = list->First.Next; state != end; state = state->Next) {
            if (state->HasUpdateRule) {
                cSequenceUpdate* handler = state->Update;
                if (handler) {
                    handler->update(state);
                }
            } else {
                advanceClipState(state, timeWarp);
            }
            ps2_ptr_cast<cSkelSequence*>(state)->cSkelSequence::advanceBlend();
        }
        setupAnimation();
    }
}

// Descriptive name: ends a sequence by its rule; returns the animation that plays then, kAID_None for none.
static inline int expireSequence(cBoarderSequence* state, cSkelSequenceList* list, int current)
{
    cSequenceExpire* handler = state->Expire;
    return handler ? handler->expire(state, list, current) : kAID_None;
}

void cAnimPlayer::expireAnimation()
{
    cSkelSequenceList* list = &List;
    if (list->getCount()) {
        cBoarderSequence* found[10];
        int count = 0;
        cBoarderSequence* end = List.end();
        for (cBoarderSequence* state = list->First.Next; state != end; state = state->Next) {
            if (state->HasExpired) {
                found[count++] = state;
            }
        }
        for (int i = 0; i < count; i++) {
            cBoarderSequence* state = found[i];
            if (state->HasExpireRule) {
                CurrentAnimID = expireSequence(state, &List, CurrentAnimID);
            } else {
                List.ring()->removeNode(state->ring());
            }
        }
    }
}

// Blends the clips of a layered state into one pose (the joints' angles, the extra offsets and the root's position),
// turns the root by the heading and, for a mirrored state, swaps the pose's sides.
void blendBoarderPose(tPoseBlend* blend)
{
    const int count = blend->Entries[0]->Frames->JointCount;
    int mirrored = blend->sequence()->IsFlipped;
    int bytes = count * 6;
    blend->sequence()->JointCount = count;
    char* position;
    char* angles;
    char* extra;
    sampleClipFrame(blend->Entries[0], blend->sequence()->Frames[0], &position, &angles, &extra);
    blend->sequence()->Position = *ps2_ptr_cast<t3Vector*>(position);
    if (extra) {
        MEM_copy(blend->sequence()->Extras, extra, count * sizeof(t3Vector));
        blend->sequence()->HasExtras = 1;
    }
    MEM_copy(gBlendJointAngles, angles, bytes);
    float total = blend->sequence()->Weights[0];
    for (int i = 1; i < blend->Count; i++) {
        float weight = blend->sequence()->Weights[i];
        if (weight != 0.0f) {
            sampleClipFrame(blend->Entries[i], blend->sequence()->Frames[i], &position, &angles, &extra);
            float sum = weight + total;
            float inverse = 1.0f / sum;
            float kept = total * inverse;
            float added = weight * inverse;
            total = sum;
            if (extra) {
                const t3Vector* offsets = ps2_ptr_cast<const t3Vector*>(extra);
                for (int j = 0; j < count; j++) {
                    blend->sequence()->Extras[j] = added * offsets[j] + kept * blend->sequence()->Extras[j];
                }
                blend->sequence()->HasExtras = 1;
            }
            blendAngleList(ps2_ptr_cast<tAngleSet*>(gBlendJointAngles),
                           ps2_ptr_cast<tAngleSet*>(angles), count, added);
            blend->sequence()->Position = added * *ps2_ptr_cast<t3Vector*>(position) +
                                          kept * blend->sequence()->Position;
            if (weight == 1.0f) {
                break;
            }
        }
    }
    if (static_cast<int>(blend->Entries[0]->Frames->PartId) < 2) {
        float whole = EA::Math::fFloor(blend->sequence()->HeadingOffset * 2607.5945f + 0.5f);
        gBlendJointAngles[0].Z += static_cast<int>(whole) & 0x3FFF;
    }
    t4Matrix matrix(1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f);
    matrix.rotate(t4Vector(0.0f, 0.0f, 1.0f, 0.0f), blend->sequence()->HeadingOffset);
    blend->sequence()->Position = as3Matrix(matrix) * blend->sequence()->Position;
    if (mirrored == 1 && static_cast<int>(blend->Entries[0]->Frames->PartId) < 2) {
        tJointAngles* source = gBlendJointAngles;
        tJointAngles* to = blend->sequence()->Joints;
        to->X = source[0].X;
        blend->sequence()->Position.Vector.Y = -blend->sequence()->Position.Vector.Y;
        to->Y = -source[0].Y;
        to->Z = -0x2000 - source[0].Z;
        if (count != 1) {
            to = &blend->sequence()->Joints[1];
            to->X = -0x2000 - source[1].X;
            to->Y = source[1].Y;
            to->Z = -0x2000 - source[1].Z;
            to = &blend->sequence()->Joints[2];
            to->X = -source[2].X;
            to->Y = -source[2].Y;
            to->Z = source[2].Z;
            to = &blend->sequence()->Joints[3];
            to->X = -source[3].X;
            to->Y = -source[3].Y;
            to->Z = source[3].Z;
            to = &blend->sequence()->Joints[4];
            to->X = -source[4].X;
            to->Y = -source[4].Y;
            to->Z = source[4].Z;
            to = &blend->sequence()->Joints[5];
            to->X = -0x2000 - source[9].X;
            to->Y = -source[9].Y;
            to->Z = source[9].Z;
            to = &blend->sequence()->Joints[6];
            to->X = 0x2000 - source[10].X;
            to->Y = source[10].Y;
            to->Z = -source[10].Z;
            to = &blend->sequence()->Joints[7];
            to->X = -source[11].X;
            to->Y = -source[11].Y;
            to->Z = source[11].Z;
            to = &blend->sequence()->Joints[8];
            to->X = -source[12].X;
            to->Y = -source[12].Y;
            to->Z = source[12].Z;
            to = &blend->sequence()->Joints[9];
            to->X = -0x2000 - source[5].X;
            to->Y = -source[5].Y;
            to->Z = source[5].Z;
            to = &blend->sequence()->Joints[10];
            to->X = 0x2000 - source[6].X;
            to->Y = source[6].Y;
            to->Z = -source[6].Z;
            to = &blend->sequence()->Joints[11];
            to->X = -source[7].X;
            to->Y = -source[7].Y;
            to->Z = source[7].Z;
            to = &blend->sequence()->Joints[12];
            to->X = -source[8].X;
            to->Y = -source[8].Y;
            to->Z = source[8].Z;
            to = &blend->sequence()->Joints[13];
            to->X = 0x2000 - source[16].X;
            to->Y = source[16].Y;
            to->Z = 0x2000 - source[16].Z;
            to = &blend->sequence()->Joints[14];
            to->X = -source[17].X;
            to->Y = -source[17].Y;
            to->Z = source[17].Z;
            to = &blend->sequence()->Joints[15];
            to->X = -source[18].X;
            to->Y = -source[18].Y;
            to->Z = source[18].Z;
            to = &blend->sequence()->Joints[16];
            to->X = 0x2000 - source[13].X;
            to->Y = source[13].Y;
            to->Z = 0x2000 - source[13].Z;
            to = &blend->sequence()->Joints[17];
            to->X = -source[14].X;
            to->Y = -source[14].Y;
            to->Z = source[14].Z;
            to = &blend->sequence()->Joints[18];
            to->X = -source[15].X;
            to->Y = -source[15].Y;
            to->Z = source[15].Z;
        }
    } else {
        MEM_copy(blend->sequence()->Joints, gBlendJointAngles, bytes);
    }
}

// Poses the rider's model from the sequences that play. A clip has a child clip for each part of the model that it
// moves; the parts are done one by one, each from that child of the sequence's clips.
void cAnimPlayer::setupAnimation()
{
    cSkelSequenceList* list = &List;
    if (!list->getCount()) {
        return;
    }
    ASSERT(list->getCount());
    cBoarderSequence* state = list->First.Next;
    cBoarderSequence* next;
    Rider->Model.resetPoses();
    for (; state != List.end(); state = next) {
        const tSequenceFrames* header = state->Anims[0]->Frames;
        next = state->Next;
        int parts = ps2_ptr_cast<const unsigned int*>(header)[3] >> 15 & 0xF; // Children
        int clips = state->Count;
        if (0.0f < state->Weight) {
            for (int child = 0; child < parts; child++) {
                tPoseBlend blend;
                state->HasExtras = 0;
                blend.Previous = state->Previous;
                blend.State = state;
                blend.Next = state->Next;
                blend.Count = 0;
                int part = getPart(state->Anims[0]->getChild(child));
                cBoarderModel* model = &Rider->Model;
                int index = findPartMesh(Rider, part);
                if (index >= 0) {
                    tBlendedPose* joint = &model->Poses[index];
                    for (int i = 0; i < clips; i++) {
                        blend.add(state->Anims[i]->getChild(child));
                    }
                    blendBoarderPose(&blend);
                    addAnimToPose(joint, state);
                    cSkelSequence* blended = blend.State;
                    blended->Previous = blend.Previous;
                    blended->Next = blend.Next;
                }
            }
        }
    }
    Rider->Model.applyPoseBlends();
}

// The clips' descriptions (gRiderSequenceInfo, at the end of the file) have one for each case of the switch below.

// Starts a sequence: its rules, then the start that belongs to its id, with its row of gRiderSequenceInfo. offset is
// in frames, from the clip point start.
int cRiderAnim::play(int id, int offset, int start)
{
    int result = kAID_None;
    cBoarderSequence* state = newSequence();
    state->Id = id;
    setHandlers(state);
    int category = kAnimCategory_AirCycle;
    switch (id) {
    case kAID_G_GATESTART:
        result = StartGateStart.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_G_GATESTART]);
        category = kAnimCategory_Scene;
        break;
    case kAID_GateLaunch:
        result = StartFromFrame.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_GateLaunch]);
        category = kAnimCategory_Scene;
        break;
    case kAID_G_GATE2BASE:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_G_GATE2BASE]);
        category = kAnimCategory_Scene;
        break;
    case kAID_SG_FREERIDEGU:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_SG_FREERIDEGU]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateIntoReady:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateIntoReady]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateReadyCycle:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateReadyCycle]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateArmsCrossed:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateArmsCrossed]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateCrouching:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateCrouching]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateEasyRock:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateEasyRock]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateHandsBehindBack:
        result = StartPlain.start(state, &List, id, offset, start,
                                  &gRiderSequenceInfo[kAID_StartGateHandsBehindBack]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateHandsOnHips:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateHandsOnHips]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateLeanOnKnees:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateLeanOnKnees]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateWeightShift:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateWeightShift]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateVisualization:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateVisualization]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateFreeRideAmbient:
        result = StartPlain.start(state, &List, id, offset, start,
                                  &gRiderSequenceInfo[kAID_StartGateFreeRideAmbient]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateArmCycle:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateArmCycle]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateBreatheCycle:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateBreatheCycle]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateSwayCycle:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateSwayCycle]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateBigWeightShiftCycle:
        result = StartPlain.start(state, &List, id, offset, start,
                                  &gRiderSequenceInfo[kAID_StartGateBigWeightShiftCycle]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateBoardSlideCycle:
        result = StartPlain.start(state, &List, id, offset, start,
                                  &gRiderSequenceInfo[kAID_StartGateBoardSlideCycle]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateFromBoardsSlideCycle:
        result = StartPlain.start(state, &List, id, offset, start,
                                  &gRiderSequenceInfo[kAID_StartGateFromBoardsSlideCycle]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateHandsOnHeadSwayCycle:
        result = StartPlain.start(state, &List, id, offset, start,
                                  &gRiderSequenceInfo[kAID_StartGateHandsOnHeadSwayCycle]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateToBoardSlideCycle:
        result = StartPlain.start(state, &List, id, offset, start,
                                  &gRiderSequenceInfo[kAID_StartGateToBoardSlideCycle]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateAdjustBinding:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateAdjustBinding]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateAdjustGloves:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateAdjustGloves]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateClapOnce:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateClapOnce]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateClick2Binding:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateClick2Binding]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateHerculesPose:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateHerculesPose]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateMilitarySalute:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateMilitarySalute]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateSwingArms:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateSwingArms]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateWave2Crowd:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateWave2Crowd]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateWave2Hands:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateWave2Hands]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateArmsUpStretch:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateArmsUpStretch]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateBackStretch:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateBackStretch]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateOneLegStretch:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateOneLegStretch]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateShoulderStretch:
        result = StartPlain.start(state, &List, id, offset, start,
                                  &gRiderSequenceInfo[kAID_StartGateShoulderStretch]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateSquatStretch:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateSquatStretch]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateTwist:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateTwist]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateTouchToes:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateTouchToes]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateTouchToes2:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateTouchToes2]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateChestTapTS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateChestTapTS]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateGunShotTS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateGunShotTS]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGatePointTS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGatePointTS]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateShowMusclesHS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateShowMusclesHS]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateWannaGoTS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateWannaGoTS]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateBrushOffHS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateBrushOffHS]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateBrushOffTS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateBrushOffTS]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateGetLostTS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateGetLostTS]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateHeadShakeHS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateHeadShakeHS]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateHeadShakeTS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateHeadShakeTS]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateWhatHS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateWhatHS]);
        category = kAnimCategory_Scene;
        break;
    case kAID_StartGateWhatTS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_StartGateWhatTS]);
        category = kAnimCategory_Scene;
        break;
    case kAID_RL_BASECYCLEFAST:
        result = StartCruise.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_RL_BASECYCLEFAST]);
        category = kAnimCategory_Cruise;
        break;
    case kAID_R_SWITCH:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_R_SWITCH]);
        category = kAnimCategory_Cruise;
        break;
    case kAID_R_UNSWITCH:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_R_UNSWITCH]);
        category = kAnimCategory_Cruise;
        break;
    case kAID_R_FAKIECRUISE:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_R_FAKIECRUISE]);
        category = kAnimCategory_Cruise;
        break;
    case kAID_R_SWITCH180HS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_R_SWITCH180HS]);
        category = kAnimCategory_Cruise;
        break;
    case kAID_R_SWITCH180TS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_R_SWITCH180TS]);
        category = kAnimCategory_Cruise;
        break;
    case kAID_R_PUSHTS:
        result = StartRandom3By2.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_R_PUSHTS]);
        category = kAnimCategory_Extra;
        break;
    case kAID_R_ELBOWHS:
        result = StartRandom3By2.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_R_ELBOWHS]);
        category = kAnimCategory_Extra;
        break;
    case kAID_R_BOBBLESM:
        result = StartRandom2By3.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_R_BOBBLESM]);
        category = kAnimCategory_Extra;
        break;
    case kAID_R_BOBBLEM:
        result = StartRandom2By3.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_R_BOBBLEM]);
        category = kAnimCategory_Extra;
        break;
    case kAID_R_BOBBLEL:
        result = StartRandom2By3.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_R_BOBBLEL]);
        category = kAnimCategory_Extra;
        break;
    case kAID_L_ARMS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_L_ARMS]);
        category = kAnimCategory_Extra;
        break;
    case kAID_L_TS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_L_TS]);
        category = kAnimCategory_Extra;
        break;
    case kAID_L_HS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_L_HS]);
        category = kAnimCategory_Extra;
        break;
    case kAID_R_HEADCHECKTS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_R_HEADCHECKTS]);
        category = kAnimCategory_Extra;
        break;
    case kAID_R_HEADCHECKHS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_R_HEADCHECKHS]);
        category = kAnimCategory_Extra;
        break;
    case kAID_Cheer:
        result = StartRandomOf5.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Cheer]);
        category = kAnimCategory_Extra;
        break;
    case kAID_A_LANDBOBBLE:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_A_LANDBOBBLE]);
        category = kAnimCategory_Extra;
        break;
    case kAID_J_PWDFWD:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_J_PWDFWD]);
        category = kAnimCategory_Jump;
        break;
    case kAID_J_TAKEOFF:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_J_TAKEOFF]);
        category = kAnimCategory_Jump;
        break;
    case kAID_J_TAKEOFFFLIPBWD:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_J_TAKEOFFFLIPBWD]);
        category = kAnimCategory_Jump;
        break;
    case kAID_J_TAKEOFFFLIPFWD:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_J_TAKEOFFFLIPFWD]);
        category = kAnimCategory_Jump;
        break;
    case kAID_J_TAKEOFFMISTYBS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_J_TAKEOFFMISTYBS]);
        category = kAnimCategory_Jump;
        break;
    case kAID_J_TAKEOFFMISTYFS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_J_TAKEOFFMISTYFS]);
        category = kAnimCategory_Jump;
        break;
    case kAID_J_TAKEOFFRODEOBS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_J_TAKEOFFRODEOBS]);
        category = kAnimCategory_Jump;
        break;
    case kAID_J_TAKEOFFRODEOFS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_J_TAKEOFFRODEOFS]);
        category = kAnimCategory_Jump;
        break;
    case kAID_J_TAKEOFFSPINBS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_J_TAKEOFFSPINBS]);
        category = kAnimCategory_Jump;
        break;
    case kAID_J_TAKEOFFSPINFS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_J_TAKEOFFSPINFS]);
        category = kAnimCategory_Jump;
        break;
    case kAID_J_2GO:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_J_2GO]);
        category = kAnimCategory_Cruise;
        break;
    case kAID_AA_BWD:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_AA_BWD]);
        category = kAnimCategory_AirCycle;
        break;
    case kAID_J_AIRT2S:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_J_AIRT2S]);
        category = kAnimCategory_AirCycle;
        break;
    case kAID_A_FALLRECOVER:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_A_FALLRECOVER]);
        category = kAnimCategory_AirCycle;
        break;
    case kAID_A_FAKIETOAIR:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_A_FAKIETOAIR]);
        category = kAnimCategory_AirCycle;
        break;
    case kAID_A_INTOFLIPBWD:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_A_INTOFLIPBWD]);
        category = kAnimCategory_SpinChange;
        break;
    case kAID_A_INTOFLIPFWD:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_A_INTOFLIPFWD]);
        category = kAnimCategory_SpinChange;
        break;
    case kAID_A_INTOMISTYBS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_A_INTOMISTYBS]);
        category = kAnimCategory_SpinChange;
        break;
    case kAID_A_INTOMISTYFS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_A_INTOMISTYFS]);
        category = kAnimCategory_SpinChange;
        break;
    case kAID_A_INTORODEOBS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_A_INTORODEOBS]);
        category = kAnimCategory_SpinChange;
        break;
    case kAID_A_INTORODEOFS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_A_INTORODEOFS]);
        category = kAnimCategory_SpinChange;
        break;
    case kAID_A_INTOSPINBS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_A_INTOSPINBS]);
        category = kAnimCategory_SpinChange;
        break;
    case kAID_A_INTOSPINFS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_A_INTOSPINFS]);
        category = kAnimCategory_SpinChange;
        break;
    case kAID_A_FLIPCYCLEBWD:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_A_FLIPCYCLEBWD]);
        category = kAnimCategory_SpinCycle;
        break;
    case kAID_A_FLIPCYCLEFWD:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_A_FLIPCYCLEFWD]);
        category = kAnimCategory_SpinCycle;
        break;
    case kAID_A_MISTYCYCLEBS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_A_MISTYCYCLEBS]);
        category = kAnimCategory_SpinCycle;
        break;
    case kAID_A_MISTYCYCLEFS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_A_MISTYCYCLEFS]);
        category = kAnimCategory_SpinCycle;
        break;
    case kAID_A_RODEOCYCLEBS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_A_RODEOCYCLEBS]);
        category = kAnimCategory_SpinCycle;
        break;
    case kAID_A_RODEOCYCLEFS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_A_RODEOCYCLEFS]);
        category = kAnimCategory_SpinCycle;
        break;
    case kAID_A_SPINCYCLEBS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_A_SPINCYCLEBS]);
        category = kAnimCategory_SpinCycle;
        break;
    case kAID_A_SPINCYCLEFS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_A_SPINCYCLEFS]);
        category = kAnimCategory_SpinCycle;
        break;
    case kAID_A_OUTOFFLIPBWD:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_A_OUTOFFLIPBWD]);
        category = kAnimCategory_SpinChange;
        break;
    case kAID_A_OUTOFFLIPFWD:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_A_OUTOFFLIPFWD]);
        category = kAnimCategory_SpinChange;
        break;
    case kAID_A_OUTOFMISTYBS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_A_OUTOFMISTYBS]);
        category = kAnimCategory_SpinChange;
        break;
    case kAID_A_OUTOFMISTYFS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_A_OUTOFMISTYFS]);
        category = kAnimCategory_SpinChange;
        break;
    case kAID_A_OUTOFRODEOBS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_A_OUTOFRODEOBS]);
        category = kAnimCategory_SpinChange;
        break;
    case kAID_A_OUTOFRODEOFS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_A_OUTOFRODEOFS]);
        category = kAnimCategory_SpinChange;
        break;
    case kAID_A_OUTOFSPINBS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_A_OUTOFSPINBS]);
        category = kAnimCategory_SpinChange;
        break;
    case kAID_A_OUTOFSPINFS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_A_OUTOFSPINFS]);
        category = kAnimCategory_SpinChange;
        break;
    case kAID_L_ATOMIC:
        result = StartRandomOf3.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_L_ATOMIC]);
        category = kAnimCategory_Land;
        break;
    case kAID_L_ATOMICBWD:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_L_ATOMICBWD]);
        category = kAnimCategory_Land;
        break;
    case kAID_L_FAKIE:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_L_FAKIE]);
        category = kAnimCategory_Land;
        break;
    case kAID_L_NORMAL:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_L_NORMAL]);
        category = kAnimCategory_Land;
        break;
    case kAID_L_TAIL:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_L_TAIL]);
        category = kAnimCategory_Land;
        break;
    case kAID_L_TAILBWD:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_L_TAILBWD]);
        category = kAnimCategory_Land;
        break;
    case kAID_B_BWD:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_B_BWD]);
        category = kAnimCategory_Bump;
        break;
    case kAID_B_FWD:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_B_FWD]);
        category = kAnimCategory_Bump;
        break;
    case kAID_B_HS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_B_HS]);
        category = kAnimCategory_Bump;
        break;
    case kAID_B_TS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_B_TS]);
        category = kAnimCategory_Bump;
        break;
    case kAID_B_HS2:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_B_HS2]);
        category = kAnimCategory_Bump;
        break;
    case kAID_B_TS2:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_B_TS2]);
        category = kAnimCategory_Bump;
        break;
    case kAID_CC_BUTTSLIDE:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_CC_BUTTSLIDE]);
        category = kAnimCategory_WStretched;
        break;
    case kAID_CC_FACESLIDE:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_CC_FACESLIDE]);
        category = kAnimCategory_WStretched;
        break;
    case kAID_F_FALLINGCYCLE:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_F_FALLINGCYCLE]);
        category = kAnimCategory_WStretched;
        break;
    case kAID_CC_CRUNCHCYCLE:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_CC_CRUNCHCYCLE]);
        category = kAnimCategory_WCrunched;
        break;
    case kAID_CT_CRUNCH2STRETCH:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_CT_CRUNCH2STRETCH]);
        category = kAnimCategory_WCrunched;
        break;
    case kAID_CI_BUTT:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_CI_BUTT]);
        category = kAnimCategory_WCrunched;
        break;
    case kAID_CI_FACE:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_CI_FACE]);
        category = kAnimCategory_WCrunched;
        break;
    case kAID_CI_FEET:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_CI_FEET]);
        category = kAnimCategory_WCrunched;
        break;
    case kAID_CI_HEAD:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_CI_HEAD]);
        category = kAnimCategory_WCrunched;
        break;
    case kAID_CI_LEFT:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_CI_LEFT]);
        category = kAnimCategory_WCrunched;
        break;
    case kAID_CI_RIGHT:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_CI_RIGHT]);
        category = kAnimCategory_WCrunched;
        break;
    case kAID_I_BUTT:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_I_BUTT]);
        category = kAnimCategory_WStretched;
        break;
    case kAID_I_FACE:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_I_FACE]);
        category = kAnimCategory_WStretched;
        break;
    case kAID_I_FEET:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_I_FEET]);
        category = kAnimCategory_WStretched;
        break;
    case kAID_I_HEAD:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_I_HEAD]);
        category = kAnimCategory_WStretched;
        break;
    case kAID_I_LEFT:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_I_LEFT]);
        category = kAnimCategory_WStretched;
        break;
    case kAID_I_RIGHT:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_I_RIGHT]);
        category = kAnimCategory_WStretched;
        break;
    case kAID_CT_ROLLBWD2BASE:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_CT_ROLLBWD2BASE]);
        category = kAnimCategory_GetUp;
        break;
    case kAID_GU_FROMBUTTFWD:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_GU_FROMBUTTFWD]);
        category = kAnimCategory_GetUp;
        break;
    case kAID_GU_FROMBUTTRIGHT:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_GU_FROMBUTTRIGHT]);
        category = kAnimCategory_GetUp;
        break;
    case kAID_GU_FROMFACEBWD:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_GU_FROMFACEBWD]);
        category = kAnimCategory_GetUp;
        break;
    case kAID_GU_FROMFACEFWD:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_GU_FROMFACEFWD]);
        category = kAnimCategory_GetUp;
        break;
    case kAID_GU_FROMFACERIGHT:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_GU_FROMFACERIGHT]);
        category = kAnimCategory_GetUp;
        break;
    case kAID_CT_CRUNCH2BASE:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_CT_CRUNCH2BASE]);
        category = kAnimCategory_GetUp;
        break;
    case kAID_CT_STRETCH2BASE:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_CT_STRETCH2BASE]);
        category = kAnimCategory_GetUp;
        break;
    case kAID_GU_FROMBUTTRIGHT2FAKIE:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_GU_FROMBUTTRIGHT2FAKIE]);
        category = kAnimCategory_GetUp;
        break;
    case kAID_GU_FROMFACERIGHT2FAKIE:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_GU_FROMFACERIGHT2FAKIE]);
        category = kAnimCategory_GetUp;
        break;
    case kAID_RS_CYCLEBASE:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_RS_CYCLEBASE]);
        category = kAnimCategory_Railslide;
        break;
    case kAID_RS_FAKIE:
        result = StartByBoard.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_RS_FAKIE]);
        category = kAnimCategory_Railslide;
        break;
    case kAID_RS_FSANTIC:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_RS_FSANTIC]);
        category = kAnimCategory_Railslide;
        break;
    case kAID_RS_BSANTIC:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_RS_BSANTIC]);
        category = kAnimCategory_Railslide;
        break;
    case kAID_RSR_REG2FS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_RSR_REG2FS]);
        category = kAnimCategory_RailSpin;
        break;
    case kAID_RSR_FAKIE2FS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_RSR_FAKIE2FS]);
        category = kAnimCategory_RailSpin;
        break;
    case kAID_RSR_REG2BS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_RSR_REG2BS]);
        category = kAnimCategory_RailSpin;
        break;
    case kAID_RSR_FAKIE2BS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_RSR_FAKIE2BS]);
        category = kAnimCategory_RailSpin;
        break;
    case kAID_RSR_FS2REG:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_RSR_FS2REG]);
        category = kAnimCategory_RailSpin;
        break;
    case kAID_RSR_FS2FAKIE:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_RSR_FS2FAKIE]);
        category = kAnimCategory_RailSpin;
        break;
    case kAID_RSR_BS2REG:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_RSR_BS2REG]);
        category = kAnimCategory_RailSpin;
        break;
    case kAID_RSR_BS2FAKIE:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_RSR_BS2FAKIE]);
        category = kAnimCategory_RailSpin;
        break;
    case kAID_RSJ_BSTAKEOFF:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_RSJ_BSTAKEOFF]);
        category = kAnimCategory_Railslide;
        break;
    case kAID_RSJ_FSTAKEOFF:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_RSJ_FSTAKEOFF]);
        category = kAnimCategory_Railslide;
        break;
    case kAID_RSJ_TOFSROT:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_RSJ_TOFSROT]);
        category = kAnimCategory_Railslide;
        break;
    case kAID_RSJ_TOBSROT:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_RSJ_TOBSROT]);
        category = kAnimCategory_Railslide;
        break;
    case kAID_RSJ_TOFLIPFWD:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_RSJ_TOFLIPFWD]);
        category = kAnimCategory_Railslide;
        break;
    case kAID_RSJ_TOFLIPBWD:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_RSJ_TOFLIPBWD]);
        category = kAnimCategory_Railslide;
        break;
    case kAID_RSJ_FS_TOFLIPFWD:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_RSJ_FS_TOFLIPFWD]);
        category = kAnimCategory_Railslide;
        break;
    case kAID_RSJ_FS_TOFLIPBWD:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_RSJ_FS_TOFLIPBWD]);
        category = kAnimCategory_Railslide;
        break;
    case kAID_RSJ_FS_TOFSROT:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_RSJ_FS_TOFSROT]);
        category = kAnimCategory_Railslide;
        break;
    case kAID_RSJ_FS_TOBSROT:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_RSJ_FS_TOBSROT]);
        category = kAnimCategory_Railslide;
        break;
    case kAID_RSJ_BS_TOFLIPFWD:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_RSJ_BS_TOFLIPFWD]);
        category = kAnimCategory_Railslide;
        break;
    case kAID_RSJ_BS_TOFLIPBWD:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_RSJ_BS_TOFLIPBWD]);
        category = kAnimCategory_Railslide;
        break;
    case kAID_RSJ_BS_TOFSROT:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_RSJ_BS_TOFSROT]);
        category = kAnimCategory_Railslide;
        break;
    case kAID_RSJ_BS_TOBSROT:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_RSJ_BS_TOBSROT]);
        category = kAnimCategory_Railslide;
        break;
    case kAID_RSA_INTOFSAIR:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_RSA_INTOFSAIR]);
        category = kAnimCategory_SpinChange;
        break;
    case kAID_RSA_INTOBSAIR:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_RSA_INTOBSAIR]);
        category = kAnimCategory_SpinChange;
        break;
    case kAID_RSA_FS_INTOFSROT:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_RSA_FS_INTOFSROT]);
        category = kAnimCategory_SpinChange;
        break;
    case kAID_RSA_FS_INTOBSROT:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_RSA_FS_INTOBSROT]);
        category = kAnimCategory_SpinChange;
        break;
    case kAID_RSA_FS_INTOFLIPFWD:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_RSA_FS_INTOFLIPFWD]);
        category = kAnimCategory_SpinChange;
        break;
    case kAID_RSA_FS_INTOFLIPBWD:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_RSA_FS_INTOFLIPBWD]);
        category = kAnimCategory_SpinChange;
        break;
    case kAID_RSA_BS_INTOFSROT:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_RSA_BS_INTOFSROT]);
        category = kAnimCategory_SpinChange;
        break;
    case kAID_RSA_BS_INTOBSROT:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_RSA_BS_INTOBSROT]);
        category = kAnimCategory_SpinChange;
        break;
    case kAID_RSA_BS_INTOFLIPFWD:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_RSA_BS_INTOFLIPFWD]);
        category = kAnimCategory_SpinChange;
        break;
    case kAID_RSA_BS_INTOFLIPBWD:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_RSA_BS_INTOFLIPBWD]);
        category = kAnimCategory_SpinChange;
        break;
    case kAID_T_CANADIAN:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_T_CANADIAN]);
        category = kAnimCategory_Grab;
        break;
    case kAID_T_CHICKENSALAD:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_T_CHICKENSALAD]);
        category = kAnimCategory_Grab;
        break;
    case kAID_T_CRAIL:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_T_CRAIL]);
        category = kAnimCategory_Grab;
        break;
    case kAID_T_CROSS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_T_CROSS]);
        category = kAnimCategory_Grab;
        break;
    case kAID_T_FLYINGSQUIRREL:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_T_FLYINGSQUIRREL]);
        category = kAnimCategory_Grab;
        break;
    case kAID_T_IGUANA:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_T_IGUANA]);
        category = kAnimCategory_Grab;
        break;
    case kAID_T_INDY:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_T_INDY]);
        category = kAnimCategory_Grab;
        break;
    case kAID_T_JAPAN:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_T_JAPAN]);
        category = kAnimCategory_Grab;
        break;
    case kAID_T_LEIN:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_T_LEIN]);
        category = kAnimCategory_Grab;
        break;
    case kAID_T_MELANCHOLY:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_T_MELANCHOLY]);
        category = kAnimCategory_Grab;
        break;
    case kAID_T_METHOD:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_T_METHOD]);
        category = kAnimCategory_Grab;
        break;
    case kAID_T_MUTE:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_T_MUTE]);
        category = kAnimCategory_Grab;
        break;
    case kAID_T_NOSEGRAB:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_T_NOSEGRAB]);
        category = kAnimCategory_Grab;
        break;
    case kAID_T_NUCLEAR:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_T_NUCLEAR]);
        category = kAnimCategory_Grab;
        break;
    case kAID_T_ROASTBEEF:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_T_ROASTBEEF]);
        category = kAnimCategory_Grab;
        break;
    case kAID_T_ROCKET:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_T_ROCKET]);
        category = kAnimCategory_Grab;
        break;
    case kAID_T_SEATBELTAIR:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_T_SEATBELTAIR]);
        category = kAnimCategory_Grab;
        break;
    case kAID_T_SKUNK:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_T_SKUNK]);
        category = kAnimCategory_Grab;
        break;
    case kAID_T_SLOBAIR:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_T_SLOBAIR]);
        category = kAnimCategory_Grab;
        break;
    case kAID_T_SPAGHETTI:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_T_SPAGHETTI]);
        category = kAnimCategory_Grab;
        break;
    case kAID_T_STALEFISH:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_T_STALEFISH]);
        category = kAnimCategory_Grab;
        break;
    case kAID_T_STALEMASKY:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_T_STALEMASKY]);
        category = kAnimCategory_Grab;
        break;
    case kAID_T_STIFFY:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_T_STIFFY]);
        category = kAnimCategory_Grab;
        break;
    case kAID_T_SWISSCHEESE:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_T_SWISSCHEESE]);
        category = kAnimCategory_Grab;
        break;
    case kAID_T_TAILGRAB:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_T_TAILGRAB]);
        category = kAnimCategory_Grab;
        break;
    case kAID_T_EXPERIMENT:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_T_EXPERIMENT]);
        category = kAnimCategory_Grab;
        break;
    case kAID_TW_CANADIAN:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_TW_CANADIAN]);
        category = kAnimCategory_Tweak;
        break;
    case kAID_TW_CHICKENSALAD:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_TW_CHICKENSALAD]);
        category = kAnimCategory_Tweak;
        break;
    case kAID_TW_CRAIL:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_TW_CRAIL]);
        category = kAnimCategory_Tweak;
        break;
    case kAID_TW_CROSS:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_TW_CROSS]);
        category = kAnimCategory_Tweak;
        break;
    case kAID_TW_FLYINGSQUIRREL:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_TW_FLYINGSQUIRREL]);
        category = kAnimCategory_Tweak;
        break;
    case kAID_TW_IGUANA:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_TW_IGUANA]);
        category = kAnimCategory_Tweak;
        break;
    case kAID_TW_INDY:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_TW_INDY]);
        category = kAnimCategory_Tweak;
        break;
    case kAID_TW_JAPAN:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_TW_JAPAN]);
        category = kAnimCategory_Tweak;
        break;
    case kAID_TW_LEIN:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_TW_LEIN]);
        category = kAnimCategory_Tweak;
        break;
    case kAID_TW_MELANCHOLY:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_TW_MELANCHOLY]);
        category = kAnimCategory_Tweak;
        break;
    case kAID_TW_METHOD:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_TW_METHOD]);
        category = kAnimCategory_Tweak;
        break;
    case kAID_TW_MUTE:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_TW_MUTE]);
        category = kAnimCategory_Tweak;
        break;
    case kAID_TW_NOSEGRAB:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_TW_NOSEGRAB]);
        category = kAnimCategory_Tweak;
        break;
    case kAID_TW_NUCLEAR:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_TW_NUCLEAR]);
        category = kAnimCategory_Tweak;
        break;
    case kAID_TW_ROASTBEEF:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_TW_ROASTBEEF]);
        category = kAnimCategory_Tweak;
        break;
    case kAID_TW_ROCKET:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_TW_ROCKET]);
        category = kAnimCategory_Tweak;
        break;
    case kAID_TW_SEATBELTAIR:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_TW_SEATBELTAIR]);
        category = kAnimCategory_Tweak;
        break;
    case kAID_TW_SKUNK:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_TW_SKUNK]);
        category = kAnimCategory_Tweak;
        break;
    case kAID_TW_SLOBAIR:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_TW_SLOBAIR]);
        category = kAnimCategory_Tweak;
        break;
    case kAID_TW_SPAGHETTI:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_TW_SPAGHETTI]);
        category = kAnimCategory_Tweak;
        break;
    case kAID_TW_STALEFISH:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_TW_STALEFISH]);
        category = kAnimCategory_Tweak;
        break;
    case kAID_TW_STALEMASKY:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_TW_STALEMASKY]);
        category = kAnimCategory_Tweak;
        break;
    case kAID_TW_STIFFY:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_TW_STIFFY]);
        category = kAnimCategory_Tweak;
        break;
    case kAID_TW_SWISSCHEESE:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_TW_SWISSCHEESE]);
        category = kAnimCategory_Tweak;
        break;
    case kAID_TW_TAILGRAB:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_TW_TAILGRAB]);
        category = kAnimCategory_Tweak;
        break;
    case kAID_TW_EXPERIMENT:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_TW_EXPERIMENT]);
        category = kAnimCategory_Tweak;
        break;
    case kAID_R_CRUISE2FINISH:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_R_CRUISE2FINISH]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish0To:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish0To]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish0Hold:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish0Hold]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish1To:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish1To]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish1Hold:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish1Hold]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish2To:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish2To]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish2Hold:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish2Hold]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish3To:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish3To]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish3Hold:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish3Hold]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish4To:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish4To]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish4Hold:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish4Hold]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish5To:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish5To]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish5Hold:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish5Hold]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish6To:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish6To]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish6Hold:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish6Hold]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish7To:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish7To]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish7Hold:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish7Hold]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish8To:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish8To]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish8Hold:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish8Hold]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish9To:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish9To]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish9Hold:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish9Hold]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish10To:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish10To]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish10Hold:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish10Hold]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish11To:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish11To]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish11Hold:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish11Hold]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish12To:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish12To]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish12Hold:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish12Hold]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish13To:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish13To]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish13Hold:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish13Hold]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish14To:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish14To]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish14Hold:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish14Hold]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish15To:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish15To]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish15Hold:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish15Hold]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish16To:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish16To]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish16Hold:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish16Hold]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish17To:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish17To]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish17Hold:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish17Hold]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish18To:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish18To]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish18Hold:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish18Hold]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish19To:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish19To]);
        category = kAnimCategory_Finish;
        break;
    case kAID_Finish19Hold:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_Finish19Hold]);
        category = kAnimCategory_Finish;
        break;
    case kAID_EliseFeBeautiful:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_EliseFeBeautiful]);
        category = kAnimCategory_Scene;
        break;
    case kAID_EliseFeLoveMe:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_EliseFeLoveMe]);
        category = kAnimCategory_Scene;
        break;
    case kAID_EliseFePerfect:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_EliseFePerfect]);
        category = kAnimCategory_Scene;
        break;
    case kAID_EliseFeBeautifulSway:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_EliseFeBeautifulSway]);
        category = kAnimCategory_Scene;
        break;
    case kAID_EliseFeLoveMeSway:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_EliseFeLoveMeSway]);
        category = kAnimCategory_Scene;
        break;
    case kAID_EliseFePerfectSway:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_EliseFePerfectSway]);
        category = kAnimCategory_Scene;
        break;
    case kAID_EliseBigFinish:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_EliseBigFinish]);
        category = kAnimCategory_Scene;
        break;
    case kAID_EliseFlcCandy:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_EliseFlcCandy]);
        category = kAnimCategory_Scene;
        break;
    case kAID_EliseFlcHaHaYeah:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_EliseFlcHaHaYeah]);
        category = kAnimCategory_Scene;
        break;
    case kAID_EliseFlcImGood:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_EliseFlcImGood]);
        category = kAnimCategory_Scene;
        break;
    case kAID_EliseFldNeverBefore:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_EliseFldNeverBefore]);
        category = kAnimCategory_Scene;
        break;
    case kAID_EliseFldOooh:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_EliseFldOooh]);
        category = kAnimCategory_Scene;
        break;
    case kAID_EliseFldThrownAway:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_EliseFldThrownAway]);
        category = kAnimCategory_Scene;
        break;
    case kAID_EliseSgApplause:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_EliseSgApplause]);
        category = kAnimCategory_Scene;
        break;
    case kAID_EliseSgLuvThisGame:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_EliseSgLuvThisGame]);
        category = kAnimCategory_Scene;
        break;
    case kAID_EliseSgPodium:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_EliseSgPodium]);
        category = kAnimCategory_Scene;
        break;
    case kAID_HiroFeDomo:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_HiroFeDomo]);
        category = kAnimCategory_Scene;
        break;
    case kAID_HiroFeSaveApplause:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_HiroFeSaveApplause]);
        category = kAnimCategory_Scene;
        break;
    case kAID_HiroFeWinning:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_HiroFeWinning]);
        category = kAnimCategory_Scene;
        break;
    case kAID_HiroFeDomoSway:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_HiroFeDomoSway]);
        category = kAnimCategory_Scene;
        break;
    case kAID_HiroFeSaveApplauseSway:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_HiroFeSaveApplauseSway]);
        category = kAnimCategory_Scene;
        break;
    case kAID_HiroFeWinningSway:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_HiroFeWinningSway]);
        category = kAnimCategory_Scene;
        break;
    case kAID_HiroBigFinish:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_HiroBigFinish]);
        category = kAnimCategory_Scene;
        break;
    case kAID_HiroFlcBestEquip:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_HiroFlcBestEquip]);
        category = kAnimCategory_Scene;
        break;
    case kAID_HiroFlcNoFlash:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_HiroFlcNoFlash]);
        category = kAnimCategory_Scene;
        break;
    case kAID_HiroFlcTech:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_HiroFlcTech]);
        category = kAnimCategory_Scene;
        break;
    case kAID_HiroFldHowCould:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_HiroFldHowCould]);
        category = kAnimCategory_Scene;
        break;
    case kAID_HiroFldMisJudged:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_HiroFldMisJudged]);
        category = kAnimCategory_Scene;
        break;
    case kAID_HiroFldStupidEquip:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_HiroFldStupidEquip]);
        category = kAnimCategory_Scene;
        break;
    case kAID_HiroSgEyesClosed:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_HiroSgEyesClosed]);
        category = kAnimCategory_Scene;
        break;
    case kAID_HiroSgThankYou:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_HiroSgThankYou]);
        category = kAnimCategory_Scene;
        break;
    case kAID_HiroSgUKnowBest:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_HiroSgUKnowBest]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JPFeFete:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JPFeFete]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JPFeGagner:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JPFeGagner]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JPFeMeilleur:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JPFeMeilleur]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JPFeFeteSway:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JPFeFeteSway]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JPFeGagnerSway:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JPFeGagnerSway]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JPFeMeilleurSway:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JPFeMeilleurSway]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JPBigFinish:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JPBigFinish]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JPFlcImbatable:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JPFlcImbatable]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JPFlcMonpublic:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JPFlcMonpublic]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JPFlcUnecoursep:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JPFlcUnecoursep]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JPFldIncroyable:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JPFldIncroyable]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JPFldPeupas:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JPFldPeupas]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JPFldReve:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JPFldReve]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JPSgAutograph:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JPSgAutograph]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JPSgBonneChance:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JPSgBonneChance]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JPSgGagnant:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JPSgGagnant]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JurgenFeGlammapus:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JurgenFeGlammapus]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JurgenFeWunderbar:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JurgenFeWunderbar]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JurgenFeYaahHaHa:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JurgenFeYaahHaHa]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JurgenFeSway:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JurgenFeSway]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JurgenBigFinish:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JurgenBigFinish]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JurgenFlcVictoryIsMine:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JurgenFlcVictoryIsMine]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JurgenFlcDriving:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JurgenFlcDriving]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JurgenFlcIAmTheMaster:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JurgenFlcIAmTheMaster]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JurgenFldAauugh:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JurgenFldAauugh]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JurgenFldNoNoNo:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JurgenFldNoNoNo]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JurgenFldNotPossible:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JurgenFldNotPossible]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JurgenSgBeGood:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JurgenSgBeGood]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JurgenSgNothing:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JurgenSgNothing]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JurgenSgStayBack:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JurgenSgStayBack]);
        category = kAnimCategory_Scene;
        break;
    case kAID_KaoriFeRyokairyok:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_KaoriFeRyokairyok]);
        category = kAnimCategory_Scene;
        break;
    case kAID_KaoriFeWakarimash:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_KaoriFeWakarimash]);
        category = kAnimCategory_Scene;
        break;
    case kAID_KaoriFeYoshiikkuz:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_KaoriFeYoshiikkuz]);
        category = kAnimCategory_Scene;
        break;
    case kAID_KaoriFeRyokairyokSway:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_KaoriFeRyokairyokSway]);
        category = kAnimCategory_Scene;
        break;
    case kAID_KaoriFeWakarimashSway:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_KaoriFeWakarimashSway]);
        category = kAnimCategory_Scene;
        break;
    case kAID_KaoriFeYoshiikkuzSway:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_KaoriFeYoshiikkuzSway]);
        category = kAnimCategory_Scene;
        break;
    case kAID_KaoriBigFinish:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_KaoriBigFinish]);
        category = kAnimCategory_Scene;
        break;
    case kAID_KaoriFlcLaughOutLoud:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_KaoriFlcLaughOutLoud]);
        category = kAnimCategory_Scene;
        break;
    case kAID_KaoriFlcLettingMe:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_KaoriFlcLettingMe]);
        category = kAnimCategory_Scene;
        break;
    case kAID_KaoriFlcThatWasGreat:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_KaoriFlcThatWasGreat]);
        category = kAnimCategory_Scene;
        break;
    case kAID_KaoriFldAnotherRace:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_KaoriFldAnotherRace]);
        category = kAnimCategory_Scene;
        break;
    case kAID_KaoriFldEmbarassing:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_KaoriFldEmbarassing]);
        category = kAnimCategory_Scene;
        break;
    case kAID_KaoriFldWhatSuppose:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_KaoriFldWhatSuppose]);
        category = kAnimCategory_Scene;
        break;
    case kAID_KaoriSgHai:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_KaoriSgHai]);
        category = kAnimCategory_Scene;
        break;
    case kAID_KaoriSgThanks:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_KaoriSgThanks]);
        category = kAnimCategory_Scene;
        break;
    case kAID_KaoriSgWhataBeauty:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_KaoriSgWhataBeauty]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MacFeWhatever:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MacFeWhatever]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MacFeWow:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MacFeWow]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MacFeYahBlah:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MacFeYahBlah]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MacFeSway:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MacFeSway]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MacBigFinish:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MacBigFinish]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MacFlcThatRocks:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MacFlcThatRocks]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MacFlcTimeTested:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MacFlcTimeTested]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MacFlcYahBoy:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MacFlcYahBoy]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MacFldAauugh:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MacFldAauugh]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MacFldAwCmon:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MacFldAwCmon]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MacFldThisSucks:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MacFldThisSucks]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MacSgGiveItUp:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MacSgGiveItUp]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MacSgNumberOne:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MacSgNumberOne]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MacSgShowTime:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MacSgShowTime]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MobyFeBrilliant:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MobyFeBrilliant]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MobyFeCrazy:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MobyFeCrazy]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MobyFeWinner:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MobyFeWinner]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MobyFeBrilliantSway:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MobyFeBrilliantSway]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MobyFeCrazySway:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MobyFeCrazySway]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MobyFeWinnerSway:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MobyFeWinnerSway]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MobyBigFinish:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MobyBigFinish]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MobyFlcCallMeMr:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MobyFlcCallMeMr]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MobyFlcCheersBoys:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MobyFlcCheersBoys]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MobyFlcOhYeah:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MobyFlcOhYeah]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MobyFldAauugh:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MobyFldAauugh]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MobyFldBullocks:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MobyFldBullocks]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MobyFldRobbed:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MobyFldRobbed]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MobySgMobyMoby:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MobySgMobyMoby]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MobySgMrJones:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MobySgMrJones]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MobySgSuperstar:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MobySgSuperstar]);
        category = kAnimCategory_Scene;
        break;
    case kAID_ZoeFeGirlsKickButt:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_ZoeFeGirlsKickButt]);
        category = kAnimCategory_Scene;
        break;
    case kAID_ZoeFePickMe:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_ZoeFePickMe]);
        category = kAnimCategory_Scene;
        break;
    case kAID_ZoeFeYouRock:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_ZoeFeYouRock]);
        category = kAnimCategory_Scene;
        break;
    case kAID_ZoeFeGirlsKickButtSway:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_ZoeFeGirlsKickButtSway]);
        category = kAnimCategory_Scene;
        break;
    case kAID_ZoeFePickMeSway:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_ZoeFePickMeSway]);
        category = kAnimCategory_Scene;
        break;
    case kAID_ZoeFeYouRockSway:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_ZoeFeYouRockSway]);
        category = kAnimCategory_Scene;
        break;
    case kAID_ZoeBigFinish:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_ZoeBigFinish]);
        category = kAnimCategory_Scene;
        break;
    case kAID_ZoeFlcLookWho:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_ZoeFlcLookWho]);
        category = kAnimCategory_Scene;
        break;
    case kAID_ZoeFlcOhYeahBaby:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_ZoeFlcOhYeahBaby]);
        category = kAnimCategory_Scene;
        break;
    case kAID_ZoeFlcWooHoo:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_ZoeFlcWooHoo]);
        category = kAnimCategory_Scene;
        break;
    case kAID_ZoeFldOhNo:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_ZoeFldOhNo]);
        category = kAnimCategory_Scene;
        break;
    case kAID_ZoeFldTotallySucks:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_ZoeFldTotallySucks]);
        category = kAnimCategory_Scene;
        break;
    case kAID_ZoeFldWontHappen:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_ZoeFldWontHappen]);
        category = kAnimCategory_Scene;
        break;
    case kAID_ZoeSgOkClass:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_ZoeSgOkClass]);
        category = kAnimCategory_Scene;
        break;
    case kAID_ZoeSgCompetition:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_ZoeSgCompetition]);
        category = kAnimCategory_Scene;
        break;
    case kAID_ZoeSgLetsGetIt:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_ZoeSgLetsGetIt]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MacLessonFinish2:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MacLessonFinish2]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MacLessonFinish1:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MacLessonFinish1]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MacLessonIntro1:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MacLessonIntro1]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MacLessonFinish3:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MacLessonFinish3]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MacLessonIntro2:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MacLessonIntro2]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JPLessonIntro1:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JPLessonIntro1]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JPLessonIntro2:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JPLessonIntro2]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JPLessonFinish1:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JPLessonFinish1]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JPLessonFinish2:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JPLessonFinish2]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JPLessonFinish3:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JPLessonFinish3]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JurgenLessonIntro1:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JurgenLessonIntro1]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JurgenLessonIntro2:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JurgenLessonIntro2]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JurgenLessonFinish1:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JurgenLessonFinish1]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JurgenLessonFinish2:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JurgenLessonFinish2]);
        category = kAnimCategory_Scene;
        break;
    case kAID_JurgenLessonFinish3:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_JurgenLessonFinish3]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MobyLessonIntro1:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MobyLessonIntro1]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MobyLessonIntro2:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MobyLessonIntro2]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MobyLessonFinish1:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MobyLessonFinish1]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MobyLessonFinish2:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MobyLessonFinish2]);
        category = kAnimCategory_Scene;
        break;
    case kAID_MobyLessonFinish3:
        result = StartPlain.start(state, &List, id, offset, start, &gRiderSequenceInfo[kAID_MobyLessonFinish3]);
        category = kAnimCategory_Scene;
        break;
    }
    if (result == kAID_None) {
        return kAID_None;
    }
    gpBXAudio->OnAnimStarted(category);
    CurrentAnimID = result;
    return result;
}

// Gives a sequence its two rules (objects inside the player), by its id.
void cRiderAnim::setHandlers(cBoarderSequence* state)
{
    switch (state->Id) {
    case kAID_G_GATESTART:
        state->Update = &UpdateGateRock;
        state->Expire = &ExpireNop;
        break;
    case kAID_GateLaunch:
        state->Update = &UpdateHoldMark;
        state->Expire = &ExpireIntoGate2Base;
        break;
    case kAID_G_GATE2BASE:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoCruiseReset;
        break;
    case kAID_SG_FREERIDEGU:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoCruiseReset;
        break;
    case kAID_RL_BASECYCLEFAST:
        state->Update = getTurnUpdate();
        state->Expire = &ExpireNop;
        break;
    case kAID_R_SWITCH:
        state->Update = &UpdateSwitch;
        state->Expire = &ExpireIntoCruiseByBoard;
        break;
    case kAID_R_UNSWITCH:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoCruiseReset;
        break;
    case kAID_R_FAKIECRUISE:
        state->Update = getTurnUpdate2();
        state->Expire = &ExpireNop;
        break;
    case kAID_R_SWITCH180HS:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoCruiseReset;
        break;
    case kAID_R_SWITCH180TS:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoCruiseReset;
        break;
    case kAID_R_PUSHTS:
        state->Update = &UpdateNone;
        state->Expire = &ExpireFade;
        break;
    case kAID_R_ELBOWHS:
        state->Update = &UpdateNone;
        state->Expire = &ExpireFade;
        break;
    case kAID_R_BOBBLESM:
        state->Update = &UpdateNone;
        state->Expire = &ExpireFade;
        break;
    case kAID_R_BOBBLEM:
        state->Update = &UpdateNone;
        state->Expire = &ExpireFade;
        break;
    case kAID_R_BOBBLEL:
        state->Update = &UpdateNone;
        state->Expire = &ExpireFade;
        break;
    case kAID_L_ARMS:
        state->Update = &UpdateNone;
        state->Expire = &ExpireFade;
        break;
    case kAID_L_TS:
        state->Update = &UpdateNone;
        state->Expire = &ExpireFade;
        break;
    case kAID_L_HS:
        state->Update = &UpdateNone;
        state->Expire = &ExpireFade;
        break;
    case kAID_R_HEADCHECKTS:
        state->Update = &UpdateNone;
        state->Expire = &ExpireFade;
        break;
    case kAID_R_HEADCHECKHS:
        state->Update = &UpdateNone;
        state->Expire = &ExpireFade;
        break;
    case kAID_Cheer:
        state->Update = &UpdateNone;
        state->Expire = &ExpireFade;
        break;
    case kAID_A_LANDBOBBLE:
        state->Update = &UpdateNone;
        state->Expire = &ExpireFade;
        break;
    case kAID_J_PWDFWD:
        state->Update = &UpdatePrewind;
        state->Expire = &ExpireNop;
        break;
    case kAID_J_TAKEOFF:
        state->Update = &UpdateTakeoff;
        state->Expire = &ExpireNop;
        break;
    case kAID_J_TAKEOFFFLIPBWD:
        state->Update = &UpdateTakeoff;
        state->Expire = &ExpireNop;
        break;
    case kAID_J_TAKEOFFFLIPFWD:
        state->Update = &UpdateTakeoff;
        state->Expire = &ExpireNop;
        break;
    case kAID_J_TAKEOFFMISTYBS:
        state->Update = &UpdateTakeoff;
        state->Expire = &ExpireNop;
        break;
    case kAID_J_TAKEOFFMISTYFS:
        state->Update = &UpdateTakeoff;
        state->Expire = &ExpireNop;
        break;
    case kAID_J_TAKEOFFRODEOBS:
        state->Update = &UpdateTakeoff;
        state->Expire = &ExpireNop;
        break;
    case kAID_J_TAKEOFFRODEOFS:
        state->Update = &UpdateTakeoff;
        state->Expire = &ExpireNop;
        break;
    case kAID_J_TAKEOFFSPINBS:
        state->Update = &UpdateTakeoff;
        state->Expire = &ExpireNop;
        break;
    case kAID_J_TAKEOFFSPINFS:
        state->Update = &UpdateTakeoff;
        state->Expire = &ExpireNop;
        break;
    case kAID_J_2GO:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoCruiseReset;
        break;
    case kAID_AA_BWD:
        state->Update = &UpdateAirAdjust;
        state->Expire = &ExpireNop;
        break;
    case kAID_J_AIRT2S:
        state->Update = &UpdateAirCycle;
        state->Expire = &ExpireNop;
        break;
    case kAID_A_FALLRECOVER:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_A_FAKIETOAIR:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_A_INTOFLIPBWD:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoSpinCycle;
        break;
    case kAID_A_INTOFLIPFWD:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoSpinCycle;
        break;
    case kAID_A_INTOMISTYBS:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoSpinCycle;
        break;
    case kAID_A_INTOMISTYFS:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoSpinCycle;
        break;
    case kAID_A_INTORODEOBS:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoSpinCycle;
        break;
    case kAID_A_INTORODEOFS:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoSpinCycle;
        break;
    case kAID_A_INTOSPINBS:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoSpinCycle;
        break;
    case kAID_A_INTOSPINFS:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoSpinCycle;
        break;
    case kAID_L_ATOMIC:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoCruiseReset;
        break;
    case kAID_L_ATOMICBWD:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoCruiseReset;
        break;
    case kAID_L_FAKIE:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoFakieCruise;
        break;
    case kAID_L_NORMAL:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoCruiseReset;
        break;
    case kAID_L_TAIL:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoCruiseReset;
        break;
    case kAID_L_TAILBWD:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoCruiseReset;
        break;
    case kAID_B_BWD:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoCruiseReset;
        break;
    case kAID_B_FWD:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoCruiseReset;
        break;
    case kAID_B_HS:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoCruiseReset;
        break;
    case kAID_B_TS:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoCruiseReset;
        break;
    case kAID_B_HS2:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoCruiseReset;
        break;
    case kAID_B_TS2:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoCruiseReset;
        break;
    case kAID_CT_CRUNCH2STRETCH:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoFallingCycle;
        break;
    case kAID_CI_BUTT:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoCrunchCycle;
        break;
    case kAID_CI_FACE:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoCrunchCycle;
        break;
    case kAID_CI_FEET:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoCrunchCycle;
        break;
    case kAID_CI_HEAD:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoCrunchCycle;
        break;
    case kAID_CI_LEFT:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoCrunchCycle;
        break;
    case kAID_CI_RIGHT:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoCrunchCycle;
        break;
    case kAID_I_BUTT:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoCrunchCycle;
        break;
    case kAID_I_FACE:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoCrunchCycle;
        break;
    case kAID_I_FEET:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoCrunchCycle;
        break;
    case kAID_I_HEAD:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoCrunchCycle;
        break;
    case kAID_I_LEFT:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoCrunchCycle;
        break;
    case kAID_I_RIGHT:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoCrunchCycle;
        break;
    case kAID_CT_ROLLBWD2BASE:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoCruiseReset;
        break;
    case kAID_GU_FROMBUTTFWD:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoCruiseReset;
        break;
    case kAID_GU_FROMBUTTRIGHT:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoCruiseReset;
        break;
    case kAID_GU_FROMFACEBWD:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoCruiseReset;
        break;
    case kAID_GU_FROMFACEFWD:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoCruiseReset;
        break;
    case kAID_GU_FROMFACERIGHT:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoCruiseReset;
        break;
    case kAID_CT_CRUNCH2BASE:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoCruiseReset;
        break;
    case kAID_CT_STRETCH2BASE:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoCruiseReset;
        break;
    case kAID_GU_FROMBUTTRIGHT2FAKIE:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoFakieCruise;
        break;
    case kAID_GU_FROMFACERIGHT2FAKIE:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoFakieCruise;
        break;
    case kAID_RS_CYCLEBASE:
        state->Update = &UpdateRail;
        state->Expire = &ExpireNop;
        break;
    case kAID_RS_FAKIE:
        state->Update = &UpdateRail;
        state->Expire = &ExpireNop;
        break;
    case kAID_RS_FSANTIC:
        state->Update = &UpdateRail;
        state->Expire = &ExpireNop;
        break;
    case kAID_RS_BSANTIC:
        state->Update = &UpdateRail;
        state->Expire = &ExpireNop;
        break;
    case kAID_RSJ_BSTAKEOFF:
        state->Update = &UpdateTakeoff;
        state->Expire = &ExpireNop;
        break;
    case kAID_RSJ_FSTAKEOFF:
        state->Update = &UpdateTakeoff;
        state->Expire = &ExpireNop;
        break;
    case kAID_RSJ_TOFSROT:
        state->Update = &UpdateTakeoff;
        state->Expire = &ExpireNop;
        break;
    case kAID_RSJ_TOBSROT:
        state->Update = &UpdateTakeoff;
        state->Expire = &ExpireNop;
        break;
    case kAID_RSJ_TOFLIPFWD:
        state->Update = &UpdateTakeoff;
        state->Expire = &ExpireNop;
        break;
    case kAID_RSJ_TOFLIPBWD:
        state->Update = &UpdateTakeoff;
        state->Expire = &ExpireNop;
        break;
    case kAID_RSJ_FS_TOFLIPFWD:
        state->Update = &UpdateTakeoff;
        state->Expire = &ExpireNop;
        break;
    case kAID_RSJ_FS_TOFLIPBWD:
        state->Update = &UpdateTakeoff;
        state->Expire = &ExpireNop;
        break;
    case kAID_RSJ_FS_TOFSROT:
        state->Update = &UpdateTakeoff;
        state->Expire = &ExpireNop;
        break;
    case kAID_RSJ_FS_TOBSROT:
        state->Update = &UpdateTakeoff;
        state->Expire = &ExpireNop;
        break;
    case kAID_RSJ_BS_TOFLIPFWD:
        state->Update = &UpdateTakeoff;
        state->Expire = &ExpireNop;
        break;
    case kAID_RSJ_BS_TOFLIPBWD:
        state->Update = &UpdateTakeoff;
        state->Expire = &ExpireNop;
        break;
    case kAID_RSJ_BS_TOFSROT:
        state->Update = &UpdateTakeoff;
        state->Expire = &ExpireNop;
        break;
    case kAID_RSJ_BS_TOBSROT:
        state->Update = &UpdateTakeoff;
        state->Expire = &ExpireNop;
        break;
    case kAID_RSA_INTOFSAIR:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoSpinCycle;
        break;
    case kAID_RSA_INTOBSAIR:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoSpinCycle;
        break;
    case kAID_RSA_FS_INTOFSROT:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoSpinCycle;
        break;
    case kAID_RSA_FS_INTOBSROT:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoSpinCycle;
        break;
    case kAID_RSA_FS_INTOFLIPFWD:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoSpinCycle;
        break;
    case kAID_RSA_FS_INTOFLIPBWD:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoSpinCycle;
        break;
    case kAID_RSA_BS_INTOFSROT:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoSpinCycle;
        break;
    case kAID_RSA_BS_INTOBSROT:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoSpinCycle;
        break;
    case kAID_RSA_BS_INTOFLIPFWD:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoSpinCycle;
        break;
    case kAID_RSA_BS_INTOFLIPBWD:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoSpinCycle;
        break;
    case kAID_T_CANADIAN:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_T_CHICKENSALAD:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_T_CRAIL:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_T_CROSS:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_T_FLYINGSQUIRREL:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_T_IGUANA:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_T_INDY:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_T_JAPAN:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_T_LEIN:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_T_MELANCHOLY:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_T_METHOD:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_T_MUTE:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_T_NOSEGRAB:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_T_NUCLEAR:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_T_ROASTBEEF:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_T_ROCKET:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_T_SEATBELTAIR:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_T_SKUNK:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_T_SLOBAIR:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_T_SPAGHETTI:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_T_STALEFISH:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_T_STALEMASKY:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_T_STIFFY:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_T_SWISSCHEESE:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_T_TAILGRAB:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_T_EXPERIMENT:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_TW_CANADIAN:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_TW_CHICKENSALAD:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_TW_CRAIL:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_TW_CROSS:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_TW_FLYINGSQUIRREL:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_TW_IGUANA:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_TW_INDY:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_TW_JAPAN:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_TW_LEIN:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_TW_MELANCHOLY:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_TW_METHOD:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_TW_MUTE:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_TW_NOSEGRAB:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_TW_NUCLEAR:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_TW_ROASTBEEF:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_TW_ROCKET:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_TW_SEATBELTAIR:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_TW_SKUNK:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_TW_SLOBAIR:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_TW_SPAGHETTI:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_TW_STALEFISH:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_TW_STALEMASKY:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_TW_STIFFY:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_TW_SWISSCHEESE:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_TW_TAILGRAB:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_TW_EXPERIMENT:
        state->Update = &UpdateNone;
        state->Expire = &ExpireIntoAir;
        break;
    case kAID_StartGateIntoReady:
    case kAID_StartGateReadyCycle:
    case kAID_StartGateArmsCrossed:
    case kAID_StartGateCrouching:
    case kAID_StartGateEasyRock:
    case kAID_StartGateHandsBehindBack:
    case kAID_StartGateHandsOnHips:
    case kAID_StartGateLeanOnKnees:
    case kAID_StartGateWeightShift:
    case kAID_StartGateVisualization:
    case kAID_StartGateFreeRideAmbient:
    case kAID_StartGateArmCycle:
    case kAID_StartGateBreatheCycle:
    case kAID_StartGateSwayCycle:
    case kAID_StartGateBigWeightShiftCycle:
    case kAID_StartGateBoardSlideCycle:
    case kAID_StartGateFromBoardsSlideCycle:
    case kAID_StartGateHandsOnHeadSwayCycle:
    case kAID_StartGateToBoardSlideCycle:
    case kAID_StartGateAdjustBinding:
    case kAID_StartGateAdjustGloves:
    case kAID_StartGateClapOnce:
    case kAID_StartGateClick2Binding:
    case kAID_StartGateHerculesPose:
    case kAID_StartGateMilitarySalute:
    case kAID_StartGateSwingArms:
    case kAID_StartGateWave2Crowd:
    case kAID_StartGateWave2Hands:
    case kAID_StartGateArmsUpStretch:
    case kAID_StartGateBackStretch:
    case kAID_StartGateOneLegStretch:
    case kAID_StartGateShoulderStretch:
    case kAID_StartGateSquatStretch:
    case kAID_StartGateTwist:
    case kAID_StartGateTouchToes:
    case kAID_StartGateTouchToes2:
    case kAID_StartGateChestTapTS:
    case kAID_StartGateGunShotTS:
    case kAID_StartGatePointTS:
    case kAID_StartGateShowMusclesHS:
    case kAID_StartGateWannaGoTS:
    case kAID_StartGateBrushOffHS:
    case kAID_StartGateBrushOffTS:
    case kAID_StartGateGetLostTS:
    case kAID_StartGateHeadShakeHS:
    case kAID_StartGateHeadShakeTS:
    case kAID_StartGateWhatHS:
    case kAID_StartGateWhatTS:
    case kAID_A_FLIPCYCLEBWD:
    case kAID_A_FLIPCYCLEFWD:
    case kAID_A_MISTYCYCLEBS:
    case kAID_A_MISTYCYCLEFS:
    case kAID_A_RODEOCYCLEBS:
    case kAID_A_RODEOCYCLEFS:
    case kAID_A_SPINCYCLEBS:
    case kAID_A_SPINCYCLEFS:
    case kAID_A_OUTOFFLIPBWD:
    case kAID_A_OUTOFFLIPFWD:
    case kAID_A_OUTOFMISTYBS:
    case kAID_A_OUTOFMISTYFS:
    case kAID_A_OUTOFRODEOBS:
    case kAID_A_OUTOFRODEOFS:
    case kAID_A_OUTOFSPINBS:
    case kAID_A_OUTOFSPINFS:
    case kAID_CC_BUTTSLIDE:
    case kAID_CC_FACESLIDE:
    case kAID_F_FALLINGCYCLE:
    case kAID_CC_CRUNCHCYCLE:
    case kAID_RSR_REG2FS:
    case kAID_RSR_FAKIE2FS:
    case kAID_RSR_REG2BS:
    case kAID_RSR_FAKIE2BS:
    case kAID_RSR_FS2REG:
    case kAID_RSR_FS2FAKIE:
    case kAID_RSR_BS2REG:
    case kAID_RSR_BS2FAKIE:
    case kAID_R_CRUISE2FINISH:
    case kAID_Finish0To:
    case kAID_Finish0Hold:
    case kAID_Finish1To:
    case kAID_Finish1Hold:
    case kAID_Finish2To:
    case kAID_Finish2Hold:
    case kAID_Finish3To:
    case kAID_Finish3Hold:
    case kAID_Finish4To:
    case kAID_Finish4Hold:
    case kAID_Finish5To:
    case kAID_Finish5Hold:
    case kAID_Finish6To:
    case kAID_Finish6Hold:
    case kAID_Finish7To:
    case kAID_Finish7Hold:
    case kAID_Finish8To:
    case kAID_Finish8Hold:
    case kAID_Finish9To:
    case kAID_Finish9Hold:
    case kAID_Finish10To:
    case kAID_Finish10Hold:
    case kAID_Finish11To:
    case kAID_Finish11Hold:
    case kAID_Finish12To:
    case kAID_Finish12Hold:
    case kAID_Finish13To:
    case kAID_Finish13Hold:
    case kAID_Finish14To:
    case kAID_Finish14Hold:
    case kAID_Finish15To:
    case kAID_Finish15Hold:
    case kAID_Finish16To:
    case kAID_Finish16Hold:
    case kAID_Finish17To:
    case kAID_Finish17Hold:
    case kAID_Finish18To:
    case kAID_Finish18Hold:
    case kAID_Finish19To:
    case kAID_Finish19Hold:
    case kAID_EliseFeBeautiful:
    case kAID_EliseFeLoveMe:
    case kAID_EliseFePerfect:
    case kAID_EliseFeBeautifulSway:
    case kAID_EliseFeLoveMeSway:
    case kAID_EliseFePerfectSway:
    case kAID_EliseBigFinish:
    case kAID_EliseFlcCandy:
    case kAID_EliseFlcHaHaYeah:
    case kAID_EliseFlcImGood:
    case kAID_EliseFldNeverBefore:
    case kAID_EliseFldOooh:
    case kAID_EliseFldThrownAway:
    case kAID_EliseSgApplause:
    case kAID_EliseSgLuvThisGame:
    case kAID_EliseSgPodium:
    case kAID_HiroFeDomo:
    case kAID_HiroFeSaveApplause:
    case kAID_HiroFeWinning:
    case kAID_HiroFeDomoSway:
    case kAID_HiroFeSaveApplauseSway:
    case kAID_HiroFeWinningSway:
    case kAID_HiroBigFinish:
    case kAID_HiroFlcBestEquip:
    case kAID_HiroFlcNoFlash:
    case kAID_HiroFlcTech:
    case kAID_HiroFldHowCould:
    case kAID_HiroFldMisJudged:
    case kAID_HiroFldStupidEquip:
    case kAID_HiroSgEyesClosed:
    case kAID_HiroSgThankYou:
    case kAID_HiroSgUKnowBest:
    case kAID_JPFeFete:
    case kAID_JPFeGagner:
    case kAID_JPFeMeilleur:
    case kAID_JPFeFeteSway:
    case kAID_JPFeGagnerSway:
    case kAID_JPFeMeilleurSway:
    case kAID_JPBigFinish:
    case kAID_JPFlcImbatable:
    case kAID_JPFlcMonpublic:
    case kAID_JPFlcUnecoursep:
    case kAID_JPFldIncroyable:
    case kAID_JPFldPeupas:
    case kAID_JPFldReve:
    case kAID_JPSgAutograph:
    case kAID_JPSgBonneChance:
    case kAID_JPSgGagnant:
    case kAID_JurgenFeGlammapus:
    case kAID_JurgenFeWunderbar:
    case kAID_JurgenFeYaahHaHa:
    case kAID_JurgenFeSway:
    case kAID_JurgenBigFinish:
    case kAID_JurgenFlcVictoryIsMine:
    case kAID_JurgenFlcDriving:
    case kAID_JurgenFlcIAmTheMaster:
    case kAID_JurgenFldAauugh:
    case kAID_JurgenFldNoNoNo:
    case kAID_JurgenFldNotPossible:
    case kAID_JurgenSgBeGood:
    case kAID_JurgenSgNothing:
    case kAID_JurgenSgStayBack:
    case kAID_KaoriFeRyokairyok:
    case kAID_KaoriFeWakarimash:
    case kAID_KaoriFeYoshiikkuz:
    case kAID_KaoriFeRyokairyokSway:
    case kAID_KaoriFeWakarimashSway:
    case kAID_KaoriFeYoshiikkuzSway:
    case kAID_KaoriBigFinish:
    case kAID_KaoriFlcLaughOutLoud:
    case kAID_KaoriFlcLettingMe:
    case kAID_KaoriFlcThatWasGreat:
    case kAID_KaoriFldAnotherRace:
    case kAID_KaoriFldEmbarassing:
    case kAID_KaoriFldWhatSuppose:
    case kAID_KaoriSgHai:
    case kAID_KaoriSgThanks:
    case kAID_KaoriSgWhataBeauty:
    case kAID_MacFeWhatever:
    case kAID_MacFeWow:
    case kAID_MacFeYahBlah:
    case kAID_MacFeSway:
    case kAID_MacBigFinish:
    case kAID_MacFlcThatRocks:
    case kAID_MacFlcTimeTested:
    case kAID_MacFlcYahBoy:
    case kAID_MacFldAauugh:
    case kAID_MacFldAwCmon:
    case kAID_MacFldThisSucks:
    case kAID_MacSgGiveItUp:
    case kAID_MacSgNumberOne:
    case kAID_MacSgShowTime:
    case kAID_MobyFeBrilliant:
    case kAID_MobyFeCrazy:
    case kAID_MobyFeWinner:
    case kAID_MobyFeBrilliantSway:
    case kAID_MobyFeCrazySway:
    case kAID_MobyFeWinnerSway:
    case kAID_MobyBigFinish:
    case kAID_MobyFlcCallMeMr:
    case kAID_MobyFlcCheersBoys:
    case kAID_MobyFlcOhYeah:
    case kAID_MobyFldAauugh:
    case kAID_MobyFldBullocks:
    case kAID_MobyFldRobbed:
    case kAID_MobySgMobyMoby:
    case kAID_MobySgMrJones:
    case kAID_MobySgSuperstar:
    case kAID_ZoeFeGirlsKickButt:
    case kAID_ZoeFePickMe:
    case kAID_ZoeFeYouRock:
    case kAID_ZoeFeGirlsKickButtSway:
    case kAID_ZoeFePickMeSway:
    case kAID_ZoeFeYouRockSway:
    case kAID_ZoeBigFinish:
    case kAID_ZoeFlcLookWho:
    case kAID_ZoeFlcOhYeahBaby:
    case kAID_ZoeFlcWooHoo:
    case kAID_ZoeFldOhNo:
    case kAID_ZoeFldTotallySucks:
    case kAID_ZoeFldWontHappen:
    case kAID_ZoeSgOkClass:
    case kAID_ZoeSgCompetition:
    case kAID_ZoeSgLetsGetIt:
    case kAID_MacLessonFinish2:
    case kAID_MacLessonFinish1:
    case kAID_MacLessonIntro1:
    case kAID_MacLessonFinish3:
    case kAID_MacLessonIntro2:
    case kAID_JPLessonIntro1:
    case kAID_JPLessonIntro2:
    case kAID_JPLessonFinish1:
    case kAID_JPLessonFinish2:
    case kAID_JPLessonFinish3:
    case kAID_JurgenLessonIntro1:
    case kAID_JurgenLessonIntro2:
    case kAID_JurgenLessonFinish1:
    case kAID_JurgenLessonFinish2:
    case kAID_JurgenLessonFinish3:
    case kAID_MobyLessonIntro1:
    case kAID_MobyLessonIntro2:
    case kAID_MobyLessonFinish1:
    case kAID_MobyLessonFinish2:
    case kAID_MobyLessonFinish3:
        state->Update = &UpdateNone;
        state->Expire = &ExpireNop;
        break;
    }
}

int cAnimPlayer::getClipCode()
{
    return *(kPlayerClipCodes[gRiderSequenceInfo[CurrentAnimID].Anim] + Rider->BoardKind);
}

cBoarderSequence* cAnimPlayer::getClipState(int id)
{
    return List.getState(id);
}

// Off the rail without a trick.
void cRiderAnim::playRailDismount()
{
    switch (Rider->RailslideMode) {
    case kRSM_BS:
        play(kAID_RSA_INTOBSAIR, 0, kClipPoint_Start);
        break;
    case kRSM_FS:
        play(kAID_RSA_INTOFSAIR, 0, kClipPoint_Start);
        break;
    default:
        play(kAID_J_AIRT2S, 0, kClipPoint_Start);
    }
}

// The crouch before a jump, wound up for the spin or flip the stick asks for: a row for none and for each of eight
// directions, a column for how he rides or slides (RailslideMode).
void cRiderAnim::playPrewind()
{
    int clips[9][5] = {
        { kAID_J_TAKEOFF, kAID_J_TAKEOFF, kAID_J_TAKEOFF, kAID_RSJ_FSTAKEOFF, kAID_RSJ_BSTAKEOFF },
        { kAID_J_TAKEOFFSPINFS, kAID_RSJ_TOFSROT, kAID_RSJ_TOFSROT, kAID_RSJ_FS_TOFSROT, kAID_RSJ_BS_TOFSROT },
        { kAID_J_TAKEOFFMISTYFS, kAID_J_TAKEOFFMISTYFS, kAID_J_TAKEOFFMISTYFS, kAID_RSJ_FS_TOFSROT, kAID_RSJ_BS_TOFSROT },
        { kAID_J_TAKEOFFFLIPFWD, kAID_RSJ_TOFLIPFWD, kAID_RSJ_TOFLIPFWD, kAID_RSJ_FS_TOFLIPFWD, kAID_RSJ_BS_TOFLIPBWD },
        { kAID_J_TAKEOFFMISTYBS, kAID_J_TAKEOFFMISTYBS, kAID_J_TAKEOFFMISTYBS, kAID_RSJ_FS_TOBSROT, kAID_RSJ_BS_TOBSROT },
        { kAID_J_TAKEOFFRODEOFS, kAID_J_TAKEOFFRODEOFS, kAID_J_TAKEOFFRODEOFS, kAID_RSJ_FS_TOFSROT, kAID_RSJ_BS_TOFSROT },
        { kAID_J_TAKEOFFFLIPBWD, kAID_RSJ_TOFLIPBWD, kAID_RSJ_TOFLIPBWD, kAID_RSJ_FS_TOFLIPBWD, kAID_RSJ_BS_TOFLIPFWD },
        { kAID_J_TAKEOFFRODEOBS, kAID_J_TAKEOFFRODEOBS, kAID_J_TAKEOFFRODEOBS, kAID_RSJ_FS_TOBSROT, kAID_RSJ_BS_TOBSROT },
        { kAID_J_TAKEOFFSPINBS, kAID_RSJ_TOBSROT, kAID_RSJ_TOBSROT, kAID_RSJ_FS_TOBSROT, kAID_RSJ_BS_TOBSROT },
    };
    cBoarder* rider = Rider;
    int surface = rider->RailslideMode;
    float along = rider->PrewindFlip.X;
    float across = rider->PrewindSpin.X;
    float angle;
    if (rider->IsRidingFakie != 0) {
        angle = EA::Math::fATan2(-along, -across);
    } else {
        angle = EA::Math::fATan2(along, across);
    }
    if (along == 0.0f && across == 0.0f) {
        play(clips[0][surface], 0, kClipPoint_Start);
    } else if (EA::Math::fAbs(angle) > 2.74889350f) {
        play(clips[1][surface], 0, kClipPoint_Start);
    } else if (angle > 1.96349537f) {
        play(clips[2][surface], 0, kClipPoint_Start);
    } else if (angle > 1.17809725f) {
        play(clips[3][surface], 0, kClipPoint_Start);
    } else if (angle > 0.392699093f) {
        play(clips[4][surface], 0, kClipPoint_Start);
    } else if (angle < -1.96349537f) {
        play(clips[5][surface], 0, kClipPoint_Start);
    } else if (angle < -1.17809725f) {
        play(clips[6][surface], 0, kClipPoint_Start);
    } else if (angle < -0.392699093f) {
        play(clips[7][surface], 0, kClipPoint_Start);
    } else {
        play(clips[8][surface], 0, kClipPoint_Start);
    }
}

// From a prewind into the spin or flip that it was for.
void cRiderAnim::playPrewindRelease()
{
    switch (CurrentAnimID) {
    case kAID_J_TAKEOFFFLIPFWD:
        play(kAID_A_INTOFLIPFWD, 0, kClipPoint_Start);
        break;
    case kAID_J_TAKEOFFFLIPBWD:
        play(kAID_A_INTOFLIPBWD, 0, kClipPoint_Start);
        break;
    case kAID_J_TAKEOFFMISTYBS:
        play(kAID_A_INTOMISTYBS, 0, kClipPoint_Start);
        break;
    case kAID_J_TAKEOFFMISTYFS:
        play(kAID_A_INTOMISTYFS, 0, kClipPoint_Start);
        break;
    case kAID_J_TAKEOFFRODEOBS:
        play(kAID_A_INTORODEOBS, 0, kClipPoint_Start);
        break;
    case kAID_J_TAKEOFFRODEOFS:
        play(kAID_A_INTORODEOFS, 0, kClipPoint_Start);
        break;
    case kAID_J_TAKEOFFSPINBS:
        play(kAID_A_INTOSPINBS, 0, kClipPoint_Start);
        break;
    case kAID_J_TAKEOFFSPINFS:
        play(kAID_A_INTOSPINFS, 0, kClipPoint_Start);
        break;
    case kAID_RSJ_FS_TOFSROT:
        play(kAID_RSA_FS_INTOFSROT, 0, kClipPoint_Start);
        break;
    case kAID_RSJ_FS_TOBSROT:
        play(kAID_RSA_FS_INTOBSROT, 0, kClipPoint_Start);
        break;
    case kAID_RSJ_FS_TOFLIPFWD:
        play(kAID_RSA_FS_INTOFLIPFWD, 0, kClipPoint_Start);
        break;
    case kAID_RSJ_FS_TOFLIPBWD:
        play(kAID_RSA_FS_INTOFLIPBWD, 0, kClipPoint_Start);
        break;
    case kAID_RSJ_BS_TOFSROT:
        play(kAID_RSA_BS_INTOFSROT, 0, kClipPoint_Start);
        break;
    case kAID_RSJ_BS_TOBSROT:
        play(kAID_RSA_BS_INTOBSROT, 0, kClipPoint_Start);
        break;
    case kAID_RSJ_BS_TOFLIPFWD:
        play(kAID_RSA_BS_INTOFLIPFWD, 0, kClipPoint_Start);
        break;
    case kAID_RSJ_BS_TOFLIPBWD:
        play(kAID_RSA_BS_INTOFLIPBWD, 0, kClipPoint_Start);
        break;
    case kAID_RSJ_TOFSROT:
        play(kAID_A_INTOSPINFS, 0, kClipPoint_Start);
        break;
    case kAID_RSJ_TOBSROT:
        play(kAID_A_INTOSPINBS, 0, kClipPoint_Start);
        break;
    case kAID_RSJ_TOFLIPFWD:
        play(kAID_A_INTOFLIPFWD, 0, kClipPoint_Start);
        break;
    case kAID_RSJ_TOFLIPBWD:
        play(kAID_A_INTOFLIPBWD, 0, kClipPoint_Start);
        break;
    }
}

// Out of the spin or flip that plays.
void cRiderAnim::playSpinExit()
{
    int id = CurrentAnimID;
    if (id == kAID_A_INTOFLIPFWD) {
        play(kAID_A_OUTOFFLIPFWD, 0, kClipPoint_Start);
    } else if (id == kAID_A_INTOFLIPBWD) {
        play(kAID_A_OUTOFFLIPBWD, 0, kClipPoint_Start);
    } else if (id == kAID_A_INTOMISTYBS) {
        play(kAID_A_OUTOFMISTYBS, 0, kClipPoint_Start);
    } else if (id == kAID_A_INTOMISTYFS) {
        play(kAID_A_OUTOFMISTYFS, 0, kClipPoint_Start);
    } else if (id == kAID_A_INTORODEOBS) {
        play(kAID_A_OUTOFRODEOBS, 0, kClipPoint_Start);
    } else if (id == kAID_A_INTORODEOFS) {
        play(kAID_A_OUTOFRODEOFS, 0, kClipPoint_Start);
    } else if (id == kAID_A_INTOSPINBS) {
        play(kAID_A_OUTOFSPINBS, 0, kClipPoint_Start);
    } else if (id == kAID_A_INTOSPINFS) {
        play(kAID_A_OUTOFSPINFS, 0, kClipPoint_Start);
    } else if (id == kAID_RSA_FS_INTOFSROT) {
        play(kAID_A_OUTOFSPINFS, 0, kClipPoint_Start);
    } else if (id == kAID_RSA_FS_INTOBSROT) {
        play(kAID_A_OUTOFSPINBS, 0, kClipPoint_Start);
    } else if (id == kAID_RSA_FS_INTOFLIPFWD) {
        play(kAID_A_OUTOFFLIPFWD, 0, kClipPoint_Start);
    } else if (id == kAID_RSA_FS_INTOFLIPBWD) {
        play(kAID_A_OUTOFFLIPBWD, 0, kClipPoint_Start);
    } else if (id == kAID_RSA_BS_INTOFSROT) {
        play(kAID_A_OUTOFSPINFS, 0, kClipPoint_Start);
    } else if (id == kAID_RSA_BS_INTOBSROT) {
        play(kAID_A_OUTOFSPINBS, 0, kClipPoint_Start);
    } else if (id == kAID_RSA_BS_INTOFLIPFWD) {
        play(kAID_A_OUTOFFLIPFWD, 0, kClipPoint_Start);
    } else if (id == kAID_RSA_BS_INTOFLIPBWD) {
        play(kAID_A_OUTOFFLIPBWD, 0, kClipPoint_Start);
    } else if (id == kAID_A_FLIPCYCLEFWD) {
        play(kAID_A_OUTOFFLIPFWD, 0, kClipPoint_Start);
    } else if (id == kAID_A_FLIPCYCLEBWD) {
        play(kAID_A_OUTOFFLIPBWD, 0, kClipPoint_Start);
    } else if (id == kAID_A_MISTYCYCLEBS) {
        play(kAID_A_OUTOFMISTYBS, 0, kClipPoint_Start);
    } else if (id == kAID_A_MISTYCYCLEFS) {
        play(kAID_A_OUTOFMISTYFS, 0, kClipPoint_Start);
    } else if (id == kAID_A_RODEOCYCLEBS) {
        play(kAID_A_OUTOFRODEOBS, 0, kClipPoint_Start);
    } else if (id == kAID_A_RODEOCYCLEFS) {
        play(kAID_A_OUTOFRODEOFS, 0, kClipPoint_Start);
    } else if (id == kAID_A_SPINCYCLEBS) {
        play(kAID_A_OUTOFSPINBS, 0, kClipPoint_Start);
    } else if (id == kAID_A_SPINCYCLEFS) {
        play(kAID_A_OUTOFSPINFS, 0, kClipPoint_Start);
    }
}

// From a grab to its tweak, at the same speed.
void cRiderAnim::playTweak()
{
    int id = CurrentAnimID;
    FrameRateFactor = List.findState(id)->FrameRateFactor;
    switch (id) {
    case kAID_T_CANADIAN:
        play(kAID_TW_CANADIAN, 0, kClipPoint_Start);
        break;
    case kAID_T_CHICKENSALAD:
        play(kAID_TW_CHICKENSALAD, 0, kClipPoint_Start);
        break;
    case kAID_T_CRAIL:
        play(kAID_TW_CRAIL, 0, kClipPoint_Start);
        break;
    case kAID_T_CROSS:
        play(kAID_TW_CROSS, 0, kClipPoint_Start);
        break;
    case kAID_T_EXPERIMENT:
        play(kAID_TW_EXPERIMENT, 0, kClipPoint_Start);
        break;
    case kAID_T_FLYINGSQUIRREL:
        play(kAID_TW_FLYINGSQUIRREL, 0, kClipPoint_Start);
        break;
    case kAID_T_IGUANA:
        play(kAID_TW_IGUANA, 0, kClipPoint_Start);
        break;
    case kAID_T_INDY:
        play(kAID_TW_INDY, 0, kClipPoint_Start);
        break;
    case kAID_T_JAPAN:
        play(kAID_TW_JAPAN, 0, kClipPoint_Start);
        break;
    case kAID_T_LEIN:
        play(kAID_TW_LEIN, 0, kClipPoint_Start);
        break;
    case kAID_T_MELANCHOLY:
        play(kAID_TW_MELANCHOLY, 0, kClipPoint_Start);
        break;
    case kAID_T_METHOD:
        play(kAID_TW_METHOD, 0, kClipPoint_Start);
        break;
    case kAID_T_MUTE:
        play(kAID_TW_MUTE, 0, kClipPoint_Start);
        break;
    case kAID_T_NOSEGRAB:
        play(kAID_TW_NOSEGRAB, 0, kClipPoint_Start);
        break;
    case kAID_T_NUCLEAR:
        play(kAID_TW_NUCLEAR, 0, kClipPoint_Start);
        break;
    case kAID_T_ROASTBEEF:
        play(kAID_TW_ROASTBEEF, 0, kClipPoint_Start);
        break;
    case kAID_T_ROCKET:
        play(kAID_TW_ROCKET, 0, kClipPoint_Start);
        break;
    case kAID_T_SEATBELTAIR:
        play(kAID_TW_SEATBELTAIR, 0, kClipPoint_Start);
        break;
    case kAID_T_SKUNK:
        play(kAID_TW_SKUNK, 0, kClipPoint_Start);
        break;
    case kAID_T_SLOBAIR:
        play(kAID_TW_SLOBAIR, 0, kClipPoint_Start);
        break;
    case kAID_T_SPAGHETTI:
        play(kAID_TW_SPAGHETTI, 0, kClipPoint_Start);
        break;
    case kAID_T_STIFFY:
        play(kAID_TW_STIFFY, 0, kClipPoint_Start);
        break;
    case kAID_T_STALEFISH:
        play(kAID_TW_STALEFISH, 0, kClipPoint_Start);
        break;
    case kAID_T_STALEMASKY:
        play(kAID_TW_STALEMASKY, 0, kClipPoint_Start);
        break;
    case kAID_T_SWISSCHEESE:
        play(kAID_TW_SWISSCHEESE, 0, kClipPoint_Start);
        break;
    case kAID_T_TAILGRAB:
        play(kAID_TW_TAILGRAB, 0, kClipPoint_Start);
        break;
    }
    FrameRateFactor = 1.0f;
}

// Drops every sequence.
void cRiderAnim::reset()
{
    List.ring()->removeAll();
    CurrentAnimID = kAID_None;
    FrameRateFactor = 1.0f;
    GraftingMask = ALL_JOINTS;
    IsFlipped = kFalse;
    HeadingOffset = 0.0f;
}

float cAnimPlayer::getClipProgress()
{
    return getClipStateProgress(List.findState(CurrentAnimID));
}

int cAnimPlayer::isAtClipStart()
{
    return List.findState(CurrentAnimID)->Frames[0] == 0.0f;
}

// Whether the grab has its hand on the board: the current clip has passed its event 1.
int cAnimPlayer::isGrabReached()
{
    return List.findState(CurrentAnimID)->words()[1] >> 1 & 1;
}

// Whether the clip is at its last frame.
int cAnimPlayer::isClipFinished()
{
    cBoarderSequence* state = List.findState(CurrentAnimID);
    return state->Frames[0] >= static_cast<float>(static_cast<int>(state->Anims[0]->Frames->Count) - 1);
}

// Whether the current clip has passed one of its clip points; 1 if none plays. The start and the end never count.
int cAnimPlayer::isCurrentAnimEventSet(int point)
{
    switch (point) {
    case kClipPoint_Event3: {
        cBoarderSequence* state = List.findState(CurrentAnimID);
        if (!state) { // written out, unlike the cases below: the branch goes the other way
            return 1;
        }
        return (state->words()[1] >> 3) & 1;
    }
    case kClipPoint_Event4: {
        cBoarderSequence* state = List.findState(CurrentAnimID);
        return state ? (state->words()[1] >> 4) & 1 : 1;
    }
    case kClipPoint_Event5: {
        cBoarderSequence* state = List.findState(CurrentAnimID);
        return state ? (state->words()[1] >> 5) & 1 : 1;
    }
    case kClipPoint_Event6: {
        cBoarderSequence* state = List.findState(CurrentAnimID);
        return state ? (state->words()[1] >> 6) & 1 : 1;
    }
    case kClipPoint_Event1: {
        cBoarderSequence* state = List.findState(CurrentAnimID);
        return state ? (state->words()[1] >> 1) & 1 : 1;
    }
    case kClipPoint_Start:
    case kClipPoint_End:
        return 0;
    }
    return 0;
}

// Whether the current clip passed one of its clip points in the last step.
int cAnimPlayer::isCurrentAnimEventJustSet(int point)
{
    switch (point) {
    case kClipPoint_Event3: {
        cBoarderSequence* state = List.findState(CurrentAnimID);
        if (!state) { // written out, unlike the cases below: the branch goes the other way
            return 1;
        }
        return (state->words()[0] >> 3) & 1;
    }
    case kClipPoint_Event4: {
        cBoarderSequence* state = List.findState(CurrentAnimID);
        return state ? (state->words()[0] >> 4) & 1 : 1;
    }
    case kClipPoint_Event5: {
        cBoarderSequence* state = List.findState(CurrentAnimID);
        return state ? (state->words()[0] >> 5) & 1 : 1;
    }
    case kClipPoint_Event6: {
        cBoarderSequence* state = List.findState(CurrentAnimID);
        return state ? (state->words()[0] >> 6) & 1 : 1;
    }
    case kClipPoint_Event1: {
        cBoarderSequence* state = List.findState(CurrentAnimID);
        return state ? (state->words()[0] >> 1) & 1 : 1;
    }
    case kClipPoint_Start:
    case kClipPoint_End:
        return 0;
    }
    return 0;
}

// The hair's player: its style's row of kHairClips.
cHairAnim::cHairAnim(int head)
{
    switch (head) {
    case kHead_Elise:
    case kHead_Elise2:
        Style = 0;
        break;
    case kHead_Kaori:
    case kHead_Kaori2:
        Style = 1;
        break;
    case kHead_Zoe:
    case kHead_Zoe2:
        Style = 2;
        break;
    default:
        Style = -1;
        break;
    }
}

void cHairAnim::setHandlers(cBoarderSequence* state)
{
    state->Update = &Update;
    state->Expire = &Expire;
}

// Each of these starts the hair's clip for how he moves, in this rider's hair style.
int cHairAnim::startIdle()
{
    cBoarderSequence* state = newSequence();
    state->Id = 0;
    setHandlers(state);
    tRiderSequenceInfo def;
    MEM_copy(&def, &gHairSequenceDefault, sizeof(def));
    def.Anim = static_cast<tAIAnimClipID>(kHairClips[Style].Clips[kHairClip_Idle]);
    return Start.start(state, &List, 0, 0, 0, &def);
}

// Starts the clip that the hair style has for "backward slow".
int cHairAnim::startBackwardSlow()
{
    cBoarderSequence* state = newSequence();
    state->Id = 1;
    setHandlers(state);
    tRiderSequenceInfo def;
    MEM_copy(&def, &gHairSequenceDefault, sizeof(def));
    def.Anim = static_cast<tAIAnimClipID>(kHairClips[Style].Clips[kHairClip_BackwardSlow]);
    return Start.start(state, &List, 1, 0, 0, &def);
}

// Starts the clip that the hair style has for "forward slow".
int cHairAnim::startForwardSlow()
{
    cBoarderSequence* state = newSequence();
    state->Id = 4;
    setHandlers(state);
    tRiderSequenceInfo def;
    MEM_copy(&def, &gHairSequenceDefault, sizeof(def));
    def.Anim = static_cast<tAIAnimClipID>(kHairClips[Style].Clips[kHairClip_ForwardSlow]);
    return Start.start(state, &List, 4, 0, 0, &def);
}

// Starts the clip that the hair style has for "backward fast".
int cHairAnim::startBackwardFast()
{
    cBoarderSequence* state = newSequence();
    state->Id = 1;
    setHandlers(state);
    tRiderSequenceInfo def;
    MEM_copy(&def, &gHairSequenceDefault, sizeof(def));
    def.Anim = static_cast<tAIAnimClipID>(kHairClips[Style].Clips[kHairClip_BackwardFast]);
    return Start.start(state, &List, 1, 0, 0, &def);
}

// Starts the clip that the hair style has for "forward fast".
int cHairAnim::startForwardFast()
{
    cBoarderSequence* state = newSequence();
    state->Id = 4;
    setHandlers(state);
    tRiderSequenceInfo def;
    MEM_copy(&def, &gHairSequenceDefault, sizeof(def));
    def.Anim = static_cast<tAIAnimClipID>(kHairClips[Style].Clips[kHairClip_ForwardFast]);
    return Start.start(state, &List, 4, 0, 0, &def);
}

// Starts the clip that the hair style has for the one side.
int cHairAnim::startSideNegative()
{
    cBoarderSequence* state = newSequence();
    state->Id = 6;
    setHandlers(state);
    tRiderSequenceInfo def;
    MEM_copy(&def, &gHairSequenceDefault, sizeof(def));
    def.Anim = static_cast<tAIAnimClipID>(kHairClips[Style].Clips[kHairClip_SideNegative]);
    return Start.start(state, &List, 6, 0, 0, &def);
}

// Starts the clip that the hair style has for the other side.
int cHairAnim::startSidePositive()
{
    cBoarderSequence* state = newSequence();
    state->Id = 7;
    setHandlers(state);
    tRiderSequenceInfo def;
    MEM_copy(&def, &gHairSequenceDefault, sizeof(def));
    def.Anim = static_cast<tAIAnimClipID>(kHairClips[Style].Clips[kHairClip_SidePositive]);
    return Start.start(state, &List, 7, 0, 0, &def);
}

// Starts the clip that the hair style has for rising.
int cHairAnim::startRising()
{
    cBoarderSequence* state = newSequence();
    state->Id = 3;
    setHandlers(state);
    tRiderSequenceInfo def;
    MEM_copy(&def, &gHairSequenceDefault, sizeof(def));
    def.Anim = static_cast<tAIAnimClipID>(kHairClips[Style].Clips[kHairClip_Rising]);
    return Start.start(state, &List, 3, 0, 0, &def);
}

// Starts the clip that the hair style has for falling.
int cHairAnim::startFalling()
{
    cBoarderSequence* state = newSequence();
    state->Id = 8;
    setHandlers(state);
    tRiderSequenceInfo def;
    MEM_copy(&def, &gHairSequenceDefault, sizeof(def));
    def.Anim = static_cast<tAIAnimClipID>(kHairClips[Style].Clips[kHairClip_Falling]);
    return Start.start(state, &List, 8, 0, 0, &def);
}

cSequenceUpdate* cHairAnim::getUpdate()
{
    return &Update;
}

cSequenceUpdate* cRiderAnim::getUpdateTakeoff()
{
    return &UpdateTakeoff;
}

cSequenceUpdate* cRiderAnim::getUpdateNone()
{
    return &UpdateNone;
}

cSequenceUpdate* cRiderAnim::getUpdateRail()
{
    return &UpdateRail;
}

cSequenceUpdate* cRiderAnim::getUpdatePrewind()
{
    return &UpdatePrewind;
}

cSequenceUpdate* cRiderAnim::getUpdateCrouch()
{
    return &UpdateCrouch;
}

cSequenceUpdate* cRiderAnim::getUpdateGateRock()
{
    return &UpdateGateRock;
}

cSequenceUpdate* cRiderAnim::getUpdateHoldMark()
{
    return &UpdateHoldMark;
}

cSequenceUpdate* cRiderAnim::getUpdateSwitch()
{
    return &UpdateSwitch;
}

cSequenceUpdate* cRiderAnim::getUpdateAirAdjust()
{
    return &UpdateAirAdjust;
}

cSequenceUpdate* cRiderAnim::getUpdateAirCycle()
{
    return &UpdateAirCycle;
}

// Whether the current clip passed its event 14 in the last step (Set: whether it has passed it at all); 1 if none
// plays. There is a pair of these for each event.
int cAnimPlayer::isCurrentAnimEvent14JustSet()
{
    cBoarderSequence* state = List.findState(CurrentAnimID);
    if (state == 0) {
        return 1;
    }
    return state->words()[0] >> 14 & 1;
}

int cAnimPlayer::isCurrentAnimEvent14Set()
{
    cBoarderSequence* state = List.findState(CurrentAnimID);
    if (state == 0) {
        return 1;
    }
    return state->words()[1] >> 14 & 1;
}

int cAnimPlayer::isCurrentAnimEvent13JustSet()
{
    cBoarderSequence* state = List.findState(CurrentAnimID);
    if (state == 0) {
        return 1;
    }
    return state->words()[0] >> 13 & 1;
}

int cAnimPlayer::isCurrentAnimEvent13Set()
{
    cBoarderSequence* state = List.findState(CurrentAnimID);
    if (state == 0) {
        return 1;
    }
    return state->words()[1] >> 13 & 1;
}

int cAnimPlayer::isCurrentAnimEvent12JustSet()
{
    cBoarderSequence* state = List.findState(CurrentAnimID);
    if (state == 0) {
        return 1;
    }
    return state->words()[0] >> 12 & 1;
}

int cAnimPlayer::isCurrentAnimEvent12Set()
{
    cBoarderSequence* state = List.findState(CurrentAnimID);
    if (state == 0) {
        return 1;
    }
    return state->words()[1] >> 12 & 1;
}

int cAnimPlayer::isCurrentAnimEvent11JustSet()
{
    cBoarderSequence* state = List.findState(CurrentAnimID);
    if (state == 0) {
        return 1;
    }
    return state->words()[0] >> 11 & 1;
}

int cAnimPlayer::isCurrentAnimEvent11Set()
{
    cBoarderSequence* state = List.findState(CurrentAnimID);
    if (state == 0) {
        return 1;
    }
    return state->words()[1] >> 11 & 1;
}

int cAnimPlayer::isCurrentAnimEvent10JustSet()
{
    cBoarderSequence* state = List.findState(CurrentAnimID);
    if (state == 0) {
        return 1;
    }
    return state->words()[0] >> 10 & 1;
}

int cAnimPlayer::isCurrentAnimEvent10Set()
{
    cBoarderSequence* state = List.findState(CurrentAnimID);
    if (state == 0) {
        return 1;
    }
    return state->words()[1] >> 10 & 1;
}

int cAnimPlayer::isCurrentAnimEvent9JustSet()
{
    cBoarderSequence* state = List.findState(CurrentAnimID);
    if (state == 0) {
        return 1;
    }
    return state->words()[0] >> 9 & 1;
}

int cAnimPlayer::isCurrentAnimEvent9Set()
{
    cBoarderSequence* state = List.findState(CurrentAnimID);
    if (state == 0) {
        return 1;
    }
    return state->words()[1] >> 9 & 1;
}

int cAnimPlayer::isCurrentAnimEvent8JustSet()
{
    cBoarderSequence* state = List.findState(CurrentAnimID);
    if (state == 0) {
        return 1;
    }
    return state->words()[0] >> 8 & 1;
}

int cAnimPlayer::isCurrentAnimEvent8Set()
{
    cBoarderSequence* state = List.findState(CurrentAnimID);
    if (state == 0) {
        return 1;
    }
    return state->words()[1] >> 8 & 1;
}

int cAnimPlayer::isCurrentAnimEvent7JustSet()
{
    cBoarderSequence* state = List.findState(CurrentAnimID);
    if (state == 0) {
        return 1;
    }
    return (state->words()[0] & 0x80) != 0;
}

int cAnimPlayer::isCurrentAnimEvent7Set()
{
    cBoarderSequence* state = List.findState(CurrentAnimID);
    if (state == 0) {
        return 1;
    }
    return (state->words()[1] & 0x80) != 0;
}

int cAnimPlayer::isCurrentAnimEvent6JustSet()
{
    cBoarderSequence* state = List.findState(CurrentAnimID);
    if (state == 0) {
        return 1;
    }
    return state->words()[0] >> 6 & 1;
}

int cAnimPlayer::isCurrentAnimEvent6Set()
{
    cBoarderSequence* state = List.findState(CurrentAnimID);
    if (state == 0) {
        return 1;
    }
    return state->words()[1] >> 6 & 1;
}

int cAnimPlayer::isCurrentAnimEvent5JustSet()
{
    cBoarderSequence* state = List.findState(CurrentAnimID);
    if (state == 0) {
        return 1;
    }
    return state->words()[0] >> 5 & 1;
}

int cAnimPlayer::isCurrentAnimEvent5Set()
{
    cBoarderSequence* state = List.findState(CurrentAnimID);
    if (state == 0) {
        return 1;
    }
    return state->words()[1] >> 5 & 1;
}

int cAnimPlayer::isCurrentAnimEvent4JustSet()
{
    cBoarderSequence* state = List.findState(CurrentAnimID);
    if (state == 0) {
        return 1;
    }
    return state->words()[0] >> 4 & 1;
}

int cAnimPlayer::isCurrentAnimEvent4Set()
{
    cBoarderSequence* state = List.findState(CurrentAnimID);
    if (state == 0) {
        return 1;
    }
    return state->words()[1] >> 4 & 1;
}

int cAnimPlayer::isCurrentAnimEvent3JustSet()
{
    cBoarderSequence* state = List.findState(CurrentAnimID);
    if (state == 0) {
        return 1;
    }
    return state->words()[0] >> 3 & 1;
}

int cAnimPlayer::isCurrentAnimEvent3Set()
{
    cBoarderSequence* state = List.findState(CurrentAnimID);
    if (state == 0) {
        return 1;
    }
    return state->words()[1] >> 3 & 1;
}

int cAnimPlayer::isCurrentAnimEvent2JustSet()
{
    cBoarderSequence* state = List.findState(CurrentAnimID);
    if (state == 0) {
        return 1;
    }
    return state->words()[0] >> 2 & 1;
}

int cAnimPlayer::isCurrentAnimEvent2Set()
{
    cBoarderSequence* state = List.findState(CurrentAnimID);
    if (state == 0) {
        return 1;
    }
    return state->words()[1] >> 2 & 1;
}

int cAnimPlayer::isCurrentAnimEvent1JustSet()
{
    cBoarderSequence* state = List.findState(CurrentAnimID);
    if (state == 0) {
        return 1;
    }
    return state->words()[0] >> 1 & 1;
}

int cAnimPlayer::isCurrentAnimEvent1Set()
{
    cBoarderSequence* state = List.findState(CurrentAnimID);
    if (state == 0) {
        return 1;
    }
    return state->words()[1] >> 1 & 1;
}

int cAnimPlayer::isCurrentAnimEvent0JustSet()
{
    cBoarderSequence* state = List.findState(CurrentAnimID);
    if (state == 0) {
        return 1;
    }
    return state->words()[0] & 1;
}

int cAnimPlayer::isCurrentAnimEvent0Set()
{
    cBoarderSequence* state = List.findState(CurrentAnimID);
    if (state == 0) {
        return 1;
    }
    return state->words()[1] & 1;
}

// Whether the current sequence is of a category; one of these for each.
bool cAnimPlayer::isCurrentAnimCategory19()
{
    return gRiderSequenceInfo[CurrentAnimID].AnimCategory == 0x13;
}

bool cAnimPlayer::isCurrentAnimCategory18()
{
    return gRiderSequenceInfo[CurrentAnimID].AnimCategory == kAnimCategory_WStretched;
}

bool cAnimPlayer::isCurrentAnimCategory17()
{
    return gRiderSequenceInfo[CurrentAnimID].AnimCategory == kAnimCategory_WCrunched;
}

bool cAnimPlayer::isCurrentAnimCategory16()
{
    return gRiderSequenceInfo[CurrentAnimID].AnimCategory == kAnimCategory_Tweak;
}

bool cAnimPlayer::isCurrentAnimCategory15()
{
    return gRiderSequenceInfo[CurrentAnimID].AnimCategory == kAnimCategory_Grab;
}

bool cAnimPlayer::isCurrentAnimCategory14()
{
    return gRiderSequenceInfo[CurrentAnimID].AnimCategory == kAnimCategory_Scene;
}

bool cAnimPlayer::isCurrentAnimCategory13()
{
    return gRiderSequenceInfo[CurrentAnimID].AnimCategory == kAnimCategory_SpinCycle;
}

bool cAnimPlayer::isCurrentAnimCategory12()
{
    return gRiderSequenceInfo[CurrentAnimID].AnimCategory == kAnimCategory_SpinChange;
}

bool cAnimPlayer::isCurrentAnimCategory11()
{
    return gRiderSequenceInfo[CurrentAnimID].AnimCategory == kAnimCategory_RailSpin;
}

bool cAnimPlayer::isCurrentAnimCategory10()
{
    return gRiderSequenceInfo[CurrentAnimID].AnimCategory == kAnimCategory_Railslide;
}

bool cAnimPlayer::isCurrentAnimCategory9()
{
    return gRiderSequenceInfo[CurrentAnimID].AnimCategory == 0x9;
}

bool cAnimPlayer::isCurrentAnimCategory8()
{
    return gRiderSequenceInfo[CurrentAnimID].AnimCategory == kAnimCategory_Land;
}

bool cAnimPlayer::isCurrentAnimCategory7()
{
    return gRiderSequenceInfo[CurrentAnimID].AnimCategory == kAnimCategory_Jump;
}

bool cAnimPlayer::isCurrentAnimCategory6()
{
    return gRiderSequenceInfo[CurrentAnimID].AnimCategory == kAnimCategory_Extra;
}

bool cAnimPlayer::isCurrentAnimCategory5()
{
    return gRiderSequenceInfo[CurrentAnimID].AnimCategory == kAnimCategory_GetUp;
}

bool cAnimPlayer::isCurrentAnimCategory4()
{
    return gRiderSequenceInfo[CurrentAnimID].AnimCategory == 0x4;
}

bool cAnimPlayer::isCurrentAnimCategory3()
{
    return gRiderSequenceInfo[CurrentAnimID].AnimCategory == kAnimCategory_Finish;
}

bool cAnimPlayer::isCurrentAnimCategory2()
{
    return gRiderSequenceInfo[CurrentAnimID].AnimCategory == kAnimCategory_Cruise;
}

bool cAnimPlayer::isCurrentAnimCategory1()
{
    return gRiderSequenceInfo[CurrentAnimID].AnimCategory == kAnimCategory_Bump;
}

bool cAnimPlayer::isCurrentAnimCategory0()
{
    return gRiderSequenceInfo[CurrentAnimID].AnimCategory == kAnimCategory_AirCycle;
}

// Ends every sequence at once.
void cAnimPlayer::stopAll()
{
    List.ring()->removeAll();
    CurrentAnimID = kAID_None;
    FrameRateFactor = 1.0f;
    GraftingMask = ALL_JOINTS;
    IsFlipped = kFalse;
    HeadingOffset = 0.0f;
}

// The unit's initialised data (retail's values; scripts/check_data.py compares them).
tHairClips kHairClips[3] = {
    { { 343, 344, 346, 347, 348, 349, 350, 345, 342 } }, { { 352, 353, 355, 356, 357, 358, 359, 354, 351 } },
    { { 361, 362, 364, 365, 366, 367, 368, 363, 360 } },
};

// What a hair sequence's description starts as.
tRiderSequenceInfo gHairSequenceDefault =
    RIDER_SEQUENCE(none, 0, 19, kSequence_Loops | kSequence_FadesIfFree); // the clip is filled in; nothing asks for 19

// The clips that a choice picks from (rows of kPlayerClipCodes, as in the tables below), one row for each choice.
extern const int kStartRandomOf3Clips[3] = { 85, 86, 87 };
extern const int kStartRandom2By3Clips[2][3] = { { 117, 115, 114 }, { 118, 116, 114 } };
extern const int kStartRandom3By2Clips[3][2] = { { 108, 111 }, { 109, 112 }, { 110, 113 } };
extern const int kStartRandomOf5Clips[5] = { 121, 122, 123, 124, 125 };
extern const int kTurnAlpineClips[3][6] = {
    { 128, 127, 130, 129, 97, 98 },
    { 132, 131, 134, 133, 97, 98 },
    { 136, 135, 138, 137, 97, 98 },
};

// The upright and the crouched clip without a direction, then a clip for each of eight directions, from the stick to
// backside round by the flip backwards (cUpdatePrewind). A column for each value of RailslideMode.
extern const int kPrewindClips[10][5] = {
    { 128, 128, 128, 143, 140 },
    { 105, 105, 105, 143, 140 },
    { 73, 73, 73, 168, 172 },
    { 70, 70, 70, 168, 172 },
    { 68, 68, 68, 165, 170 },
    { 69, 69, 69, 167, 171 },
    { 74, 74, 74, 167, 171 },
    { 71, 71, 71, 167, 171 },
    { 67, 67, 67, 166, 169 },
    { 72, 72, 72, 168, 172 },
};

// The upright and the crouched clip for leaning to one side, to the other and not at all, by RailslideMode.
extern const int kRailClips[6][5] = {
    { 127, 146, 146, 145, 142 },
    { 129, 154, 154, 153, 151 },
    { 128, 146, 146, 144, 141 },
    { 130, 154, 154, 152, 150 },
    { 128, 146, 146, 148, 147 },
    { 130, 154, 154, 156, 155 },
};

// How each sequence is played: its id (the row; the macro leaves it out), its clip, its category and its flags.
const tRiderSequenceInfo gRiderSequenceInfo[421] = {
    RIDER_SEQUENCE(kAID_G_GATESTART, 58, kAnimCategory_Scene,
                   kSequence_HasUpdateRule | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_GateLaunch, 58, kAnimCategory_Scene,
                   kSequence_HasUpdateRule | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_G_GATE2BASE, 57, kAnimCategory_Scene, kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_SG_FREERIDEGU, 201, kAnimCategory_Scene, kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_StartGateIntoReady, 203, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateReadyCycle, 204, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateArmsCrossed, 205, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateCrouching, 206, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateEasyRock, 207, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateHandsBehindBack, 208, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateHandsOnHips, 209, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateLeanOnKnees, 210, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateWeightShift, 211, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateVisualization, 212, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateFreeRideAmbient, 202, kAnimCategory_Scene,
                   kSequence_Loops | kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateArmCycle, 213, kAnimCategory_Scene, kSequence_Loops | kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateBreatheCycle, 214, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateSwayCycle, 215, kAnimCategory_Scene, kSequence_Loops | kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateBigWeightShiftCycle, 216, kAnimCategory_Scene,
                   kSequence_Loops | kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateBoardSlideCycle, 217, kAnimCategory_Scene,
                   kSequence_Loops | kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateFromBoardsSlideCycle, 218, kAnimCategory_Scene,
                   kSequence_Loops | kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateHandsOnHeadSwayCycle, 219, kAnimCategory_Scene,
                   kSequence_Loops | kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateToBoardSlideCycle, 220, kAnimCategory_Scene,
                   kSequence_Loops | kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateAdjustBinding, 228, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateAdjustGloves, 229, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateClapOnce, 230, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateClick2Binding, 231, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateHerculesPose, 232, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateMilitarySalute, 233, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateSwingArms, 234, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateWave2Crowd, 235, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateWave2Hands, 236, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateArmsUpStretch, 237, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateBackStretch, 238, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateOneLegStretch, 239, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateShoulderStretch, 240, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateSquatStretch, 241, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateTwist, 242, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateTouchToes, 243, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateTouchToes2, 244, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateChestTapTS, 245, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateGunShotTS, 246, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGatePointTS, 247, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateShowMusclesHS, 248, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateWannaGoTS, 249, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateBrushOffHS, 221, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateBrushOffTS, 222, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateGetLostTS, 223, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateHeadShakeHS, 224, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateHeadShakeTS, 225, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateWhatHS, 226, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_StartGateWhatTS, 227, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_RL_BASECYCLEFAST, 106, kAnimCategory_Cruise,
                   kSequence_HasUpdateRule | kSequence_Fades),
    RIDER_SEQUENCE(kAID_R_SWITCH, 101, kAnimCategory_Cruise, kSequence_HasUpdateRule),
    RIDER_SEQUENCE(kAID_R_UNSWITCH, 102, kAnimCategory_Cruise, 0),
    RIDER_SEQUENCE(kAID_R_FAKIECRUISE, 96, kAnimCategory_Cruise,
                   kSequence_HasUpdateRule | kSequence_Fades),
    RIDER_SEQUENCE(kAID_R_SWITCH180HS, 103, kAnimCategory_Cruise, 0),
    RIDER_SEQUENCE(kAID_R_SWITCH180TS, 104, kAnimCategory_Cruise, 0),
    RIDER_SEQUENCE(kAID_R_PUSHTS, 108, kAnimCategory_Extra, kSequence_Fades),
    RIDER_SEQUENCE(kAID_R_ELBOWHS, 111, kAnimCategory_Extra, kSequence_Fades),
    RIDER_SEQUENCE(kAID_R_BOBBLESM, 117, kAnimCategory_Extra, kSequence_Fades),
    RIDER_SEQUENCE(kAID_R_BOBBLEM, 115, kAnimCategory_Extra, kSequence_Fades),
    RIDER_SEQUENCE(kAID_R_BOBBLEL, 114, kAnimCategory_Extra, kSequence_Fades),
    RIDER_SEQUENCE(kAID_L_ARMS, 93, kAnimCategory_Extra, kSequence_Fades),
    RIDER_SEQUENCE(kAID_L_TS, 95, kAnimCategory_Extra, kSequence_Fades),
    RIDER_SEQUENCE(kAID_L_HS, 94, kAnimCategory_Extra, kSequence_Fades),
    RIDER_SEQUENCE(kAID_R_HEADCHECKTS, 119, kAnimCategory_Extra, kSequence_Fades),
    RIDER_SEQUENCE(kAID_R_HEADCHECKHS, 120, kAnimCategory_Extra, kSequence_Fades),
    RIDER_SEQUENCE(kAID_Cheer, 121, kAnimCategory_Extra, kSequence_Fades),
    RIDER_SEQUENCE(kAID_A_LANDBOBBLE, 26, kAnimCategory_Extra, kSequence_Loops | kSequence_Fades),
    RIDER_SEQUENCE(kAID_J_PWDFWD, 68, kAnimCategory_Jump, kSequence_HasUpdateRule | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_J_TAKEOFF, 75, kAnimCategory_Jump,
                   kSequence_HasUpdateRule | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_J_TAKEOFFFLIPBWD, 76, kAnimCategory_Jump,
                   kSequence_HasUpdateRule | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_J_TAKEOFFFLIPFWD, 77, kAnimCategory_Jump,
                   kSequence_HasUpdateRule | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_J_TAKEOFFMISTYBS, 78, kAnimCategory_Jump,
                   kSequence_HasUpdateRule | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_J_TAKEOFFMISTYFS, 79, kAnimCategory_Jump,
                   kSequence_HasUpdateRule | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_J_TAKEOFFRODEOBS, 80, kAnimCategory_Jump,
                   kSequence_HasUpdateRule | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_J_TAKEOFFRODEOFS, 81, kAnimCategory_Jump,
                   kSequence_HasUpdateRule | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_J_TAKEOFFSPINBS, 83, kAnimCategory_Jump,
                   kSequence_HasUpdateRule | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_J_TAKEOFFSPINFS, 82, kAnimCategory_Jump,
                   kSequence_HasUpdateRule | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_J_2GO, 84, kAnimCategory_Cruise, kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_AA_BWD, 27, kAnimCategory_AirCycle, kSequence_HasUpdateRule | kSequence_Fades),
    RIDER_SEQUENCE(kAID_J_AIRT2S, 66, kAnimCategory_AirCycle, kSequence_HasUpdateRule | kSequence_Fades),
    RIDER_SEQUENCE(kAID_A_FALLRECOVER, 0, kAnimCategory_AirCycle, kSequence_Fades),
    RIDER_SEQUENCE(kAID_A_FAKIETOAIR, 25, kAnimCategory_AirCycle, 0),
    RIDER_SEQUENCE(kAID_A_INTOFLIPBWD, 9, kAnimCategory_SpinChange, kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_A_INTOFLIPFWD, 10, kAnimCategory_SpinChange, kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_A_INTOMISTYBS, 11, kAnimCategory_SpinChange, kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_A_INTOMISTYFS, 12, kAnimCategory_SpinChange, kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_A_INTORODEOBS, 13, kAnimCategory_SpinChange, kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_A_INTORODEOFS, 14, kAnimCategory_SpinChange, kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_A_INTOSPINBS, 15, kAnimCategory_SpinChange, kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_A_INTOSPINFS, 16, kAnimCategory_SpinChange, kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_A_FLIPCYCLEBWD, 1, kAnimCategory_SpinCycle,
                   kSequence_Loops | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_A_FLIPCYCLEFWD, 2, kAnimCategory_SpinCycle,
                   kSequence_Loops | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_A_MISTYCYCLEBS, 3, kAnimCategory_SpinCycle,
                   kSequence_Loops | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_A_MISTYCYCLEFS, 4, kAnimCategory_SpinCycle,
                   kSequence_Loops | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_A_RODEOCYCLEBS, 5, kAnimCategory_SpinCycle,
                   kSequence_Loops | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_A_RODEOCYCLEFS, 6, kAnimCategory_SpinCycle,
                   kSequence_Loops | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_A_SPINCYCLEBS, 7, kAnimCategory_SpinCycle,
                   kSequence_Loops | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_A_SPINCYCLEFS, 8, kAnimCategory_SpinCycle,
                   kSequence_Loops | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_A_OUTOFFLIPBWD, 17, kAnimCategory_SpinChange,
                   kSequence_HoldsEnd | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_A_OUTOFFLIPFWD, 18, kAnimCategory_SpinChange,
                   kSequence_HoldsEnd | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_A_OUTOFMISTYBS, 19, kAnimCategory_SpinChange,
                   kSequence_HoldsEnd | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_A_OUTOFMISTYFS, 20, kAnimCategory_SpinChange,
                   kSequence_HoldsEnd | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_A_OUTOFRODEOBS, 21, kAnimCategory_SpinChange,
                   kSequence_HoldsEnd | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_A_OUTOFRODEOFS, 22, kAnimCategory_SpinChange,
                   kSequence_HoldsEnd | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_A_OUTOFSPINBS, 23, kAnimCategory_SpinChange,
                   kSequence_HoldsEnd | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_A_OUTOFSPINFS, 24, kAnimCategory_SpinChange,
                   kSequence_HoldsEnd | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_L_ATOMIC, 85, kAnimCategory_Land, kSequence_Fades),
    RIDER_SEQUENCE(kAID_L_ATOMICBWD, 88, kAnimCategory_Land, kSequence_Fades),
    RIDER_SEQUENCE(kAID_L_FAKIE, 89, kAnimCategory_Land, kSequence_Fades),
    RIDER_SEQUENCE(kAID_L_NORMAL, 90, kAnimCategory_Land, kSequence_Fades),
    RIDER_SEQUENCE(kAID_L_TAIL, 91, kAnimCategory_Land, kSequence_Fades),
    RIDER_SEQUENCE(kAID_L_TAILBWD, 92, kAnimCategory_Land, kSequence_Fades),
    RIDER_SEQUENCE(kAID_B_BWD, 36, kAnimCategory_Bump, 0),
    RIDER_SEQUENCE(kAID_B_FWD, 35, kAnimCategory_Bump, 0),
    RIDER_SEQUENCE(kAID_B_HS, 31, kAnimCategory_Bump, 0),
    RIDER_SEQUENCE(kAID_B_TS, 32, kAnimCategory_Bump, 0),
    RIDER_SEQUENCE(kAID_B_HS2, 33, kAnimCategory_Bump, 0),
    RIDER_SEQUENCE(kAID_B_TS2, 34, kAnimCategory_Bump, 0),
    RIDER_SEQUENCE(kAID_CC_BUTTSLIDE, 37, kAnimCategory_WStretched, kSequence_Loops | kSequence_Fades),
    RIDER_SEQUENCE(kAID_CC_FACESLIDE, 39, kAnimCategory_WStretched, kSequence_Loops | kSequence_Fades),
    RIDER_SEQUENCE(kAID_F_FALLINGCYCLE, 40, kAnimCategory_WStretched, kSequence_Loops | kSequence_Fades),
    RIDER_SEQUENCE(kAID_CC_CRUNCHCYCLE, 38, kAnimCategory_WCrunched, kSequence_Loops | kSequence_Fades),
    RIDER_SEQUENCE(kAID_CT_CRUNCH2STRETCH, 54, kAnimCategory_WCrunched, kSequence_Fades),
    RIDER_SEQUENCE(kAID_CI_BUTT, 41, kAnimCategory_WCrunched, kSequence_Fades),
    RIDER_SEQUENCE(kAID_CI_FACE, 42, kAnimCategory_WCrunched, kSequence_Fades),
    RIDER_SEQUENCE(kAID_CI_FEET, 43, kAnimCategory_WCrunched, kSequence_Fades),
    RIDER_SEQUENCE(kAID_CI_HEAD, 44, kAnimCategory_WCrunched, kSequence_Fades),
    RIDER_SEQUENCE(kAID_CI_LEFT, 45, kAnimCategory_WCrunched, kSequence_Fades),
    RIDER_SEQUENCE(kAID_CI_RIGHT, 46, kAnimCategory_WCrunched, kSequence_Fades),
    RIDER_SEQUENCE(kAID_I_BUTT, 47, kAnimCategory_WStretched, kSequence_Fades),
    RIDER_SEQUENCE(kAID_I_FACE, 48, kAnimCategory_WStretched, kSequence_Fades),
    RIDER_SEQUENCE(kAID_I_FEET, 49, kAnimCategory_WStretched, kSequence_Fades),
    RIDER_SEQUENCE(kAID_I_HEAD, 50, kAnimCategory_WStretched, kSequence_Fades),
    RIDER_SEQUENCE(kAID_I_LEFT, 51, kAnimCategory_WStretched, kSequence_Fades),
    RIDER_SEQUENCE(kAID_I_RIGHT, 52, kAnimCategory_WStretched, kSequence_Fades),
    RIDER_SEQUENCE(kAID_CT_ROLLBWD2BASE, 53, kAnimCategory_GetUp, 0),
    RIDER_SEQUENCE(kAID_GU_FROMBUTTFWD, 59, kAnimCategory_GetUp, 0),
    RIDER_SEQUENCE(kAID_GU_FROMBUTTRIGHT, 60, kAnimCategory_GetUp, 0),
    RIDER_SEQUENCE(kAID_GU_FROMFACEBWD, 62, kAnimCategory_GetUp, 0),
    RIDER_SEQUENCE(kAID_GU_FROMFACEFWD, 63, kAnimCategory_GetUp, 0),
    RIDER_SEQUENCE(kAID_GU_FROMFACERIGHT, 64, kAnimCategory_GetUp, 0),
    RIDER_SEQUENCE(kAID_CT_CRUNCH2BASE, 55, kAnimCategory_GetUp, kSequence_Fades),
    RIDER_SEQUENCE(kAID_CT_STRETCH2BASE, 56, kAnimCategory_GetUp, kSequence_Fades),
    RIDER_SEQUENCE(kAID_GU_FROMBUTTRIGHT2FAKIE, 61, kAnimCategory_GetUp, 0),
    RIDER_SEQUENCE(kAID_GU_FROMFACERIGHT2FAKIE, 65, kAnimCategory_GetUp, 0),
    RIDER_SEQUENCE(kAID_RS_CYCLEBASE, 146, kAnimCategory_Railslide,
                   kSequence_HasUpdateRule | kSequence_Loops),
    RIDER_SEQUENCE(kAID_RS_FAKIE, 146, kAnimCategory_Railslide, kSequence_HasUpdateRule | kSequence_Loops),
    RIDER_SEQUENCE(kAID_RS_FSANTIC, 143, kAnimCategory_Railslide, kSequence_HasUpdateRule),
    RIDER_SEQUENCE(kAID_RS_BSANTIC, 140, kAnimCategory_Railslide, kSequence_HasUpdateRule),
    RIDER_SEQUENCE(kAID_RSR_REG2FS, 193, kAnimCategory_RailSpin, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_RSR_FAKIE2FS, 194, kAnimCategory_RailSpin, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_RSR_REG2BS, 195, kAnimCategory_RailSpin, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_RSR_FAKIE2BS, 196, kAnimCategory_RailSpin, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_RSR_FS2REG, 197, kAnimCategory_RailSpin, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_RSR_FS2FAKIE, 198, kAnimCategory_RailSpin, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_RSR_BS2REG, 199, kAnimCategory_RailSpin, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_RSR_BS2FAKIE, 200, kAnimCategory_RailSpin, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_RSJ_BSTAKEOFF, 178, kAnimCategory_Railslide,
                   kSequence_HasUpdateRule | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_RSJ_FSTAKEOFF, 173, kAnimCategory_Railslide,
                   kSequence_HasUpdateRule | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_RSJ_TOFSROT, 161, kAnimCategory_Railslide,
                   kSequence_HasUpdateRule | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_RSJ_TOBSROT, 162, kAnimCategory_Railslide,
                   kSequence_HasUpdateRule | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_RSJ_TOFLIPFWD, 163, kAnimCategory_Railslide,
                   kSequence_HasUpdateRule | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_RSJ_TOFLIPBWD, 164, kAnimCategory_Railslide,
                   kSequence_HasUpdateRule | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_RSJ_FS_TOFLIPFWD, 174, kAnimCategory_Railslide,
                   kSequence_HasUpdateRule | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_RSJ_FS_TOFLIPBWD, 175, kAnimCategory_Railslide,
                   kSequence_HasUpdateRule | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_RSJ_FS_TOFSROT, 176, kAnimCategory_Railslide,
                   kSequence_HasUpdateRule | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_RSJ_FS_TOBSROT, 177, kAnimCategory_Railslide,
                   kSequence_HasUpdateRule | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_RSJ_BS_TOFLIPFWD, 179, kAnimCategory_Railslide,
                   kSequence_HasUpdateRule | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_RSJ_BS_TOFLIPBWD, 180, kAnimCategory_Railslide,
                   kSequence_HasUpdateRule | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_RSJ_BS_TOFSROT, 181, kAnimCategory_Railslide,
                   kSequence_HasUpdateRule | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_RSJ_BS_TOBSROT, 182, kAnimCategory_Railslide,
                   kSequence_HasUpdateRule | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_RSA_INTOFSAIR, 192, kAnimCategory_SpinChange, kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_RSA_INTOBSAIR, 191, kAnimCategory_SpinChange, kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_RSA_FS_INTOFSROT, 183, kAnimCategory_SpinChange, kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_RSA_FS_INTOBSROT, 184, kAnimCategory_SpinChange, kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_RSA_FS_INTOFLIPFWD, 185, kAnimCategory_SpinChange, kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_RSA_FS_INTOFLIPBWD, 186, kAnimCategory_SpinChange, kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_RSA_BS_INTOFSROT, 187, kAnimCategory_SpinChange, kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_RSA_BS_INTOBSROT, 188, kAnimCategory_SpinChange, kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_RSA_BS_INTOFLIPFWD, 189, kAnimCategory_SpinChange, kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_RSA_BS_INTOFLIPBWD, 190, kAnimCategory_SpinChange, kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_T_CANADIAN, 290, kAnimCategory_Grab, kSequence_HoldsEvent1 | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_T_CHICKENSALAD, 291, kAnimCategory_Grab,
                   kSequence_HoldsEvent1 | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_T_CRAIL, 292, kAnimCategory_Grab, kSequence_HoldsEvent1 | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_T_CROSS, 293, kAnimCategory_Grab, kSequence_HoldsEvent1 | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_T_FLYINGSQUIRREL, 294, kAnimCategory_Grab,
                   kSequence_HoldsEvent1 | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_T_IGUANA, 295, kAnimCategory_Grab, kSequence_HoldsEvent1 | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_T_INDY, 296, kAnimCategory_Grab, kSequence_HoldsEvent1 | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_T_JAPAN, 297, kAnimCategory_Grab, kSequence_HoldsEvent1 | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_T_LEIN, 298, kAnimCategory_Grab, kSequence_HoldsEvent1 | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_T_MELANCHOLY, 299, kAnimCategory_Grab,
                   kSequence_HoldsEvent1 | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_T_METHOD, 300, kAnimCategory_Grab, kSequence_HoldsEvent1 | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_T_MUTE, 302, kAnimCategory_Grab, kSequence_HoldsEvent1 | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_T_NOSEGRAB, 303, kAnimCategory_Grab, kSequence_HoldsEvent1 | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_T_NUCLEAR, 301, kAnimCategory_Grab, kSequence_HoldsEvent1 | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_T_ROASTBEEF, 304, kAnimCategory_Grab,
                   kSequence_HoldsEvent1 | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_T_ROCKET, 305, kAnimCategory_Grab, kSequence_HoldsEvent1 | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_T_SEATBELTAIR, 306, kAnimCategory_Grab,
                   kSequence_HoldsEvent1 | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_T_SKUNK, 307, kAnimCategory_Grab, kSequence_HoldsEvent1 | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_T_SLOBAIR, 308, kAnimCategory_Grab, kSequence_HoldsEvent1 | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_T_SPAGHETTI, 309, kAnimCategory_Grab,
                   kSequence_HoldsEvent1 | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_T_STALEFISH, 310, kAnimCategory_Grab,
                   kSequence_HoldsEvent1 | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_T_STALEMASKY, 311, kAnimCategory_Grab,
                   kSequence_HoldsEvent1 | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_T_STIFFY, 312, kAnimCategory_Grab, kSequence_HoldsEvent1 | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_T_SWISSCHEESE, 313, kAnimCategory_Grab,
                   kSequence_HoldsEvent1 | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_T_TAILGRAB, 314, kAnimCategory_Grab, kSequence_HoldsEvent1 | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_T_EXPERIMENT, 315, kAnimCategory_Grab,
                   kSequence_HoldsEvent1 | kSequence_FadesIfFree),
    RIDER_SEQUENCE(kAID_TW_CANADIAN, 316, kAnimCategory_Tweak, kSequence_HoldsEvent1),
    RIDER_SEQUENCE(kAID_TW_CHICKENSALAD, 317, kAnimCategory_Tweak, kSequence_HoldsEvent1),
    RIDER_SEQUENCE(kAID_TW_CRAIL, 318, kAnimCategory_Tweak, kSequence_HoldsEvent1),
    RIDER_SEQUENCE(kAID_TW_CROSS, 319, kAnimCategory_Tweak, kSequence_HoldsEvent1),
    RIDER_SEQUENCE(kAID_TW_FLYINGSQUIRREL, 320, kAnimCategory_Tweak, kSequence_HoldsEvent1),
    RIDER_SEQUENCE(kAID_TW_IGUANA, 321, kAnimCategory_Tweak, kSequence_HoldsEvent1),
    RIDER_SEQUENCE(kAID_TW_INDY, 322, kAnimCategory_Tweak, kSequence_HoldsEvent1),
    RIDER_SEQUENCE(kAID_TW_JAPAN, 323, kAnimCategory_Tweak, kSequence_HoldsEvent1),
    RIDER_SEQUENCE(kAID_TW_LEIN, 324, kAnimCategory_Tweak, kSequence_HoldsEvent1),
    RIDER_SEQUENCE(kAID_TW_MELANCHOLY, 325, kAnimCategory_Tweak, kSequence_HoldsEvent1),
    RIDER_SEQUENCE(kAID_TW_METHOD, 326, kAnimCategory_Tweak, kSequence_HoldsEvent1),
    RIDER_SEQUENCE(kAID_TW_MUTE, 328, kAnimCategory_Tweak, kSequence_HoldsEvent1),
    RIDER_SEQUENCE(kAID_TW_NOSEGRAB, 329, kAnimCategory_Tweak, kSequence_HoldsEvent1),
    RIDER_SEQUENCE(kAID_TW_NUCLEAR, 327, kAnimCategory_Tweak, kSequence_HoldsEvent1),
    RIDER_SEQUENCE(kAID_TW_ROASTBEEF, 330, kAnimCategory_Tweak, kSequence_HoldsEvent1),
    RIDER_SEQUENCE(kAID_TW_ROCKET, 331, kAnimCategory_Tweak, kSequence_HoldsEvent1),
    RIDER_SEQUENCE(kAID_TW_SEATBELTAIR, 332, kAnimCategory_Tweak, kSequence_HoldsEvent1),
    RIDER_SEQUENCE(kAID_TW_SKUNK, 333, kAnimCategory_Tweak, kSequence_HoldsEvent1),
    RIDER_SEQUENCE(kAID_TW_SLOBAIR, 334, kAnimCategory_Tweak, kSequence_HoldsEvent1),
    RIDER_SEQUENCE(kAID_TW_SPAGHETTI, 335, kAnimCategory_Tweak, kSequence_HoldsEvent1),
    RIDER_SEQUENCE(kAID_TW_STALEFISH, 336, kAnimCategory_Tweak, kSequence_HoldsEvent1),
    RIDER_SEQUENCE(kAID_TW_STALEMASKY, 337, kAnimCategory_Tweak, kSequence_HoldsEvent1),
    RIDER_SEQUENCE(kAID_TW_STIFFY, 338, kAnimCategory_Tweak, kSequence_HoldsEvent1),
    RIDER_SEQUENCE(kAID_TW_SWISSCHEESE, 339, kAnimCategory_Tweak, kSequence_HoldsEvent1),
    RIDER_SEQUENCE(kAID_TW_TAILGRAB, 340, kAnimCategory_Tweak, kSequence_HoldsEvent1),
    RIDER_SEQUENCE(kAID_TW_EXPERIMENT, 341, kAnimCategory_Tweak, kSequence_HoldsEvent1),
    RIDER_SEQUENCE(kAID_R_CRUISE2FINISH, 126, kAnimCategory_Finish, kSequence_Fades),
    RIDER_SEQUENCE(kAID_Finish0To, 268, kAnimCategory_Finish, 0),
    RIDER_SEQUENCE(kAID_Finish0Hold, 269, kAnimCategory_Finish, kSequence_Loops),
    RIDER_SEQUENCE(kAID_Finish1To, 270, kAnimCategory_Finish, 0),
    RIDER_SEQUENCE(kAID_Finish1Hold, 271, kAnimCategory_Finish, kSequence_Loops),
    RIDER_SEQUENCE(kAID_Finish2To, 272, kAnimCategory_Finish, 0),
    RIDER_SEQUENCE(kAID_Finish2Hold, 273, kAnimCategory_Finish, kSequence_Loops),
    RIDER_SEQUENCE(kAID_Finish3To, 274, kAnimCategory_Finish, 0),
    RIDER_SEQUENCE(kAID_Finish3Hold, 275, kAnimCategory_Finish, kSequence_Loops),
    RIDER_SEQUENCE(kAID_Finish4To, 276, kAnimCategory_Finish, 0),
    RIDER_SEQUENCE(kAID_Finish4Hold, 277, kAnimCategory_Finish, kSequence_Loops),
    RIDER_SEQUENCE(kAID_Finish5To, 278, kAnimCategory_Finish, 0),
    RIDER_SEQUENCE(kAID_Finish5Hold, 279, kAnimCategory_Finish, kSequence_Loops),
    RIDER_SEQUENCE(kAID_Finish6To, 280, kAnimCategory_Finish, 0),
    RIDER_SEQUENCE(kAID_Finish6Hold, 281, kAnimCategory_Finish, kSequence_Loops),
    RIDER_SEQUENCE(kAID_Finish7To, 250, kAnimCategory_Finish, 0),
    RIDER_SEQUENCE(kAID_Finish7Hold, 251, kAnimCategory_Finish, kSequence_Loops),
    RIDER_SEQUENCE(kAID_Finish8To, 252, kAnimCategory_Finish, 0),
    RIDER_SEQUENCE(kAID_Finish8Hold, 253, kAnimCategory_Finish, kSequence_Loops),
    RIDER_SEQUENCE(kAID_Finish9To, 254, kAnimCategory_Finish, 0),
    RIDER_SEQUENCE(kAID_Finish9Hold, 255, kAnimCategory_Finish, kSequence_Loops),
    RIDER_SEQUENCE(kAID_Finish10To, 256, kAnimCategory_Finish, 0),
    RIDER_SEQUENCE(kAID_Finish10Hold, 257, kAnimCategory_Finish, kSequence_Loops),
    RIDER_SEQUENCE(kAID_Finish11To, 258, kAnimCategory_Finish, 0),
    RIDER_SEQUENCE(kAID_Finish11Hold, 259, kAnimCategory_Finish, kSequence_Loops),
    RIDER_SEQUENCE(kAID_Finish12To, 260, kAnimCategory_Finish, 0),
    RIDER_SEQUENCE(kAID_Finish12Hold, 261, kAnimCategory_Finish, kSequence_Loops),
    RIDER_SEQUENCE(kAID_Finish13To, 262, kAnimCategory_Finish, 0),
    RIDER_SEQUENCE(kAID_Finish13Hold, 263, kAnimCategory_Finish, kSequence_Loops),
    RIDER_SEQUENCE(kAID_Finish14To, 264, kAnimCategory_Finish, 0),
    RIDER_SEQUENCE(kAID_Finish14Hold, 265, kAnimCategory_Finish, kSequence_Loops),
    RIDER_SEQUENCE(kAID_Finish15To, 266, kAnimCategory_Finish, 0),
    RIDER_SEQUENCE(kAID_Finish15Hold, 267, kAnimCategory_Finish, kSequence_Loops),
    RIDER_SEQUENCE(kAID_Finish16To, 282, kAnimCategory_Finish, 0),
    RIDER_SEQUENCE(kAID_Finish16Hold, 283, kAnimCategory_Finish, kSequence_Loops),
    RIDER_SEQUENCE(kAID_Finish17To, 284, kAnimCategory_Finish, 0),
    RIDER_SEQUENCE(kAID_Finish17Hold, 285, kAnimCategory_Finish, kSequence_Loops),
    RIDER_SEQUENCE(kAID_Finish18To, 286, kAnimCategory_Finish, 0),
    RIDER_SEQUENCE(kAID_Finish18Hold, 287, kAnimCategory_Finish, kSequence_Loops),
    RIDER_SEQUENCE(kAID_Finish19To, 288, kAnimCategory_Finish, 0),
    RIDER_SEQUENCE(kAID_Finish19Hold, 289, kAnimCategory_Finish, kSequence_Loops),
    RIDER_SEQUENCE(kAID_EliseFeBeautiful, 369, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_EliseFeLoveMe, 370, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_EliseFePerfect, 371, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_EliseFeBeautifulSway, 372, kAnimCategory_Scene,
                   kSequence_Loops | kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_EliseFeLoveMeSway, 373, kAnimCategory_Scene, kSequence_Loops | kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_EliseFePerfectSway, 374, kAnimCategory_Scene, kSequence_Loops | kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_EliseBigFinish, 375, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_EliseFlcCandy, 376, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_EliseFlcHaHaYeah, 377, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_EliseFlcImGood, 378, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_EliseFldNeverBefore, 379, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_EliseFldOooh, 380, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_EliseFldThrownAway, 381, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_EliseSgApplause, 382, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_EliseSgLuvThisGame, 383, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_EliseSgPodium, 384, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_HiroFeDomo, 385, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_HiroFeSaveApplause, 387, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_HiroFeWinning, 389, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_HiroFeDomoSway, 386, kAnimCategory_Scene, kSequence_Loops | kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_HiroFeSaveApplauseSway, 388, kAnimCategory_Scene,
                   kSequence_Loops | kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_HiroFeWinningSway, 390, kAnimCategory_Scene, kSequence_Loops | kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_HiroBigFinish, 391, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_HiroFlcBestEquip, 392, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_HiroFlcNoFlash, 393, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_HiroFlcTech, 394, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_HiroFldHowCould, 395, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_HiroFldMisJudged, 396, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_HiroFldStupidEquip, 397, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_HiroSgEyesClosed, 398, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_HiroSgThankYou, 399, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_HiroSgUKnowBest, 400, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_JPFeFete, 401, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_JPFeGagner, 402, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_JPFeMeilleur, 403, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_JPFeFeteSway, 404, kAnimCategory_Scene, kSequence_Loops | kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_JPFeGagnerSway, 405, kAnimCategory_Scene, kSequence_Loops | kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_JPFeMeilleurSway, 406, kAnimCategory_Scene, kSequence_Loops | kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_JPBigFinish, 407, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_JPFlcImbatable, 408, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_JPFlcMonpublic, 409, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_JPFlcUnecoursep, 410, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_JPFldIncroyable, 411, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_JPFldPeupas, 412, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_JPFldReve, 413, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_JPSgAutograph, 414, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_JPSgBonneChance, 415, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_JPSgGagnant, 416, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_JurgenFeGlammapus, 417, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_JurgenFeWunderbar, 418, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_JurgenFeYaahHaHa, 419, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_JurgenFeSway, 420, kAnimCategory_Scene, kSequence_Loops | kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_JurgenBigFinish, 421, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_JurgenFlcVictoryIsMine, 422, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_JurgenFlcDriving, 423, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_JurgenFlcIAmTheMaster, 424, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_JurgenFldAauugh, 425, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_JurgenFldNoNoNo, 426, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_JurgenFldNotPossible, 427, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_JurgenSgBeGood, 428, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_JurgenSgNothing, 429, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_JurgenSgStayBack, 430, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_KaoriFeRyokairyok, 431, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_KaoriFeWakarimash, 432, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_KaoriFeYoshiikkuz, 433, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_KaoriFeRyokairyokSway, 434, kAnimCategory_Scene,
                   kSequence_Loops | kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_KaoriFeWakarimashSway, 435, kAnimCategory_Scene,
                   kSequence_Loops | kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_KaoriFeYoshiikkuzSway, 436, kAnimCategory_Scene,
                   kSequence_Loops | kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_KaoriBigFinish, 437, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_KaoriFlcLaughOutLoud, 438, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_KaoriFlcLettingMe, 439, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_KaoriFlcThatWasGreat, 440, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_KaoriFldAnotherRace, 441, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_KaoriFldEmbarassing, 442, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_KaoriFldWhatSuppose, 443, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_KaoriSgHai, 444, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_KaoriSgThanks, 445, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_KaoriSgWhataBeauty, 446, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_MacFeWhatever, 447, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_MacFeWow, 448, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_MacFeYahBlah, 449, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_MacFeSway, 450, kAnimCategory_Scene, kSequence_Loops | kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_MacBigFinish, 451, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_MacFlcThatRocks, 452, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_MacFlcTimeTested, 453, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_MacFlcYahBoy, 454, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_MacFldAauugh, 455, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_MacFldAwCmon, 456, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_MacFldThisSucks, 457, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_MacSgGiveItUp, 458, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_MacSgNumberOne, 459, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_MacSgShowTime, 460, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_MobyFeBrilliant, 461, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_MobyFeCrazy, 462, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_MobyFeWinner, 463, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_MobyFeBrilliantSway, 464, kAnimCategory_Scene,
                   kSequence_Loops | kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_MobyFeCrazySway, 465, kAnimCategory_Scene, kSequence_Loops | kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_MobyFeWinnerSway, 466, kAnimCategory_Scene, kSequence_Loops | kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_MobyBigFinish, 467, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_MobyFlcCallMeMr, 468, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_MobyFlcCheersBoys, 469, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_MobyFlcOhYeah, 470, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_MobyFldAauugh, 471, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_MobyFldBullocks, 472, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_MobyFldRobbed, 473, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_MobySgMobyMoby, 474, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_MobySgMrJones, 475, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_MobySgSuperstar, 476, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_ZoeFeGirlsKickButt, 477, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_ZoeFePickMe, 478, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_ZoeFeYouRock, 479, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_ZoeFeGirlsKickButtSway, 480, kAnimCategory_Scene,
                   kSequence_Loops | kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_ZoeFePickMeSway, 481, kAnimCategory_Scene, kSequence_Loops | kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_ZoeFeYouRockSway, 482, kAnimCategory_Scene, kSequence_Loops | kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_ZoeBigFinish, 483, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_ZoeFlcLookWho, 484, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_ZoeFlcOhYeahBaby, 485, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_ZoeFlcWooHoo, 486, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_ZoeFldOhNo, 487, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_ZoeFldTotallySucks, 488, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_ZoeFldWontHappen, 489, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_ZoeSgOkClass, 490, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_ZoeSgCompetition, 491, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_ZoeSgLetsGetIt, 492, kAnimCategory_Scene, kSequence_HoldsEnd),
    RIDER_SEQUENCE(kAID_MacLessonFinish2, 493, kAnimCategory_Scene, 0),
    RIDER_SEQUENCE(kAID_MacLessonFinish1, 494, kAnimCategory_Scene, 0),
    RIDER_SEQUENCE(kAID_MacLessonIntro1, 495, kAnimCategory_Scene, 0),
    RIDER_SEQUENCE(kAID_MacLessonFinish3, 496, kAnimCategory_Scene, 0),
    RIDER_SEQUENCE(kAID_MacLessonIntro2, 497, kAnimCategory_Scene, 0),
    RIDER_SEQUENCE(kAID_JPLessonIntro1, 498, kAnimCategory_Scene, 0),
    RIDER_SEQUENCE(kAID_JPLessonIntro2, 499, kAnimCategory_Scene, 0),
    RIDER_SEQUENCE(kAID_JPLessonFinish1, 500, kAnimCategory_Scene, 0),
    RIDER_SEQUENCE(kAID_JPLessonFinish2, 501, kAnimCategory_Scene, 0),
    RIDER_SEQUENCE(kAID_JPLessonFinish3, 502, kAnimCategory_Scene, 0),
    RIDER_SEQUENCE(kAID_JurgenLessonIntro1, 503, kAnimCategory_Scene, 0),
    RIDER_SEQUENCE(kAID_JurgenLessonIntro2, 504, kAnimCategory_Scene, 0),
    RIDER_SEQUENCE(kAID_JurgenLessonFinish1, 505, kAnimCategory_Scene, 0),
    RIDER_SEQUENCE(kAID_JurgenLessonFinish2, 506, kAnimCategory_Scene, 0),
    RIDER_SEQUENCE(kAID_JurgenLessonFinish3, 507, kAnimCategory_Scene, 0),
    RIDER_SEQUENCE(kAID_MobyLessonIntro1, 508, kAnimCategory_Scene, 0),
    RIDER_SEQUENCE(kAID_MobyLessonIntro2, 509, kAnimCategory_Scene, 0),
    RIDER_SEQUENCE(kAID_MobyLessonFinish1, 510, kAnimCategory_Scene, 0),
    RIDER_SEQUENCE(kAID_MobyLessonFinish2, 511, kAnimCategory_Scene, 0),
    RIDER_SEQUENCE(kAID_MobyLessonFinish3, 512, kAnimCategory_Scene, 0),
};

const int kTurnClips[3][4] = {
    { 0x80, 0x7F, 0x82, 0x81 },
    { 0x84, 0x83, 0x86, 0x85 },
    { 0x88, 0x87, 0x8A, 0x89 },
};
} // namespace ssx::online::ssx1::ride
