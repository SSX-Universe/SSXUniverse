// Copied from SSX 3 (the decomp's src/visualfx/boardtrailfx.h).
#ifndef VISUALFX_BOARDTRAILFX_H
#define VISUALFX_BOARDTRAILFX_H

#include "common.h"
#include "vector.h"
#include "ai/rider.h"
#include "render/visualeffect.h"

namespace ssx::online::ssx3::game {
class cReplayFramePtr;

// The texture columns the board trails are drawn with (PSP names).
class cBoardTrail : public cVisualEffect {
public:
    virtual ~cBoardTrail() {} // PSP name; out-of-line copy in inline/boardtrailfx_2F8188
    static float& Depth2HeightScale() { return m_Depth2HeightScale; }
    static float& HeightScale() { return m_HeightScale; }
    static float& InnerPositionJitter() { return m_InnerPositionJitter; }
    static float& InnerWidthScale() { return m_InnerWidthScale; }
    static int& NumFadeSegments() { return m_NumFadeSegments; }
    static float& OuterWidthScale() { return m_OuterWidthScale; }
    static int& Texture() { return m_Texture; } // PSP name
    static int& DrawFixupLayer() { return m_DrawFixupLayer; } // PSP name
    static int m_Texture;
    static float& BaseU() { return m_BaseU; }
    static float& InnerU() { return m_InnerU; }
    static float& OuterU() { return m_OuterU; }
    static float& PackedDepthScale() { return m_PackedDepthScale; }
    static float& LooseDepthScale() { return m_LooseDepthScale; }
    static float& PowderDepthScale() { return m_PowderDepthScale; }
    static float& DeepPowderDepthScale() { return m_DeepPowderDepthScale; }
    static float m_BaseU;
    static float m_InnerU;
    static float m_OuterU;
    static int m_Enable;
    static float m_InnerWidthScale;
    static float m_OuterWidthScale;
    static float m_HeightScale;
    static float m_Depth2HeightScale;
    static float m_PackedDepthScale;
    static float m_LooseDepthScale;
    static float m_PowderDepthScale;
    static float m_DeepPowderDepthScale;
    static float m_TopBiasFront;
    static float m_TopBiasBehind;
    static float m_TopBiasClear;
    static float m_InnerPositionJitter;
    static float m_OuterNormalOffset;
    static float m_InnerNormalOffset;
    static float m_BaseNormalOffset;
    static int m_NumFadeSegments;
    static int m_DrawFixupLayer;
    static int m_UseSliceCaps;
};

// One entry of a board trail's vertex strips: 0x30 bytes on the PS2, of which reset() sets the texture
// coordinates. The layout of tBxVertex with an empty constructor (new[] runs a constructor loop). (The real name
// isn't known.)
struct tBoardTrailVertex {
    tBoardTrailVertex() {}
    /* 0x00 */ float u;
    /* 0x04 */ float v;
    /* 0x08 */ float q;
    /* 0x0C */ char Unknown0C[0x4];
    /* 0x10 */ int R; // colour, 0 to 255
    /* 0x14 */ int G;
    /* 0x18 */ int B;
    /* 0x1C */ int A;
    /* 0x20 */ t4Vector Position;
};

// Where a board trail is (PSP names).
enum eBoardTrailState {
    eBTSInAir = 0,
    eBTSLand = 1,
    eBTSNormal = 2,
};

// The vertex rows in each strip of a board trail (the July 17 prototype asserts `BufHead < kTrailNumSeg`).
enum { kTrailNumSeg = 54 };

// Unnamed .sdata floats cBoardTrailFX::update reads: how far above the ground the trail is laid, and the shortest
// step its inner edges take when they would go backwards.
extern float gBoardTrailTime;
extern float kBoardTrailRate;

// A board's trail in the snow (the PSP's cRiderHandler holds two as members; on the PS2 it is one of
// cRiderHandler's bases). It derives from cRider virtually: its pointer to the shared cRider is at 0x0 (its
// in-charge ctor __13cBoardTrailFXi builds the cRider at 0xF0). Only the members reset() uses are declared; the
// PSP names are used.
class cBoardTrailFX : virtual public cRider {
public:
    cBoardTrailFX();
    ~cBoardTrailFX();
    // Called by cRiderHandler::updateRiderFX (on the PSP update(cRider*, eBoardTrailType); the PS2 one
    // takes no arguments).
    void update();
    void render(); // PSP name; renderRiderFX calls it
    void reset();
    // July 17 names (.gnu.linkonce.t); nothing calls them in retail.
    // PSP names; the PSP passes the rider to both, which the PS2 reaches through its virtual base. shouldSample
    // takes the cosine of the turn since the last sample.
    bool shouldSample(float cosTurn);
    bool shouldPlow();
    /* 0x04 */ float LeftRandWidth;
    /* 0x08 */ float RightRandWidth;
    /* 0x0C */ int BufId;
    /* 0x10 */ tBoardTrailVertex* BufVerts[6];
    /* 0x28 */ int CurSliceCap;
    /* 0x2C */ short SliceCaps[48];
    /* 0x8C */ int BufHead;
    /* 0x90 */ int BufLen;
    /* 0x94 */ int State; // eBoardTrailState
    /* 0x98 */ float CurAlpha;
    /* 0x9C */ float CurDepth;
    /* 0xA0 */ float CurHeight;
    /* 0xA4 */ float LightSide;
    /* 0xB0 */ t4Vector LastCen;
    /* 0xC0 */ t4Vector LastVel;
    /* 0xD0 */ t4Vector LastSide;
    /* 0xE0 */ int DelaySampling;
    // ONLINE: the end of the trail that still goes along with the board, as it was before the last update, for pictures
    // from between two updates (renderBoardTrails).
    enum { kLiveSlices = 3 };
    void keepBefore();
    bool blendFromBefore(float part, tBoardTrailVertex (&kept)[6][kLiveSlices]);
    void putBack(const tBoardTrailVertex (&kept)[6][kLiveSlices]);
    int BeforeHead; // -1 for none
    int BeforeState;
    tBoardTrailVertex Before[6][kLiveSlices]; // the slices up to BeforeHead
};

// Draws the board trails of count riders in one pass (PS2 only; see docs/unnamed_symbols.md).
void renderBoardTrails(cBoardTrailFX** trails, int count);
// ONLINE: how far the picture is between the last two updates, 0 to 1.
extern float gBoardTrailBetween;

} // namespace ssx::online::ssx3::game

#endif /* VISUALFX_BOARDTRAILFX_H */
