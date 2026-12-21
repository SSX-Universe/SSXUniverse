// Copied from SSX 3 (the decomp's src/render/tube.h).
#ifndef RENDER_TUBE_H
#define RENDER_TUBE_H

// Inline methods have out-of-line copies in src/inline units (#pragma implementation).

#include "common.h"
#include "outside.h"
#include "render/visualeffect.h"

namespace ssx::online::ssx3::game {

struct t4Vector;
struct tBxVertex;

// The tube effect. Only the settings used by decompiled code are declared (PSP names).
class cTube : public cVisualEffect {
public:
    // Static accessors, in member order (their out-of-line copies are in src/inline units).
    static int& Enable() { return m_Enable; }
    static float& ScaleWidth() { return m_ScaleWidth; }
    static float& ScaleHeight() { return m_ScaleHeight; }
    static int& R() { return m_R; }
    static int& G() { return m_G; }
    static int& B() { return m_B; }
    cTube() {} // PSP name (out-of-line copy in inline/tube_396820)
    virtual ~cTube() {} // PSP name
    virtual void update(); // PSP name; refreshes the shared tube colours
    virtual void render() {} // PSP name; empty in cTube

    static int m_Enable;
    static float m_ScaleWidth;
    static float m_ScaleHeight;
    static int m_R;
    static int m_G;
    static int m_B;
};

// A tube along a run of segments (PSP name). Size 0xC.
class cSimpleTube : public cTube {
public:
    cSimpleTube(int numSegments);
    virtual ~cSimpleTube();
    virtual void render(); // PSP name
    static void updateColours();
    virtual void setPosition(int index, t4Vector& position) { m_positions[index] = position; }

    static tBxVertex m_vertices[262];
    static int m_initialized;
    static float m_lastR; // colours updateColours last wrote into m_vertices (no PSP name)
    static float m_lastG;
    static float m_lastB;

    /* 0x4 */ int m_numSegments;
    /* 0x8 */ t4Vector* m_positions;
};

} // namespace ssx::online::ssx3::game

#endif /* RENDER_TUBE_H */
