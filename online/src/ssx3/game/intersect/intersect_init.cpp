// Copied from SSX 3 (the decomp's src/intersect/intersect_init.cpp).
#include "common.h"
#include "intersect/nash.h"
#include "intersect/nashcallbacks.h"
#include "intersect/nashquery.h"
#include "outside.h"
#include "vector.h"

namespace ssx::online::ssx3::game {
// A printf-style function compiled down to returning its format, like func_002FA600 (no callers; unnamed, see
// docs/unnamed_symbols.md).
const char* func_003388E0(const char* format, ...)
{
    return format;
}

// The out-of-line copies of the nash query templates for the world's callbacks.

template class nash::privy::QueryHelper<OverlapInstancesCallback, OverlapInstancesCallback, tBoundBox>;

// The out-of-line copies of the nash query templates for the world's callbacks.

template class nash::privy::QueryHelper<OverlapTypedCallback, OverlapTypedCallback, tBoundBox>;

// The out-of-line copies of the nash query templates for the world's callbacks.

template class nash::privy::QueryHelper<OverlapPatchesAndInstancesCallback, OverlapPatchesAndInstancesCallback, tBoundBox>;

// The out-of-line copies of the nash query templates for the world's callbacks.

template class nash::privy::QueryHelper<OverlapEverythingCallback, OverlapEverythingCallback, tBoundBox>;

// The out-of-line copies of the nash query templates for the world's callbacks.

template class nash::privy::QueryHelper<TerrainCallback, TerrainCallback, tBoundBox>;

// The out-of-line copies of the nash query templates for the world's callbacks.

template class nash::privy::QueryHelper<TerrainCallback, TerrainCallback, VerticalLineProximityTest>;

// The out-of-line copies of the nash query templates for the world's callbacks.

template class nash::privy::QueryHelper<StaticObjectCallback, StaticObjectCallback, tBoundBox>;

template class nash::privy::QueryHelper<SplineCallback, SplineCallback, tBoundBox>;

// The eight corners of the unit cube, x-major (PSP name), the default sphere tree axes (intersect/tree). Defined
// after cfm_sav.h colours, as in retail (DevvyDont: intersect/worldsphtree).
extern const t4Vector gSphTreeAlignAxis[8];
const t4Vector gSphTreeAlignAxis[8] = {
    t4Vector(-1.0f, -1.0f, -1.0f, 0.0f), t4Vector(-1.0f, -1.0f, 1.0f, 0.0f), t4Vector(-1.0f, 1.0f, -1.0f, 0.0f),
    t4Vector(-1.0f, 1.0f, 1.0f, 0.0f),   t4Vector(1.0f, -1.0f, -1.0f, 0.0f), t4Vector(1.0f, -1.0f, 1.0f, 0.0f),
    t4Vector(1.0f, 1.0f, -1.0f, 0.0f),   t4Vector(1.0f, 1.0f, 1.0f, 0.0f),
};

// The static initialiser, which GCC builds from the colours and the table above. Its symbol gets this name
// through config/static_inits.txt (scripts/rename_static_init.py); its stub func_00341368 is another _Unknown file.
// PORT: written for the port (retail's body is code GCC generates). Called with 1 and priority 0xFFFF, retail's
// body constructs the unit's static objects; called with 0, it destroys them. The port's compiler constructs and
// destroys the same objects with its own static initialisation, and nothing calls the $I/$D stubs, so it is empty.
void func_003400D8(int unknown1, int unknown2) {}

} // namespace ssx::online::ssx3::game
