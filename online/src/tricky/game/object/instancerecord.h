// Copied from SSX Tricky's decomp (object/instancerecord.h): changed only to run in SSX Online (// ONLINE:).
#ifndef OBJECT_INSTANCERECORD_H
#define OBJECT_INSTANCERECORD_H

// The records of the instances and models of a loaded course.

#include "math/matrix.h"
#include "math/vector.h"
#include "object/animrecord.h"
#include "object/materialrecord.h"
#include "object/meshrecord.h"

namespace ssx::online::tricky::game {
class cBxObjNode;
class cControllerNode;
struct tInstanceScripts;
struct tInstanceAudio;

// One mesh of a model, in up to three levels of detail (the resolver's "Mesh LOD HI", "MED" and "LO"). Size 0x18. The offsets are
// from the record itself, and are resolved to pointers.
struct tModelMesh {
    /* 0x00 */ int Parent; // the parent mesh, -1 for none
    union {
        /* 0x04 */ int MeshLodHiOffset;
        /* 0x04 */ ps2::ptr32<tPS2Mesh> MeshLodHi; // 0 for none
    };
    union {
        /* 0x08 */ int MeshLodMedOffset;
        /* 0x08 */ ps2::ptr32<tPS2Mesh> MeshLodMed;
    };
    union {
        /* 0x0C */ int MeshLodLoOffset;
        /* 0x0C */ ps2::ptr32<tPS2Mesh> MeshLodLo;
    };
    union {
        /* 0x10 */ int AnimationOffset;
        /* 0x10 */ ps2::ptr32<tAnimRecord> Animation; // 0 for none
    };
    union {
        /* 0x14 */ unsigned int MatrixOffset; // -1 for the identity matrix
        /* 0x14 */ ps2::ptr32<const t4Matrix> Matrix; // its place when it has no animation
    };
};

// A model. The models follow each other, each starting with its length. The names without an m are the resolver's debug strings.
struct tModelRecord {
    /* 0x00 */ int Length;
    /* 0x04 */ int m_iNumMeshes;
    union {
        /* 0x08 */ int m_iMeshes; // an offset from the model until the course is resolved
        /* 0x08 */ ps2::ptr32<tModelMesh> m_Meshes;
    };
    union { // the block that its instances are drawn with
        /* 0x0C */ int m_iMaterialBlock; // the block's number until the course is resolved
        /* 0x0C */ ps2::ptr32<tMaterialBlockRecord> m_MaterialBlock;
    };
    /* 0x10 */ int Flags; // tModelFlags
    /* 0x14 */ float AnimTime; // the length of its animation in 30ths of a second
    /* 0x18 */ t3Vector Scale; // of the packed vertices
    /* 0x24 */ int NumContexts;
    /* 0x28 */ char Unknown28[4];
    /* 0x2C */ int NumStrips;
    /* 0x30 */ int NumStripVerts;
};

// Descriptive name: how many meshes the game has room for when it moves or draws a model's meshes one by one.
enum { MAX_MODEL_MESHES = 24 };

// Descriptive names: bits of tModelRecord::Flags.
enum tModelFlags {
    MODEL_CROWD = 0x1,        // its materials get the crowd's pictures
    MODEL_OWN_LIGHT = 0x2,    // always drawn with its instance's LightMats, even while it moves
    MODEL_SPLIT_CHAIN = 0x10, // the DMA chains of its meshes keep several blocks and aren't made into one
};

// Descriptive names: bits of tInstanceRecord::m_iFlags. The low half is the state while the course is
// played, the high half the one it starts with.
enum tInstanceFlags {
    INST_VISIBLE = 0x1,
    INST_DRAWN_BY_COURSE = 0x2, // drawn with the other models of its group
    INST_DRAWN_BY_NODE = 0x4,   // drawn by the node that drives it
    INST_CAN_BE_HIT = 0x20,     // the intersection tests skip an instance without it
    INST_HIT_BY_NODE = 0x40,    // set in place of it when the node looks for the hits; never read
    INST_SOLID = 0x80,          // it pushes back a rider who hits it
    INST_COLLISION = 0xF0,      // all the bits about hits
    INST_GROUP_ACTIVE = 0x100,  // its group is near a rider
    INST_FIRST_FENCE = 0x200,   // the wave of a hit fence doesn't go past it
    INST_LAST_FENCE = 0x400,
    INST_STOPPED = 0x800,       // its emitters give nothing, and its spline path ends
    INST_SPLIT_CHAIN = 0x2000,  // its model gets MODEL_SPLIT_CHAIN
    INST_START_SHIFT = 16,      // moves the high half to the low one
    INST_START_FLAGS = 0xFFFF0000, // the high half
};

// An object of the course.
struct tInstanceRecord {
    /* 0x00 */ t4Matrix m_fmTransform;
    /* 0x40 */ t4Matrix LightMats[2]; // descriptive name: the light at its place, as the two matrices of tLightMats
    // An ID or offset in the file, a pointer once the course is resolved.
    union {
        /* 0xC0 */ int m_iModel;
        /* 0xC0 */ ps2::ptr32<tModelRecord> m_Model;
    };
    // Descriptive names: the fences on either side, for a fence. Indices or -1 until the course is resolved, then 0 for none.
    union {
        /* 0xC4 */ int PrevInstanceIndex;
        /* 0xC4 */ ps2::ptr32<tInstanceRecord> PrevInstance;
    };
    union {
        /* 0xC8 */ int NextInstanceIndex;
        /* 0xC8 */ ps2::ptr32<tInstanceRecord> NextInstance;
    };
    /* 0xCC */ t3Vector m_fvMin; // the bounding box
    /* 0xD8 */ t3Vector m_fvMax;
    /* 0xE4 */ ps2::ptr32<cControllerNode> m_pActiveNode; // the node driving the instance
    /* 0xE8 */ int m_iFlags;
    /* 0xEC */ ps2::ptr32<tInstanceScripts> Scripts; // descriptive name: what the course's script file says about it
    union {
        /* 0xF0 */ int m_iMaterialBlock; // the block's number until the course is resolved
        /* 0xF0 */ ps2::ptr32<tMaterialBlockRecord> m_MaterialBlock;
    };
    /* 0xF4 */ ps2::ptr32<tInstanceAudio> Audio; // descriptive name: the sound code's record (sound/icepick/worldsound.h)

    // Descriptive name: where the transform puts the origin.
    t4Vector getPosition() const
    {
        t4Vector position = m_fmTransform.Rows[3];
        return position;
    }
};

} // namespace ssx::online::tricky::game

#endif /* OBJECT_INSTANCERECORD_H */
