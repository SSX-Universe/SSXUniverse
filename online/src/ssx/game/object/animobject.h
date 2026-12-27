// Copied from SSX (2000)'s decomp (object/animobject.h): changed only to run in SSX Online (// ONLINE:).
#ifndef OBJECT_ANIMOBJECT_H
#define OBJECT_ANIMOBJECT_H

#include "object/counternode.h"
#include "object/keyframeanim.h"
#include "object/railmannode.h"

namespace ssx::online::ssx1::game {
// Descriptive names: what an animated object does when its animation ends.
enum tAnimObjectType {
    kAnimObject_Once = 0,
    kAnimObject_Again = 1,
    kAnimObject_BackAndForth = 2,
};

// Descriptive name: the value of tAnimObjectData::Dir for playing backwards; with any other the animation plays forwards.
enum { kAnimDir_Backwards = 4 };

// What a script asks for to animate an object.
struct tAnimObjectData : tMakeNodeData {
    /* 0x08 */ short Type; // a tAnimObjectType
    /* 0x0A */ short Dir; // kAnimDir_Backwards or anything else
    /* 0x0C */ float FromTime; // times are in frames, 30 a second; below zero for the animation's own
    /* 0x10 */ float ToTime;
    /* 0x14 */ float Speed;
    /* 0x18 */ float SpeedRange;
    /* 0x1C */ float ScriptInterval; // the seconds between two runs of the instance's script
    /* 0x20 */ int RandomStart; // whether it starts at a random time
};

// The same for a combo node.
struct tAnimComboData : tAnimObjectData {
    /* 0x24 */ float StartTime;
    /* 0x28 */ float EndTime;
    /* 0x2C */ float ComboSpeed;
    // 0 to go on with the first animation, below zero to stay at the last frame, above it to stop where the first one was.
    /* 0x30 */ int StopAtEnd;
};

// The same for a texture flip node.
struct tAnimTexFlipData : tAnimObjectData {
    /* 0x24 */ int StartTexture; // below zero for a random one, -2 for a random one at each flip
    /* 0x28 */ float FlipSpeed;  // flips a second
};

// Descriptive name: the cube around an animated object that a path moves.
struct tAnimObjectBounds {
    t4Vector Center;
    t3Vector Rotation;
};

// What an animated object writes to the replay.
class cAnimObjectNodeState : public cReplayRecordHeader {
public:
    /* 0x08 */ short AnimType; // a tAnimObjectType
    /* 0x0C */ int AnimActive;
    /* 0x10 */ int AnimComplete;
    /* 0x14 */ int Delay; // ticks
    /* 0x18 */ int ScriptInterval; // the ticks between two runs of the instance's script, below zero for no limit
    /* 0x1C */ int ScriptDelay; // the ticks left of them
    /* 0x20 */ float AnimSpeed;
    /* 0x24 */ float CurrTime;
    /* 0x28 */ float FromTime;
    /* 0x2C */ float ToTime;
};

// Plays the animation of an instance's meshes.
class cAnimObjectNode : public cAnimObjectNodeState, public cControllerNode {
public:
    // start isn't 0 when a hit made the node: then its script waits before it runs again.
    cAnimObjectNode(int bucket, int type, tInstanceRecord* instance, tAnimObjectData* data, int start,
                    int cacheNow);
    virtual ~cAnimObjectNode();
    virtual void update();
    virtual int pose(t4Matrix* meshes);
    void drawInstance(const t4Matrix* transform, t4Matrix* meshes); // ONLINE: into meshes
    virtual void signal(int signal, float arg);
    virtual void onCollide(cBoarder* rider, const tCollideInfo* start, const tIntersectInfo* end);
    // Descriptive name: counts the time down until the instance's script may run again.
    void countScriptDelay();
    virtual int hasBounds() { return HasBounds; }
    virtual void makeBounds();
    virtual void setPosition(const t4Vector& center, const t3Vector& rotation);
    virtual void getTransform(t4Matrix* out); // where its bounds put it
    virtual struct tAnimObjectBounds* getBounds() { return HasBounds ? &Bounds : 0; }
    virtual void loseFocus();
    virtual void cacheFrame();
    // Descriptive name: returns the matrix of an animated mesh.
    t4Matrix* getFrameMatrix(int index);
    // Descriptive name: how many of its meshes are animated.
    virtual int getFrameCount() { return FrameCount; }
    // Descriptive name: makes the frames of the meshes that have an animation.
    void createFrames();

    /* 0x5C */ int FrameCount;
    /* 0x60 */ cMeshAnimFrame* Frames;
    int HasBounds;
    tAnimObjectBounds Bounds;
};

// Plays an animation only as far as the signals ask for (kAnimSignal_Advance).
class cAnimDeltaNode : public cAnimObjectNode {
public:
    cAnimDeltaNode(int bucket, tInstanceRecord* instance, tAnimObjectData* data, int start);
    virtual ~cAnimDeltaNode() {}
    virtual void update();
    virtual void signal(int signal, float arg);

    /* 0x68 */ float Delta; // the frames of the animation it has yet to play
};

// What a combo node writes to the replay: the second animation.
class cAnimComboNodeState : public cReplayRecordHeader {
public:
    /* 0x08 */ float AnimSpeed2;
    /* 0x0C */ float CurrTime2;
    /* 0x10 */ float FromTime2;
    /* 0x14 */ float ToTime2;
    /* 0x18 */ char AnimActive2;
    /* 0x19 */ char AnimComplete2;
    /* 0x1A */ char Stop;
    /* 0x1B */ char StopInPlace;
};

// Plays an animation, and a second one from there when a signal asks for it (kAnimSignal_Combo).
class cAnimComboNode : private cAnimComboNodeState, public cAnimObjectNode {
public:
    cAnimComboNode(int bucket, tInstanceRecord* instance, tAnimObjectData* data, int start);
    virtual ~cAnimComboNode();
    virtual void cacheFrame();
    virtual void signal(int signal, float arg);
    virtual void loseFocus();
    virtual void update();

    /* 0x84 */ tFrameMatrix* ComboXform; // where the first animation left each mesh
};

// What an animated texture flip node writes to the replay.
class cAnimTexFlipNodeState : public cReplayRecordHeader {
public:
    /* 0x08 */ float FlipTime; // flips at 1
    /* 0x0C */ float FlipStep;
    /* 0x10 */ int Texture;
    /* 0x14 */ int RandomTexture;
};

// Plays an animation and flips through the instance's textures.
class cAnimTexFlipNode : private cAnimTexFlipNodeState, public cAnimObjectNode {
public:
    cAnimTexFlipNode(int bucket, tInstanceRecord* instance, tAnimObjectData* data, int start);
    virtual ~cAnimTexFlipNode() {}
    virtual void update();
    virtual int picture() const { return Flip.TexIndex; } // ONLINE:

    /* 0x80 */ cTexFlip Flip;
};

} // namespace ssx::online::ssx1::game

#endif /* OBJECT_ANIMOBJECT_H */
