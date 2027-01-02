// Copied from SSX (2000)'s decomp (object/scriptnode.h): changed only to run in SSX Online (// ONLINE:).
#ifndef OBJECT_SCRIPTNODE_H
#define OBJECT_SCRIPTNODE_H

#include "common.h"
#include "bx/bxobjnode.h"
#include "object/courseplay.h"
#include "object/instancerecord.h"
#include "object/scriptrecords.h"
#include "replay/recordheader.h"

namespace ssx::online::ssx1::game {
int getWScriptHeaderId(cCourseData* course, tInstanceRecord* inst, int index);
tScriptData* getWScriptScript(cCourseData* course, int script);

// ONLINE: whether it is something for the rider: points, a multiplier, a boost or time.
bool isGift(int command);

// Descriptive name: starts an instance's collision script, or tells the node that drives it of the hit.
void onInstanceCollide(tInstanceRecord* inst, cBoarder* rider, const tCollideInfo* start, const tIntersectInfo* end);
// What a script node writes to the replay. Size 0xB0.
class cScriptNodeState : public cReplayRecordHeader {
public:

    /* 0x08 */ int CommandIndex; // the command that is next
    /* 0x0C */ int CommandOffset; // where it is in the script's commands
    /* 0x10 */ float Delay; // the seconds left of a wait
    /* 0x20 */ tCollideInfo Start; // the hit that started the script, if HasStart
    /* 0x60 */ tIntersectInfo End; // what was hit, if HasEnd
    /* 0xA0 */ int HasStart;
    /* 0xA4 */ int HasEnd;
};

// A node that runs a script.
class cScriptNode : public cBxSortObjNode, public cScriptNodeState {
public:
    cScriptNode(const int bucket, const int script, void* instance, cBoarder* rider, const tCollideInfo* start,
                const tIntersectInfo* end);
    virtual ~cScriptNode();
    virtual void update();
    // Descriptive name: keeps the rider and copies of the hit that started the script.
    void setRider(cBoarder* rider, const tCollideInfo* start, const tIntersectInfo* end);
    // Descriptive name: counts the delay down, then runs commands until one has to wait or the script ends.
    void runCommands();
    // Descriptive name: runs the current command; 1 to go on, 0 to wait, -1 to end the script.
    int runCommand();
    // Descriptive name: makes the node a command asks for, in place of the one that drives the instance.
    void makeNode(tScriptArgCommand* command);
    // Descriptive name: makes the emitter or the spline path a command asks for.
    void makeEffect(tScriptArgCommand* command);
    // Descriptive name: the rider who set the script off.
    cBoarder* getRider() { return Rider; }
    // Descriptive name: starts a script on an instance, without a rider.
    static void startScript(int script, void* instance) { run(kBucket_Objects, script, instance, 0, 0, 0); }
    // ONLINE: makes a node and runs it as far as it goes at once, which the game does in the constructors: it may be gone then.
    static void run(const int bucket, const int script, void* instance, cBoarder* rider, const tCollideInfo* start, const tIntersectInfo* end);

    /* 0xE0 */ tScriptData* Script;
    /* 0xE4 */ tInstanceRecord* Instance; // the instance the script runs on, 0 for none
    /* 0xE8 */ cBoarder* Rider;
};

} // namespace ssx::online::ssx1::game

#endif /* OBJECT_SCRIPTNODE_H */
