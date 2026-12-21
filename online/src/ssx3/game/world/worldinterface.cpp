// Copied from SSX 3 (the decomp's src/world/worldinterface.cpp).
#include "common.h"
#include "main/occlude.h"
#include "render/dmautil.h"
#include "world/worldinterface.h"
#include "visualfx/lensfx.h"
#include "visualfx/worldlightman.h"
#include "outside.h"
#include "ai/rider.h"
#include "worldpainter/worldpainterquery.h"

namespace ssx::online::ssx3::game {

// Returns the game object (SSXApp->Game).
cGame* getGame()
{
    return SSXApp->Game;
}

// Returns the game's occlusion manager.
cOcclusionMan* getOcclusionMan()
{
    return SSXApp->Game->OcclusionMan;
}

float cWorldInterface::getHaloRadius(int type)
// ONLINE: the body of cLensFxMan::getHaloRadius (visualfx/lensfx.cpp).
{
    switch (type) {
    case 0x10:
        return 180.0f;
    case 0x20:
        return 100.0f;
    case 0x40:
        return 350.0f;
    }
    return 0.0f;
}

// A variadic stub (retail has its debug printing compiled out) that returns its format string.
const char* func_003AD250(const char* format, ...)
{
    return format;
}

// VU1 microprogram entry points (VU memory addresses).
extern char D_2400[];
extern char D_2270[];
extern char D_22C8[];

// Defined after cfm_sav.h colours and worldpainterquery.h statics, as in retail (DevvyDont: world/wscriptcache).
tMscalPacket gChunkResolveTagA(D_2400);
tMscalPacket gChunkResolveTagB(D_2270);
tMscalPacket gChunkResolveTagC(D_22C8);

// The static initialiser, which GCC builds from the colours, the world painter statics and the packets above.
// Its symbol gets this name through config/static_inits.txt (scripts/rename_static_init.py); its stub
// func_003ADDA0 is another _Unknown file.
// PORT: written for the port (retail's body is code GCC generates). Called with 1 and priority 0xFFFF, retail's
// body constructs the unit's static objects; called with 0, it destroys them. The port's compiler constructs and
// destroys the same objects with its own static initialisation, and nothing calls the $I/$D stubs, so it is empty.
void func_003AD290(int unknown1, int unknown2) {}

} // namespace ssx::online::ssx3::game
