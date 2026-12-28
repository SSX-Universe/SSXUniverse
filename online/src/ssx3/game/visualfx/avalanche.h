// Copied from SSX 3 (the decomp's src/visualfx/avalanche.h).
#ifndef VISUALFX_AVALANCHE_H
#define VISUALFX_AVALANCHE_H

// Inline methods have out-of-line copies in src/inline units (#pragma implementation).

#include "common.h"
#include "object/instancenode.h"
#include "outside.h"
#include "object/particlenode.h"
#include "render/visualeffect.h"

namespace ssx::online::ssx3::game {

struct tAvalanche;
class cReplayFramePtr;

// One node of an avalanche. Size 0x120; only what decompiled code uses is declared.
struct tActiveAvalancheNode;
// One packed frame of a node's history (PSP layout). Size 0xA.
struct tAvalanchePackedFrameData {
    /* 0x0 */ signed char m_x;
    /* 0x1 */ signed char m_y;
    /* 0x2 */ signed char m_z;
    /* 0x3 */ unsigned char m_r;
    /* 0x4 */ unsigned char m_g;
    /* 0x5 */ unsigned char m_b;
    /* 0x6 */ signed char m_rx;
    /* 0x7 */ signed char m_ry;
    /* 0x8 */ signed char m_rz;
    /* 0x9 */ unsigned char m_rs;

    // The offset in whole units.
    void setPositionOffset(float x, float y, float z);
    // Scaled by the effect brightness and clamped to 0..1.
    void setColour(float r, float g, float b);
    void setRotation(float x, float y, float z, float w);
};

// qsort orders for an avalanche's collision lists (PSP names).
int compareAvalancheCollisions(const void* a, const void* b);
int compareAvalancheGroundCollisions(const void* a, const void* b);

// What a node's history gives for one moment. No PSP name.
struct tAvalancheFrameData {
    /* 0x00 */ t4Vector position;
    /* 0x10 */ t4Vector colour;
    /* 0x20 */ t4Matrix rotation;
};

struct tAvalancheNode {
    void calculate(tAvalanche* avalanche);
    void fixVelocity(t4Vector& velocity); // doesn't use the node
    unsigned short getBaseType() const { return m_baseType; }
    // PSP name.
    void setStartPosition(const t4Vector& position)
    {
        m_start = position;
        m_start.w = 1.0f;
    }

    /* 0x000 */ tParticleData m_data;
    /* 0x0D8 */ char Unknown0D8[0x8];
    /* 0x0E0 */ t4Vector m_start;
    /* 0x0F0 */ unsigned short m_baseType;
    /* 0x0F2 */ unsigned char m_hasEmitter;
    /* 0x0F3 */ unsigned char m_historyDeleteable;
    /* 0x0F4 */ tAvalancheNode* m_next;
    /* 0x0F8 */ tInstanceRecord* m_instance;
    /* 0x0FC */ tAvalanchePackedFrameData* m_history;
    /* 0x100 */ float m_life; // in frames, like the fade times
    /* 0x104 */ float m_fadein;
    /* 0x108 */ float m_fadeout;
    /* 0x10C */ float m_speed;
    /* 0x110 */ float m_radius;
    /* 0x114 */ tActiveAvalancheNode* m_activeNode;
    /* 0x118 */ char Unknown118[0x8];
};

// The moving, emitting state of a node while it plays. Only the members used by decompiled code are declared.
struct tActiveAvalancheNode {
    ~tActiveAvalancheNode();
    bool isActive() { return m_node != 0; }
    // Starts playing node as part of avalanche (PSP name).
    inline void init(tAvalancheNode* node, struct tActiveAvalanche* avalanche);
    void end(bool force);

    void calculateScale(float currTime);
    tAvalancheFrameData getFrameData(float currTime);
    // Moves the node to currTime; false when it's no longer playing.
    bool update(float currTime);
    // Draws the node history as lines (PSP name).
    void renderLines();

