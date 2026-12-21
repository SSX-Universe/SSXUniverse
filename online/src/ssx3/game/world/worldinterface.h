// Copied from SSX 3 (the decomp's src/world/worldinterface.h).
#ifndef WORLD_WORLDINTERFACE_H
#define WORLD_WORLDINTERFACE_H

namespace ssx::online::ssx3::game {

// Static accessors the world code uses to reach the rest of the game. Only the members used by decompiled
// code are declared.
class cWorldInterface {
public:
    static float getHaloRadius(int type);
    // Flushes the light manager's overlap cache and each rider's active lights (PSP name; see docs/unnamed_symbols.md).
    static void flushWorldLightCache();
};

} // namespace ssx::online::ssx3::game

#endif /* WORLD_WORLDINTERFACE_H */
