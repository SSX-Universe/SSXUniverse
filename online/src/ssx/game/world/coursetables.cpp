// Copied from SSX (2000)'s decomp (world/coursetables.cpp): changed only to run in SSX Online (// ONLINE:); the last of its functions.
#include "common.h"
#include "math/eamath.h"
#include "world/coursedata.h"

namespace ssx::online::ssx1::game {

// Six functions that stand between the two halves of SSX Tricky's _Unknown/tu_00256188 in this game. They work on one
// terrain group (world/coursedata.h's tPS2TGroup): the node of its grid that holds a point,
// four identical accessors of its references, and the function that finds the tables behind the group's header, which
// loadCourse calls for every group. Where the file ends is not certain: nothing marks it but the change of class.

// Finds the tables that follow a group's header; nodes is its number of nodes. A table with nothing in it is left null.
void setupCourseTables(tPS2TGroup* group, int nodes)
{
    int offset = sizeof(tGroupHeader);
    group->Nodes = ps2_ptr_cast<tPS2INode*>(group->Header + 1);
    group->Refs = ps2_ptr_cast<tGroupRef*>(ps2_ptr_cast<char*>(group->Nodes) + nodes * offset);
    offset = nodes * 0x30 + group->Header->NumRefs * 4;
    offset = (offset + 0x3F) & ~0xF;
    group->Instances = ps2_ptr_cast<tInstanceRecord*>(ps2_ptr_cast<char*>(group->Header) + offset);
    group->Patches = ps2_ptr_cast<tPatchRecord*>(ps2_ptr_cast<char*>(group->Instances) +
                                                     group->Header->NumInstances * 0x110);
    group->Segments = ps2_ptr_cast<cSplineSegment*>(ps2_ptr_cast<char*>(group->Patches) +
                                                        group->Header->NumPatches * 0x1C0);
    group->Lights = ps2_ptr_cast<int>(ps2_ptr_cast<char*>(group->Patches) + group->Header->NumPatches * 0x1C0) + group->Header->NumSegments * 0x80; // ONLINE: spelled out
    if (group->Header->NumInstances == 0) {
        group->Instances = 0;
    }
    if (group->Header->NumPatches == 0) {
        group->Patches = 0;
    }
    if (group->Header->NumLights == 0) {
        group->Lights = 0;
    }
    if (group->Header->NumSegments == 0) {
        group->Segments = 0;
    }
}

} // namespace ssx::online::ssx1::game
