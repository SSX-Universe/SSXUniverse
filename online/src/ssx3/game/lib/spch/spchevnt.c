// Copied from SSX 3 (the decomp's src/lib/spch/spchevnt.c).
#include "lib/spch/spchpriv.h"
#include <stdarg.h>

unsigned short* iSPCH_FindEvent(EventSpec* key) {
    UnkBankEntry* entry;
    unsigned short* result = 0;

    if (UnkBank_find(key, &entry)) {
        result = UnkBank_findRecord(entry->bank, key->id);
    }
    return result;
}

extern int gLastTick;   /* gp+0x1750 */
extern unsigned short gLastSubTick; /* gp+0x1754 */

void iSPCH_InitEventQueue(void) {
    int i;
    int j;

    for (i = 0; i < 8; i++) {
        gVoxEvents.counts[i] = 0;
        gVoxEvents.a[i] = -1;
        gVoxEvents.b[i] = -1;
    }
    gVoxEvents.stolen = 0;
    for (i = 0; i < 16; i++) {
        gVoxEvents.voices[i].active = 0;
        gVoxEvents.voices[i].sub = 0;
        gVoxEvents.voices[i].age = 0;
        gVoxEvents.voices[i].sound = 0;
        gVoxEvents.voices[i].slot = 0xFF;
        for (j = 19; j >= 0; j--) {
            gVoxEvents.voices[i].data[j] = 0;
        }
    }
    gLastTick = 0;
    gLastSubTick = 0;
}

unsigned int SPCHEXT_gettick(void);
void iSPCH_ClearEvent(unsigned int index);

int iSPCH_FindEventSlot(unsigned int level, int slot, int flag) {
    int result = -1;
    int skip = -1;
    unsigned int now;
    int i;

    for (i = 0; i < 16; i++) {
        if (gVoxEvents.voices[i].active == 0) {
            result = i;
            goto end;
        }
    }
    if (flag) {
        skip = gVoxEvents.b[slot];
    }
    now = SPCHEXT_gettick();
    for (i = 0; i < 16; i++) {
        if (gVoxEvents.voices[i].busy == 0) {
            unsigned int t = gVoxEvents.voices[i].sound->timeout;
            if (t != 0 && t < now - gVoxEvents.voices[i].age && skip != i) {
                iSPCH_ClearEvent(i);
                result = i;
                goto end;
            }
        }
    }
    for (i = 0; i < 16; i++) {
        if (gVoxEvents.voices[i].busy == 0) {
            unsigned int vs;
            unsigned int lv = gVoxEvents.voices[i].sound->level;
            vs = gVoxEvents.voices[i].slot;
            if (!(level < lv) && vs == slot && i != skip) {
                gVoxEvents.voices[i].active = 0;
                result = i;
                gVoxEvents.counts[vs]--;
                goto end;
            }
        }
    }
end:
    return result;
}

extern int gLastTick;            /* gp+0x1750 */
extern unsigned short gLastSubTick; /* gp+0x1754 */
extern int gAddEventStatus;            /* gp+0x1758: re-entry guard */

int iSPCH_FindEventSlot(unsigned int level, int slot, int flag);

/* iSPCH_FindEventDatInfo in indexed form, as it was inlined here (spchpriv.h's pointer form keeps one induction pointer; retail has two). */
static __inline int UnkBank_find2(EventSpec* key, UnkBankEntry** out) {
    int found = 0;
    int i;

    for (i = 0; i < 8; i++) {
        if (gEventDats[i].bank != 0 && gEventDats[i].bank->b9 == key->b2 && gEventDats[i].bank->b8 == key->b3) {
            *out = &gEventDats[i];
            found = 1;
            break;
        }
    }
    return found;
}

/* iSPCH_FindEventChannel, inlined. */
static __inline int UnkBank_value(EventSpec* key, int* value) {
    UnkBankEntry* entry;
    int result = 0;

    if (UnkBank_find2(key, &entry)) {
        result = 1;
        *value = entry->value;
    }
    return result;
}

