// Copied from SSX 3 (the decomp's src/wscript/wscriptman.cpp).
#include "common.h"
#include "luno/lunofunc.h"
#include "luno/lunovm.h"
#include "outside.h"
#include "bx/hashname.h"
#include "wscript/wscriptman.h"
#include "ai/trickname.h"
#include "wscript/wscriptprocess.h"
#include "wscript/wscripttask.h"
#include "wscript/wscriptmission.h"
#include "world/world.h"
#include "world/wscriptcache.h"
#include "world/worldcache.h"
#include "luno/lunotable.h"
#include "object/instancenode.h"
#include "ai/rider.h"
#include "intersect/intersectinfo.h"
#include "ai/being.h"
#include "visualfx/avalanche.h"

namespace ssx::online::ssx3::game {

// The base and member constructors run first (MissionHeightInstId -1, the menu queue, the three process lists and
// the collect pool); then the one manager is noted, the section tables cleared and init run.
cWScriptMan::cWScriptMan()
{
    TheWScriptMan = this;
    World = cWorld::getTheWorld();
    MEM_fill(GlobalTables, 0, sizeof(GlobalTables));
    init();
}

cWScriptMan::~cWScriptMan()
{
    purgeGlobalTables();
    TheWScriptMan = 0;
}

void cWScriptMan::init()
{
    Inst = 0;
    Being = 0;
    CollideInfo = 0;
    IntersectInfo = 0;
    CurrentProcess = 0;
    CurrentTask = 0;
    TrickDef = 0;
    LocalMissionCmd = 0;
    MissionPointsEnable = false;
    MissionPoints = 0;
    MissionCountEnable = false;
    MissionCount = 0;
    MissionCountMax = 0;
    MissionTicksEnable = false;
    MissionTicks = 0;
    MissionHeightEnable = false;
    MissionHeightBeing = 0;
    MissionTrickEnable = false;
    LocalMissionId = 0xFFFFFFFF;
    LocalMissionCmdId = 0xFFFFFFFF;
    MissionPointsGoal = -1;
    MissionTicksDir = -1;
    MissionHeightInstId.m_ID = 0xFFFFFFFF;
    MEM_fill(&MissionTrick, 0, sizeof(MissionTrick));
    MissionMenuQueue.init();
    Events.NumEvents = 0;
    MEM_fill(Events.Events, 0, sizeof(Events.Events));
    rebuildGlobalTables();
}

void cWScriptMan::purgeGlobalTables()
{
    for (int i = 0; i < 50; i++)
    {
        if (GlobalTables[i])
        {
            delete GlobalTables[i];
            GlobalTables[i] = 0;
        }
    }
}

// Makes the global tables again for every section whose scripts are loaded.
void cWScriptMan::rebuildGlobalTables()
{
    purgeGlobalTables();
    int numSections = World->getNumSections();
    for (int i = 0; i < numSections; i++) {
        if (World->getWScriptCache()->hasScriptData(i)) {
            allocateGlobalTable(i);
        }
    }
}

void cWScriptMan::loadSection(unsigned int sectionId)
{
    allocateGlobalTable(sectionId);
}

void cWScriptMan::allocateGlobalTable(unsigned int sectionId)
{
    if (GlobalTables[sectionId]) {
        delete GlobalTables[sectionId];
    }
    GlobalTables[sectionId] = new luno::cLunoTable(0x40);
}

void cWScriptMan::activeSection(unsigned int sectionId)
{
    int numScripts = World->getNumProcessScripts(sectionId);
    const tWScriptProcessData* scripts = World->getProcessScripts(sectionId);

    for (int i = 0; i < numScripts; i++)
    {
        addProcess(sectionId, &scripts[i], false);
    }
}

// Adds every section's missions in a mode-4 race with one player, then loads the location's playbacks.
void cWScriptMan::setupMissions()
{
    SSXApp->getGame()->getPlaybackMan()->purgeLocation();
    cBENewRaceInterface* race = static_cast<cBENewRaceInterface*>(cBE::getBE()->getInterface(kInt_Newrace));
    const bool career = race->getGamePath() == kGAMEPATH_WORLDCIRCUIT; // ONLINE: the Big Challenges are Conquer the Mountain's; a freeride here has none
    if (career && race->getGameMode() == kGAMEMODE_FREERIDE && SSXApp->getGame()->getAI()->getNumPlayers() == 1) {
        int numSections = World->getNumSections();
        for (int section = 0; section < numSections; section++) {
            int numMissions = World->getNumMissionScripts(section);
            const tWScriptMissionData* missions = World->getMissionScripts(section);
            for (int i = 0; i < numMissions; i++) {
                addProcess(section, &missions[i], (section << 16) + section, false);
            }
        }
        SSXApp->getGame()->getPlaybackMan()->initLocation(race->getLocation()->fileName);
    }
    updateWorld();
}

// Runs the world-update script of every mission but the local one, each on a temporary table.
void cWScriptMan::updateWorld()
{
    int numSections = World->getNumSections();
    for (int section = 0; section < numSections; section++) {
        int numMissions = World->getNumMissionScripts(section);
        const tWScriptMissionData* missions = World->getMissionScripts(section);
        for (int i = 0; i < numMissions; i++) {
            if (missions[i].ProcessId != LocalMissionId) {
                luno::cLunoTable* table = new luno::cLunoTable(8);
                const char* code = getScriptCode(missions[i].MissionScriptId[3]);
                if (code) {
                    luno::cLunoFunc func(code, 0);
                    luno::cLunoVar result;
                    luno::cLunoVM vm;
                    vm.run(func, *table, result);
                }
                delete table;
            }
        }
    }
    Inst = 0;
    CollideInfo = 0;
    IntersectInfo = 0;
    CurrentProcess = 0;
    CurrentTask = 0;
}

void cWScriptMan::purgeMissions()
{
    ActiveList.deleteAll();
    AddList.deleteAll();
    IdleList.deleteAll();
}

void cWScriptMan::purgeSection(unsigned int sectionId)
{
    IdleList.unloadSection(sectionId);
    ActiveList.unloadSection(sectionId);
    AddList.unloadSection(sectionId);

    if (GlobalTables[sectionId])
    {
        delete GlobalTables[sectionId];
        GlobalTables[sectionId] = 0;
    }
}

void cWScriptMan::unloadSection(unsigned int sectionId)
{
    purgeSection(sectionId);
    World->getWScriptCache()->unload(sectionId);
}

// Drops every process, then reactivates the sections whose scripts are loaded and purges the others.
void cWScriptMan::initMissions()
{
    ActiveList.deleteAll();
    AddList.deleteAll();
    IdleList.deleteAll();
    init();
    int numSections = World->getNumSections();
    for (int section = 0; section < numSections; section++) {
        if (World->getWScriptCache()->hasScriptData(section)) {
            activeSection(section);
        } else {
            purgeSection(section);
        }
    }
}

// Carries out the pending local-mission command.
void cWScriptMan::processLocalMissionCmd()
{
    switch (LocalMissionCmd) {
    case 1:
        updateWorld();
        doMissionCmd(LocalMissionCmdId, 1, 0);
        cAudioInterface::bxAudio()->BigChallengeBegin(LocalMissionId);
        SSXApp->getGame()->getReplay()->startRace();
        break;
    case 2:
        doMissionCmd(LocalMissionCmdId, 3, 0);
        break;
    case 3:
        doMissionCmd(LocalMissionCmdId, 0x12, 0);
        updateWorld();
        cAudioInterface::bxAudio()->BigChallengeFailed(true);
        break;
    case 4:
        doMissionCmd(LocalMissionCmdId, 5, 0);
        updateWorld();
        cAudioInterface::bxAudio()->BigChallengeFailed(true);
        break;
    case 5:
        SSXApp->getGame()->getPlaybackMan()->startPreview();
        doMissionCmd(LocalMissionCmdId, 1, 1);
        updateWorld();
        break;
    case 6:
        doMissionCmd(LocalMissionCmdId, 0x12, 0);
        updateWorld();
        break;
    }
    LocalMissionCmd = 0;
    LocalMissionCmdId = 0xFFFFFFFF;
}

// Runs the pending mission command, starts the added processes, then hands the events to the active
// processes and updates them.
void cWScriptMan::update()
{
    processLocalMissionCmd();
    MissionPointsEnable = false;
    MissionCountEnable = false;
    MissionTicksEnable = false;
    MissionHeightEnable = false;
    MissionTrickEnable = false;

    cWScriptProcess* process;
    while ((process = AddList.removeHead()) != 0) {
        IdleList.addProcess(process);
        startProcess(process);
    }

    tWScriptEventList events = Events;
    Events.NumEvents = 0;
    for (int i = 0; i < events.NumEvents; i++) {
        tWScriptEvent& event = events.Events[i];
        if (static_cast<unsigned short>(event.EventId) == 0) {
            Inst = World->getInstanceResource(event.InstId);
        }
        cWScriptProcess* next = ActiveList.getHead();
        while (next) {
            cWScriptProcess* current = next;
            next = current->getNext();
            CurrentProcess = current;
            if (event.EventId & 0x20000) {
                current->dispatchProcessEvent(event);
            }
            if (event.EventId & 0x10000) {
                current->dispatchTaskEvent(event);
            }
        }
        Inst = 0;
        CurrentProcess = 0;
    }

    cWScriptProcess* next = ActiveList.getHead();
    while (next) {
        cWScriptProcess* current = next;
        next = current->getNext();
        CurrentProcess = current;
        current->update();
    }
    CurrentProcess = 0;
}

cWScriptProcess* cWScriptMan::addProcess(unsigned int sectionId, const tWScriptProcessData* data, bool start)
{
    cWScriptProcess* process = new cWScriptProcess(this, sectionId, data);
    if (start) {
        AddList.addProcess(process);
    } else {
        IdleList.addProcess(process);
    }
    return process;
}

cWScriptMission* cWScriptMan::addProcess(unsigned int sectionId, const tWScriptMissionData* data, int sortKey,
                                         bool start)
{
    cWScriptMission* mission =
        new cWScriptMission(this, sectionId, data, sortKey);
    if (start) {
        AddList.addProcess(mission);
    } else {
        IdleList.addProcess(mission);
    }
    return mission;
}

// Deletes the process with this ID.
void cWScriptMan::remProcess(unsigned int processId)
{
    cWScriptProcess* process;
    if ((process = ActiveList.findProcess(processId)) != 0) {
        ActiveList.removeProcess(process);
        delete process;
    } else if ((process = AddList.findProcess(processId)) != 0) {
        AddList.removeProcess(process);
        delete process;
    } else if ((process = IdleList.findProcess(processId)) != 0) {
        IdleList.removeProcess(process);
        delete process;
    }
}

// Unlinks the process from whichever list holds it.
void cWScriptMan::removeProcess(cWScriptProcess* process)
{
    if (!ActiveList.removeProcess(process)) {
        if (!IdleList.removeProcess(process)) {
            AddList.removeProcess(process);
        }
    }
}

void cWScriptMan::startProcess(cWScriptProcess* process)
{
    cWScriptProcess* previous = CurrentProcess;
    CurrentProcess = process;
    process->processStart();
    CurrentProcess = previous;
}

void cWScriptMan::stopProcess(cWScriptProcess* process)
{
    cWScriptProcess* previous = CurrentProcess;
    CurrentProcess = process;
    process->processEnd();
    CurrentProcess = previous;
}

void cWScriptMan::eventCollide(tResourceID instId)
{
    tWScriptEvent event;
    event.EventId = 0x70000; // the collision event
    event.InstId = instId;
    Events.add(event);
}

void cWScriptMan::eventJump()
{
    tWScriptEvent event;
    event.EventId = 0x70001;
    Events.add(event);
}

void cWScriptMan::eventLand()
{
    tWScriptEvent event;
    event.EventId = 0x70002;
    Events.add(event);
}

void cWScriptMan::eventTrick(const tTrickNameDef* trick)
{
    tWScriptEvent event;
    event.EventId = 0x70003;
    event.Trick = *trick;
    Events.add(event);
}

void cWScriptMan::eventWipeout()
{
    tWScriptEvent event;
    event.EventId = 0x70004;
    Events.add(event);
}

void cWScriptMan::eventReset()
{
    tWScriptEvent event;
    event.EventId = 0x70005;
    Events.add(event);
}

void cWScriptMan::processStart(cWScriptProcess* process)
{
    IdleList.removeProcess(process);
    ActiveList.addProcess(process);
}

void cWScriptMan::processEnd(cWScriptProcess* process)
{
    if (ActiveList.findProcess(process)) {
        ActiveList.removeProcess(process);
        IdleList.addProcess(process);
    }
}

void cWScriptMan::processPass(cWScriptProcess* process)
{
    if (ActiveList.findProcess(process)) {
        ActiveList.removeProcess(process);
        IdleList.addProcess(process);
    }
    LocalMissionId = 0xFFFFFFFF;
}

const char* cWScriptMan::getScriptCode(tResourceID scriptId) const
{
    if (scriptId.m_ID != tResourceID::Invalid().m_ID)
    {
        return World->getWScriptScript(scriptId);
    }
    return 0;
}

float cWScriptMan::getHeightCurr()
{
    if (MissionHeightEnable) {
        tInstanceRecord* instance = World->getInstanceResource(MissionHeightInstId);
        cRider* rider = SSXApp->getGame()->getAI()->getRider(MissionHeightBeing);
        float riderHeight = rider->getPosition().z;
        t4Vector instancePosition = instance->m_fmTransform.getOffset();
        float height = riderHeight - instancePosition.z;
        if (height >= 0.0f) {
            return height;
        }
    }
    return 0.0f;
}

// 91.58%: one register (v1 for v0) and one store order differ. See docs/problematic_functions.md.
// Runs the script on its section's global table.
void cWScriptMan::runScript(const tResourceID& scriptId)
{
    luno::cLunoFunc func(World->getWScriptScript(scriptId), 0);
    luno::cLunoVar result;
    const luno::cLunoTable* table = GlobalTables[scriptId.m_Section];
    luno::cLunoVM vm;
    vm.run(func, *table, result);
}

// runScript with the given instance as the current one.
void cWScriptMan::runScriptAs(const tResourceID& scriptId, tInstanceRecord* instance)
{
    tInstanceRecord* previous = Inst;
    Inst = instance;
    luno::cLunoFunc func(World->getWScriptScript(scriptId), 0);
    luno::cLunoVar result;
    const luno::cLunoTable* table = GlobalTables[scriptId.m_Section];
    luno::cLunoVM vm;
    vm.run(func, *table, result);
    Inst = previous;
}

// Whether the section's global script table holds a function at this index.
bool cWScriptMan::isFunc(unsigned int sectionId, unsigned int funcId) const
{
    if (GlobalTables[sectionId]) {
        luno::cLunoVar index(funcId);
        return GlobalTables[sectionId]->get(index).isFunc();
    }
    return false;
}

// Runs the function at this index of the section's global script table.
void cWScriptMan::runFunc(unsigned int sectionId, unsigned int funcId)
{
    luno::cLunoVar index(funcId);
    luno::cLunoFunc func = GlobalTables[sectionId]->get(index).asFunc();
    luno::cLunoVar result;
    luno::cLunoVM vm;
    vm.run(func, *GlobalTables[sectionId], result);
}

// Runs the global scripts of every fully loaded section, with no being.
void cWScriptMan::runGlobalScripts()
{
    cAvalanche::reset();
    for (int i = 0; i < 1; i++) {
        CollectPools[i].init();
    }
    int being = Being;
    Being = -1;
    Inst = 0;
    CollideInfo = 0;
    IntersectInfo = 0;
    CurrentProcess = 0;
    CurrentTask = 0;
    int numSections = World->getNumSections();
    for (int section = 0; section < numSections; section++) {
        if (World->getWScriptCache()->isResolved(section)) {
            const tWScriptGlobalData* scripts = World->getGlobalScripts(section);
            if (scripts) {
                int numScripts = World->getNumGlobalScripts(section);
                for (int i = 0; i < numScripts; i++, scripts++) {
                    runScript(scripts->ScriptId);
                }
            }
        }
    }
    Being = being;
    CollideInfo = 0;
    IntersectInfo = 0;
    CurrentProcess = 0;
    CurrentTask = 0;
    Inst = 0;
}

// ONLINE: whether a script calls one of these of the game's functions, by their places in gLunoCFuncHooks. Its code is looked through.
static bool calls(const char* script, unsigned int one, unsigned int other)
{
    constexpr unsigned int kCall = 33; // cLunoVM::execute's
    const luno::tChunkHeader* chunk = reinterpret_cast<const luno::tChunkHeader*>(script);
    const unsigned int* code = reinterpret_cast<const unsigned int*>(chunk + 1);
    const int count = (chunk->FunctionOffset - static_cast<int>(sizeof(luno::tChunkHeader))) / 4;
    for (int pc = 0; pc < count; pc++) {
        const unsigned int op = code[pc] & 0xFF;
        const unsigned int called = (code[pc] >> 16) & 0xFF;
        if (op == kCall && (called == one || called == other)) {
            return true;
        }
        // Those that a value follows.
        if ((op >= 20 && op <= 23) || op == 29 || (op >= 36 && op <= 39)) {
            pc++;
        }
    }
    return false;
}

// Whether it brings in another part of the mountain.
static bool bringsInSections(const char* script)
{
    constexpr unsigned int kSection = 68;
    return calls(script, kSection, kSection);
}

// Things to take, such as multipliers, boosts and snowflakes: their script gives the rider something and takes them away. Another
// machine's riders have theirs there, and here one goes only once all of this machine's players had it.
cWScriptMan::tTaken cWScriptMan::howTaken(const tInstanceRecord* instance, cBeing* being) const
{
    constexpr unsigned int kMakeDebounce = 1, kMakeDead = 2, kAIEvent = 27, kCollect = 39;
    if (!SSXApp->OwnCollectables || SSXApp->OnlyGives) {
        return kTaken_Whole;
    }
    const tResourceID id = World->getWScriptHeaderId(instance, 2);
    const char* script = id != tResourceID::Invalid() ? World->getWScriptScript(id) : 0;
    if (!script || !calls(script, kAIEvent, kCollect) || !calls(script, kMakeDebounce, kMakeDead)) {
        return kTaken_Whole;
    }
    const int index = being->getAIIndex();
    if (!static_cast<cRider*>(being)->IsOurs || Taken.contains({instance->m_RID.m_ID, index})) {
        return kTaken_Nothing;
    }
    if (!being->isHuman()) {
        return kTaken_OnlyGives;
    }
    cAI* ai = SSXApp->getGame()->getAI();
    for (int i = 0; i < ai->getNumRiders(); i++) {
        cRider* other = ai->getRider(i);
        if (i != index && other->IsOurs && other->isHuman() && !Taken.contains({instance->m_RID.m_ID, i})) {
            return kTaken_OnlyGives;
        }
    }
    return kTaken_Whole;
}

// Runs the collision script of the instance a being hit, unless it is a rider who didn't finish.
void cWScriptMan::doOnCollideScript(const tCollideInfo* collide, const tIntersectInfo* intersect, cBeing* being)
{
    // ONLINE: the mountain is loaded around this machine's player. The places that do it hide themselves and show the next
    // one, so computer riders ahead of the player would use them up, and another machine's player would have this one's
    // mountain change under them: the game has nobody else on a whole peak.
    if (!being->isHuman() || (static_cast<cRider*>(being)->Elsewhere && !static_cast<cRider*>(being)->Leads)) {
        const tResourceID id = World->getWScriptHeaderId(intersect->Inst, 2);
        if (id != tResourceID::Invalid() && bringsInSections(World->getWScriptScript(id))) {
            return;
        }
    }
    // ONLINE: each has their own things to take
    const tTaken taken = howTaken(intersect->Inst, being);
    const unsigned int takenId = intersect->Inst->m_RID.m_ID;
    if (taken == kTaken_Nothing) {
        return;
    }
    if (SSXApp->OwnCollectables && taken == kTaken_Whole) {
        std::erase_if(Taken, [&](const std::pair<unsigned int, int>& t) { return t.first == takenId; });
    }
    int previous = Being;
    Being = being->getAIIndex();
    Inst = intersect->Inst;
    CollideInfo = collide;
    IntersectInfo = intersect;
    if (being->isHuman()) {
        if (SSXApp->getGame()->getCurrentState() != 4 && static_cast<cRider*>(being)->getDidNotFinish()) {
            Being = previous;
            CollideInfo = 0;
            IntersectInfo = 0;
            Inst = 0;
            return;
        }
        eventCollide(Inst->m_RID);
    }
    {
        tResourceID scriptId = World->getWScriptHeaderId(Inst, 2);
        if (taken == kTaken_OnlyGives) { // ONLINE
            Taken.insert({takenId, Being});
            SSXApp->OnlyGives = true;
        }
        if (scriptId != tResourceID::Invalid()) {
            if (!CurrentProcess && !CurrentTask) {
                runScript(scriptId);
            } else {
                luno::cLunoFunc func(World->getWScriptScript(scriptId), 0);
                luno::cLunoVar result;
                luno::cLunoVM vm;
                luno::cLunoTable* table =
                    CurrentTask ? CurrentTask->Process->getLocalTable() : CurrentProcess->getLocalTable();
                if (table) {
                    vm.run(func, *table, result);
                } else {
                    table = new luno::cLunoTable(8);
                    vm.run(func, *table, result);
                    delete table;
                }
            }
        }
        SSXApp->OnlyGives = false; // ONLINE
        if (Inst->m_pActiveNode && taken == kTaken_Whole) {
            Inst->m_pActiveNode->setDebounce(0.5f);
        }
    }
    Being = previous;
    CollideInfo = 0;
    IntersectInfo = 0;
    Inst = 0;
}

bool cWScriptMan::hasOnFocusScript(tInstanceRecord* instance) const
{
    return World->getWScriptHeaderId(instance, 1) != tResourceID::Invalid();
}

void cWScriptMan::doOnFocusScript(tInstanceRecord* instance)
{
    Inst = instance;
    tResourceID scriptId = World->getWScriptHeaderId(instance, 1);
    if (scriptId != tResourceID::Invalid()) {
        runScript(scriptId);
    }
    Inst = 0;
}

bool cWScriptMan::hasOnLoseFocusScript(tInstanceRecord* instance) const
{
    return World->getWScriptHeaderId(instance, 3) != tResourceID::Invalid();
}

// Whether an instance needs focus: it has a node already, or its loaded section gives it a focus script.
bool cWScriptMan::isFocusInstance(tInstanceRecord* instance) const
{
    if (instance->m_pActiveNode) {
        return true;
    }
    if (World->getWScriptCache()->isResolved(instance->m_RID.m_Section)) {
        if (hasOnFocusScript(instance) || hasOnLoseFocusScript(instance)) {
            return true;
        }
    }
    return false;
}

// An instance with a node counts its focus there; otherwise its section's focus script runs.
void cWScriptMan::upFocusScript(tInstanceRecord* instance)
{
    if (instance->m_pActiveNode != 0) {
        if (instance->m_pActiveNode->hasFocusCount()) {
            instance->m_pActiveNode->incFocusCount(instance);
        }
    } else if (World->getWScriptCache()->isResolved(instance->m_RID.m_Section)) {
        if (hasOnFocusScript(instance)) {
            doOnFocusScript(instance);
        }
    }
}

// An instance with a node drops its focus there. A node without a focus count (other than a dead one) runs
// its instance's lose-focus script, or loses the focus itself.
void cWScriptMan::downFocusScript(tInstanceRecord* instance)
{
    if (instance->m_pActiveNode != 0) {
        if (instance->m_pActiveNode->hasFocusCount()) {
            instance->m_pActiveNode->decFocusCount(instance);
        } else if (instance->m_pActiveNode->ObjNodeType != ATYPE_DEAD) {
            // From here on, the node's own instance.
            instance = instance->m_pActiveNode->Instance;
            if (hasOnLoseFocusScript(instance)) {
                doOnLoseFocusScript(instance);
            } else {
                instance->m_pActiveNode->loseFocus();
            }
        }
    } else if (hasOnLoseFocusScript(instance)) {
        doOnLoseFocusScript(instance);
    }
}

void cWScriptMan::doOnLoseFocusScript(tInstanceRecord* instance)
{
    Inst = instance;
    tResourceID scriptId = World->getWScriptHeaderId(instance, 3);
    if (scriptId != tResourceID::Invalid()) {
        runScript(scriptId);
    }
    Inst = 0;
}

bool cWScriptMan::hasOnExpireScript(tInstanceRecord* instance) const
{
    return World->getWScriptHeaderId(instance, 4) != tResourceID::Invalid();
}

void cWScriptMan::doOnExpireScript(tInstanceRecord* instance)
{
    Inst = instance;
    tResourceID scriptId = World->getWScriptHeaderId(instance, 4);
    if (scriptId != tResourceID::Invalid()) {
        runScript(scriptId);
    }
    Inst = 0;
}

// Runs the instance's script of header type 0.
void cWScriptMan::doOnInitScript(tInstanceRecord* instance)
{
    Inst = instance;
    tResourceID scriptId = World->getWScriptHeaderId(instance, 0);
    if (scriptId != tResourceID::Invalid()) {
        runScript(scriptId);
    }
    Inst = 0;
}

bool cWScriptMan::hasOnFrameUpdateScript(tInstanceRecord* instance)
{
    return World->getWScriptHeaderId(instance, 5) != tResourceID::Invalid();
}

void cWScriptMan::doOnFrameUpdateScript(tInstanceRecord* instance)
{
    Inst = instance;
    tResourceID scriptId = World->getWScriptHeaderId(instance, 5);
    if (scriptId != tResourceID::Invalid()) {
        runScript(scriptId);
    }
    Inst = 0;
}

void cWScriptMan::gotoTask(unsigned int taskId)
{
    if (CurrentProcess) {
        CurrentProcess->gotoTask(taskId);
    }
}

void cWScriptMan::advanceToTask(unsigned int taskId)
{
    if (CurrentProcess) {
        CurrentProcess->advanceToTask(taskId);
    }
}

// Starts, stops or ends the process with this ID (the current one for 0xFFFFFFFF).
void cWScriptMan::doProcessCmd(unsigned int processId, int cmd)
{
    cWScriptProcess* process = CurrentProcess;
    switch (cmd) {
    case 1:
        if (processId != 0xFFFFFFFF) {
            process = IdleList.findProcess(processId);
        }
        if (process) {
            startProcess(process);
        }
        break;
    case 0:
        if (processId != 0xFFFFFFFF) {
            process = ActiveList.findProcess(processId);
        }
        if (process) {
            stopProcess(process);
        }
        break;
    case 2:
        if (processId != 0xFFFFFFFF) {
            process = ActiveList.findProcess(processId);
        }
        if (process) {
            process->endTask();
        }
        break;
    case 0x12:
        if (processId != 0xFFFFFFFF) {
            process = ActiveList.findProcess(processId);
        }
        if (process) {
            process->end();
        }
        break;
    }
}

// Runs a mission command. Commands 12 to 16 and 19 are queries that return their answer. Outside a mode-4
// race with one player only commands 15 and 19 work.
int cWScriptMan::doMissionCmd(unsigned int missionId, int cmd, int being)
{
    bool always = false;
    if (cmd == 0xF || cmd == 0x13) {
        always = true;
    }
    cBENewRaceInterface* race = static_cast<cBENewRaceInterface*>(cBE::getBE()->getInterface(kInt_Newrace));
    if (!always) {
        if (race->getGameMode() != kGAMEMODE_FREERIDE || SSXApp->getGame()->getAI()->getNumPlayers() != 1) {
            return 0;
        }
    }

    int previous = Being;
    if (being != -1) {
        Being = being;
    }

    switch (cmd) {
    case 0:
    case 1:
    case 2:
    case 0x12:
        doProcessCmd(missionId, cmd);
        break;
    case 8:
    case 9:
    case 0xB:
        if (!SSXApp->getGame()->getReplay()->isPlayback()) {
            MissionMenuQueue.addEntry(missionId, cmd, Being);
        }
        break;
    }

    int result = 0;
    cWScriptMission* mission = getCurrentMission();
    cBEMissionInterface* missions = static_cast<cBEMissionInterface*>(cBE::getBE()->getInterface(kInt_Mission));
    switch (cmd) {
    case 0:
    case 1:
    case 2:
        break;
    case 3:
        if (missionId != 0xFFFFFFFF) {
            mission = ActiveList.findMission(missionId);
            if (!mission) {
                mission = IdleList.findMission(missionId);
            }
        }
        if (mission) {
            mission->missionRestart();
            cAudioInterface::bxAudio()->BigChallengeBegin(missionId);
        }
        break;
    case 4:
        if (missionId != 0xFFFFFFFF) {
            mission = ActiveList.findMission(missionId);
        }
        if (mission) {
            mission->processComplete();
        }
        break;
    case 5:
        if (missionId != 0xFFFFFFFF) {
            mission = ActiveList.findMission(missionId);
        }
        if (mission) {
            mission->missionFail();
            cAudioInterface::bxAudio()->BigChallengeFailed(false);
        }
        break;
    case 0x11:
        if (missionId != 0xFFFFFFFF) {
            mission = ActiveList.findMission(missionId);
            if (!mission) {
                mission = IdleList.findMission(missionId);
            }
        }
        if (mission) {
            mission->missionUpdateWorld();
        }
        break;
    case 0xD:
        if (missionId == 0xFFFFFFFF) {
            if (mission) {
                missionId = mission->getProcessId();
            }
        }
        if (missionId != 0xFFFFFFFF) {
            result = missions->isMissionLocked(missionId) != 0;
        }
        break;
    case 0xC:
        if (missionId == 0xFFFFFFFF) {
            if (mission) {
                missionId = mission->getProcessId();
            }
        }
        if (missionId != 0xFFFFFFFF) {
            result = missions->isMissionReady(missionId) != 0;
        }
        break;
    case 0x10:
        if (missionId == 0xFFFFFFFF) {
            if (mission) {
                missionId = mission->getProcessId();
            }
        }
        if (missionId != 0xFFFFFFFF && LocalMissionCmd != 1 && !isLocalMissionActive()) {
            if (missions->isMissionShowIcon(missionId)) {
                result = 1;
            }
        }
        break;
    case 0x13:
        if (missionId == 0xFFFFFFFF) {
            if (mission) {
                missionId = mission->getProcessId();
            }
        }
        if (missionId != 0xFFFFFFFF) {
            result = missions->getNextMissionID(missionId) == 0xFFFFFFFF;
        }
        break;
    case 0xE:
        if (missionId == 0xFFFFFFFF) {
            if (mission) {
                missionId = mission->getProcessId();
            }
        }
        if (missionId != 0xFFFFFFFF) {
            result = missions->isMissionAvailable(missionId) != 0;
        }
        break;
    case 0xF:
        if (missionId == 0xFFFFFFFF) {
            if (mission) {
                missionId = mission->getProcessId();
            }
        }
        if (missionId != 0xFFFFFFFF) {
            result = missions->isMissionCompleted(missionId) != 0;
        }
        break;
    }
    Being = previous;
    return result;
}

// Runs the code on the process's local table (a temporary table without one).
void cWScriptMan::runScriptCode(cWScriptProcess* process, const char* code)
{
    cWScriptProcess* previous = CurrentProcess;
    CurrentProcess = process;
    tInstanceRecord* instance = Inst;
    luno::cLunoFunc func(code, 0);
    luno::cLunoVar result;
    luno::cLunoVM vm;
    luno::cLunoTable* table = CurrentProcess->getLocalTable();
    if (table) {
        vm.run(func, *table, result);
    } else {
        table = new luno::cLunoTable(8);
        vm.run(func, *table, result);
        delete table;
    }
    CurrentProcess = previous;
    Inst = instance;
}

// Runs the code on the task's local table (a temporary table without one).
void cWScriptMan::runScriptCode(cWScriptTask* task, const char* code)
{
    cWScriptTask* previous = CurrentTask;
    CurrentTask = task;
    tInstanceRecord* instance = Inst;
    luno::cLunoFunc func(code, 0);
    luno::cLunoVar result;
    luno::cLunoVM vm;
    luno::cLunoTable* table = CurrentTask->Process->getLocalTable();
    if (table) {
        vm.run(func, *table, result);
    } else {
        table = new luno::cLunoTable(8);
        vm.run(func, *table, result);
        delete table;
    }
    CurrentTask = previous;
    Inst = instance;
}

cWScriptMission* cWScriptMan::getCurrentMission()
{
    if (CurrentProcess && CurrentProcess->isMission()) {
        return static_cast<cWScriptMission*>(CurrentProcess);
    }
    return 0;
}

// A field of the current trick's definition, by index (0 without a trick; the first argument is unused).
int cWScriptMan::getCurrentTrick(int, int field) const
{
    if (TrickDef) {
        switch (field) {
        case 0:
            return TrickDef->rail;
        case 1:
            return TrickDef->railSpin;
        case 2:
            return TrickDef->takeoff;
        case 3:
            return TrickDef->orient;
        case 4:
            return TrickDef->spin;
        case 5:
            return TrickDef->reps;
        case 6:
            return TrickDef->flip;
        case 7:
            return TrickDef->special;
        case 8:
            return TrickDef->postSpin;
        case 9:
            return TrickDef->uberGrind;
        case 10:
            return TrickDef->grab;
        case 11:
            return TrickDef->toLate;
        case 13:
            return TrickDef->handplant;
        case 14:
            return TrickDef->land;
        case 15:
            return TrickDef->press;
        }
    }
    return 0;
}

cProcessList::cProcessList()
{
    List = 0;
}

cProcessList::~cProcessList()
{
    cWScriptProcess* next = List;
    while (next) {
        cWScriptProcess* process = next;
        next = next->getNext();
        delete process;
    }
}

// Deletes the section's processes at the head of the list, then the run of them after the new head (retail
// stops at the first other process and doesn't relink the list).
void cProcessList::unloadSection(unsigned int sectionId)
{
    if (List == 0) {
        return;
    }
    cWScriptProcess* next;
    while (next = List->getNext(), List->SectionId == sectionId) {
        delete List;
        List = next;
        if (List == 0) {
            return;
        }
    }
    if (List) {
        next = List->getNext();
        while (next) {
            cWScriptProcess* process = next;
            next = process->getNext();
            if (process->SectionId != sectionId) {
                break;
            }
            delete process;
        }
    }
}

void cProcessList::deleteAll()
{
    cWScriptProcess* process;
    while ((process = removeHead()) != 0) {
        delete process;
    }
}

cWScriptProcess* cProcessList::removeHead()
{
    cWScriptProcess* head = List;
    if (head) {
        List = head->getNext();
    }
    return head;
}

int cProcessList::getCount() const
{
    int count = 0;
    for (cWScriptProcess* process = List; process; process = process->getNext()) {
        count++;
    }
    return count;
}

// Adds a process at the front of the list.
void cProcessList::addProcess(cWScriptProcess* process)
{
    process->setNext(List);
    List = process;
}

// Adds a process at the end of the list.
void cProcessList::appendProcess(cWScriptProcess* process)
{
    process->setNext(0);

    cWScriptProcess* last = List;
    if (last) {
        while (last->getNext()) {
            last = last->getNext();
        }
        last->setNext(process);
    } else {
        List = process;
    }
}

void cProcessList::addProcess(cWScriptMission* mission)
{
    mission->setNext(List);
    List = mission;
}

// Unlinks a process. Returns false if it was not in the list.
bool cProcessList::removeProcess(cWScriptProcess* process)
{
    if (process == List) {
        List = process->getNext();
        return true;
    }

    cWScriptProcess* next = List;
    while (next) {
        cWScriptProcess* prev = next;
        next = next->getNext();
        if (next == process) {
            prev->setNext(next->getNext());
            return true;
        }
    }
    return false;
}

cWScriptProcess* cProcessList::findProcess(unsigned int processId) const
{
    for (cWScriptProcess* process = List; process; process = process->getNext()) {
        if (process->getProcessId() == processId) {
            return process;
        }
    }
    return 0;
}

cWScriptProcess* cProcessList::findProcess(const char* name) const
{
    return findProcess(GetHashValue32(name));
}

cWScriptMission* cProcessList::findMission(unsigned int processId) const
{
    cWScriptMission* mission = 0;

    if (processId != 0xFFFFFFFF) {
        cWScriptProcess* process = findProcess(processId);
        if (process && process->isMission()) {
            mission = (cWScriptMission*)process;
        }
    }
    return mission;
}

cWScriptMission* cProcessList::findMission(const char* name) const
{
    return findMission(GetHashValue32(name));
}

// Returns whether the process is in this list.
bool cProcessList::findProcess(cWScriptProcess* process) const
{
    for (cWScriptProcess* p = List; p; p = p->getNext()) {
        if (p == process) {
            return true;
        }
    }
    return false;
}

cWScriptMission* cWScriptMan::findMission(unsigned int processId)
{
    cWScriptMission* mission;
    if ((mission = ActiveList.findMission(processId)) != 0) {
        return mission;
    }
    if ((mission = IdleList.findMission(processId)) != 0) {
        return mission;
    }
    return AddList.findMission(processId);
}

void cWScriptMan::render()
{
}

void cWScriptMan::updateMissionPoints(int points, int goal)
{
    MissionPointsEnable = true;
    MissionPoints = points;
    MissionPointsGoal = goal;
}

void cWScriptMan::updateMissionCount(int count, int max)
{
    MissionCountEnable = true;
    MissionCount = count;
    MissionCountMax = max;
}

void cWScriptMan::updateMissionTicks(int ticks, int direction)
{
    MissionTicksEnable = true;
    MissionTicks = ticks;
    MissionTicksDir = direction;
}

void cWScriptMan::updateMissionHeight(int height, tInstanceRecord* instance)
{
    MissionHeightEnable = true;
    MissionHeightBeing = height;
    MissionHeightInstId = instance->m_RID;
}

void cWScriptMan::updateMissionTrick(const tTrickNameDef& trick)
{
    MissionTrickEnable = true;
    MissionTrick = trick;
}

void cWScriptMan::startLocalMission()
{
    SSXApp->getGame()->getPlaybackMan()->stop();
    SSXApp->getGame()->getReplay()->reset();
    LocalMissionCmd = 1;
    LocalMissionCmdId = LocalMissionId;
}

// Starts the current local mission's playback, if there is one for it.
bool cWScriptMan::previewLocalMission()
{
    SSXApp->getGame()->getPlaybackMan()->stop();
    SSXApp->getGame()->getReplay()->reset();
    if (SSXApp->getGame()->getPlaybackMan()->setupPreview(LocalMissionId)) {
        LocalMissionCmd = 5;
        LocalMissionCmdId = LocalMissionId;
        return true;
    }
    return false;
}

void cWScriptMan::cancelPreviewLocalMission()
{
    SSXApp->getGame()->getPlaybackMan()->stop();
    SSXApp->getGame()->getPlaybackMan()->reset();
    LocalMissionCmd = 6;
    LocalMissionCmdId = LocalMissionId;
}

void cWScriptMan::cancelLocalMission()
{
    SSXApp->getGame()->getPlaybackMan()->stop();
    SSXApp->getGame()->getPlaybackMan()->reset();
    SSXApp->getGame()->getReplay()->reset();
    SSXApp->getGame()->getReplay()->startRace();
    // ONLINE: no challenges, so nothing restarts the rider for one (cRider::resetForMission)
    LocalMissionCmd = 3;
    LocalMissionCmdId = LocalMissionId;
    LocalMissionId = 0xFFFFFFFF;
}

void cWScriptMan::restartLocalMission()
{
    SSXApp->getGame()->getPlaybackMan()->stop();
    SSXApp->getGame()->getReplay()->reset();
    SSXApp->getGame()->getReplay()->startRace();
    LocalMissionCmd = 2;
    LocalMissionCmdId = LocalMissionId;
}

void cWScriptMan::quitLocalMission()
{
    SSXApp->getGame()->getPlaybackMan()->stop();
    SSXApp->getGame()->getPlaybackMan()->reset();
    SSXApp->getGame()->getReplay()->reset();
    SSXApp->getGame()->getReplay()->startRace();
    // ONLINE: no challenges, so nothing restarts the rider for one (cRider::resetForMission)
    LocalMissionCmd = 4;
    LocalMissionCmdId = LocalMissionId;
    LocalMissionId = 0xFFFFFFFF;
}

void cWScriptMan::failActiveLocalMission()
{
    if (LocalMissionId != 0xFFFFFFFF) {
        cWScriptMission* mission = ActiveList.findMission(LocalMissionId);
        if (mission) {
            mission->end();
        }
        LocalMissionCmd = 0;
        LocalMissionCmdId = 0xFFFFFFFF;
        LocalMissionId = 0xFFFFFFFF;
    }
    cWScriptProcess* process;
    while ((process = ActiveList.removeHead()) != 0) {
        process->State = 0;
        IdleList.addProcess(process);
    }
    MissionMenuQueue.empty();
}

bool cWScriptMan::isProcessActive(cWScriptProcess* process) const
{
    return ActiveList.findProcess(process->getProcessId()) != 0;
}

bool cWScriptMan::isLocalMissionActive() const
{
    int count = 0;
    for (cWScriptProcess* process = ActiveList.getHead(); process; process = process->getNext()) {
        if (process->isMission() && static_cast<cWScriptMission*>(process)->isScopeLocal()) {
            count++;
        }
    }
    return count != 0;
}

void cWScriptMan::collectPool(unsigned int poolId, int size)
{
    cCollectPool* pool = CollectPools;
    for (int i = 0; i < 1; i++, pool++) {
        if (pool->PoolId == poolId) {
            return;
        }
        if (pool->PoolId == 0xFFFFFFFF) {
            pool->init();
            pool->PoolId = poolId;
            pool->Size = size;
            return;
        }
    }
}

// Takes the instance out of the pool and awards the rider the cash a collectible is worth at this peak.
void cWScriptMan::collect(int riderIndex, unsigned int poolId, tResourceID instId)
{
    for (int i = 0; i < 1; i++) {
        cCollectPool& pool = CollectPools[i];
        if (pool.PoolId == poolId) {
            pool.collect(instId);
            cAudioInterface::bxAudio()->PlayIconSound(keIcon_Collectable, 0, 1.0f);
            cBENewRaceInterface* race =
                static_cast<cBENewRaceInterface*>(cBE::getBE()->getInterface(kInt_Newrace));
            cBEEconInterface* econ = static_cast<cBEEconInterface*>(cBE::getBE()->getInterface(kInt_Economy));
            eBEPeakID peak = race->getLocationPeak();
            int cash = econ->getCollectableCash(peak);
            SSXApp->getGame()->getAI()->getRider(riderIndex)->flagEventAddCollectible(peak, cash);
            return;
        }
    }
}

int cWScriptMan::collectCount(unsigned int poolId)
{
    cCollectPool* pool = CollectPools;
    for (int i = 0; i < 1; i++, pool++) {
        if (pool->PoolId == poolId) {
            return pool->collectCount();
        }
    }
    return 0;
}

void cWScriptMan::collectInst(unsigned int poolId, tResourceID* instIds, int count)
{
    cCollectPool* pool = CollectPools;
    for (int i = 0; i < 1; i++, pool++) {
        if (pool->PoolId == poolId) {
            pool->collectInst(instIds, count);
            return;
        }
    }
}

// How the current being stands to the gate instance gate between from and to (either may be invalid):
// 1 while it is intersecting, 0 while it is near enough to the gate, otherwise -1.
int cWScriptMan::checkGate(tResourceID from, tResourceID gate, tResourceID to)
{
    tInstanceRecord* gateInstance = 0;
    tInstanceRecord* fromInstance = 0;
    tInstanceRecord* toInstance = 0;
    if (from != tResourceID::Invalid()) {
        fromInstance = cWorld::getTheWorld()->getInstanceResource(from);
    }
    if (gate != tResourceID::Invalid()) {
        gateInstance = cWorld::getTheWorld()->getInstanceResource(gate);
    }
    if (to != tResourceID::Invalid()) {
        toInstance = cWorld::getTheWorld()->getInstanceResource(to);
    }

    cRider* being = SSXApp->getGame()->getAI()->getRider(Being);
    if (being->isIntersecting(gateInstance)) {
        return 1;
    }
    const t4Vector& position = being->getPosition();

    float distance;
    float limit;
    if (fromInstance) {
        distance = ~(position - fromInstance->m_fmTransform.getOffset());
        limit = ~(gateInstance->m_fmTransform.getOffset() - fromInstance->m_fmTransform.getOffset()) * 1.1f;
    } else {
        distance = ~(position - gateInstance->m_fmTransform.getOffset());
        limit = ~(toInstance->m_fmTransform.getOffset() - gateInstance->m_fmTransform.getOffset()) * 1.5f;
    }
    if (distance <= limit) {
        return 0;
    }

    if (toInstance) {
        distance = ~(position - gateInstance->m_fmTransform.getOffset());
        limit = ~(toInstance->m_fmTransform.getOffset() - gateInstance->m_fmTransform.getOffset()) * 1.1f;
    } else {
        distance = ~(position - gateInstance->m_fmTransform.getOffset());
        limit = ~(gateInstance->m_fmTransform.getOffset() - fromInstance->m_fmTransform.getOffset()) * 1.5f;
    }
    if (distance <= limit) {
        return 0;
    }
    return -1;
}

void cCollectPool::init()
{
    PoolId = 0xFFFFFFFF;
    Size = 0;
    NumInstIds = 0;
    InstIds.clear();
}

void cCollectPool::collect(tResourceID instId)
{
    for (int i = 0; i < NumInstIds; i++) {
        if (InstIds[i] == instId) {
            cBEMissionInterface* mission = static_cast<cBEMissionInterface*>(cBE::getBE()->getInterface(kInt_Mission));
            mission->setBit(0, i, PoolId);
            return;
        }
    }
}

int cCollectPool::collectCount()
{
    cBEMissionInterface* mission = static_cast<cBEMissionInterface*>(cBE::getBE()->getInterface(kInt_Mission));
    return mission->getCurrentCollectByType(0, PoolId);
}

// Adds the instances (skipping -1 IDs) to the pool. Ones already collected (or every one, on a game path) are taken
// out of the world: the active node is deleted and replaced with a cDeadNode.
void cCollectPool::collectInst(tResourceID* instIds, int count)
{
    cBEMissionInterface* mission = static_cast<cBEMissionInterface*>(cBE::getBE()->getInterface(kInt_Mission));
    if (count <= 0) {
        return;
    }
    for (int n = count; n != 0; n--, instIds++) {
        if (*instIds == tResourceID::Invalid()) {
            continue;
        }
        InstIds.push_back(*instIds);
        cBENewRaceInterface* race = static_cast<cBENewRaceInterface*>(cBE::getBE()->getInterface(kInt_Newrace));
        if (race->getGamePath() == kGAMEPATH_WORLDCIRCUIT) {
            if (mission->isBitSet(0, NumInstIds, PoolId)) {
                tInstanceRecord* instance = cWorld::getTheWorld()->getInstanceResource(*instIds);
                if (instance->m_pActiveNode) {
                    delete instance->m_pActiveNode;
                }
                new cDeadNode(instance);
            }
        } else {
            tInstanceRecord* instance = cWorld::getTheWorld()->getInstanceResource(*instIds);
            if (instance->m_pActiveNode) {
                delete instance->m_pActiveNode;
            }
            new cDeadNode(instance);
        }
        NumInstIds++;
    }
}

tMissionMenuQueue::tMissionMenuQueue()
{
    init();
}

void tMissionMenuQueue::init()
{
    Current = 0;
    Next = 0;
    MEM_fill(Queue, 0, sizeof(Queue));
}

void tMissionMenuQueue::empty()
{
    Current = 0;
    Next = 0;
    MEM_fill(Queue, 0, sizeof(Queue));
}

void tMissionMenuQueue::addEntry(unsigned int missionId, int cmd, int being)
{
    Queue[Next].MissionId = missionId;
    Queue[Next].Cmd = cmd;
    Queue[Next].Being = being;
    Next = (Next + 1) % 16;
}

tMissionMenuQueueEntry* tMissionMenuQueue::getNextEntry()
{
    if (Current == Next) {
        return 0;
    }
    tMissionMenuQueueEntry* entry = &Queue[Current];
    Current = (Current + 1) % 16;
    return entry;
}

tMissionMenuQueueEntry* tMissionMenuQueue::getEntry()
{
    if (Current == Next) {
        return 0;
    }
    return &Queue[Current];
}

// .data/.sdata/.rodata at this point of the file in retail (the linked build takes it from the asm piece).
cWScriptMan* cWScriptMan::TheWScriptMan = 0;

} // namespace ssx::online::ssx3::game
