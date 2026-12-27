// Copied from SSX 3 (the decomp's src/visualfx/boardtrailfx.cpp).
#include "common.h"
#include "visualfx/fxworld.h"
#include "visualfx/boardtrailfx.h"
#include "outside.h"
#include "ai/riderhandler.h"
#include "ai/rideranim.h"
#include "animation/animsequencer.h"
#include "render/graphicsman.h"
#include "render/rendertoggles.h"
#include "visualfx/renderstateman.h"
#include "animation/animmodel.h"
#include "eamath.h"
#include "visualfx/fxloader.h"
#include "intersect/bxnash.h"

namespace ssx::online::ssx3::game {

cBoardTrailFX::cBoardTrailFX()
{
    CurSliceCap = 0;
    int i;
    for (i = 0; i < 48; i++) {
        SliceCaps[i] = -1;
    }
    BufVerts[0] = new tBoardTrailVertex[6 * 54];
    // The same index as the loop above: a second variable swaps the registers.
    for (i = 1; i < 6; i++) {
        BufVerts[i] = BufVerts[0] + i * 54;
    }
    BufId = 0;
    MEM_fill(BufVerts[0], 0, 6 * 54 * sizeof(tBoardTrailVertex));
    reset();
}

cBoardTrailFX::~cBoardTrailFX()
{
    if (BufVerts[0]) {
        delete[] BufVerts[0];
    }
}

void cBoardTrailFX::reset()
{
    BufLen = 0;
    BufHead = 0;
    State = 2; // eBoardTrailState
    CurAlpha = 0.0f;
    CurDepth = 0.0f;
    CurHeight = 0.0f;
    LightSide = 0.0f;
    LastCen = t4Vector::Origin;
    LastVel = t4Vector::Zero;
    LastSide = t4Vector::Zero;
    LeftRandWidth = 1.0f;
    RightRandWidth = 1.0f;
    DelaySampling = 0;
    BeforeHead = -1; // ONLINE
    BeforeState = eBTSInAir;

    // Every vertex row: the texture column of each of the six strips, then the shared v and q.
    for (int i = 0; i < 54; i++) {
        BufVerts[2][i].u = cBoardTrail::OuterU();
        BufVerts[0][i].u = cBoardTrail::InnerU();
        BufVerts[3][i].u = cBoardTrail::BaseU();
        BufVerts[4][i].u = 1.0f - cBoardTrail::BaseU();
        BufVerts[1][i].u = 1.0f - cBoardTrail::InnerU();
        BufVerts[5][i].u = 1.0f - cBoardTrail::OuterU();

        // The rows alternate between the two ends of the texture.
        float v = static_cast<float>(i & 1);
        BufVerts[2][i].v = BufVerts[0][i].v = BufVerts[3][i].v = BufVerts[4][i].v = BufVerts[1][i].v = BufVerts[5][i].v
            = v;

        BufVerts[2][i].q = BufVerts[0][i].q = BufVerts[3][i].q = BufVerts[4][i].q = BufVerts[1][i].q = BufVerts[5][i].q
            = 1.0f;
    }
}

bool cBoardTrailFX::shouldSample(float cosTurn)
{
    if (!tickFrame60()) { // PORT: the trail's slices are as far apart as on the PS2
        return false;
    }
    if (DelaySampling > 0) {
        DelaySampling--;
        return false;
    }
    float dist = ~(SurfacePos - LastCen);
    float minDist = 110.0f;
    if (DoForceBoardVisualFXForNIS()) {
        minDist = 30.0f;
    }
    if (State == 1 || dist >= minDist || cosTurn < 0.999f) {
        if (State == 1) {
            DelaySampling = 2;
        }
        LastCen = SurfacePos;
        return true;
    }
    return false;
}

bool cBoardTrailFX::shouldPlow()
{
    if (getMotionState() == MS_Wipeout) {
        if (RiderHandler->getWipeoutMotionState() != cWipeoutMotionState::kWMS_Ground) {
            return false;
        }
    } else if (getMotionState() != 0) {
        if (!(DoForceBoardVisualFXForNIS() && IsOnGroundInNIS())) {
            return false;
        }
    }
    if (RiderAnim->getCurrentAnimID(kSEQR_Body) == kAID_GetGoing) {
        if (RiderAnim->getCurrentAnimSequence(kSEQR_Body)->isEventSet(0)
            && !RiderAnim->getCurrentAnimSequence(kSEQR_Body)->isEventSet(1)) {
            return false;
        }
    }
    switch (SurfaceType) {
    case 1:
        CurDepth = cBoardTrail::LooseDepthScale();
        return true;
    case 0:
    case 5:
    case 6:
    case 12:
        CurDepth = cBoardTrail::PackedDepthScale();
        return true;
    case 2:
    case 13:
        CurDepth = cBoardTrail::PowderDepthScale();
        return true;
    case 3:
        CurDepth = cBoardTrail::DeepPowderDepthScale();
        return true;
    }
    return false;
}

// A bone's scaled matrix (no PSP counterpart; retail forms the address as the base plus the index).
static inline const t4Matrix* boardTrailBone(cAnimModel* model, int bone)
{
    return &model->SkelMatricesScaled[bone];
}

// Adds this frame's slice to the trail ring (six strips of kTrailNumSeg vertices). Off the snow the trail is
// closed: faded out to alpha 0, or rewound when it had only just landed. On the snow it takes the board's
// outermost edges across the direction of travel (the board corners, or the hands and feet when not riding),
// drops them to the ground, builds the six strip points (random inner widths, the trail's height and the snow
// depth) coloured from the view's render state, and moves the head on when shouldSample agrees. A new trail
// starts with three slices.
void cBoardTrailFX::update()
{
    keepBefore(); // ONLINE
    int prev = (BufHead + kTrailNumSeg - 1) % kTrailNumSeg;
    if (!shouldPlow()) {
        if (State == eBTSInAir) {
            return;
        }
        if (State == eBTSLand) {
            BufHead = (BufHead + kTrailNumSeg - 3) % kTrailNumSeg;
            prev = (BufHead + kTrailNumSeg - 1) % kTrailNumSeg;
            int len = BufLen - 3;
            if (len < 0) {
                len = 0;
            }
            BufLen = len;
        } else {
            BufVerts[2][prev].Position = BufVerts[3][prev].Position = BufVerts[0][prev].Position;
            BufVerts[5][prev].Position = BufVerts[4][prev].Position = BufVerts[1][prev].Position;
            for (int i = 0; i < 6; i++) {
                BufVerts[i][BufHead].Position = BufVerts[1][prev].Position;
                BufVerts[i][BufHead].Position.w = 1.0f;
                BufVerts[i][BufHead].A = BufVerts[1][prev].A = 0;
                BufVerts[i][BufHead].R = BufVerts[1][prev].R;
                BufVerts[i][BufHead].G = BufVerts[1][prev].G;
                BufVerts[i][BufHead].B = BufVerts[1][prev].B;
            }
        }
        State = eBTSInAir;
        return;
    }
    if (State == eBTSInAir) {
        BufHead = (BufHead + 3) % kTrailNumSeg;
        prev = (BufHead + kTrailNumSeg - 1) % kTrailNumSeg;
    }
    CurHeight = cBoardTrail::HeightScale() - CurDepth * cBoardTrail::Depth2HeightScale();

    // The four points that can make the trail's edges.
    t4Vector corner0;
    t4Vector corner1;
    t4Vector corner2;
    t4Vector corner3;
    const t4Vector& boardPos = boardTrailBone(AnimModel, BoardChildSkelIndex)->getOffset();
    t4Vector boardSide = boardTrailBone(AnimModel, BoardChildSkelIndex)->getZAxis();
    const t4Vector& boardFront = boardTrailBone(AnimModel, BoardChildSkelIndex)->getXAxis();
    t4Vector halfLength = boardFront * 87.5f;
    t4Vector halfWidth = boardSide * 17.5f;
    if (getMotionState() == MS_Ground || (DoForceBoardVisualFXForNIS() && IsOnGroundInNIS())) {
        t4Vector back = boardPos - halfLength;
        float pressSide = 0.0f;
        t4Vector front = boardPos + halfLength;
        if (PressMode != kPM_None) {
            int anim = RiderAnim->getCurrentAnimID(kSEQR_Body);
            if (anim >= 23 && anim <= 30) {
                pressSide = -1.0f;
                if (IsRidingFakie) {
                    pressSide = 1.0f;
                }
            } else {
                pressSide = 1.0f;
                if (IsRidingFakie) {
                    pressSide = -1.0f;
                }
            }
        }
        if (0.0f < pressSide) {
            back += boardFront * (ps2_min(pressSide * 175.0f, 140.0f));
        } else if (pressSide < 0.0f) {
            front += boardFront * (ps2_max(pressSide * 175.0f, -140.0f));
        }
        corner0 = front + halfWidth;
        corner2 = back + halfWidth;
        corner1 = front - halfWidth;
        corner3 = back - halfWidth;
    } else {
        corner0 = boardTrailBone(AnimModel, LHandSkelIndex)->getOffset();
        corner1 = boardTrailBone(AnimModel, RHandSkelIndex)->getOffset();
        if (UseBoardOrientation) {
            corner2 = boardTrailBone(AnimModel, LeftLeg.FootSkelIndex)->getOffset();
            corner3 = boardTrailBone(AnimModel, RightLeg.FootSkelIndex)->getOffset();
        } else {
            t4Vector back = boardPos - halfLength;
            corner2 = back + halfWidth;
            corner3 = back - halfWidth;
        }
    }

    // The direction of travel along the ground, and across it.
    float speed = ~Velocity;
    t4Vector dir;
    if (speed < 0.01f) {
        dir = LastVel;
    } else {
        dir = Velocity / speed;
    }
    dir = !(dir - GroundNormal * (dir * GroundNormal));
    t4Vector across = dir % GroundNormal;
    if (across * LastSide < 0.0f) {
        across = across * -1.0f;
    }

    // The outermost corners on each side, dropped to the ground.
    t4Vector toCorner1 = corner1 - SurfacePos;
    t4Vector toCorner0 = corner0 - SurfacePos;
    t4Vector toCorner3 = corner3 - SurfacePos;
    t4Vector toCorner2 = corner2 - SurfacePos;
    float side1 = toCorner1 * across;
    float side0 = toCorner0 * across;
    float side3 = toCorner3 * across;
    float side2 = toCorner2 * across;
    t4Vector top;
    t4Vector bottom;
    if (side0 < side1 && side3 < side1 && side2 < side1) {
        top = corner1 - GroundNormal * (GroundNormal * toCorner1 - gBoardTrailTime);
    } else if (side1 < side0 && side3 < side0 && side2 < side0) {
        top = corner0 - GroundNormal * (GroundNormal * toCorner0 - gBoardTrailTime);
    } else if (side1 < side3 && side0 < side3 && side2 < side3) {
        top = corner3 - GroundNormal * (GroundNormal * toCorner3 - gBoardTrailTime);
    } else {
        top = corner2 - GroundNormal * (GroundNormal * toCorner2 - gBoardTrailTime);
    }
    if (side1 < side0 && side1 < side3 && side1 < side2) {
        bottom = corner1 - GroundNormal * (GroundNormal * toCorner1 - gBoardTrailTime);
    } else if (side0 < side1 && side0 < side3 && side0 < side2) {
        bottom = corner0 - GroundNormal * (GroundNormal * toCorner0 - gBoardTrailTime);
    } else if (side3 < side1 && side3 < side0 && side3 < side2) {
        bottom = corner3 - GroundNormal * (GroundNormal * toCorner3 - gBoardTrailTime);
    } else {
        bottom = corner2 - GroundNormal * (GroundNormal * toCorner2 - gBoardTrailTime);
    }
    t4Vector topOffset = top - SurfacePos;
    t4Vector bottomOffset = bottom - SurfacePos;
    float topAlong = topOffset * dir;
    float bottomAlong = bottomOffset * dir;
    float topSide = topOffset * across;
    float bottomSide = bottomOffset * across;
    if (getMotionState() == MS_Wipeout) {
        top = SurfacePos + across * (topSide * 0.75f) + GroundNormal * gBoardTrailTime;
        bottom = SurfacePos + across * (bottomSide * 0.75f) + GroundNormal * gBoardTrailTime;
    }
    BufVerts[2][BufHead].Position = top;
    BufVerts[0][BufHead].Position = top;
    BufVerts[3][BufHead].Position = top;
    BufVerts[4][BufHead].Position = bottom;
    BufVerts[1][BufHead].Position = bottom;
    BufVerts[5][BufHead].Position = bottom;

    // Pull the slice's centre back toward the board by how much it is turned across the travel.
    float angle = EA::Math::fATan2(EA::Math::fAbs(topAlong), EA::Math::fAbs(topSide));
    float pull;
    if (0.7853982448577881f < angle) {
        pull = bracket(0.0f, 2.0f - angle * 1.2732393741607666f, 1.0f);
    } else {
        pull = bracket(0.0f, angle * 1.2732393741607666f, 1.0f);
    }
    if (speed * 0.0036000001709908247f <= 1.0f) {
        pull *= speed * 0.0036000001709908247f;
    }
    t4Vector ground = SurfacePos + GroundNormal * gBoardTrailTime;
    t4Vector centre;
    if (topAlong < bottomAlong) {
        centre = ground + dir * (pull * topAlong);
    } else {
        centre = ground + dir * (pull * bottomAlong);
    }
    t4Vector topEdge = centre + across * topSide;
    t4Vector bottomEdge = centre + across * bottomSide;
    t4Vector edgeDir = !(bottomEdge - topEdge);
    t4Vector innerWidth = edgeDir * cBoardTrail::InnerWidthScale();
    t4Vector outerWidth = edgeDir * cBoardTrail::OuterWidthScale() * (EA::Math::fAbs(ps2_min(SnowOffset, 0.0f)) + 10.0f);
    t4Vector height = GroundNormal * CurHeight;
    t4Vector depth = GroundNormal * (ps2_min(SnowOffset, 0.0f));
    if (!SSXApp->getGame()->getNash()->isWorld()) { // ONLINE: drawn over the snow, not in a groove (drawBoardTrail)
        depth = t4Vector::Zero;
    }
    BufVerts[2][prev].Position = topEdge - outerWidth + depth + depth;
    BufVerts[0][prev].Position = topEdge - innerWidth * LeftRandWidth + height;
    BufVerts[3][prev].Position = topEdge + depth;
    BufVerts[4][prev].Position = bottomEdge + depth;
    BufVerts[1][prev].Position = bottomEdge + innerWidth * RightRandWidth + height;
    BufVerts[5][prev].Position = bottomEdge + outerWidth + depth + depth;

    tARGB colour = cRenderStateMan::m_state[getAIIndex()].m_colour;
    for (int i = 0; i < 6; i++) {
        BufVerts[i][BufHead].A = BufVerts[i][prev].A = static_cast<int>(bracket(0.0f, colour.A * 255.0f, 255.0f));
        BufVerts[i][BufHead].R = BufVerts[i][prev].R = static_cast<int>(bracket(0.0f, colour.R * 255.0f, 255.0f));
        BufVerts[i][BufHead].G = BufVerts[i][prev].G = static_cast<int>(bracket(0.0f, colour.G * 255.0f, 255.0f));
        BufVerts[i][BufHead].B = BufVerts[i][prev].B = static_cast<int>(bracket(0.0f, colour.B * 255.0f, 255.0f));
    }
    for (int i = 0; i < 6; i++) {
        BufVerts[i][BufHead].Position.w = 1.0f;
    }

    // Never let the inner edges step backwards.
    t4Vector step0 = BufVerts[0][BufHead].Position - BufVerts[0][prev].Position;
    t4Vector step1 = BufVerts[1][BufHead].Position - BufVerts[1][prev].Position;
    bool back0 = step0 * dir < 0.0f;
    bool back1 = step1 * dir < 0.0f;
    if (back0) {
        if (back1) {
            BufVerts[0][BufHead].Position = BufVerts[2][BufHead].Position = BufVerts[3][BufHead].Position
                = BufVerts[0][prev].Position + dir * kBoardTrailRate;
            BufVerts[1][BufHead].Position = BufVerts[5][BufHead].Position = BufVerts[4][BufHead].Position
                = BufVerts[1][prev].Position + dir * kBoardTrailRate;
        } else {
            BufVerts[0][BufHead].Position = BufVerts[2][BufHead].Position = BufVerts[3][BufHead].Position
                = BufVerts[1][BufHead].Position;
        }
    } else if (back1) {
        BufVerts[1][BufHead].Position = BufVerts[5][BufHead].Position = BufVerts[4][BufHead].Position
            = BufVerts[0][BufHead].Position;
    }

    if (State == eBTSInAir) {
        int start = (prev + kTrailNumSeg - 1) % kTrailNumSeg;
        for (int i = 0; i < 6; i++) {
            BufVerts[i][start].Position = BufVerts[1][prev].Position;
            BufVerts[i][start].R = BufVerts[1][prev].R;
            BufVerts[i][start].G = BufVerts[1][prev].G;
            BufVerts[i][start].B = BufVerts[1][prev].B;
            BufVerts[i][start].A = BufVerts[i][prev].A = 0;
        }
        BufVerts[2][prev].Position = BufVerts[3][prev].Position = BufVerts[0][prev].Position;
        BufVerts[5][prev].Position = BufVerts[4][prev].Position = BufVerts[1][prev].Position;
        if (BufLen < kTrailNumSeg) {
            BufLen++;
        }
        if (BufLen < kTrailNumSeg) {
            BufLen++;
        }
        if (BufLen < kTrailNumSeg) {
            BufLen++;
        }
        State = eBTSLand;
    }
    if (shouldSample(dir * LastVel)) {
        int head = BufHead;
        LastSide = across;
        LeftRandWidth = FXRand(cBoardTrail::InnerPositionJitter()) + 1.0f;
        RightRandWidth = FXRand(cBoardTrail::InnerPositionJitter()) + 1.0f;
        BufHead = (head + 1) % kTrailNumSeg;
        if (BufLen < kTrailNumSeg) {
            BufLen++;
        }
        for (int i = 0; i < 6; i++) {
            BufVerts[i][BufHead].Position = BufVerts[i][head].Position;
            BufVerts[i][BufHead].A = BufVerts[i][head].A;
            BufVerts[i][BufHead].R = BufVerts[i][head].R;
            BufVerts[i][BufHead].G = BufVerts[i][head].G;
            BufVerts[i][BufHead].B = BufVerts[i][head].B;
        }
        State = eBTSNormal;
    }
    if (tickFrame60()) { // PORT: a slice is added when it turns this much in a 60th of a second
        LastVel = dir;
    }
    BufId = 1 - BufId;
}

// Only pushes and pops a draw state on the PS2; the PSP draws the trail here.
void cBoardTrailFX::render()
{
    if (cRenderToggles::m_DisableBoardTrail) {
        return;
    }
    if (cRenderToggles::m_DisableAIBoardTrail && isComputer()) {
        return;
    }
    if (BufLen < 2) {
        return;
    }
    cGraphicsMan::TheGraphicsMan->PushDrawState();
    cGraphicsMan::TheGraphicsMan->PopDrawState();
}

// ONLINE: SSX Online draws riders between two updates, and the game's updates are all a 60th of a second apart. The trail's
// last slices are where the board was at the last one, so on a faster display its end would jump ahead of the board and
// fall back again, 60 times a second. They are drawn from where they were and where they are now instead.
float gBoardTrailBetween = 1.0f;

void cBoardTrailFX::keepBefore()
{
    BeforeHead = BufHead;
    BeforeState = State;
    for (int i = 0; i < 6; i++) {
        for (int k = 0; k < kLiveSlices; k++) {
            Before[i][k] = BufVerts[i][(BufHead + kTrailNumSeg - (kLiveSlices - 1) + k) % kTrailNumSeg];
        }
    }
}

// Moves the last slices to where they were at `part` of the last update, and keeps them as they are in `kept` for putBack.
// False, with nothing changed, when the trail wasn't being made all along: it has just begun, or ended.
bool cBoardTrailFX::blendFromBefore(float part, tBoardTrailVertex (&kept)[6][kLiveSlices])
{
    if (part >= 1.0f || BeforeHead < 0 || BeforeState == eBTSInAir || State == eBTSInAir) {
        return false;
    }
    const int added = (BufHead - BeforeHead + kTrailNumSeg) % kTrailNumSeg;
    if (added > 1) {
        return false;
    }
    const float kPutElsewhere = 2000.0f; // cm: not ridden there
    if (~(BufVerts[0][BufHead].Position - Before[0][kLiveSlices - 1].Position) > kPutElsewhere) {
        return false;
    }
    for (int i = 0; i < 6; i++) {
        for (int k = 0; k < kLiveSlices; k++) {
            tBoardTrailVertex& now = BufVerts[i][(BufHead + kTrailNumSeg - (kLiveSlices - 1) + k) % kTrailNumSeg];
            kept[i][k] = now;
            // A slice that was added came out of the last one there was.
            const int from = k + added < kLiveSlices ? k + added : kLiveSlices - 1;
            now.Position = Before[i][from].Position * (1.0f - part) + now.Position * part;
            now.Position.w = 1.0f;
        }
    }
    return true;
}

void cBoardTrailFX::putBack(const tBoardTrailVertex (&kept)[6][kLiveSlices])
{
    for (int i = 0; i < 6; i++) {
        for (int k = 0; k < kLiveSlices; k++) {
            BufVerts[i][(BufHead + kTrailNumSeg - (kLiveSlices - 1) + k) % kTrailNumSeg] = kept[i][k];
        }
    }
}

// One trail's strip, as the graphics manager draws it (PSP layout, size 0x14).
struct BoardTrailInfoT {
    /* 0x00 */ tBoardTrailVertex** verts;
    /* 0x04 */ int startIndex;
    /* 0x08 */ int stripLength;
    /* 0x0C */ float alphaMultiplier;
    /* 0x10 */ float alphaDelta;
};

// Draws the board trails of several riders in one batch: for each trail with enough samples it builds a strip (the
// vertex rings, where the ring starts, how many segments and the fade step); at most 16 strips go to
// RenderMultipleBoardTrails.
void renderBoardTrails(cBoardTrailFX** trails, int count)
{
    BoardTrailInfoT strips[PORT_MAX_RIDERS];
    int numStrips = 0;
    // ONLINE: whose last slices were moved for this picture.
    static tBoardTrailVertex kept[PORT_MAX_RIDERS][6][cBoardTrailFX::kLiveSlices];
    cBoardTrailFX* moved[PORT_MAX_RIDERS];
    int numMoved = 0;
    cGraphicsMan* graphics = cGraphicsMan::getGraphicsMan();

    graphics->PushDrawState();
    if (count > 0) {
        do {
            cBoardTrailFX* trail = *trails;
            int length = trail->BufLen;
            if (length < 2) {
                continue;
            }
            int ringBase = length - 57;
            int start = trail->BufHead - ringBase;
            int segments = length - 2;
            int excess = length - 50;
            if (excess > 0) {
                segments -= excess;
                start += excess;
            }
            if (segments < 2) {
                continue;
            }
            int index = start % 54;
            float fade = 1.0f / static_cast<float>(cBoardTrail::m_NumFadeSegments);
            if (numStrips < PORT_MAX_RIDERS) {
                if (trail->blendFromBefore(gBoardTrailBetween, kept[numMoved])) { // ONLINE
                    moved[numMoved++] = trail;
                }
                strips[numStrips].verts = trail->BufVerts;
                strips[numStrips].startIndex = index;
                strips[numStrips].stripLength = segments;
                strips[numStrips].alphaMultiplier = 0.0f;
                strips[numStrips].alphaDelta = fade;
                numStrips++;
            }
        } while (trails++, --count > 0);
    }
    cGraphicsMan::getGraphicsMan()->RenderMultipleBoardTrails(strips, numStrips);
    for (int i = 0; i < numMoved; i++) { // ONLINE
        moved[i]->putBack(kept[i]);
    }
    cGraphicsMan::getGraphicsMan()->PopDrawState();
}

const tFXShape gFXShape[81] = {
    {"part", GM_TEXTYPE_DYNAMIC},
    {"ftr0", GM_TEXTYPE_DYNAMIC},
    {"ftr1", GM_TEXTYPE_DYNAMIC},
    {"ftr2", GM_TEXTYPE_DYNAMIC},
    {"fog0", GM_TEXTYPE_DYNAMIC},
    {"spry", GM_TEXTYPE_DYNAMIC},
    {"impt", GM_TEXTYPE_DYNAMIC},
    {"nois", GM_TEXTYPE_DYNAMIC},
    {"sfal", GM_TEXTYPE_DYNAMIC},
    {"ftr3", GM_TEXTYPE_DYNAMIC},
    {"ftr4", GM_TEXTYPE_DYNAMIC},
    {"spla", GM_TEXTYPE_DYNAMIC},
    {"ftr5", GM_TEXTYPE_DYNAMIC},
    {"star", GM_TEXTYPE_DYNAMIC},
    {"tmb1", GM_TEXTYPE_DYNAMIC},
    {"tmb2", GM_TEXTYPE_DYNAMIC},
    {"tmb3", GM_TEXTYPE_DYNAMIC},
    {"tmb4", GM_TEXTYPE_DYNAMIC},
    {"tmb5", GM_TEXTYPE_DYNAMIC},
    {"tmb6", GM_TEXTYPE_DYNAMIC},
    {"tmb7", GM_TEXTYPE_DYNAMIC},
    {"tmb8", GM_TEXTYPE_DYNAMIC},
    {"sprk", GM_TEXTYPE_DYNAMIC},
    {"exlm", GM_TEXTYPE_DYNAMIC},
    {"ospk", GM_TEXTYPE_DYNAMIC},
    {"brth", GM_TEXTYPE_DYNAMIC},
    {"spx0", GM_TEXTYPE_DYNAMIC},
    {"spx1", GM_TEXTYPE_DYNAMIC},
    {"spx2", GM_TEXTYPE_DYNAMIC},
    {"spx3", GM_TEXTYPE_DYNAMIC},
    {"spx4", GM_TEXTYPE_DYNAMIC},
    {"spx5", GM_TEXTYPE_DYNAMIC},
    {"spx6", GM_TEXTYPE_DYNAMIC},
    {"mnav", GM_TEXTYPE_DYNAMIC},
    {"ftr7", GM_TEXTYPE_DYNAMIC},
    {"ftr8", GM_TEXTYPE_DYNAMIC},
    {"ftr9", GM_TEXTYPE_DYNAMIC},
    {"blha", GM_TEXTYPE_DYNAMIC},
    {"bsha", GM_TEXTYPE_DYNAMIC},
    {"gcha", GM_TEXTYPE_DYNAMIC},
    {"orha", GM_TEXTYPE_DYNAMIC},
    {"rdha", GM_TEXTYPE_DYNAMIC},
    {"whha", GM_TEXTYPE_DYNAMIC},
    {"beam", GM_TEXTYPE_DYNAMIC},
    {"halo", GM_TEXTYPE_DYNAMIC},
    {"lens", GM_TEXTYPE_DYNAMIC},
    {"spec", GM_TEXTYPE_DYNAMIC},
    {"rim_", GM_TEXTYPE_DYNAMIC},
    {"glow", GM_TEXTYPE_DYNAMIC},
    {"pspc", GM_TEXTYPE_DYNAMIC},
    {"shad", GM_TEXTYPE_DYNAMIC},
    {"sun1", GM_TEXTYPE_DYNAMIC},
    {"sun2", GM_TEXTYPE_DYNAMIC},
    {"shal", GM_TEXTYPE_DYNAMIC},
    {"mhal", GM_TEXTYPE_DYNAMIC},
    {"btrl", GM_TEXTYPE_DYNAMIC},
    {"wake", GM_TEXTYPE_DYNAMIC},
    {"yrbn", GM_TEXTYPE_DYNAMIC},
    {"orbn", GM_TEXTYPE_DYNAMIC},
    {"rrbn", GM_TEXTYPE_DYNAMIC},
    {"brbn", GM_TEXTYPE_DYNAMIC},
    {"prbn", GM_TEXTYPE_DYNAMIC},
    {"psmr", GM_TEXTYPE_DYNAMIC},
    {"strm", GM_TEXTYPE_DYNAMIC},
    {"smal", GM_TEXTYPE_DYNAMIC},
    {"flsh", GM_TEXTYPE_DYNAMIC},
    {"ices", GM_TEXTYPE_DYNAMIC},
    {"icel", GM_TEXTYPE_DYNAMIC},
    {"gltr", GM_TEXTYPE_DYNAMIC},
    {"mist", GM_TEXTYPE_DYNAMIC},
    {"load", GM_TEXTYPE_DYNAMIC},
    {"env0", GM_TEXTYPE_DYNAMIC},
    {"env1", GM_TEXTYPE_DYNAMIC},
    {"env2", GM_TEXTYPE_DYNAMIC},
    {"env3", GM_TEXTYPE_DYNAMIC},
    {"env4", GM_TEXTYPE_DYNAMIC},
    {"env5", GM_TEXTYPE_DYNAMIC},
    {"env6", GM_TEXTYPE_DYNAMIC},
    {"env7", GM_TEXTYPE_DYNAMIC},
    {"env8", GM_TEXTYPE_DYNAMIC},
    {"env9", GM_TEXTYPE_DYNAMIC}
};

} // namespace ssx::online::ssx3::game