    /* 0x000 */ int m_lastKeyFrame;
    /* 0x010 */ t4Vector m_lastKeyFramePosition;
    /* 0x020 */ t4Matrix m_lastKeyFrameRotation;
    /* 0x060 */ t4Vector m_position;
    /* 0x070 */ t4Matrix m_rotation;
    /* 0x0B0 */ float m_objectScale;
    /* 0x0B4 */ float m_emitterAlphaScale;
    /* 0x0B8 */ char Unknown0B8[0x8];
    /* 0x0C0 */ t4Vector m_colour;
    /* 0x0D0 */ cDynamicColourEmitter m_emitter;
    /* 0x2E0 */ tAvalancheNode* m_node;
    /* 0x2E4 */ tActiveAvalancheNode* m_next;
    /* 0x2E8 */ unsigned int m_endFrame;
    // Set when a replay is restored and the node has an emitter: getFrameData then updates the emitter
    // along the way (a bool on the PSP; the PS2 reads a word).
    /* 0x2EC */ int m_updateEmitters;
};

// The path arrow effect (PSP name). Only the switch cAvalanche::render reads is declared.
class cPathArrow : public cVisualEffect {
public:
    cPathArrow();
    virtual void update(); // empty in retail
    virtual void render(); // empty in retail
    static int& A() { return m_A; }
    static int& B() { return m_B; }
    static int& Enable() { return m_Enable; }
    static int& G() { return m_G; }
    static int& R() { return m_R; }
    static int m_Enable;
    static float m_ScaleForwardWidth;
    static float m_ScaleMiddleWidth;
    static float m_ScaleRearWidth;
    static float m_ScaleFowardLength;
    static float m_ScaleRearLength;
    static float m_ScaleHeight;
    static int m_R;
    static int m_G;
    static int m_B;
    static int m_A;
    static float m_MoveSpeed;
    static float m_DrawSpeed;
    static float m_Distance;
    static int m_PathId;
    static int m_MaxTick;
    static int m_initialized; // set once the arrow's vertices are built (PSP name)
};

// A playing avalanche (PSP layout). Only the members used by decompiled code are declared.
struct tActiveAvalanche {
    void buildArray();
    void update();
    void render();
    void end();
    bool isActive() { return m_avalanche != 0; }
    void init(tAvalanche* avalanche)
    {
        m_avalanche = avalanche;
        m_activeNodeList = 0;
        m_currTime = 0.0f;
        m_nextCollision = 0;
        m_nextGroundCollision = 0;
    }

    /* 0x00 */ tAvalanche* m_avalanche;
    /* 0x04 */ tActiveAvalancheNode* m_activeNodeList;
    /* 0x08 */ tActiveAvalancheNode** m_activeNodeArray;
    /* 0x0C */ int m_frame;
    /* 0x10 */ int m_nextCollision;
    /* 0x14 */ int m_nextGroundCollision;
    /* 0x18 */ float m_currTime;
};

// A node hitting the ground (names from the PSP build). Size 0x4.
struct tAvalancheGroundCollision {
    /* 0x0 */ unsigned short m_time;
    /* 0x2 */ unsigned short m_nodeId;
};

// A node's collision with an instance (PSP layout). Size 0x8.
struct tAvalancheCollision {
    /* 0x0 */ float m_time;
    /* 0x4 */ tInstanceRecord* m_inst;
};

// One avalanche: a list of nodes. Only what decompiled code uses is declared.
struct tAvalanche {
    void calculate();
    void addGroundCollision(int time, tAvalancheNode* node);
    // The node playing on instance, or 0 (PSP declares getNode; the signature is inferred).
    tAvalancheNode* getNode(tInstanceRecord* instance);
    // An empty avalanche (PSP name; the signature is inferred).
    void init(int id)
    {
        m_id = id;
        m_section = -1;
        m_hasData = false;
        m_next = 0;
        m_numCollisions = 0;
        m_numGroundCollisions = 0;
        m_nodeList = 0;
    }

