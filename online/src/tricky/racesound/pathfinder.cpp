// Copied from SSX Tricky's decomp (lib/path/pathfinder.c): changed only to run in SSX Online (// ONLINE:).
#include "pathi.h"

namespace ssx::online::tricky::sound {
// EA PathFinder without its debug functions: the parts that later versions of the library keep in pathinit, pathnode,
// pathserv, pathcontrol, pathevent and pathvol are mixed here, so this is one file until a boundary shows. It is C.

// Descriptive name: a node of the selected project's map.
static inline PATHFINDNODE* getNode(int node)
{
    if (node < 0 || node >= pfstate->Map->NumNodes) { // ONLINE: where the path ends
        static PATHFINDNODE nowhere;
        nowhere = {};
        nowhere.Sample = 1;
        return &nowhere;
    }
    return (PATHFINDNODE*)((int*)pfstate->Map + pfstate->NodeOffsets[node]);
}

int PATHI_init(void)
{
    int i;
    if (pflock >= 0) {
        return PATHERR_NOTREADY;
    }
    for (i = 0; i < PATH_MAXPROJECTS; i++) {
        int j;
        pfstates[i].Map = 0;
        for (j = 0; j < PATH_MAXTRACKS; j++) {
            pfstates[i].Tracks[j] = 0;
        }
    }
    inited = 1;
    pflock = -1;
    pfstate = 0;
    paused = 0;
    return 0;
}

// Selects a project if it is loaded. Returns its number, or -1.
int PATHI_switchproject(int index)
{
    pflock = 0;
    if ((unsigned int)index < PATH_MAXPROJECTS && pfstates[index].Map) {
        pfstate = &pfstates[index];
        pflock = index;
        return index;
    }
    pflock = -1;
    return -1;
}

int PATH_shutdown(void)
{
    PATH_destroy(-1);
    inited = 0;
    pflock = -1;
    return 0;
}

// The track a handle names: a project bit and a track bit.
PATHTRACK* PATHI_gettrackptr(unsigned int trackhandle)
{
    unsigned int group = trackhandle & PATH_ALLPROJECTS;
    unsigned int bits = trackhandle & PATH_ALLTRACKS;
    int i;
    for (i = 0; i < PATH_MAXPROJECTS; i++) {
        if (PROJECTBIT(i) == group && pfstates[i].Map) {
            int j;
            for (j = 0; j < PATH_MAXTRACKS; j++) {
                if ((1 << j) == bits) {
                    return pfstates[i].Tracks[j];
                }
            }
        }
    }
    return 0;
}

// The number of open tracks in the projects a handle selects.
int PATH_numtracks(unsigned int trackhandle)
{
    int count = 0;
    int i;
    for (i = 0; i < PATH_MAXPROJECTS; i++) {
        if ((trackhandle & PROJECTBIT(i)) && pfstates[i].Map) {
            int j;
            for (j = 0; j < PATH_MAXTRACKS; j++) {
                if (pfstates[i].Tracks[j]) {
                    count++;
                }
            }
        }
    }
    return count;
}

// Sets the player volume of the tracks a mask selects, or fades to it over half a second.
void PATHI_settrackvolumes(int tracks)
{
    int i;
    for (i = 0; i < PATH_MAXTRACKS; i++) {
        PATHTRACK* track = pfstate->Tracks[i];
        if (track && ((tracks >> i) & 1) && track->Levels[0].Node >= 0) {
            int volume = track->Levels[0].Level * track->Volume / 100;
            if (track->Levels[0].Flags & PATHLEVEL_FADE) {
                pathxSND_fade(track->Sound, volume, 500);
            } else {
                pathxSND_setvolume(track->Sound, volume);
            }
        }
    }
}

// The stream offset of a node's sample; 0 for a control node or a node out of range.
int PATHI_sampleoffset(int index)
{
    int result = 0;
    PATHFINDNODE* node;
    if (index < 0 || index >= pfstate->Map->NumNodes) {
        return 0;
    }
    node = getNode(index);
    if (node->Sample > 0) {
        result = pfstate->StreamRecords[node->Sample - 1].ByteOffset;
    }
    return result;
}

// Picks the node that follows a node for a selector value: the first branch whose range holds it, or -1. A track that
// loops the node uses its remaining loop count as the selector and counts it down.
short PATHI_nextnode(short node, unsigned char selector)
{
    short result = -1;
    PATHFINDNODE* record = getNode(node);
    PATHFINDBRANCH* branches = record->Branches;
    PATHTRACK* track = pfstate->Tracks[record->Track];
    short i;

    if (track->LoopNode == node) {
        selector = track->LoopCount & 0x7F;
        if (record->LoopCount) {
            if (--track->LoopCount == -1) {
                track->LoopNode = -1;
            }
        }
    }
    for (i = 0; i < record->NumBranches; i++) {
        if (selector >= branches[i].Low && branches[i].High >= selector) {
            result = branches[i].Node;
            break;
        }
    }
    return result;
}

// Follows the path from a node through its control nodes to a node with a sample, and returns it.
short PATHI_enternode(short current, short target, unsigned char selector)
{
    short index = PATHI_routenode(current, target);
    PATHFINDNODE* node = getNode(index);
    PATHTRACK* track = pfstate->Tracks[node->Track];

    for (int steps = 0; node->Sample <= 0; steps++) {
        if (steps > pfstate->Map->NumNodes) { // ONLINE: round and round
            return -1;
        }
        if (node->Sample == PATHSAMPLE_CONTROL) {
            track->NextNode = node;
            if (songprogress) {
                songprogress(pflock, index);
            }
        } else if (node->Sample == PATHSAMPLE_LOOP) {
            if (node->LoopCount && index != track->LoopNode) {
                track->LoopCount = node->LoopCount;
                track->LoopNode = index;
            }
        }
        index = PATHI_routenode(current, PATHI_nextnode(index, selector));
        node = getNode(index);
    }
    return PATHI_routenode(current, index);
}

// Maps a node through the route list of node index: a list of (from, to) pairs.
int PATHI_routenode(int index, int node)
{
    PATHPROJECT* project;
    int list;
    int start;
    int count;
    int* pairs;
    int i;
    if (index < 0) {
        return node;
    }
    project = pfstate;
    list = ((PATHFINDNODE*)((int*)project->Map + project->NodeOffsets[index]))->Route;
    if (!list) {
        return node;
    }
    start = project->RouteOffsets[list - 1];
    count = project->RouteOffsets[list] - start;
    pairs = (int*)project->Map + start;
    for (i = 0; i < count; i++) {
        int pair = pairs[i];
        if (node == pair >> 16) {
            node = pair & 0xFFFF;
        }
    }
    return node;
}

// Looks up what an event does to a track, in the section of the node the track plays (or, when it plays none, the
// first playing track's). Returns the table index.
short PATHI_lookupevent(short event, short track, PathLevel* level)
{
    PATHFINDNODE* node = 0;
    int index;
    if (pfstate->Tracks[track] && pfstate->Tracks[track]->Levels[0].Node >= 0) {
        node = getNode(pfstate->Tracks[track]->Levels[0].Node);
    }
    index = track * pfstate->Map->NumSections * pfstate->Map->NumEvents + event * pfstate->Map->NumSections;
    for (track = 0; !node && track < PATH_MAXTRACKS; track++) {
        if (pfstate->Tracks[track] && pfstate->Tracks[track]->Levels[0].Node >= 0) {
            node = getNode(pfstate->Tracks[track]->Levels[0].Node);
        }
    }
    if (node) {
        index += node->Section & PATHSECTION_COLUMN;
    }
    // ONLINE: some of the game's nodes are of a section that the map hasn't got: whatever lies there, but not past the end.
    if (event < 0 || index >= pfstate->Map->NumEvents * pfstate->Map->NumSections * pfstate->Map->NumTracks) {
        const PathLevel none = {-1, 0, -1};
        *level = none;
        return 0;
    }
    *level = pfstate->Levels[pfstate->EventLevels[index]];
    if (level->Node >= 0) {
        node = getNode(level->Node);
        if (node->Section & PATHSECTION_NORETURN) {
            level->Flags |= PATHLEVEL_NORETURN;
        }
    }
    return index;
}

// Gets what an event does to a track; level is left alone when it changes nothing. Returns the node, or -1.
short PATHI_eventnode(short event, PATHTRACK* track, PathLevel* level)
{
    PathLevel found;
    if (PATHI_lookupevent(event, track->Track, &found) < 0) {
        return -1;
    }
    if ((found.Flags & (PATHLEVEL_PLAY | PATHLEVEL_STOP)) || found.Level >= 0) {
        *level = found;
    }
    return found.Node;
}

// Runs the first event of the queue on a track. Returns the track's node, or -1 when nothing was queued.
int PATHI_serviceevent(int index)
{
    int part = 1;
    int result = 0;
    short event = pfstate->Events[0].Id;
    PATHTRACK* track = pfstate->Tracks[index];
    PATHFINDNODE* node;
    short target;
    PATHTRACK save = *track;
    PathLevel old = track->Levels[0];
    PathLevel level = old;
    level.Flags = 0;

    if (event < 0) {
        target = -event - 1;
        node = getNode(target);
        track->Levels[0].Node = PATHI_enternode(track->Levels[0].Node, target, track->Controller);
        result = PATHI_queuenode(track, pfstate->Events[0].Immediate);
        if (node->Sample == PATHSAMPLE_CONTROL) {
            track->NextNode = node;
        }
    } else {
        target = PATHI_eventnode(event, track, &level);
        if (level.Level >= 0) {
            if (level.Flags & PATHLEVEL_NORETURN) {
                track->Levels[1].Flags = 0;
                track->Levels[1].Node = -1;
                track->Event = -1;
            } else {
                track->Levels[0].Level = level.Level;
                track->Event = event;
                track->Levels[1] = old;
            }
        }
        if (level.Flags & PATHLEVEL_FADE) {
            track->Levels[0].Flags |= PATHLEVEL_FADE;
        }
        if (!(level.Flags & (PATHLEVEL_PLAY | PATHLEVEL_STOP))) {
            result = -1;
        } else {
            track->EndTime = 0;
            track->Unknown07 = 0;
            if (target >= 0) {
                if (level.Flags & PATHLEVEL_NORETURN) {
                    track->Levels[1].Flags = 0;
                    track->Levels[1].Node = -1;
                    track->Event = -1;
                } else {
                    track->Levels[1].Flags = track->NextNode ? PATHLEVEL_PLAY : PATHLEVEL_STOP;
                    track->Event = event;
                    track->Levels[1].Node = target;
                }
                target = PATHI_enternode(track->Levels[0].Node, target, track->Controller);
            }
            if (target >= 0) {
                node = getNode(target);
                if (index != pfstate->MasterTrack) {
                    part = PATHI_calcwaitbeat(node, track->NextNode, &track->EndTime);
                }
                if (track->EndTime > 0) {
                    track->EndTime += PATH_milliseconds();
                    if (pfstate->Events[0].EndTime < track->EndTime) {
                        pfstate->Events[0].EndTime = track->EndTime;
                    }
                }
                track->Levels[0].Node = target;
                track->Part = part;
                if (track->EndTime == 0) {
                    result = PATHI_queuenode(track, pfstate->Events[0].Immediate);
                }
            } else {
                if (track->Levels[0].Flags & PATHLEVEL_FADE) {
                    return -1;
                }
                if (old.Node >= 0) {
                    if (pfstate->Events[0].Immediate) {
                        pathxSND_stop(track->Sound);
                    } else if (pfstate->Events[0].Time < pfstate->Events[0].EndTime) {
                        pfstate->Events[0].Time = pfstate->Events[0].EndTime;
                        *track = save;
                        return -1;
                    }
                }
                track->NextNode = 0;
                track->Request = -1;
                track->Levels[0].Node = -1;
            }
        }
    }
    pfstate->Events[0].Tracks |= 1 << track->Track;
    if (result < 0) {
        if (level.Level < 0) {
            *track = save;
        }
        return -1;
    }
    return track->Levels[0].Node;
}

// Takes the tracks that an event changed back to what they did before it.
void PATHI_undoevent(short event)
{
    int i;
    for (i = 0; i < PATH_MAXTRACKS; i++) {
        PATHTRACK* track = pfstate->Tracks[i];
        if (track && track->NextNode && event >= 0 && track->Event == event) {
            int volume = track->Levels[1].Level & 0x7F;
            pathxSND_setvolume(track->Sound, volume * track->Volume / 100);
            track->Levels[0].Level = volume;
            if (track->Levels[1].Flags & PATHLEVEL_STOP) {
                track->Request = -1;
                track->Levels[0].Node = -1;
                track->EndTime = 0;
                track->NextNode = 0;
            } else if (track->Levels[1].Flags & PATHLEVEL_PLAY) {
                track->Levels[0].Node = PATHI_enternode(0, track->Levels[1].Node, track->Controller);
                track->Levels[0].Flags = track->Levels[1].Flags;
                track->Part = 1;
                track->EndTime = 0;
                PATHI_queuenode(track, 0);
            }
            track->Event = -1;
        }
    }
}

// Moves a track on to its next part or node and queues it. The track is restored when queueing fails.
void PATHI_seeknextnode(int index)
{
    short next = -1;
    int part = 1;
    PATHTRACK* track = pfstate->Tracks[index];
    PATHTRACK save = *track;
    PATHFINDNODE* node = getNode(track->Levels[0].Node);

    if (track->Part > 0 && node->Bars >= track->Part) {
        next = track->Levels[0].Node;
        part = track->Part;
    } else if (track->Levels[0].Node >= 0) {
        next = PATHI_nextnode(track->Levels[0].Node, track->Controller);
    }
    if (next >= 0) {
        next = PATHI_enternode(track->Levels[0].Node, next, track->Controller);
    }
    track->Part = part;
    track->EndTime = 0;
    track->Levels[0].Node = next;
    if (PATHI_queuenode(track, 0) < 0) {
        *track = save;
    }
}

// Queues a track's current node, or its next part, on the track's stream. Returns the stream request, or 0 when the
// track has no node.
int PATHI_queuenode(PATHTRACK* track, signed char purge)
{
    int priority = 100;
    int now = PATH_milliseconds();
    int part;

    if (track->Levels[0].Node >= 0) {
        int left = GetPathTimeRemaining(track->Sound);
        unsigned char volume;
        if (track->Latency >= PATH_LOWLATENCY) {
            if (left <= 0) {
                track->StartTime = now + track->Latency;
                if (track->EndTime > 0) {
                    track->StartTime = track->EndTime;
                }
                priority = -1;
            }
            track->Part = 0;
        } else if (track->Part == 0) {
            track->Part = 1;
        }
        part = track->Part;
        if (pfstate->Events[0].Tracks && left) {
            volume = 0xFF;
        } else {
            volume = track->Levels[0].Level * track->Volume / 100;
        }
        track->Request = pathxSND_play(track->Sound, priority, track->Path, PATHI_sampleoffset(track->Levels[0].Node), volume,
                                       track->Part, purge);
        if (track->Latency < PATH_LOWLATENCY) {
            PATHFINDNODE* node = getNode(track->Levels[0].Node);
            track->PartLength = pfstate->StreamRecords[node->Sample - 1].Duration;
            if (node->Bars) {
                track->PartLength /= node->Bars;
            }
            track->EndTime = (now + track->PartLength + left) / 10 * 10;
            track->StartTime = 0;
            if (track->Part++ >= node->Bars) {
                track->Part = 0;
            }
        } else {
            track->PartLength = 0;
        }
    } else {
        track->Request = -1;
        if (track->NextNode) {
            PATHI_undoevent(track->Event);
        }
        return 0;
    }
    if (track->Request >= 0) {
        track->Requests[track->NextRequest].Request = track->Request;
        track->Requests[track->NextRequest].Node = track->Levels[0].Node;
        track->Requests[track->NextRequest].Part = part;
        track->NextRequest++;
        if (track->NextRequest >= track->NumRequests) {
            track->NextRequest = 0;
        }
    }
    return track->Request;
}

// Works out how long the target node has to wait to start on a beat of the master track, by the sync mode of node.
// Returns the part of the target to start with.
int PATHI_calcwaitbeat(PATHFINDNODE* target, PATHFINDNODE* node, int* wait)
{
    int result = 1;
    int position;
    int left;
    PATHTRACK* track;
    PATHFINDNODE* playing;
    PathStreamRecord record;
    PathStreamRecord targetRecord;
    int beat;
    int bar;
    int targetBeat;
    PATHTRACK* targetTrack;
    signed char sync;
    int beats;

    *wait = 0;
    if (pfstate->MasterTrack < 0) {
        return 0;
    }
    track = pfstate->Tracks[pfstate->MasterTrack];
    if (!track->NextNode || !node->Sync) {
        return 0;
    }
    playing = getNode(track->Levels[0].Node);
    record = pfstate->StreamRecords[playing->Sample - 1];
    targetRecord = pfstate->StreamRecords[target->Sample - 1];
    beat = record.Duration;
    if (playing->Bars) {
        beat /= playing->Bars * playing->Beats;
    }
    bar = record.Duration / playing->Beats;
    targetBeat = targetRecord.Duration;
    if (target->Bars) {
        targetBeat /= target->Bars * target->Beats;
    }
    pathxSND_getposition(track->Sound, &position, &left);
    if (position < 0 || left < 0) {
        return 0;
    }
    if (track->PartLength) {
        if (track->Part) {
            int offset = pfstate->NodeOffsets[track->Levels[0].Node];
            int parts = ((PATHFINDNODE*)((int*)pfstate->Map + offset))->Bars - (track->Part - 1);
            left += parts * track->PartLength;
        }
        position = record.Duration - left;
    }
    // Not used any more.
    beats = position / beat;
    targetTrack = pfstate->Tracks[target->Track];
    sync = node->Sync;
    position += targetTrack->Latency;
    if (sync == PATHSYNC_END) {
        *wait = left - targetRecord.Duration;
        while (*wait < targetTrack->Latency) {
            *wait += record.Duration;
        }
    } else if (sync == PATHSYNC_PART) {
        int part;
        position %= targetRecord.Duration;
        part = position / targetBeat;
        result = part + 2;
        *wait = part * targetBeat + targetBeat - position;
    } else if (playing->Bars && node->SyncStart && node->SyncStep) {
        int phase;
        int start;
        beat = (int)(beat * ((double)playing->Sync / node->Sync));
        phase = position % bar;
        start = (node->SyncStart - 1) * beat;
        *wait = -phase;
        if (start > 0) {
            *wait += start;
        }
        while (*wait < 0) {
            *wait += node->SyncStep * beat;
        }
        *wait += position - phase;
    }
    return result;
}

// Whether a track plays a node.
static inline int isValidTrack(PATHTRACK* track)
{
    return track->Levels[0].Node >= 0 && track->NextNode != 0;
}

// Descriptive name: how long a time is ahead, 0 when it isn't set.
static inline int timeUntil(unsigned int time, int now)
{
    int wait = time - now;
    if (!time) {
        wait = 0;
    }
    return wait;
}

// Services the projects' tracks: releases the ones on hold, runs the first event on the tracks it is due on, and
// queues the next node of the tracks that are about to run out.
void PATHI_servicetask(void)
{
    int now = 0;

    if (inited && !paused && pflock < 0) {
        int i;
        for (i = 0; i < PATH_MAXPROJECTS; i++) {
            PATHTRACK* track;
            int valid;
            int j;
            PATHEVENT* event;
            if (PATHI_switchproject(i) < 0) {
                continue;
            }
            event = &pfstate->Events[0];
            pfstate->MasterTrack = -1;
            pfstate->MasterPosition = 0;
            // The master track: the playing track with the largest latency.
            for (j = 0; j < PATH_MAXTRACKS; j++) {
                track = pfstate->Tracks[j];
                if (track && !track->Paused) {
                    valid = isValidTrack(track);
                    if (valid && pfstate->MasterPosition < track->Latency) {
                        pfstate->MasterPosition = track->Latency;
                        pfstate->MasterTrack = j;
                    }
                }
            }
            for (j = 0; j < PATH_MAXTRACKS; j++) {
                int end;
                int pending;
                int left;
                int waiting;
                track = pfstate->Tracks[j];
                if (!track || track->Paused) {
                    continue;
                }
                now = PATH_milliseconds();
                end = now + track->Latency;
                valid = isValidTrack(track);
                pending = event->Tracks && ((event->Tracks >> j) & 1) == 0;
                if (pending && (event->Immediate || event->Time)) {
                    int wait = timeUntil(event->Time, end);
                    if (pfstate->ServiceStep >= wait) {
                        if (PATHI_serviceevent(j) < 0) {
                            continue;
                        }
                        valid = 1;
                    }
                }
                if (!valid) {
                    continue;
                }
                if (track->StartTime) {
                    if (now >= track->StartTime) {
                        pathxSND_releasehold(track->Sound, 0);
                        track->StartTime = 0;
                    }
                    continue;
                }
                if (!pathxSND_canqueue(track->Sound)) {
                    continue;
                }
                left = GetPathTimeRemaining(track->Sound);
                if (pending && !event->Immediate) {
                    int nodeLeft = left;
                    unsigned int due;
                    if (track->PartLength && track->Part) {
                        int offset = pfstate->NodeOffsets[track->Levels[0].Node];
                        int parts = ((PATHFINDNODE*)((int*)pfstate->Map + offset))->Bars - (track->Part - 1);
                        nodeLeft = parts * track->PartLength + left;
                    }
                    due = now + nodeLeft;
                    if (event->Track == j || due < event->Time || (event->Time == 0 && pfstate->MasterTrack == j)) {
                        event->Time = due;
                        event->Track = j;
                    }
                }
                if (track->EndTime > 0) {
                    end += track->Latency >= PATH_LOWLATENCY ? pfstate->ServiceStep : pfstate->ServiceStepB;
                    waiting = end < track->EndTime;
                } else {
                    waiting = track->Latency < left;
                }
                if (waiting) {
                    continue;
                }
                if (pending && (!track->Part || !track->PartLength) && PATHI_serviceevent(j) >= 0) {
                    continue;
                }
                PATHI_seeknextnode(j);
            }
            if (event->Tracks == -1 && event->EndTime < now) {
                int k;
                PATHI_settrackvolumes(PATH_ALLTRACKS);
                for (k = 0; k < PATH_MAXEVENTS - 1; k++) {
                    pfstate->Events[k] = pfstate->Events[k + 1];
                }
                pfstate->Events[PATH_MAXEVENTS - 1].Tracks = 0;
            }
        }
        pfstate = 0;
        pflock = -1;
    }
}

// Queues the next node of the low-latency tracks, except where an event is due soon.
void PATHI_servicetimer(void)
{
    if (inited && !paused && pflock < 0) {
        int i;
        for (i = 0; i < PATH_MAXPROJECTS; i++) {
            PATHTRACK* track;
            int valid;
            int j;
            PATHEVENT* event;
            if (PATHI_switchproject(i) < 0) {
                continue;
            }
            event = &pfstate->Events[0];
            pfstate->MasterTrack = -1;
            pfstate->MasterPosition = 0;
            // The master track: the playing track with the largest latency.
            for (j = 0; j < PATH_MAXTRACKS; j++) {
                track = pfstate->Tracks[j];
                if (track && !track->Paused) {
                    valid = isValidTrack(track);
                    if (valid && pfstate->MasterPosition < track->Latency) {
                        pfstate->MasterPosition = track->Latency;
                        pfstate->MasterTrack = j;
                    }
                }
            }
            for (j = 0; j < PATH_MAXTRACKS; j++) {
                int end;
                int pending;
                int left;
                track = pfstate->Tracks[j];
                if (!track || track->Paused || track->Latency >= PATH_LOWLATENCY) {
                    continue;
                }
                end = PATH_milliseconds() + track->Latency;
                valid = isValidTrack(track);
                pending = pfstate->Events[0].Tracks && ((pfstate->Events[0].Tracks >> j) & 1) == 0;
                if (pending && (event->Immediate || event->Time)) {
                    int wait = timeUntil(event->Time, end);
                    if (pfstate->ServiceStep >= wait) {
                        continue;
                    }
                }
                if (!valid) {
                    continue;
                }
                left = GetPathTimeRemaining(track->Sound);
                if (track->EndTime > 0 ? end < track->EndTime : track->Latency < left) {
                    continue;
                }
                PATHI_seeknextnode(j);
            }
        }
        pfstate = 0;
        pflock = -1;
    }
}

char* PATH_version(void)
{
    return pathlibauthor;
}

void PATH_setnodecallback(void (*callback)(int project, int node))
{
    songprogress = callback;
}

// Gives a path map its project's slot and finds its tables. Returns the project's number, or -1 when its slot is taken
// or it isn't a path map.
int PATH_addmapfile(char* pmap)
{
    PathMapHeader* map = (PathMapHeader*)pmap;
    int result = -1;
    unsigned char project;

    if (!inited) {
        PATHI_init();
    }
    if (pflock >= 0) {
        return PATHERR_NOTREADY;
    }
    project = map->Project;
    if (pfstates[project].Map == 0 && map->Magic == PATHMAP_MAGIC && map->Version == PATHMAP_VERSION) {
        PATHPROJECT* state;
        PathMapHeader* data;
        PATHFINDNODE* last;
        char* table;
        int size;
        pfstates[project].Map = map;
        PATHI_switchproject(project);
        result = project;
        state = pfstate;
        data = state->Map;
        state->NodeOffsets = data->NodeOffsets;
        state->Nodes = (PATHFINDNODE*)(state->NodeOffsets + data->NumNodes);
        size = data->NumEvents * data->NumSections * data->NumTracks;
        size = (size + 3) & ~3;
        // The other tables follow the last node's branches, one after the other.
        last = (PATHFINDNODE*)((int*)data + state->NodeOffsets[data->NumNodes - 1]);
        table = (char*)last->Branches;
        table += last->NumBranches * sizeof(last->Branches[0]);
        state->EventLevels = (unsigned char*)table;
        table += size;
        state->Levels = (PathLevel*)table;
        table += data->NumLevels * sizeof(PathLevel);
        state->RouteOffsets = (int*)table;
        state->TrackOffsets = (int*)data + state->RouteOffsets[data->NumRoutes];
        state->StreamRecords = (PathStreamRecord*)(state->TrackOffsets + data->NumTracks);
        state->ServiceStep = 50;
        state->ServiceStepB = 10;
        state->Events[0].Tracks = 0;
        state->Events[1].Tracks = 0;
        state->DefaultController = 0;
    }
    pfstate = 0;
    pflock = -1;
    return result;
}

// Makes a track of a project that streams the file at path; the track goes at the start of mem. Returns the track's
// handle, PATHERR_TRACKEXISTS, PATHERR_NOTREADY, or the player's error.
int PATH_createstream(int project, int track, char* path, int latency, void* opts, int requests, int maxchunks,
                      char* mem, int size)
{
    int result = -1;

    if (!inited || pflock >= 0) {
        return PATHERR_NOTREADY;
    }
    if (PATHI_switchproject(project) >= 0) {
        result = PATHERR_TRACKEXISTS;
        if (pfstate->Tracks[track] == 0) {
            PATHTRACK* newtrack = (PATHTRACK*)mem;
            PathLevel level;
            int used;
            int i;
            unsigned char* c;

            mem += sizeof(PATHTRACK);
            newtrack->Requests = (PATHREQUEST*)mem;
            mem += requests * sizeof(PATHREQUEST);
            used = mem - (char*)newtrack;
            mem += 16 - used % 16;
            size -= mem - (char*)newtrack;
            for (i = 0; i < requests; i++) {
                newtrack->Requests[i].Request = -1;
                newtrack->Requests[i].Node = 0;
                newtrack->Requests[i].Part = 0;
            }
            level.Level = -1;
            level.Flags = 0;
            level.Node = -1;
            newtrack->Track = track;
            newtrack->Controller = pfstate->DefaultController;
            newtrack->Paused = 0;
            newtrack->Volume = volscale;
            newtrack->Latency = latency;
            newtrack->NextNode = 0;
            newtrack->NumRequests = requests;
            newtrack->Levels[0] = level;
            newtrack->Levels[0].Level = 127;
            newtrack->Levels[1] = level;
            newtrack->Levels[2] = level;
            newtrack->Part = 0;
            newtrack->Unknown07 = 0;
            newtrack->LoopCount = 0;
            newtrack->EndTime = 0;
            newtrack->PartLength = 0;
            newtrack->StartTime = 0;
            newtrack->Request = 0;
            newtrack->NextRequest = 0;
            newtrack->Event = -1;
            newtrack->LoopNode = -1;
            snprintf(newtrack->Path, sizeof(newtrack->Path), "%s", path);
            for (c = (unsigned char*)path + strlen(path);
                 c >= (unsigned char*)path; c--) {
                if (*c == '\\' || *c == '/' || *c == ':') {
                    break;
                }
            }
            c++;
            snprintf(newtrack->Name, sizeof(newtrack->Name), "%-8s", c);
            for (c = (unsigned char*)newtrack->Name; *c != 0; c++) {
                if (*c == '.') {
                    *c = 0;
                }
            }
            pfstate->Tracks[track] = newtrack;
            if (PATH_numtracks(PATH_ALLPROJECTS) == 1) {
                pathxSND_create((int (*)())PATHI_servicetask, PATHI_servicetimer,
                              (void (*)())PATH_shutdown);
            }
            newtrack->Sound = PATHI_createplayer(path, (SNDPLAYOPTS*)opts, requests, maxchunks, mem, size);
            if (newtrack->Sound < 0) {
                pfstate->Tracks[track] = 0;
                result = newtrack->Sound;
            } else {
                newtrack->Request = -1;
                result = PROJECTBIT(project) + (1 << track);
            }
        }
    }
    pflock = -1;
    pfstate = 0;
    return result;
}

// The memory PATH_createstream needs for a stream with count requests: rounded to 16 bytes, with 16 to spare.
int PATH_streammemsize(int count, int priority)
{
    int size = PATHI_memsize(count, priority) + sizeof(PATHTRACK);
    size += count * sizeof(PATHREQUEST);
    return size / 16 * 16 + 16;
}

// Sets the service periods of the projects a mask selects.
void PATH_setprojectparms(unsigned int projects, int servicestep, int servicestepB)
{
    int i;
    if (!inited || pflock >= 0) {
        return;
    }
    for (i = 0; i < PATH_MAXPROJECTS; i++) {
        if ((projects & PROJECTBIT(i)) && PATHI_switchproject(i) >= 0) {
            pfstate->ServiceStep = servicestep;
            pfstate->ServiceStepB = servicestepB;
        }
    }
    pfstate = 0;
    pflock = -1;
}

int PATH_latency(int trackhandle, int latency)
{
    PATHTRACK* track = PATHI_gettrackptr(trackhandle);
    if (!track) {
        return PATHERR_NOTRACK;
    }
    track->Latency = latency;
    return 0;
}

int PATH_getplayer(int trackhandle)
{
    PATHTRACK* track = PATHI_gettrackptr(trackhandle);
    if (!track) {
        return PATHERR_NOTRACK;
    }
    return track->Sound;
}

// Fills in what a track is playing. Returns its current request, PATHERR_NOTRACK, or the player's error.
int PATH_status(int trackhandle, PATHSTATUS* psps)
{
    int result = PATHERR_NOTRACK;
    PATHTRACK* track;
    psps->playingnode = -1;
    psps->nodeduration = 0;
    psps->timeleftinnode = 0;
    track = PATHI_gettrackptr(trackhandle);
    if (track) {
        int played;
        int left;
        result = pathxSND_getposition(track->Sound, &played, &left);
        if (result >= 0) {
            int i;
            psps->timeleftinnode = left;
            psps->nodeduration = played + left;
            psps->nextnode = track->Levels[0].Node;
            for (i = 0; i < track->NumRequests; i++) {
                if (track->Requests[i].Request == result) {
                    if (left < 0) {
                        track->Requests[i].Request = -1;
                    } else {
                        psps->playingnode = track->Requests[i].Node;
                        psps->playingpart = track->Requests[i].Part;
                        break;
                    }
                }
            }
        }
    }
    return result;
}

// Sets the controller of every track of the projects a mask selects; only values below 128 are applied.
int PATH_control(int tracks, unsigned int controller)
{
    if (!inited || pflock >= 0) {
        return PATHERR_NOTREADY;
    }
    if (controller < 128) {
        int i;
        for (i = 0; i < PATH_MAXPROJECTS; i++) {
            if ((tracks & PROJECTBIT(i)) && PATHI_switchproject(i) >= 0) {
                int j;
                for (j = 0; j < PATH_MAXTRACKS; j++) {
                    PATHTRACK* track = pfstate->Tracks[j];
                    if (track) {
                        track->Controller = controller;
                    }
                }
            }
        }
    }
    pfstate = 0;
    pflock = -1;
    return 0;
}

void PATH_clearallevents(int projects)
{
    int i;
    for (i = 0; i < PATH_MAXPROJECTS; i++) {
        if ((projects & PROJECTBIT(i)) && PATHI_switchproject(i) >= 0) {
            int j;
            for (j = 0; j < PATH_MAXEVENTS; j++) {
                pfstate->Events[j].Tracks = 0;
            }
        }
    }
    pfstate = 0;
    pflock = -1;
}

// The number of pending events of the first loaded project a mask selects.
int PATH_numevents(unsigned int projects)
{
    int count = 0;
    int i;
    for (i = 0; i < PATH_MAXPROJECTS; i++) {
        if ((projects & PROJECTBIT(i)) && PATHI_switchproject(i) >= 0) {
            int j;
            for (j = 0; j < PATH_MAXEVENTS; j++) {
                if (pfstate->Events[j].Tracks) {
                    count++;
                }
            }
            break;
        }
    }
    pflock = -1;
    pfstate = 0;
    return count;
}

// The number of the first pending event of the projects a mask selects, and when it is due.
int PATH_nextevent(int projects, unsigned int* time)
{
    int event = -1;
    int i;
    for (i = 0; i < PATH_MAXPROJECTS; i++) {
        if ((projects & PROJECTBIT(i)) && PATHI_switchproject(i) >= 0) {
            if (pfstate->Events[0].Tracks) {
                if (time) {
                    *time = pfstate->Events[0].Time;
                }
                event = pfstate->Events[0].Id;
                break;
            }
        }
    }
    pfstate = 0;
    pflock = -1;
    return event;
}

// Queues an event (bits 8-11 of its id: the project) for the tracks a mask selects, ahead of the queued ones with a
// lower priority. Priority 2 stops everything first if the event is the first in the queue; a negative one takes the
// tracks back from the event instead.
int PATH_event(int tracks, short eventID, int priority)
{
    int slot = PATH_MAXEVENTS;
    int project;

    if (!inited || pflock >= 0) {
        return PATHERR_NOTREADY;
    }
    project = (eventID & 0xF00) >> 8;
    eventID &= 0xFF;
    if (PATHI_switchproject(project) >= 0 && eventID < pfstate->Map->NumEvents) {
        PATHEVENT event;
        int i;

        event.Id = eventID;
        event.Tracks = -1;
        event.Priority = priority;
        event.Immediate = 0;
        event.Track = 0;
        event.Time = 0;
        event.EndTime = 0;
        for (i = 0; i < PATH_MAXTRACKS; i++) {
            if (pfstate->Tracks[i] && ((tracks >> i) & 1)) {
                PathMapHeader* map = pfstate->Map;
                PathLevel level = pfstate->Levels[pfstate->EventLevels[(i * map->NumEvents + eventID) *
                                                                             map->NumSections]];
                event.Tracks -= 1 << i;
                if (level.Flags & PATHLEVEL_IMMEDIATE) {
                    event.Immediate = 1;
                }
            }
        }
        if (priority < 0) {
            PATHI_undoevent(eventID);
        } else {
            int k;
            for (k = 0; k < PATH_MAXEVENTS; k++) {
                if (pfstate->Events[k].Tracks == 0 || pfstate->Events[k].Priority < priority) {
                    slot = k;
                    break;
                }
            }
            if (slot < PATH_MAXEVENTS) {
                for (k = PATH_MAXEVENTS - 1; k > slot; k--) {
                    pfstate->Events[k] = pfstate->Events[k - 1];
                }
                pfstate->Events[slot] = event;
                if (event.Priority == 2) {
                    pfstate->Events[slot].Immediate = 1;
                    pfstate->Events[slot].Priority = 1;
                    if (slot == 0) {
                        pflock = -1;
                        pfstate = 0;
                        PATH_stop(-1);
                        PATH_pause(-1, 0);
                    }
                }
            }
        }
    }
    pfstate = 0;
    pflock = -1;
    return 0;
}

// Descriptive name: puts an event with the id ~node first in the queue of each project a mask selects. Stops when the
// node isn't in the project's map or belongs to a track the mask doesn't select first.
static inline void postBranch(int tracks, int node, signed char immediate)
{
    int i;
    for (i = 0; i < PATH_MAXPROJECTS; i++) {
        if ((tracks & PROJECTBIT(i)) && PATHI_switchproject(i) >= 0) {
            int j;
            if (node < 0 || node >= pfstate->Map->NumNodes) {
                return;
            }
            for (j = 0; j < PATH_MAXTRACKS; j++) {
                int bit = 1 << j;
                if (tracks & bit) {
                    PATHFINDNODE* target = getNode(node);
                    int track;
                    PATHEVENT event;
                    if (!target) {
                        return;
                    }
                    track = 1 << target->Track;
                    if (track != bit) {
                        return;
                    }
                    event.Track = track;
                    event.Tracks = ~track;
                    event.Id = -node - 1;
                    event.Priority = 1;
                    event.Immediate = immediate;
                    event.Time = 0;
                    event.EndTime = 0;
                    pfstate->Events[0] = event;
                    pfstate->Events[1].Tracks = 0;
                }
            }
        }
    }
}

// Sends the tracks a mask selects to a node.
int PATH_branchto(int tracks, int node, signed char immediate)
{
    if (!inited || pflock >= 0) {
        return PATHERR_NOTREADY;
    }
    postBranch(tracks, node, immediate);
    pfstate = 0;
    pflock = -1;
    return 0;
}

// Closes the first track a handle selects, frees its project when it was the last one, and shuts the player down when
// nothing is left. Returns the closed track.
int PATH_destroy(int trackhandle)
{
    PATHTRACK* track = 0;
    int i;
    int left;
    if (!inited || pflock >= 0) {
        return 0;
    }
    for (i = 0; i < PATH_MAXPROJECTS; i++) {
        if ((trackhandle & PROJECTBIT(i)) && PATHI_switchproject(i) >= 0) {
            int j;
            for (j = 0; j < PATH_MAXTRACKS; j++) {
                track = pfstate->Tracks[j];
                if (track && ((trackhandle >> j) & 1)) {
                    int player = track->Sound;
                    pfstate->Tracks[j] = 0;
                    pathxSND_close(player);
                    if (PATH_numtracks(PROJECTBIT(i)) == 0) {
                        pfstate->Map = 0;
                    }
                    i = PATH_MAXPROJECTS;
                    break;
                }
            }
        }
    }
    left = PATH_numtracks(PATH_ALLPROJECTS);
    if (inited && left == 0) {
        pathxSND_destroy();
    }
    pfstate = 0;
    pflock = -1;
    return track != 0;
}

// Pauses or resumes the tracks a mask selects; -1 also pauses the whole library.
void PATH_pause(int tracks, signed char pause)
{
    int i;
    if (!inited || pflock >= 0) {
        return;
    }
    if ((unsigned int)tracks == 0xFFFFFFFF) {
        paused = pause;
    }
    for (i = 0; i < PATH_MAXPROJECTS; i++) {
        if ((tracks & PROJECTBIT(i)) && PATHI_switchproject(i) >= 0) {
            int j;
            for (j = 0; j < PATH_MAXTRACKS; j++) {
                PATHTRACK* track = pfstate->Tracks[j];
                if (track && ((tracks >> j) & 1)) {
                    pathxSND_pause(track->Sound, pause);
                    track->Paused = pause;
                }
            }
        }
    }
    pfstate = 0;
    pflock = -1;
}

// Stops every track of the projects a mask selects.
void PATH_stop(int tracks)
{
    int i;
    if (!inited || pflock >= 0) {
        return;
    }
    for (i = 0; i < PATH_MAXPROJECTS; i++) {
        if ((tracks & PROJECTBIT(i)) && PATHI_switchproject(i) >= 0) {
            int j;
            for (j = 0; j < PATH_MAXTRACKS; j++) {
                PATHTRACK* track = pfstate->Tracks[j];
                if (track) {
                    pathxSND_stop(track->Sound);
                    track->Levels[0].Node = -1;
                }
            }
        }
    }
    pfstate = 0;
    pflock = -1;
}

// Sets the volume percent of the tracks a mask selects; -1 also sets it for new tracks.
void PATH_volume(int tracks, signed char scale)
{
    int i;
    if (!inited || pflock >= 0) {
        return;
    }
    if (scale > 100) {
        scale = 100;
    }
    if (scale < 0) {
        scale = 0;
    }
    if ((unsigned int)tracks == 0xFFFFFFFF) {
        volscale = scale;
    }
    for (i = 0; i < PATH_MAXPROJECTS; i++) {
        if ((tracks & PROJECTBIT(i)) && PATHI_switchproject(i) >= 0) {
            int j;
            for (j = 0; j < PATH_MAXTRACKS; j++) {
                PATHTRACK* track = pfstate->Tracks[j];
                if (track && ((tracks >> j) & 1)) {
                    track->Volume = scale;
                    pathxSND_setvolume(track->Sound, track->Levels[0].Level * scale / 100);
                }
            }
        }
    }
    pfstate = 0;
    pflock = -1;
}

// Fades the tracks a mask selects to a level, which their volume percents scale.
void PATH_fade(int tracks, int volume, int milliseconds)
{
    int i;
    if (!inited || pflock >= 0) {
        return;
    }
    for (i = 0; i < PATH_MAXPROJECTS; i++) {
        if ((tracks & PROJECTBIT(i)) && PATHI_switchproject(i) >= 0) {
            int j;
            for (j = 0; j < PATH_MAXTRACKS; j++) {
                PATHTRACK* track = pfstate->Tracks[j];
                if (track && ((tracks >> j) & 1)) {
                    pathxSND_fade(track->Sound, volume * track->Volume / 100, milliseconds);
                }
            }
        }
    }
    pfstate = 0;
    pflock = -1;
}

PATHPROJECT* pfstate = 0;
void (*songprogress)(int project, int node) = 0;
signed char inited = 0;
signed char paused = 0;
signed char volscale = 100;
signed char pflock = -1;
// Nothing refers to these.
int D_003495D4 = 0;
int D_003495D8[2] = { 0 };
PATHPROJECT pfstates[4] = { { 0 } };
static char pathlibauthortext[] = "PATHAUTH:  Barton Jaques, Friday 12:14PM May 25, 2001, v11S";
char* pathlibauthor = pathlibauthortext;
// Nothing refers to these.
int D_00349D34 = 0;
int D_00349D38[2] = { 0 };

} // namespace ssx::online::tricky::sound
