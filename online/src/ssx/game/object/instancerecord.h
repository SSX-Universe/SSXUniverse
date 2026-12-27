// Copied from SSX (2000)'s decomp (object/counternode.h): changed only to run in SSX Online (// ONLINE:); an instance only.
// From the SSX Tricky decomp (GlitcherOG/SSXTrickyDecomp, commit 14b0829, 2026-12-24), reworked for this game:
// cControllerNode, cDeadNode, cCounterNode, their vtables and the members of tInstanceRecord, tMakeDeadData and
// tMakeCounterData that object/counternode uses are checked against its code here. The other records
// (tScriptRider, tScriptPose, tModelMesh, tModelRecord, the rest of tInstanceRecord) are Tricky's and unchecked.
// Placeholder names carry this game's addresses.
#ifndef OBJECT_INSTANCERECORD_H
#define OBJECT_INSTANCERECORD_H

#include "common.h"
#include "math/vector.h"
#include "math/matrix.h"
#include "object/instanceid.h"

namespace ssx::online::ssx1::game {

class cControllerNode;
// Descriptive names (SSX Tricky's): bits of tInstanceRecord::m_iFlags. The low half is the state while the course is
// played, the high half the one it starts with.
enum tInstanceFlags : unsigned int { // ONLINE: the last doesn't fit an int
    INST_VISIBLE = 0x1, // ONLINE: named as in Tricky
    INST_DRAWN_BY_COURSE = 0x2, // drawn with the other models of its group
    INST_DRAWN_BY_NODE = 0x4,   // drawn by the node that drives it
    INST_CAN_BE_HIT = 0x20,
    INST_HIT_BY_NODE = 0x40,   // set in place of it when the node looks for the hits
    INST_SOLID = 0x80,         // it pushes back a rider who hits it
    INST_COLLISION = 0xF0,     // all the bits about hits
    INST_GROUP_ACTIVE = 0x100, // its group is near a rider
    INST_FIRST_FENCE = 0x200,  // the wave of a hit fence doesn't go past it
    INST_LAST_FENCE = 0x400,
    INST_STOPPED = 0x800,          // its emitters give nothing, and its spline path ends
    INST_START_SHIFT = 16,         // moves the high half to the low one
    INST_START_FLAGS = 0xFFFF0000, // the high half
};

// Descriptive names: what an instance is tested against when something may hit it (instanceIntersect). Any other number
// means that nothing can.
enum tCollisionMethod {
    kCollision_Mesh = 1, // its polygons
    kCollision_Box = 2, // the boxes of its model's meshes
    kCollision_SphereTree = 3
};

// A world instance, as far as the controller nodes use it (the SSX 3 decomp's tInstanceRecord). Checked here:
// m_iFlags at 0xE8 and m_pActiveNode at 0x100 (Tricky has the node at 0xE4). Everything else is Tricky's
// layout up to 0xE4 and unknown after the flags.
struct tInstanceRecord {
    /* 0x00 */ t4Matrix m_fmTransform;
    // Its lights. The renderer takes the address of the first for both (tLightMats). Descriptive names.
    /* 0x40 */ t4Matrix LightMats; // the directions, a column each
    /* 0x80 */ t4Matrix LightColours; // the colours; the last row is the ambient light
    // An ID or offset in the file, a pointer once the course is resolved (a union in SSX 3 too: m_ModelID, m_pModel).
    union {
        /* 0xC0 */ int m_iModel;
        /* 0xC0 */ tInstanceId Id; // this game: what getSphereTreeInfo finds the collision trees with
    };
    // The neighbours of a fence, as ids (Tricky has pointers here).
    /* 0xC4 */ tInstanceId PrevInstance; // descriptive name
    /* 0xC8 */ tInstanceId NextInstance; // descriptive name
    // The box is at 0xD0 here (SSX Tricky: 0xCC): object/railmannode's constructors pass it from there.
    /* 0xCC */ int ModelIndex; // in the course's table of models; descriptive name
    /* 0xD0 */ t3Vector m_fvMin; // the bounding box
    /* 0xDC */ t3Vector m_fvMax;
    /* 0xE8 */ int m_iFlags; // tInstanceFlags
    // 0xF4 to 0xF7 are SSX Tricky's members, not checked in this game.
    /* 0xEC */ float Mass; // 0 for one that can't move; checked, and so is Elasticity (cBoarder::doObjectCollision)
    /* 0xF0 */ short CollisionMethod; // tCollisionMethod
    /* 0xF2 */ short PolyMeshIndex; // the index of its collision meshes, for kCollision_Mesh
    /* 0xF4 */ short CollisionIndex; // the index of its collision trees (cCourseData::getSphereTreeInfo)
    // The instance's collision sound, or negative: a patch of bank 2, plus 1000 or 2000 (cBXAudio::CollisionSound)
    /* 0xF6 */ short CollisionSound;
    /* 0xF8 */ float Elasticity; // how much of the speed a hit gives back; descriptive name
    // Bit fields: retail tests the surface with nor.
    /* 0xFC */ int ScriptSet : 16; // the index of its scripts in the course's (getWScriptHeaderId), or negative
    /* 0xFE */ int SurfaceType : 16; // an eSurfaceType when riders can ride on it, or -1
    /* 0x100 */ int Number; // ONLINE: which of the course's things it is, in place of m_pActiveNode, which a cCoursePlay has

    // Descriptive name: where the transform puts the origin.
    t4Vector getPosition() const
    {
        t4Vector position = m_fmTransform.Rows[3];
        return position;
    }
};

} // namespace ssx::online::ssx1::game

#endif /* OBJECT_INSTANCERECORD_H */