/* 97.40%: same behaviour; retail's level is a second test on linked after the if/else, resolved on the unlinked
   path. See docs/problematic_functions.md. */
int iSPCH_AddEvent(int* data) {
    EventSpec key;
    VoxEvent* rec;
    int slot;
    int linked;
    int v;
    int i;
    unsigned int now;
    int ok = 0;
    int prev = -1;
    int last = -1;

    if (gAddEventStatus == 0) {
        gAddEventStatus = 1;
        key = *(EventSpec*)data;
        rec = (VoxEvent*)iSPCH_FindEvent(&key);
        if (rec != 0) {
            VoxEvent* src;
            if (!UnkBank_value(&key, &slot)) {
                goto end;
            }
            linked = (rec->flags >> 5) & 1;
            if (linked) {
                unsigned int aa = gVoxEvents.a[slot];
                unsigned int bb = gVoxEvents.b[slot];
                int good = aa < 16;
                if (bb >= 16) {
                    good = 0;
                }
                if (!good) {
                    goto end;
                }
                last = bb;
                prev = aa;
                src = gVoxEvents.voices[last].sound;
            } else {
                if (rec->priority < iSPCH_Rand(100, -1)) {
                    goto end;
                }
                src = rec;
            }
            v = iSPCH_FindEventSlot(src->level, slot, linked);
            if (v < 0) {
                if (linked) {
                    iSPCH_ClearEvent(last);
                }
                goto end;
            }
            now = SPCHEXT_gettick();
            if (now == gLastTick) {
                gLastSubTick++;
            } else {
                gLastSubTick = 0;
            }
            gLastTick = now;
            gVoxEvents.voices[v].sound = rec;
            gVoxEvents.voices[v].slot = slot;
            gVoxEvents.voices[v].sub = gLastSubTick;
            gVoxEvents.voices[v].age = now;
            gVoxEvents.voices[v].next = -1;
            gVoxEvents.voices[v].busy = linked;
            if (linked) {
                gVoxEvents.voices[prev].next = v;
            }
            for (i = 0; i < 20; i++) {
                gVoxEvents.voices[v].data[i] = data[i];
            }
            if (!linked) {
                gVoxEvents.counts[slot]++;
            }
            gVoxEvents.voices[v].active = 1;
            gVoxEvents.a[slot] = v;
            if (!linked) {
                gVoxEvents.b[slot] = v;
            }
            ok = 1;
        }
    }
end:
    gAddEventStatus = 0;
    return ok;
}

void SPCH_AddEventV(int first, int count, ...) {
    int args[20];
    int* p;
    va_list ap;

    args[0] = first;
    va_start(ap, count);
    if (count > 0) {
        p = &args[1];
        do {
            count--;
            *p++ = va_arg(ap, int);
        } while (count != 0);
    }
    va_end(ap);
    iSPCH_AddEvent(args);
}

extern int gFilterSetting[];

typedef struct {
    int first;            /* 0x0 */
    unsigned short* rest; /* 0x4 */
} UnkVoiceArg;

typedef struct {
    char pad0[0x16];
    unsigned short level; /* 0x16 */
} UnkBankLevel;

