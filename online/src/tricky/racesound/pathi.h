// Copied from SSX Tricky's decomp (include/pathi.h): changed only to run in SSX Online (// ONLINE:).
#ifndef TRICKY_SOUND_PATHI_H
#define TRICKY_SOUND_PATHI_H

#include "pathxsnd.h"

namespace ssx::online::tricky::sound {
// EA PathFinder's internals (lib/path/pathdebug and lib/path/pathfinder), an older version of the library in SSX 3's
// src/lib/path. Struct and member names are SSX 3's where the use agrees; the PATHI_ names too.

// The library's sizes. Descriptive names.
#define PATH_MAXPROJECTS 4
#define PATH_MAXTRACKS 24
#define PATH_MAXEVENTS 16

// Track handles and masks: a project's bit, all of the projects' and all of the tracks'. Descriptive names.
#define PROJECTBIT(project) (0x1000000 << (project))
#define PATH_ALLPROJECTS 0x0F000000
#define PATH_ALLTRACKS 0x00FFFFFF

// What the functions return for an error. Descriptive names.
#define PATHERR_NOTRACK -8
#define PATHERR_TRACKEXISTS -13
#define PATHERR_NOTREADY -18 // not started, or busy with a project

// A track with a latency below this is serviced by the timer too, and plays its nodes in parts. In ms; descriptive name.
#define PATH_LOWLATENCY 50

// The path map's Magic ("PFDx") and Version. Descriptive names.
#define PATHMAP_MAGIC 0x50464478
#define PATHMAP_VERSION 0x103

// PATHFINDNODE::Sample of the nodes without one. Descriptive names.
#define PATHSAMPLE_CONTROL 0 // the game is told that the track passes it
#define PATHSAMPLE_LOOP -1   // sets the track's loop count

// PATHFINDNODE::Section: the event table's column, and a flag. Descriptive names.
#define PATHSECTION_COLUMN 0x7F
#define PATHSECTION_NORETURN 0x80 // no event returns from this node

// PATHFINDNODE::Sync, when it isn't a number of beats. Descriptive names.
#define PATHSYNC_NONE 0
#define PATHSYNC_END 0x7F // the next node ends together with the master track's
#define PATHSYNC_PART -1  // the next node goes on at the master track's position, in its next part

// PathLevel::Flags. Descriptive names.
#define PATHLEVEL_PLAY 0x1 // go to Node
#define PATHLEVEL_STOP 0x2 // the same, but the track stops when the event is taken back
#define PATHLEVEL_NORETURN 0x4
#define PATHLEVEL_FADE 0x40
#define PATHLEVEL_IMMEDIATE 0x80

// A branch of a node: the controller range that takes it and the node it leads to.
typedef struct PATHFINDBRANCH {
    signed char Low;
    signed char High;
    short Node;
} PATHFINDBRANCH;

// A node of the path map.
typedef struct PATHFINDNODE {
    short Sample; // the stream record, from 1, or PATHSAMPLE_...
    unsigned char Track;
    unsigned char Section; // PATHSECTION_...
    unsigned char Beats;   // beats in each bar
    unsigned char Bars;    // parts of the node, 0 when it isn't divided
    unsigned char Sync;    // how the next node waits for this one: PATHSYNC_... or beats
    unsigned char SyncStep;
    unsigned char SyncStart; // from 1
    unsigned char LoopCount;
    unsigned char Route; // the route list, from 1; 0 for none
    unsigned char NumBranches;
    PATHFINDBRANCH Branches[1]; // NumBranches of them
} PATHFINDNODE;

// A node's stream record.
typedef struct PathStreamRecord {
    int ByteOffset;
    int Duration;
} PathStreamRecord;

// The head of the path map data; the node offsets follow it.
typedef struct PathMapHeader {
    int Magic; // PATHMAP_MAGIC
    unsigned short Version; // PATHMAP_VERSION
    char Unknown06[6]; // nothing reads it
    unsigned char Project;
    unsigned char NumTracks;
    unsigned char NumSections;
    unsigned char NumEvents;
    unsigned char NumLevels;
    unsigned char NumRoutes;
    unsigned short NumNodes;
    char Unknown14[0x10]; // nothing reads it
    short NodeOffsets[1]; // NumNodes of them, in words
} PathMapHeader;

// What an event does to a track: its level and the node it goes to.
typedef struct PathLevel {
    signed char Level; // negative: unchanged
    signed char Flags; // PATHLEVEL_...
    short Node;          // negative when none
} PathLevel;

// A posted event. Size 0x14. Member names descriptive.
typedef struct PATHEVENT {
    short Id; // the event's number, or ~node for PATH_branchto
    signed char Priority;
    signed char Immediate;
    int Track;           // the track whose end it waits for
    unsigned int Time;   // when it is due; 0 when not known yet
    unsigned int EndTime;
    int Tracks;          // the tracks that are done with it; 0 when the slot is free, -1 when all are
} PATHEVENT;

// A track's queued stream request. Size 0xC.
typedef struct PATHREQUEST {
    int Node;
    int Part;
    int Request;
} PATHREQUEST;

// One track of a project. Size 0xD8. A track lives at the start of the memory PATH_createstream is given, followed by
// its request records and then the stream's own memory.
typedef struct PATHTRACK {
    unsigned char Track; // its number in the project
    unsigned char Controller;
    signed char Paused;
    char Unknown03; // nothing uses it
    signed char Volume; // percent
    signed char LoopCount;
    signed char Part;   // the next part of the node, 0 when it isn't divided
    char Unknown07; // only set to 0
    unsigned char NumRequests;
    unsigned char NextRequest;
    unsigned short Latency; // in ms
    short LoopNode;         // the node being looped, -1 when none
    short Event;            // the event to return from, -1 when none
    PATHFINDNODE* NextNode;
    PathLevel Levels[3];    // the current one, the one to return to, and one unused here
    int PartLength;
    int EndTime;   // when to queue the next node; 0 when not known
    int StartTime; // when to release the queued node's hold; 0 when none
    int Sound;     // the slot in the game's player table
    int Request;   // the last stream request
    char Path[0x80];
    char Name[0x20];
    PATHREQUEST* Requests;
} PATHTRACK;

// One project's state. Size 0x1D4.
typedef struct PATHPROJECT {
    int MasterTrack;    // the playing track with the largest latency (-1: none)
    int MasterPosition; // and its latency
    int ServiceStep;    // the service period of the task (PATHI_servicetask), in ms
    int ServiceStepB;   // and of the timer callback (PATHI_servicetimer)
    unsigned char DefaultController;
    PathMapHeader* Map; // 0 while the slot is free
    short* NodeOffsets; // each node's offset in the map, in words
    PATHFINDNODE* Nodes;
    unsigned char* EventLevels; // by track, event and section: an index in Levels
    PathLevel* Levels;
    int* RouteOffsets;  // in words
    int* TrackOffsets;  // in words
    PathStreamRecord* StreamRecords;
    PATHEVENT Events[PATH_MAXEVENTS]; // the first is the one being serviced
    PATHTRACK* Tracks[PATH_MAXTRACKS];
} PATHPROJECT;

// Defined in a .c file.
extern PATHPROJECT* pfstate; // the selected project
extern void (*songprogress)(int project, int node); // told each control node a track passes
extern signed char inited; // set once the library is up
extern signed char paused; // PATH_pause has paused the whole library
extern signed char volscale; // the volume percent new tracks get
extern signed char pflock; // the selected project's number, -1 when none is
extern PATHPROJECT pfstates[PATH_MAXPROJECTS];
extern char* pathlibauthor; // the author string, "PATHAUTH: ... v11S"; descriptive name

void PATHI_error(const char* format, ...);
void PATHI_printf(char* format, ...); // these two do nothing in this build
void PATHI_debugprintf(char* format, ...);
int PATHI_init(void);
char* PATH_version(void);
int PATHI_switchproject(int index);
PATHTRACK* PATHI_gettrackptr(unsigned int trackhandle);
int PATHI_sampleoffset(int index);
short PATHI_nextnode(short node, unsigned char selector);
short PATHI_enternode(short current, short target, unsigned char selector);
int PATHI_routenode(int index, int node);
void PATHI_seeknextnode(int index);
int PATHI_queuenode(PATHTRACK* track, signed char purge);
int PATHI_calcwaitbeat(PATHFINDNODE* target, PATHFINDNODE* node, int* wait);
void PATHI_servicetask(void);
void PATHI_servicetimer(void);

int PATHI_serviceevent(int index); // runs the first event on a track
// The names of these four are descriptive.
void PATHI_settrackvolumes(int tracks);
short PATHI_lookupevent(short event, short track, PathLevel* level); // what an event does to a track
short PATHI_eventnode(short event, PATHTRACK* track, PathLevel* level);
void PATHI_undoevent(short event); // takes the tracks back from an event


// The game's side (sound/musicsys) takes the patch as signed: C names don't show it (SSX 3's two sides differ too).
int pathxSND_play(int index, int priority, const char* name, unsigned int key, signed char volume, signed char patch,
                  signed char purge);

} // namespace ssx::online::tricky::sound

#endif /* TRICKY_SOUND_PATHI_H */
