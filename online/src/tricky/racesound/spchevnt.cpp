// Copied from SSX Tricky's decomp (lib/spch/spchevnt.cpp): changed only to run in SSX Online (// ONLINE:).
#include "spch_internal.h"

namespace ssx::online::tricky::sound {
extern int gAddEventStatus;
extern int gSPCHPlayStatus;

// The events that may follow one. Descriptive name.
struct FollowList {
    int count;
    unsigned short* ids;
};

// The parameter that a phrase has posted, and its value as a bit. Descriptive names.
int gSpchPostedParm = -1;
int gSpchPostedMask = 0;

VoxEvent* iSPCH_SearchEventDat(VoxDat* dat, unsigned int id)
{
    VoxEvent* event;
    int count = dat->count;
    int i;

    for (i = 0; i < count; i++) {
        event = ps2_ptr_cast<VoxEvent*>(ps2_ptr_cast<char*>(dat) + dat->index[i] * 4);
        if (event->id == id) {
            return event;
        }
    }
    return 0;
}

int iSPCH_FindEventDatInfo(EventKey* key, EventDat** out)
{
    EventDat* entry = gEventDats;
    int found = 0;
    int i;

    i = 0;
    do {
        if (entry->bank != 0 && entry->bank->datId == key->datId && entry->bank->Unknown08 == key->Unknown03) {
            *out = entry;
            found = 1;
            break;
        }
        i++;
        entry++;
    } while (i < SPCH_MAXEVENTDATS);
    return found;
}

VoxEvent* iSPCH_FindEvent(EventKey* key)
{
    EventDat* entry;
    VoxEvent* result = 0;

    if (iSPCH_FindEventDatInfo(key, &entry)) {
        result = iSPCH_SearchEventDat(entry->bank, key->id);
    }
    return result;
}

int iSPCH_FindEventChannel(EventKey* key, int* channel)
{
    EventDat* entry;
    int found = 0;

    if (iSPCH_FindEventDatInfo(key, &entry)) {
        *channel = entry->channel;
        found = 1;
    }
    return found;
}

int iSPCH_GetDatID(EventKey* key, int* datId)
{
    EventDat* entry;
    int found = 0;

    if (iSPCH_FindEventDatInfo(key, &entry)) {
        *datId = entry->bank->datId;
        found = 1;
    }
    return found;
}

void iSPCH_InitEventDat(void)
{
    EventDat* entry = gEventDats;
    for (int i = SPCH_MAXEVENTDATS - 1; i >= 0; i--) {
        entry->bank = 0;
        entry->channel = 0;
        entry++;
    }
}

int iSPCH_GetFilterLength(EventKey* key)
{
    EventDat* entry;
    int result = 0;

    if (iSPCH_FindEventDatInfo(key, &entry)) {
        result = entry->bank->filterLength;
    }
    return result;
}

void iSPCH_InitEventQueue(void)
{
    int i;
    int j;

    for (i = 0; i < SPCH_MAXCHANNELS; i++) {
        gVoxEvents.counts[i] = 0;
        gVoxEvents.lastlinked[i] = -1;
        gVoxEvents.last[i] = -1;
    }
    gVoxEvents.urgent = 0;
    for (i = 0; i < SPCH_MAXEVENTS; i++) {
        gVoxEvents.events[i].active = 0;
        gVoxEvents.events[i].subtime = 0;
        gVoxEvents.events[i].time = 0;
        gVoxEvents.events[i].event = 0;
        gVoxEvents.events[i].channel = 0xFF;
        for (j = SPCH_MAXPARMS - 1; j >= 0; j--) {
            gVoxEvents.events[i].data[j] = 0;
        }
    }
    gLastTick = 0;
    gLastSubTick = 0;
}

// A place in the queue for an event: a free one, that of an event that has timed out, or that of one of the same channel
// with a level that isn't higher. An event that is linked to the channel's last one doesn't take that one's place.
int iSPCH_FindEventSlot(unsigned int level, int channel, int linked)
{
    int result = -1;
    int skip = -1;
    unsigned int now;
    int i;

    for (i = 0; i < SPCH_MAXEVENTS; i++) {
        if (gVoxEvents.events[i].active == 0) {
            result = i;
            return result;
        }
    }
    if (linked) {
        skip = gVoxEvents.last[channel];
    }
    now = SPCHEXT_gettick();
    for (i = 0; i < SPCH_MAXEVENTS; i++) {
        if (gVoxEvents.events[i].linked == 0) {
            unsigned int timeout = gVoxEvents.events[i].event->timeout;
            if (timeout != 0 && timeout < now - gVoxEvents.events[i].time && skip != i) {
                iSPCH_ClearEvent(i);
                result = i;
                return result;
            }
        }
    }
    for (i = 0; i < SPCH_MAXEVENTS; i++) {
        if (gVoxEvents.events[i].linked == 0) {
            unsigned int other;
            unsigned int eventLevel = gVoxEvents.events[i].event->level;
            other = gVoxEvents.events[i].channel;
            if (!(level < eventLevel) && other == channel && i != skip) {
                gVoxEvents.events[i].active = 0;
                result = i;
                gVoxEvents.counts[other]--;
                break;
            }
        }
    }
    return result;
}

int iSPCH_CheckLastEventIndex(int index)
{
    int ok = (unsigned int)gVoxEvents.lastlinked[index] < SPCH_MAXEVENTS;

    if ((unsigned int)gVoxEvents.last[index] >= SPCH_MAXEVENTS) {
        ok = 0;
    }
    return ok;
}

// Queues an event; data has its key and its parameters. An event of a lower priority isn't always taken.
int iSPCH_AddEvent(int* data)
{
    EventKey key;
    int channel;
    int ok = 0;
    int prev = -1;
    int last = -1;

    if (gAddEventStatus == 0) {
        VoxEvent* rec;

        gAddEventStatus = 1;
        key = *ps2_ptr_cast<EventKey*>(data);
        rec = iSPCH_FindEvent(&key);
        if (rec != 0 && iSPCH_FindEventChannel(&key, &channel)) {
            int linked = (rec->flags >> VOXEVENT_LINKED) & 1;
            int level;
            int index;
            unsigned int now;
            int i;

            if (linked) {
                if (!iSPCH_CheckLastEventIndex(channel)) {
                    gAddEventStatus = 0;
                    return ok;
                }
                last = gVoxEvents.last[channel];
                prev = gVoxEvents.lastlinked[channel];
                level = gVoxEvents.events[last].event->level;
            } else {
                if (rec->priority < iSPCH_Rand(100, -1)) {
                    gAddEventStatus = 0;
                    return ok;
                }
                level = rec->level;
            }
            index = iSPCH_FindEventSlot(level, channel, linked);
            if (index < 0) {
                if (linked) {
                    iSPCH_ClearEvent(last);
                }
                gAddEventStatus = 0;
                return ok;
            }
            now = SPCHEXT_gettick();
            if (now == gLastTick) {
                gLastSubTick++;
            } else {
                gLastSubTick = 0;
            }
            gLastTick = now;
            gVoxEvents.events[index].event = rec;
            gVoxEvents.events[index].channel = channel;
            gVoxEvents.events[index].subtime = gLastSubTick;
            gVoxEvents.events[index].time = now;
            gVoxEvents.events[index].next = -1;
            gVoxEvents.events[index].linked = linked;
            if (linked) {
                gVoxEvents.events[prev].next = index;
            }
            for (i = 0; i < SPCH_MAXPARMS; i++) {
                gVoxEvents.events[index].data[i] = data[i];
            }
            if (!linked) {
                gVoxEvents.counts[channel]++;
            }
            gVoxEvents.events[index].active = 1;
            gVoxEvents.lastlinked[channel] = index;
            if (!linked) {
                gVoxEvents.last[channel] = index;
            }
            ok = 1;
        }
    }
    gAddEventStatus = 0;
    return ok;
}

void SPCH_AddEventV(int first, int count, ...)
{
    int args[SPCH_MAXPARMS];
    int* next;
    va_list ap;

    args[0] = first;
    va_start(ap, count);
    if (count > 0) {
        next = &args[1];
        do {
            count--;
            *next++ = va_arg(ap, int);
        } while (count != 0);
    }
    va_end(ap);
    iSPCH_AddEvent(args);
}

void iSPCH_InitFollowData(FollowList* list)
{
    list->count = 0;
    list->ids = 0;
}

int iSPCH_EventInFollowGroup(unsigned short id, FollowList* list)
{
    int found = 0;
    int i;

    for (i = 0; i < list->count; i++) {
        if (list->ids[i] == id) {
            found = 1;
            break;
        }
    }
    return found;
}

// The best waiting event of a channel (highest level, then newest), only from the follow list when one is given.
int iSPCH_ChooseEventSearch(FollowList* follow, int channel)
{
    unsigned int now;
    int i;
    unsigned int bestAge = 0xFFFFFFFF;
    int bestLevel;
    int best;
    unsigned int bestSub;

    best = -1;
    bestLevel = 0;
    bestSub = 0;

    now = SPCHEXT_gettick() + gPreLoadTicks;
    for (i = 0; i < SPCH_MAXEVENTS; i++) {
        if (gVoxEvents.events[i].active != 0 && gVoxEvents.events[i].channel == channel && gVoxEvents.events[i].linked == 0) {
            VoxEvent* rec = gVoxEvents.events[i].event;
            int timedOut = 0;
            int locked = 0;
            int listed = 1;
            unsigned int age;

            if (follow != 0) {
                listed = iSPCH_EventInFollowGroup(rec->id, follow);
            }
            age = now - gVoxEvents.events[i].time;
            if (rec->timeout != 0 && rec->timeout < age) {
                timedOut = 1;
            }
            if (gFilterSetting[channel] == SPCHFILTER_LIMIT && (rec->flags & (1 << VOXEVENT_FILTERED))) {
                // Whether the event's level is below the one its bank sets.
                EventKey key;
                EventDat* entry;
                int below = 0;

                key = *ps2_ptr_cast<EventKey*>(gVoxEvents.events[i].data);
                if (iSPCH_FindEventDatInfo(&key, &entry)) {
                    if (rec->level < entry->bank->level) {
                        below = 1;
                    }
                }
                locked = below;
            }
            if (timedOut) {
                iSPCH_ClearEvent(i);
            } else if (listed && !locked) {
                if (bestLevel < rec->level) {
                    best = i;
                    bestAge = age;
                    bestLevel = rec->level;
                    bestSub = gVoxEvents.events[best].subtime;
                } else if (rec->level == bestLevel) {
                    if (age < bestAge || (age == bestAge && bestSub < gVoxEvents.events[i].subtime)) {
                        best = i;
                        bestAge = age;
                        bestSub = gVoxEvents.events[best].subtime;
                    }
                }
            }
        }
    }
    return best;
}

// The next event of a channel. One that may follow the event that was played last comes first.
int iSPCH_ChooseEvent(int channel)
{
    FollowList follow;
    int listed = 0;
    int event;

    iSPCH_InitFollowData(&follow);
    if (gVoxInGame[channel].id != 0xFFFF) {
        VoxEvent* rec =
            iSPCH_FindEvent(ps2_ptr_cast<EventKey*>(&gVoxInGame[channel]));

        if (rec != 0) {
            int found = 0;

            if ((rec->flags >> VOXEVENT_FOLLOW) & 1) {
                // The follow list is behind the sentences, the rules and the context data.
                unsigned char* list = ps2_ptr_cast<unsigned char*>(rec) + (((rec->numsentences * 2 + 3) & 0xFFFFFFFC) + 0xC);
                list += (rec->numrules * 3 + 3) & ~3;

                found = 1;
                if ((rec->flags >> VOXEVENT_CONTEXT) & 1) {
                    list += (rec->numsentences * 2 + 7) & 0xFFFFFFFC;
                }
                follow.count = list[0];
                follow.ids = ps2_ptr_cast<unsigned short*>(list + 2);
            }
            listed = found;
        }
    }
    if (listed) {
        event = iSPCH_ChooseEventSearch(&follow, channel);
    } else {
        event = iSPCH_ChooseEventSearch(0, channel);
    }
    if (listed && event < 0) {
        event = iSPCH_ChooseEventSearch(0, channel);
    }
    return event;
}

void SPCH_ClearEventQueue(void)
{
    int i;
    for (i = 0; i < SPCH_MAXEVENTS; i++) {
        if (gVoxEvents.events[i].active) {
            gVoxEvents.events[i].active = 0;
            gVoxEvents.counts[gVoxEvents.events[i].channel]--;
        }
    }
    for (i = 0; i < SPCH_MAXCHANNELS; i++) {
        if (gVoxEvents.counts[i]) {
            gVoxEvents.counts[i] = 0;
        }
    }
    iSPCH_InitInGame();
}

int SPCH_GetEventCount(int channel)
{
    return gVoxEvents.counts[channel];
}

void iSPCH_ClearEvent(unsigned int index)
{
    int channel;
    int next = -1;

    if (index < SPCH_MAXEVENTS) {
        if (gVoxEvents.events[index].linked == 0) {
            channel = gVoxEvents.events[index].channel;
            gVoxEvents.events[index].active = 0;
            if (index == gVoxEvents.last[channel]) {
                gVoxEvents.last[channel] = -1;
            }
            if (index == gVoxEvents.lastlinked[channel]) {
                gVoxEvents.lastlinked[channel] = -1;
            }
            next = gVoxEvents.events[index].next;
            while (next != -1) {
                if ((unsigned int)next >= SPCH_MAXEVENTS) {
                    break;
                }
                if (gVoxEvents.events[next].linked != 0 && gVoxEvents.events[next].active != 0) {
                    if (next == gVoxEvents.lastlinked[channel]) {
                        gVoxEvents.lastlinked[channel] = -1;
                    }
                    gVoxEvents.events[next].active = 0;
                    next = gVoxEvents.events[next].next;
                } else {
                    next = -1;
                }
            }
            if (gVoxEvents.events[index].linked == 0) {
                gVoxEvents.counts[channel]--;
            }
            if (gVoxEvents.counts[channel] < 0) {
                gVoxEvents.counts[channel] = 0;
            }
        }
    }
}

// Drops the events of a channel that are older than the given one, unless they ask to be kept.
void iSPCH_ClearOldEvents(int index)
{
    unsigned int age;
    unsigned int channel;
    unsigned int sub;
    int i;

    age = gVoxEvents.events[index].time;
    channel = gVoxEvents.events[index].channel;
    sub = gVoxEvents.events[index].subtime;
    gVoxEvents.urgent = 0;
    for (i = 0; i < SPCH_MAXEVENTS; i++) {
        if (i == index) {
            continue;
        }
        if (!gVoxEvents.events[i].active || gVoxEvents.events[i].channel != channel || gVoxEvents.events[i].linked != 0) {
            continue;
        }
        unsigned int otherAge = gVoxEvents.events[i].time;
        unsigned int otherSub = gVoxEvents.events[i].subtime;
        if (otherAge < age || (otherAge == age && otherSub < sub)) {
            if (((gVoxEvents.events[i].event->flags >> VOXEVENT_KEEP) & 1) == 0) {
                iSPCH_ClearEvent(i);
            }
        } else if (gVoxEvents.events[i].event->priority == 100) {
            if (gVoxEvents.events[i].channel == channel) {
                gVoxEvents.urgent = 1;
            }
        }
    }
}

int iSPCH_Callback_EventRule(int key)
{
    int result = 1;

    if (gCallbacks.eventRule != 0) {
        result = gCallbacks.eventRule(key);
    }
    return result;
}

void SPCH_PlayLastEvent(int index)
{
    if (iSPCH_CheckLastEventIndex(index)) {
        int last = gVoxEvents.last[index];
        iSPCH_InitSentenceChoice();
        int chosen = iSPCH_ChooseSingleSentence(last);
        iSPCH_ClearEvent(last);
        if (chosen) {
            iSPCH_PlayChosen(index);
        }
    }
}

int SPCH_Play(int channel)
{
    int result = 0;

    if (!gSPCHPlayStatus) {
        gSPCHPlayStatus = 1;
        if (iSPCH_OneChosen(channel)) {
            result = iSPCH_PlayChosen(channel);
        } else if (SPCH_Choose(channel)) {
            result = iSPCH_PlayChosen(channel);
        }
    }
    gSPCHPlayStatus = 0;
    return result;
}

void SPCH_PlaySpeech(void)
{
    SPCH_Play(0);
}

int SPCH_Choose(int channel)
{
    int done = 0;
    int result = 0;

    if (gVoxEvents.counts[channel] != 0) {
        int event;
        int next;

        do {
            EventKey key;

            event = iSPCH_ChooseEvent(channel);
            if (event < 0) {
                return result;
            }
            key = *ps2_ptr_cast<EventKey*>(gVoxEvents.events[event].data);
            if (iSPCH_Callback_EventRule(0) == 1) {
                done = 1;
            } else {
                iSPCH_ClearEvent(event);
            }
        } while (!done);
        iSPCH_ClearOldEvents(event);
        next = event;
        iSPCH_InitSentenceChoice();
        do {
            result = iSPCH_ChooseSingleSentence(next);
            next = gVoxEvents.events[next].next;
        } while (next != -1 && result != 0);
        iSPCH_ClearEvent(event);
    }
    return result;
}

int SPCH_ChooseSpeech(void)
{
    return SPCH_Choose(0);
}

void SPCH_SetFilter(int filter, int channel)
{
    gFilterSetting[channel] = filter;
}

void SPCH_GetEventDatInfo(VoxDat* bank, int* unknown08, int* datId)
{
    *unknown08 = bank->Unknown08;
    *datId = bank->datId;
}

void iSPCH_PostParm(int parm, int mask)
{
    gSpchPostedParm = parm;
    gSpchPostedMask = mask;
}

int iSPCH_GetPostedParm(int parm)
{
    int result = 0;

    if (gSpchPostedParm == parm) {
        result = gSpchPostedMask;
    }
    return result;
}

void iSPCH_ClearPostedParm(void)
{
    gSpchPostedParm = -1;
    gSpchPostedMask = 0;
}

int gAddEventStatus = 0; // iSPCH_AddEvent is running
int gSPCHPlayStatus = 0; // SPCH_Play is running

} // namespace ssx::online::tricky::sound