int iSPCH_ChooseEventSearch(UnkVoiceArg* arg, int slot) {
    unsigned int now;
    int i;
    int best = -1;
    unsigned int bestAge = 0xFFFFFFFF;
    int bestLevel = 0;
    unsigned int bestSub = 0;

    now = SPCHEXT_gettick() + gPreLoadTicks;
    for (i = 0; i < 16; i++) {
        if (gVoxEvents.voices[i].active != 0 && gVoxEvents.voices[i].slot == slot && gVoxEvents.voices[i].busy == 0) {
            VoxEvent* s = gVoxEvents.voices[i].sound;
            int timedOut = 0;
            int locked = 0;
            int listed = 1;
            unsigned int age;

            if (arg != 0) {
                int found = 0;
                unsigned int id = *(unsigned short*)s;
                int j;
                for (j = 0; j < arg->first; j++) {
                    if (arg->rest[j] == id) {
                        found = 1;
                        break;
                    }
                }
                listed = found;
            }
            age = now - gVoxEvents.voices[i].age;
            if (s->timeout != 0 && s->timeout < age) {
                timedOut = 1;
            }
            if (gFilterSetting[slot] == 1 && (s->flags & 1)) {
                EventSpec key;
                UnkBankEntry* entry;
                int r = 0;
                key = *(EventSpec*)gVoxEvents.voices[i].data;
                if (UnkBank_find2(&key, &entry)) {
                    if (s->level < ((UnkBankLevel*)entry->bank)->level) {
                        r = 1;
                    }
                }
                locked = r;
            }
            if (timedOut) {
                iSPCH_ClearEvent(i);
            } else if (listed && !locked) {
                if (bestLevel < s->level) {
                    best = i;
                    bestAge = age;
                    bestLevel = s->level;
                    bestSub = gVoxEvents.voices[best].sub;
                } else if (s->level == bestLevel) {
                    if (age < bestAge || (age == bestAge && bestSub < gVoxEvents.voices[i].sub)) {
                        best = i;
                        bestAge = age;
                        bestSub = gVoxEvents.voices[best].sub;
                    }
                }
            }
        }
    }
    return best;
}

typedef struct {
    char pad0[6];
    unsigned char b6;      /* 0x6 */
    unsigned char lo : 4;  /* 0x7 */
    signed char hi : 4;
    char pad8[2];
    unsigned char bA;      /* 0xA: 0x10 = has data, 0x8 = skip a block */
} UnkRecordHead;

int iSPCH_ChooseEventSearch(UnkVoiceArg* arg, int index);

int iSPCH_ChooseEvent(int index) {
    UnkVoiceArg arg;
    int ok = 0;
    int r;

    arg.first = 0;
    arg.rest = 0;
    if (gVoxInGame[index].id != 0xFFFF) {
        UnkRecordHead* h = (UnkRecordHead*)iSPCH_FindEvent((EventSpec*)&gVoxInGame[index]);
        if (h != 0) {
            int found = 0;
            if ((h->bA >> 4) & 1) {
                unsigned char* p = (unsigned char*)h + (((h->b6 * 2 + 3) & 0xFFFFFFFC) + 0xC) + ((h->lo * 3 + 3) & ~3) +
                                   ((h->hi * 3 + 3) & ~3);
                found = 1;
                if ((h->bA >> 3) & 1) {
                    p += (h->b6 * 2 + 7) & 0xFFFFFFFC;
                }
                arg.first = p[0];
                arg.rest = (unsigned short*)(p + 2);
            }
            ok = found;
        }
    }
    if (ok) {
        r = iSPCH_ChooseEventSearch(&arg, index);
    } else {
        r = iSPCH_ChooseEventSearch(0, index);
    }
    if (ok && r < 0) {
        r = iSPCH_ChooseEventSearch(0, index);
    }
    return r;
}

void iSPCH_InitInGame(void);

void SPCH_ClearEventQueue(void) {
    int i;

    for (i = 0; i < 16; i++) {
        if (gVoxEvents.voices[i].active) {
            gVoxEvents.voices[i].active = 0;
            gVoxEvents.counts[gVoxEvents.voices[i].slot]--;
        }
    }
    for (i = 0; i < 8; i++) {
        gVoxEvents.b[i] = -1;
        gVoxEvents.a[i] = -1;
        if (gVoxEvents.counts[i] != 0) {
            gVoxEvents.counts[i] = 0;
        }
    }
    iSPCH_InitInGame();
}

