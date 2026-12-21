// Copied from SSX 3 (the decomp's src/lib/spch/spchrule.c).
#include "lib/spch/spchpriv.h"

typedef struct {
    char pad0[6];
    unsigned char b6;        /* 0x6 */
    unsigned char b7;        /* 0x7: low nibble = triple count */
    char pad8[4];
    unsigned short index[1]; /* 0xC: word offsets of the patterns */
} UnkTripleHead;

typedef struct {
    int a; /* 0x0 */
    int b; /* 0x4: id */
    int c; /* 0x8: kind */
} UnkTriple;

typedef struct {
    unsigned char a, b, c;
} UnkTripleBytes;

/* PORT: a is the event key (an EventSpec*, often on the caller's stack); these took it as an int. */
int iSPCH_GetDatID(EventSpec* a, int* out);

void iSPCH_RuleSet(EventSpec* a, UnkTripleHead* rec, int which, int* args) {
    int key;
    int n;
    int i;
    VoxSentence* pat;
    UnkTripleBytes* base;

    if (gCallbacks[2] == 0) {
        return;
    }
    iSPCH_GetDatID(a, &key);
    n = rec->b7 & 0xF;
    pat = (VoxSentence*)((char*)rec + rec->index[which] * 4);
    base = (UnkTripleBytes*)((char*)rec + (((rec->b6 * 2 + 3) & 0x3FC) + 0xC));
    for (i = 0; i < n; i++) {
        UnkTriple t;
        int x = base[i].a;
        int id = base[i].b;
        int kind = base[i].c;

        t.a = x;
        t.b = id;
        t.c = kind;
        switch (kind) {
            case 0:
            case 3: {
                int cnt = pat->b4 >> 2;
                int found = 0;
                int j;
                for (j = 0; j < cnt; j++) {
                    VoxPhrase* q = (VoxPhrase*)((char*)pat + pat->hdr[j] * 4);
                    int k;
                    if (q->b2 == id) {
                        found = 1;
                        break;
                    }
                    for (k = 0; k < 4; k++) {
                        if (q->ids[k] == id) {
                            found = 1;
                            break;
                        }
                    }
                }
                if (found && id < 24) { /* ONLINE: within the words */
                    ((void (*)(EventSpec*, int, int, int))gCallbacks[2])(a, x, args[id], key); /* PORT: a is a pointer */
                }
                break;
            }
            case 1:
            case 2:
            case 4:
            case 5:
                break;
        }
    }
}

typedef struct {
    char pad0[6];
    unsigned char b6;      /* 0x6 */
    unsigned char b7;      /* 0x7: low nibble = triple count */
} UnkRecordHead;

int iSPCH_GetDatID(EventSpec* a, int* out);

int iSPCH_GetRuleSettings(EventSpec* a, UnkRecordHead* rec, int* args, unsigned char* missed) { /* PORT: a was an int */
    int key;
    int result = 0;
    int miss = 0;
    int ch;
    int n;
    unsigned char* base;

    iSPCH_GetDatID(a, &key);
    n = rec->b7 & 0xF;
    base = (unsigned char*)rec + (((rec->b6 * 2 + 3) & 0x3FC) + 0xC);
    for (ch = 1; ch < 21; ch++) {
        int i;
        for (i = 0; i < n; i++) {
            UnkTriple t;
            int arg;
            int r;
            int got = 0;
            unsigned char bit;
            unsigned char* p = base + i * 3;

            t.a = p[0];
            t.b = p[1];
            t.c = p[2];
            if (ch == 20) {
                if (t.b != 0) {
                    continue;
                }
                arg = 0;
            } else {
                if (t.b != ch) {
                    continue;
                }
                arg = args[ch];
            }
            bit = 1 << (7 - i);
            {
                int (*cb)(int, int, int, int) = (int (*)(int, int, int, int))gCallbacks[1];
                int id = t.a;
                if (cb != 0) {
                    r = cb(PS2_PTR2INT(a), id, arg, key);
                } else {
                    r = -1;
                }
            }
            if (r == 0) {
                got = 0;
            } else if (r > 0) {
                got = bit;
            } else {
                miss |= bit;
            }
            result |= got;
        }
    }
    *missed = miss;
    return result;
}

int iSPCH_TestRuleBits(unsigned char value, unsigned char ignore, EventSpec* key) {
    int care = key->b2 & ~ignore;
    return ((key->b3 ^ value) & care) == 0;
}

typedef struct {
    char pad0[6];
    unsigned char b6; /* 0x6 */
} UnkTable;

typedef struct {
    unsigned char a;
    unsigned char b;
    unsigned char c;
} UnkBytes3;

int iSPCH_GetRuleID(UnkTable* t, unsigned int index) {
    int result = -1;
    UnkTriple e;
    unsigned char* base = (unsigned char*)t + (((t->b6 * 2 + 3) & 0x3FC) + 0xC);

    if (index < 8) {
        e.a = ((UnkBytes3*)base)[index].a;
        e.b = ((UnkBytes3*)base)[index].b;
        e.c = ((UnkBytes3*)base)[index].c;
        result = e.a;
    }
    return result;
}

int iSPCH_SentenceUsesParm(VoxSentence* r, int id) {
    int n = r->b4 >> 2;
    int i = 0;
    int found = 0;

    for (; i < n; i++) {
        unsigned char* e = (unsigned char*)r + r->hdr[i] * 4;
        int j;
        if (e[2] == id) {
            found = 1;
            break;
        }
        for (j = 0; j < 4; j++) {
            if ((e + j)[8] == id) {
                found = 1;
                break;
            }
        }
    }
    return found;
}
