// Copied from SSX (2000)'s decomp (lib/spch/spchevnt.cpp): changed only to run in SSX Online (// ONLINE:).
#include "spch_internal.h"

namespace ssx::online::ssx1::sound {
extern unsigned int gLastTick;
extern unsigned short gLastSubTick;

// The events that may follow one. Descriptive name.
struct FollowList {
    int count;
    unsigned short* ids;
};

// Splits an event key into the datId of its file and the event's number there.
void iSPCH_SplitEventKey(int key, int* bank, int* event)
{
    *bank = (key >> 13) & 7;
    *event = key & 0x1FFF;
}

int iSPCH_MakeEventKey(int bank, int event)
{
    return (bank << 13) | (event & 0x1FFF);
}

unsigned short* iSPCH_SearchEventDat(VoxDat* dat, unsigned int id)
{
    unsigned short* record;
    int count = dat->count;
    int i;

    for (i = 0; i < count; i++) {
        record = ps2_ptr_cast<unsigned short*>(ps2_ptr_cast<char*>(dat) + dat->index[i] * 4);
        if (*record == id) {
            return record;
        }
    }
    return 0;
}

// The file with this datId among those that have been added.
int iSPCH_FindEventDatInfo(int bank, EventDat** out)
{
    int found = 0;

    for (int i = 0; i < SPCH_MAXEVENTDATS; i++) {
        if (gEventDats[i].bank != 0 && gEventDats[i].bank->datId == bank) {
            *out = &gEventDats[i];
            found = 1;
            break;
        }
    }
    return found;
}

// The event of a key, in whichever file has it, or 0.
unsigned short* iSPCH_FindEvent(int key)
{
    int bank;
    int event;
    EventDat* entry;
    unsigned short* result = 0;

    iSPCH_SplitEventKey(key, &bank, &event);
    if (iSPCH_FindEventDatInfo(bank, &entry)) {
        result = iSPCH_SearchEventDat(entry->bank, key);
    }
    return result;
}

// The channel that an event's file was added for.
int iSPCH_GetEventDatValue(int key, int* out)
{
    int bank;
    int event;
    EventDat* entry;
    int found = 0;

    iSPCH_SplitEventKey(key, &bank, &event);
    if (iSPCH_FindEventDatInfo(bank, &entry)) {
        *out = entry->channel;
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

// The time that an event's sentences have to stay below with SPCHFILTER_LIMIT.
int iSPCH_GetFilterLength(int key)
{
    int bank;
    int event;
    EventDat* entry;
    int result = 0;

    iSPCH_SplitEventKey(key, &bank, &event);
    if (iSPCH_FindEventDatInfo(bank, &entry)) {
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

// A place in the queue for an event: a free one, that of an event that has timed out, or that of one of the same
// channel with a level that isn't higher. An event that is linked to the channel's last one doesn't take that
// one's place.
int iSPCH_FindEventSlot(unsigned int level, int channel, int linked)
{
    int result = -1;
    int skip = -1;
    unsigned int now;
    int i;

    for (i = 0; i < SPCH_MAXEVENTS; i++) {
        if (gVoxEvents.events[i].active == 0) {
            result = i;
            goto done;
        }
    }
    if (linked) {
        skip = gVoxEvents.last[channel];
    }
    now = spchGetTick();
    for (i = 0; i < SPCH_MAXEVENTS; i++) {
        if (gVoxEvents.events[i].linked == 0) {
            unsigned int t = gVoxEvents.events[i].event->timeout;
            if (t != 0 && t < now - gVoxEvents.events[i].time && skip != i) {
                iSPCH_ClearEvent(i);
                result = i;
                goto done;
            }
        }
    }
    for (i = 0; i < SPCH_MAXEVENTS; i++) {
        if (gVoxEvents.events[i].linked == 0) {
            unsigned int vs;
            unsigned int lv = gVoxEvents.events[i].event->level;
            vs = gVoxEvents.events[i].channel;
            if (!(level < lv) && vs == channel && i != skip) {
                gVoxEvents.events[i].active = 0;
                result = i;
                gVoxEvents.counts[vs]--;
                break;
            }
        }
    }
done:
    return result;
}

// Whether the channel has an event that another one can be linked to.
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
    int key;
    int channel;
    int ok = 0;
    int prev = -1;
    int last = -1;

    {
        VoxEvent* rec;

        key = data[0];
        rec = ps2_ptr_cast<VoxEvent*>(iSPCH_FindEvent(key));
        if (rec != 0 && iSPCH_GetEventDatValue(key, &channel)) {
            int linked = (rec->flags >> VOXEVENT_LINKED) & 1;
            int level;
            int index;
            unsigned int now;
            int i;

            if (linked) {
                if (!iSPCH_CheckLastEventIndex(channel)) {
                    goto done;
                }
                last = gVoxEvents.last[channel];
                prev = gVoxEvents.lastlinked[channel];
                level = gVoxEvents.events[last].event->level;
            } else {
                if (rec->priority < iSPCH_Rand(100, -1)) {
                    goto done;
                }
                level = rec->level;
            }
            index = iSPCH_FindEventSlot(level, channel, linked);
            if (index < 0) {
                if (linked) {
                    iSPCH_ClearEvent(last);
                }
                goto done;
            }
            now = spchGetTick();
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
            gVoxEvents.events[index].linked = linked;
            gVoxEvents.events[index].next = -1;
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
done:
    return ok;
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

    now = spchGetTick() + gPreLoadTicks;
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
            if (gFilterSetting == SPCHFILTER_LIMIT && (rec->flags & (1 << VOXEVENT_FILTERED))) {
                // Whether the event's level is below the one its bank sets.
                int bank;
                int event;
                EventDat* entry;
                int below = 0;

                iSPCH_SplitEventKey(rec->id, &bank, &event);
                if (iSPCH_FindEventDatInfo(bank, &entry)) {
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
    int listed;
    int event = -1;

    iSPCH_InitFollowData(&follow);
    listed = 0;
    if (gVoxInGame[channel].id != -1) {
        VoxEvent* rec =
            ps2_ptr_cast<VoxEvent*>(iSPCH_FindEvent(gVoxInGame[channel].id));

        if (rec != 0) {
            int found = 0;

            if ((rec->flags >> VOXEVENT_FOLLOW) & 1) {
                unsigned char* p = ps2_ptr_cast<unsigned char*>(rec) + (((rec->numsentences * 2 + 3) & ~3) + 0xC);
                p += (rec->numrules * 2 + 3) & ~3;

                found = 1;
                if ((rec->flags >> VOXEVENT_CONTEXT) & 1) {
                    p += (rec->numsentences * 2 + 7) & ~3;
                }
                follow.count = *ps2_ptr_cast<unsigned short*>(p);
                follow.ids = ps2_ptr_cast<unsigned short*>(p + 2);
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

// Drops every event, and forgets which was played last.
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

int SPCH_GetEventCount(int index)
{
    return gVoxEvents.counts[index];
}

// Drops an event and those that are linked to it.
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

// Asks the game whether an event may still be played; 1 when it hasn't given a callback.
int iSPCH_Callback_EventRule(int a)
{
    int result = 1;

    if (gEventRuleCallback != 0) {
        result = gEventRuleCallback(a);
    }
    return result;
}

// Plays the sentences that are chosen for a channel, or chooses some first. Returns the number of phrases.
int SPCH_Play(int channel)
{
    int result = 0;

    if (iSPCH_OneChosen(channel)) {
        return iSPCH_PlayChosen(channel);
    }
    if (SPCH_Choose(channel)) {
        result = iSPCH_PlayChosen(channel);
    }
    return result;
}

void SPCH_PlaySpeech(void)
{
    SPCH_Play(0);
}

// Chooses the sentences of a channel's next event and of the ones linked to it. Returns 0 when there is nothing to
// say.
int SPCH_Choose(int channel)
{
    int result = 0;
    int done = 0;

    if (gVoxEvents.counts[channel] != 0) {
        int event;
        int next;

        do {
            event = iSPCH_ChooseEvent(channel);
            if (event < 0) {
                goto end;
            }
            if (iSPCH_Callback_EventRule(gVoxEvents.events[event].data[0]) == 1) {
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
end:
    return result;
}

int SPCH_ChooseSpeech(void)
{
    return SPCH_Choose(0);
}

void SPCH_SetFilter(int setting)
{
    gFilterSetting = setting;
}

// The unit's initialised data (retail's values; scripts/check_data.py compares them).
EventDat gEventDats[SPCH_MAXEVENTDATS] = { 0 };

VoxEvents gVoxEvents = { 0 };

VoxInGame gVoxInGame[SPCH_MAXCHANNELS] = { 0 };

// The unit's small variables.
int gFilterSetting = SPCHFILTER_NONE;
int gPreLoadTicks = 0;
unsigned int gLastTick = 0;
unsigned short gLastSubTick = 0;

} // namespace ssx::online::ssx1::sound