void iSPCH_ClearEvent(unsigned int index) {
    int slot;
    int next = -1;

    if (index < 16) {
        if (gVoxEvents.voices[index].busy == 0) {
            slot = gVoxEvents.voices[index].slot;
            gVoxEvents.voices[index].active = 0;
            if (index == gVoxEvents.b[slot]) {
                gVoxEvents.b[slot] = -1;
            }
            if (index == gVoxEvents.a[slot]) {
                gVoxEvents.a[slot] = -1;
            }
            next = gVoxEvents.voices[index].next;
            while (next != -1) {
                if ((unsigned int)next >= 16) {
                    break;
                }
                if (gVoxEvents.voices[next].busy != 0 && gVoxEvents.voices[next].active != 0) {
                    if (next == gVoxEvents.a[slot]) {
                        gVoxEvents.a[slot] = -1;
                    }
                    gVoxEvents.voices[next].active = 0;
                    next = gVoxEvents.voices[next].next;
                } else {
                    next = -1;
                }
            }
            if (gVoxEvents.voices[index].busy == 0) {
                gVoxEvents.counts[slot]--;
            }
            if (gVoxEvents.counts[slot] < 0) {
                gVoxEvents.counts[slot] = 0;
            }
        }
    }
}

void iSPCH_ClearOldEvents(int index) {
    unsigned int age;
    unsigned int slot;
    unsigned int sub;
    unsigned int vage;
    unsigned int vsub;
    int i;

    age = gVoxEvents.voices[index].age;
    slot = gVoxEvents.voices[index].slot;
    sub = gVoxEvents.voices[index].sub;
    gVoxEvents.stolen = 0;
    for (i = 0; i < 16; i++) {
        if (i == index) {
            continue;
        }
        if (!gVoxEvents.voices[i].active || gVoxEvents.voices[i].slot != slot || gVoxEvents.voices[i].busy != 0) {
            continue;
        }
        vage = gVoxEvents.voices[i].age;
        vsub = gVoxEvents.voices[i].sub;
        if (vage < age || (vage == age && vsub < sub)) {
            if (!((gVoxEvents.voices[i].sound->flags >> 2) & 1)) {
                iSPCH_ClearEvent(i);
            }
        } else if (gVoxEvents.voices[i].sound->priority == 100) {
            if (gVoxEvents.voices[i].slot == slot) {
                gVoxEvents.stolen = 1;
            }
        }
    }
}

typedef struct {
    char b[4];
} UnkBytes4;

int iSPCH_ChooseEvent(int index);
void iSPCH_ClearOldEvents(int index);

int SPCH_Choose(int index) {
    int result = 0;
    int done = 0;
    int voice;
    int ok;
    int chain;
    UnkBytes4 tag;
    int (*callback)(UnkBytes4*);

    if (gVoxEvents.counts[index] != 0) {
        do {
            voice = iSPCH_ChooseEvent(index);
            if (voice < 0) {
                goto end;
            }
            ok = 1;
            tag = *(UnkBytes4*)gVoxEvents.voices[voice].data;
            callback = (int (*)(UnkBytes4*))gCallbacks[3];
            if (callback != 0) {
                ok = callback(&tag);
            }
            if (ok == 1) {
                done = 1;
            } else {
                iSPCH_ClearEvent(voice);
            }
        } while (!done);
        iSPCH_ClearOldEvents(voice);
        chain = voice;
        iSPCH_InitSentenceChoice();
        do {
            result = iSPCH_ChooseSingleSentence(chain);
            chain = gVoxEvents.voices[chain].next;
        } while (chain != -1 && result != 0);
        iSPCH_ClearEvent(voice);
    }
end:
    return result;
}

typedef struct {
    unsigned short c;
    unsigned char b;
    unsigned char a;
} UnkPacked;

int SPCH_MakeEventSpec(int a, int b, int c) {
    UnkPacked p;

    p.a = a;
    p.b = b;
    p.c = c;
    return *(int*)&p;
}

int SPCH_GetEventCount(int index) {
    return gVoxEvents.counts[index];
}

int SPCH_Play(int a) {
    int result = 0;

    if (gSPCHPlayStatus == 0) {
        gSPCHPlayStatus = 1;
        if (iSPCH_OneChosen(a) != 0 || SPCH_Choose(a) != 0) {
            result = iSPCH_PlayChosen(a);
        }
    }
    gSPCHPlayStatus = 0;
    return result;
}