    /* 0x0 */ int m_id;
    /* 0x4 */ tAvalancheNode* m_nodeList;
    /* 0x8 */ tAvalanche* m_next;
    /* 0x00C */ unsigned short m_numCollisions;
    /* 0x00E */ unsigned short m_numGroundCollisions;
    /* 0x010 */ tAvalancheCollision m_collisions[32];
    /* 0x110 */ tAvalancheGroundCollision m_groundCollisions[64];
    // ONLINE: while every section is kept (cAvalanche::m_keepsAll), the one it is in, and whether its part of that one's file was found.
    int m_section;
    bool m_hasData;
};

// Where the active avalanches are relative to a point (PSP name and layout). Size 0x20.
struct tAvalanchePositionalData {
    /* 0x00 */ t4Vector m_averagePosition;
    /* 0x10 */ float m_averageScale;
    /* 0x14 */ float m_distance;
    /* 0x18 */ int m_numNodes;
    /* 0x1C */ int m_isRockAvalanche; // a bool on the PSP; the PS2 writes a word
};

// The avalanche effect. Size 0x4, vtable pointer at 0x0 (retail vtable 0x488648; slot 4, deferredRender, is
// cVisualEffect's). Only what decompiled code uses is declared.
class cAvalanche : public cVisualEffect {
public:
    // Static accessors, in member order (their out-of-line copies are in src/inline units).
    static int& Enable() { return m_Enable; }
    static int& Recalc() { return m_Recalc; }
    static float& Brightness() { return m_Brightness; }
    static int& UseLightMapColour() { return m_UseLightMapColour; } // named after the member like its siblings
    static int& UseEndColour() { return m_UseEndColour; } // named after the member like its siblings
    static int& SquareLerp() { return m_SquareLerp; }
    static int& Save() { return m_Save; }
    static int& Load() { return m_Load; }
    static float& MinImpactVelocity() { return m_MinImpactVelocity; }
    static int& RenderEmitters() { return m_RenderEmitters; }
    static int& RenderLines() { return m_RenderLines; }
    static int& Trigger() { return m_Trigger; }
    static int& Update() { return m_Update; }
    static float& UpdateTimeStep() { return m_UpdateTimeStep; }
    static float& RotationalVelocityScale() { return m_RotationalVelocityScale; }
    static float& RandomBounceChance() { return m_RandomBounceChance; }
    static float& RandomBounceVelocityScaleXY() { return m_RandomBounceVelocityScaleXY; }
    static float& RandomBounceVelocityScaleZ() { return m_RandomBounceVelocityScaleZ; }
    static float& RandomBounceVelocityScale() { return m_RandomBounceVelocityScale; }
    static int& AvalancheId() { return m_AvalancheId; }
    static float& Gravity() { return m_Gravity; }
    static float& VelocityDamping() { return m_VelocityDamping; }
    static float& NormalVelocityScale() { return m_NormalVelocityScale; }
    static float& ForwardVelocityScale() { return m_ForwardVelocityScale; }
    static float& NormalToForwardScale() { return m_NormalToForwardScale; }
    static float& MaxVelocity() { return m_MaxVelocity; }
    static float& Damping() { return m_Damping; } // named after the member like its siblings
    static int& NumParticles() { return m_NumParticles; } // named after the member like its siblings
    static float& DefaultSize() { return m_DefaultSize; } // named after the member like its siblings
    static float& PatchColourScale() { return m_PatchColourScale; }
    static float& PatchColourScale2() { return m_PatchColourScale2; }
    static float& Seed() { return m_Seed; } // named after the member like its siblings
    cAvalanche() { init(); }
    virtual ~cAvalanche();
    virtual void update();
    virtual void render();
    virtual void init();
    static tAvalanchePositionalData getAvalancheDataByPosition(t3Vector pos); // PSP name
    static tActiveAvalancheNode m_activeNodes[64];
    static tAvalanche* m_avalancheList;
    static tAvalancheNode* m_nodeList[256];
    static int m_numNodes;
    // Adds a node for instance to avalanche id, making the avalanche if it's new. Times are in seconds (PSP name;
    // signature from the PS2 body).
    static void addAvalancheNode(int id, tInstanceRecord* instance, float life, float fadein,
                                 float fadeout, float speed, int type);
    static float m_MaxVelocity;
    static float m_Brightness;
    static float m_PatchColourScale2;
    // Gives the node on instance a copy of data and an emitter (PSP name; signature from the PS2 body).
    static void setAvalancheNodeEmitterData(tInstanceRecord* instance, tParticleData* data);
    // The colour of the node on instance (PSP name; signature from the PS2 body).
    static t4Vector getColour(tInstanceRecord* instance);
    static void calculate();
    static void getTransform(tInstanceRecord* instance, t4Matrix& matrix);
    static void reset();
    static void resolve(void* data);
    static void unresolve() { reset(); }
    static void resolveDataPointers();
    // ONLINE: retail has the avalanches of one section at a time, as it lets go of the last one before the next. With several
    // players every section stays (cSectionMan::KeepsAll), so each has its own file and avalanches then.
    static bool m_keepsAll;
    static int m_fileSection;  // whose m_filedata is
    static void* m_files[256]; // by section: tResourceID has eight bits for it
    static void keepAll(bool keeps);
    static void resolveSection(int section, void* data);
    static void unresolveSection(int section);
    static bool resolveSectionPointers(int section);
    static tAvalanche* nearest(int id);
    static void* m_filedata;
    static bool m_fileDataDeleteable;
    static bool m_badCookie;
    static bool fileDataDeleteable() { return m_fileDataDeleteable; }
    static bool isBadCookie() { return m_badCookie; } // PSP name
    static bool m_resolved;
    static int m_Enable;
    static int m_Recalc;
    static int m_Trigger;
    static int m_Update;
    static int m_Save;
    static int m_Load;
    static int m_AvalancheId;
    // The rest of the debug menu's tuning values (PSP names and types; see main/aivisualeffectsmenu).
    static int m_UseLightMapColour;
    static int m_UseEndColour;
    static int m_SquareLerp;
    static float m_MinImpactVelocity;
    static int m_RenderEmitters;
    static int m_RenderLines;
    static float m_UpdateTimeStep;
    static float m_RotationalVelocityScale;
    static float m_RandomBounceChance;
    static float m_RandomBounceVelocityScaleXY;
    static float m_RandomBounceVelocityScaleZ;
    static float m_RandomBounceVelocityScale;
    static float m_Gravity;
    static float m_VelocityDamping;
    static float m_NormalVelocityScale;
    static float m_ForwardVelocityScale;
    static float m_NormalToForwardScale;
    static float m_Damping;
    static int m_NumParticles;
    static float m_DefaultSize;
    static float m_PatchColourScale;
    static float m_Seed;
    static tActiveAvalanche m_activeAvalanches[16];
    static int triggerAvalanche(int id);
    static void end();
    static void LoadData();
    static void SaveData();
    static void SaveData(bool, const char*);
    // Writes count elements of size bytes, reversing each element's bytes unless nativeOrder is set. Returns the
    // number of bytes.
    static int writeData(bool nativeOrder, int handle, int offset, char* data, int size, int count);
};

// Inline bodies; their out-of-line copies are in inline/avalanche_3968E8.cpp.

inline void cPathArrow::update() {}

inline void cPathArrow::render() {}

} // namespace ssx::online::ssx3::game

#endif /* VISUALFX_AVALANCHE_H */
