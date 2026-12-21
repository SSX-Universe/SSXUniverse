// Copied from SSX 3 (the decomp's src/util/objectinterface.h).
#ifndef UTIL_OBJECTINTERFACE_H
#define UTIL_OBJECTINTERFACE_H

#include "common.h"

namespace ssx::online::ssx3::game {

class cBXNash;
class cWorld;
class cInstanceMan;
class cFlagManager;
class cBeing;
struct tResourceID;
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
    // The avalanche spline's transform for the instance (PSP name; it asks cAvalanche).
    static void getAvaSplineTransform(tInstanceRecord* instance, t4Matrix& matrix);
    static void makeDead(tInstanceRecord* instance, const tMakeDeadData* data);
    static int getAITick();
    static int getPeakNumber();
    static int getAIIndex(cBeing* being);
    static int getNumBeings();
    static cBeing* getBeing(int index);
    static const t4Vector& getPosition(int index);
    static void runInitScript(tInstanceRecord* instance);
    static void runScript(const tResourceID& scriptId, tInstanceRecord* instance);
    static void runFrameUpdateScript(tInstanceRecord* instance);
    static void addToFocusBox(tInstanceRecord* instance);
    static float getUpdateTime();
    static float getUpdateHz();
    static cInstanceMan* getInstanceMan();
    static cFlagManager* getFlagManager();
    static int getNumCameras();
    static int getCurrentCameraNum();
    static bool runExpireScript(tInstanceRecord* instance);
    static bool runOnLoseFocusScript(tInstanceRecord* instance);
    static void runCollideScript(const tCollideInfo* collide, const tIntersectInfo* intersect, cBeing* being);
    static const t4Vector& getCameraPosition(int view);
    static bool isSphereOccluded(const t4Vector& sphere);
    // Draws a halo sprite at a point unless it is out of view (PSP name). The colour is x red, y green, z blue,
    // w alpha; type picks the effect texture; rotation is in degrees.
    static void renderSimpleLightHalo(const t4Vector& position, const t4Vector& colour, int type, float size,
                                      float rotation);
};

} // namespace ssx::online::ssx3::game

#endif /* UTIL_OBJECTINTERFACE_H */