void SPCH_PlayLastEvent(int index) {
    unsigned int a;
    unsigned int b;
    int ok;
    int valid;

    if (gSPCHPlayStatus == 0) {
        gSPCHPlayStatus = 1;
        a = gVoxEvents.a[index];
        b = gVoxEvents.b[index];
        valid = 1;
        if (a >= 16) {
            valid = 0;
        }
        if (b >= 16) {
            valid = 0;
        }
        if (valid) {
            iSPCH_InitSentenceChoice();
            ok = iSPCH_ChooseSingleSentence(b);
            iSPCH_ClearEvent(b);
            if (ok) {
                iSPCH_PlayChosen(index);
            }
        }
    }
    gSPCHPlayStatus = 0;
}

extern int gFilterSetting[];

void SPCH_SetFilter(int value, int index) {
    gFilterSetting[index] = value;
}

extern int SPCH_Choose(int value);

int SPCH_ChooseSpeech(void) {
    return SPCH_Choose(0);
}

void SPCH_PlaySpeech(void) {
    if (gSPCHPlayStatus == 0) {
        gSPCHPlayStatus = 1;
        if (iSPCH_OneChosen(0) != 0) {
            iSPCH_PlayChosen(0);
        } else if (SPCH_Choose(0) != 0) {
            iSPCH_PlayChosen(0);
        }
    }
    gSPCHPlayStatus = 0;
}

int iSPCH_FindEventChannel(EventSpec* key, int* value) {
    UnkBankEntry* entry;
    int result = 0;

    if (UnkBank_find(key, &entry)) {
        result = 1;
        *value = entry->value;
    }
    return result;
}

void iSPCH_InitEventDat(void) {
    int i;

    for (i = 0; i < 8; i++) {
        gEventDats[i].bank = 0;
        gEventDats[i].value = 0;
    }
}

unsigned short iSPCH_GetFilterLength(EventSpec* key) {
    UnkBankEntry* entry;
    unsigned short result = 0;

    if (UnkBank_find(key, &entry)) {
        result = entry->bank->field14;
    }
    return result;
}

int iSPCH_GetDatID(EventSpec* key, int* out) {
    UnkBankEntry* entry;
    int result = 0;

    if (UnkBank_find(key, &entry)) {
        result = 1;
        *out = entry->bank->b9;
    }
    return result;
}

int iSPCH_GetGlobalMatchParmsArray(EventSpec* key, void** out) {
    UnkBankEntry* entry;
    int result = 0;

    if (UnkBank_find(key, &entry)) {
        result = 1;
        /* The data after the record index table, rounded up to a word. */
        *out = (char*)entry->bank + (((entry->bank->count * 2 + 3) & 0xFFFFFFFC) + 0x18);
    }
    return result;
}

unsigned short* iSPCH_SearchEventDat(VoxDat* b, unsigned int id) {
    return UnkBank_findRecord(b, id);
}

int iSPCH_FindEventDatInfo(EventSpec* key, UnkBankEntry** out) {
    return UnkBank_find(key, out);
}

int iSPCH_CheckLastEventIndex(int index) {
    int ok = (unsigned int)gVoxEvents.a[index] < 16;

    if ((unsigned int)gVoxEvents.b[index] >= 16) {
        ok = 0;
    }
    return ok;
}

typedef struct Func003D8530Obj {
    /* 0x0 */ int unk0;
    /* 0x4 */ int unk4;
} Func003D8530Obj;

void iSPCH_InitFollowData(Func003D8530Obj* obj) {
    obj->unk0 = 0;
    obj->unk4 = 0;
}

typedef struct {
    int count;
    unsigned short* ids;
} UnkIdList;

int iSPCH_EventInFollowGroup(unsigned short id, UnkIdList* list) {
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

int iSPCH_Callback_EventRule(int a) {
    int (*cb)(int) = (int (*)(int))gCallbacks[3];
    int result = 1;

    if (cb != 0) {
        result = cb(a);
    }
    return result;
}

// .data/.sdata/.rodata at this point of the file in retail (the linked build takes it from the asm piece).
int gAddEventStatus = 0;
int gSPCHPlayStatus = 0;
