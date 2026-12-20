// Copied from SSX 3 (the decomp's src/util/objectinterface.h).
#ifndef UTIL_OBJECTINTERFACE_H
#define UTIL_OBJECTINTERFACE_H

#include "common.h"

namespace ssx::online::ssx3::game {

class cBXNash;
class cWorld;
struct tCollideInfo;
struct tIntersectInfo;
struct tInstanceRecord;
struct t4Vector;
struct t4Matrix;
struct tInstanceRecord;
struct tMakeDeadData;

// Kills an instance (not decompiled yet).
void makeDead(tInstanceRecord* instance, const tMakeDeadData* data);

// Static accessors that game objects use to reach the game's managers.
class cObjectInterface {
public:
    static cBXNash* getNash();
    static cWorld* getWorld();
    static void makeDead(tInstanceRecord* instance, const tMakeDeadData* data);
    static int getAITick();
    static int getAIIndex(cRider* being);
    static int getNumBeings();
    static cRider* getBeing(int index);
    static const t4Vector& getPosition(int index);
    static void runInitScript(tInstanceRecord* instance);
    static void runFrameUpdateScript(tInstanceRecord* instance);
    static void addToFocusBox(tInstanceRecord* instance);
    static float getUpdateTime();
    static float getUpdateHz();
    static bool runExpireScript(tInstanceRecord* instance);
    static bool runOnLoseFocusScript(tInstanceRecord* instance);
    static void runCollideScript(const tCollideInfo* collide, const tIntersectInfo* intersect, cRider* being);
};

} // namespace ssx::online::ssx3::game

#endif /* UTIL_OBJECTINTERFACE_H */
