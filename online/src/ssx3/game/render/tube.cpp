// Copied from SSX 3 (the decomp's src/render/tube.cpp).
#include "render/tube.h"
#include "common.h"
#include "render/shadow.h"
#include "bx/bxvertex.h"
#include "visualfx/avalanche.h"
#include "render/graphicsman.h"
#include "outside.h"

namespace ssx::online::ssx3::game {

// The settings of the effects defined in this file (PSP names), in retail .sdata order.
int cShadow::m_Enable = 1;
int cShadow::m_ShowShadowPolys = 0;
float cShadow::m_ShadowDirX = 0.7f;
float cShadow::m_ShadowDirY = 0.3f;
float cShadow::m_ShadowDirZ = -0.4f;
float cShadow::m_Length = 100000.0f;
float cShadow::m_Intensity = 0.5f;
float cShadow::m_StartUV = 0.0042f;
float cShadow::m_EndUV = 1.808f;
int cTube::m_Enable = 1;
float cTube::m_ScaleWidth = 2.5f;
float cTube::m_ScaleHeight = 5.0f;
int cTube::m_R = 96;
int cTube::m_G = 96;
int cTube::m_B = 96;
int cPathArrow::m_Enable = 0;
float cPathArrow::m_ScaleForwardWidth = 20.0f;
float cPathArrow::m_ScaleMiddleWidth = 10.0f;
float cPathArrow::m_ScaleRearWidth = 10.0f;
float cPathArrow::m_ScaleFowardLength = 20.0f;
float cPathArrow::m_ScaleRearLength = 30.0f;
float cPathArrow::m_ScaleHeight = 30.0f;
int cPathArrow::m_R = 0;
int cPathArrow::m_G = 0;
int cPathArrow::m_B = 255;
int cPathArrow::m_A = 255;
float cPathArrow::m_MoveSpeed = 20.0f;
float cPathArrow::m_DrawSpeed = 1.0f;
float cPathArrow::m_Distance = 200.0f;
int cPathArrow::m_PathId = 2;
int cPathArrow::m_MaxTick = 90;
int cSimpleTube::m_initialized = 0;
float cSimpleTube::m_lastR = -1.0f;
float cSimpleTube::m_lastG = -1.0f;
float cSimpleTube::m_lastB = -1.0f;
int cPathArrow::m_initialized = 0;

void cTube::update()
{
    cSimpleTube::updateColours();
}

cSimpleTube::cSimpleTube(int numSegments)
    : m_numSegments(numSegments), m_positions(0) {
    if (!m_initialized) {
        for (int i = 0; i < 262; i++) {
            m_vertices[i].a = 0xFF;
            m_vertices[i].r = m_R;
            m_vertices[i].g = m_G;
            m_vertices[i].b = m_B;
            m_vertices[i].one = 1.0f;
            m_vertices[i].pad = 0.0f;
            m_vertices[i].u = 0.0f;
            m_vertices[i].v = (i & 1) ? 1.0f : 0.0f;
        }
        m_initialized = 1;
    }
}

void cSimpleTube::updateColours() {
    if (m_lastR != m_R || m_lastG != m_G || m_lastB != m_B) {
        for (int i = 0; i < 262; i++) {
            m_vertices[i].r = m_R;
            m_vertices[i].g = m_G;
            m_vertices[i].b = m_B;
        }
        m_lastR = m_R;
        m_lastG = m_G;
        m_lastB = m_B;
    }
}

cSimpleTube::~cSimpleTube() {
    delete[] m_positions;
}

// Draws the tube as two strips, one each side of the path, then the path itself as a line.
// The last strip index is written with << 1: with * 2 GCC folds it into the 0x60 stride as for the third, where retail keeps
// a shift and a 0x30 multiply.
void cSimpleTube::render()
{
    if (Enable()) {
        t4Vector axis = !(m_positions[m_numSegments] - m_positions[0]);
        t4Vector right = (!(axis % t4Vector::ZAxis)) * ScaleWidth();
        t4Vector left = right * -1.0f;
        right -= t4Vector::ZAxis * ScaleHeight();
        left -= t4Vector::ZAxis * ScaleHeight();
        for (int i = 0; i < m_numSegments + 1; i++) {
            m_vertices[i * 2].p = m_positions[i] + left;
            m_vertices[i * 2 + 1].p = m_positions[i];
            m_vertices[(i + m_numSegments) * 2 + 4].p = m_positions[i];
            m_vertices[((m_numSegments + i) << 1) + 5].p = m_positions[i] + right;
        }
        m_vertices[m_numSegments * 2 + 2] = m_vertices[m_numSegments * 2 + 1];
        m_vertices[m_numSegments * 2 + 3] = m_vertices[m_numSegments * 2 + 4];

        cGraphicsMan* graphics = GrMan;
        graphics->PushDrawState();
        graphics->SetDefaultDrawState();
        graphics->DrawMenuStrip((m_numSegments + 1) * 4 + 2, reinterpret_cast<tBxVertex*>(m_vertices), 0);
        for (int i = 0; i < m_numSegments + 1; i++) {
            m_vertices[i].p = m_positions[i];
        }
        graphics->RenderLineStrip(m_numSegments + 1, reinterpret_cast<tBxVertex*>(m_vertices), 0);
        graphics->PopDrawState();
    }
}

// A set of eight records the path arrows share, filled in the first time an object is made (unnamed).
struct tPathArrowRecord {
    /* 0x00 */ int Unknown00;
    /* 0x04 */ int Unknown04;
    /* 0x08 */ float Unknown08;
    /* 0x0C */ int Unknown0C;
    /* 0x10 */ int Unknown10;
    /* 0x14 */ int Unknown14;
    /* 0x18 */ int Unknown18;
    /* 0x1C */ int Unknown1C;
    char Unknown20[0x10];
};
tPathArrowRecord gTubeRecords[8]; // ONLINE: render/vifpacket.cpp defines it in the game

cPathArrow::cPathArrow()
{
    if (!m_initialized) {
        for (int i = 0; i < 8; i++) {
            gTubeRecords[i].Unknown1C = m_A;
            gTubeRecords[i].Unknown10 = m_R;
            gTubeRecords[i].Unknown14 = m_G;
            gTubeRecords[i].Unknown18 = m_B;
            gTubeRecords[i].Unknown08 = 1.0f;
            gTubeRecords[i].Unknown0C = 0;
            gTubeRecords[i].Unknown00 = 0;
            gTubeRecords[i].Unknown04 = 0;
        }
        m_initialized = 1;
    }
}

} // namespace ssx::online::ssx3::game
