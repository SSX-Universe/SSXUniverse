// Copied from SSX 3 (the decomp's src/wscript/wscriptman_init.cpp).
#include "common.h"
#include "outside.h"
#include "animation/animsequencer.h"
#include "worldpainter/worldpainterquery.h"

namespace ssx::online::ssx3::game {
// A variadic stub (retail has its debug printing compiled out) that returns its format string.
const char* func_0030C898(const char* format, ...)
{
    return format;
}

// The static initialiser of the unit around wscriptman (DevvyDont body): cfm_sav.h's colours, kAnimIDInvalid,
// worldpainterquery.h's statics and two colours of its own. Its symbol gets this name through
// config/static_inits.txt.
// PORT: written for the port (retail's body is code GCC generates). Called with 1 and priority 0xFFFF, retail's
// body constructs the unit's static objects; called with 0, it destroys them. The port's compiler constructs and
// destroys the same objects with its own static initialisation, and nothing calls the $I/$D stubs, so it is empty.
void func_0030C8D8(int unknown1, int unknown2) {}
static tAnimID kAnimIDInvalid(-1, -1);

// Two colours of the unit's own (unnamed).
tARGB kWScriptDebugColour0(1.0f, 0.2f, 0.2f, 0.7f);
tARGB kWScriptDebugColour1(0.5f, 0.9f, 0.9f, 0.9f);

// Stores its two arguments in the first two words of the object.
void func_0030D238(int* self, int a, int b)
{
    self[0] = a;
    self[1] = b;
}

// Returns its argument.
int func_0030D248(int a)
{
    return a;
}

// Returns its argument.
int func_0030D250(int a)
{
    return a;
}

} // namespace ssx::online::ssx3::game
