// Copied from SSX 3 (the decomp's src/lib/spch/spchpriv.h).
#ifndef SPCH_SPCHPRIV_H
#define SPCH_SPCHPRIV_H

/* Shared declarations of the EA speech library (SPCH) files in this folder (0x3D6498-0x3DB9D8). */

#include <stdint.h>

#define SN114LIB_INIT_MAGIC 0x1789A34
#define PS2_PTR2INT(p) ((int)(intptr_t)(p))
#define PS2_INT2PTR(t, i) ((t)(intptr_t)(i))

/* A speech bank header: the contents of a .hdr file (VOXBANKHDR in NASCAR 2005's and FIFA 2005's symbols; field
   names are ours). See docs/notes/speech_hdr.md. */
typedef struct {
    unsigned short id;     /* 0x0: bank id (iSPCH_FindBank) */
    unsigned short subId;  /* 0x2: sub-bank id, 0xFFFF = none (iSPCH_FindSubBank) */
    unsigned char flags;   /* 0x4: low nibble = parameter bytes per sample, 0x80 = has cycle bits */
    unsigned char width;   /* 0x5: number of samples */
    unsigned char count;   /* 0x6: length of the sample repeat queue */
    unsigned char scale;   /* 0x7: sample offsets are in units of (scale + 1) * 256 bytes */
    unsigned short end;    /* 0x8: end of the last sample, in the same units */
    unsigned short limit;  /* 0xA: sub-bank rows of array bank bits, 0xFFFF = none (iSPCH_TestSubBankBounds) */
    unsigned char rows[1]; /* 0xC: one row per sample: big-endian offset (0x80 in the first byte = alias of row
                              [1]), then the parameter bytes */
} VOXBANKHDR;

/* Variable-length data after the slot header: an optional bitmap (flags & 0x80), then a ring buffer. */
#define SLOT_DATA(s) ((unsigned char*)(s) + (((s)->width * (((s)->flags & 0xF) + 2) + 15) & 0x3FFC) + ((s)->flags & 0xF) * 4)

/* One phrase's pick while a sentence is chosen (PhrasePickInfo in NASCAR 2005's symbols; field names are ours). */
typedef struct {
    short id;            /* 0x0: index into the bank table */
    short row;           /* 0x2: sub-bank row, -1 = none */
    unsigned char start; /* 0x4: first of this phrase's picks in SentencePickInfo.buf */
    unsigned char count; /* 0x5 */
    unsigned char sel;   /* 0x6: index into buf of the current pick */
    unsigned char flag;  /* 0x7 */
} PhrasePickInfo;

/* The picks for one sentence (SentencePickInfo in NASCAR 2005's symbols; field names are ours). */
typedef struct {
    PhrasePickInfo entries[12]; /* 0x00 */
    unsigned char b60;          /* 0x60 */
    unsigned char used;         /* 0x61: bytes of buf in use */
    unsigned char buf[200];     /* 0x62: sample numbers */
} SentencePickInfo;

/* What iSPCH_GetSampleSizeData reports for one sample of a bank. */
typedef struct {
    int length;           /* 0x0: bytes */
    int start;            /* 0x4: byte offset in the bank's data, -1 = none */
    int n;                /* 0x8: parameter bytes per sample */
    unsigned char ids[4]; /* 0xC: the sample's parameter bytes */
} UnkSpan;

int iSPCH_GetSampleSizeData(VOXBANKHDR* s, int index, UnkSpan* out);

typedef struct {
    unsigned short id;
    int value;
} UnkEntry_00450660;

/* The bank table gEventDats: 8 entries. SPCH_RemoveEventDB reads the first word as a plain key. */
typedef struct {
    unsigned short id; /* 0x0 */
    unsigned char b2;  /* 0x2: matched against VoxDat.b9 */
    unsigned char b3;  /* 0x3: matched against VoxDat.b8 */
} EventSpec;

typedef struct {
    char pad0[8];
    unsigned char b8;        /* 0x8 */
    unsigned char b9;        /* 0x9 */
    char padA[6];
    unsigned short count;    /* 0x10 */
    unsigned char b12;       /* 0x12: bytes of per-bank flags after the index */
    char pad13;
    unsigned short field14;  /* 0x14 */
    char pad16[2];
    unsigned short index[1]; /* 0x18: count entries, word offsets of the records */
} VoxDat;

typedef struct {
    VoxDat* bank;
    int value;
} UnkBankEntry;

extern UnkBankEntry gEventDats[];

/* iSPCH_FindEventDatInfo, also inlined into the bank lookups. */
static __inline int UnkBank_find(EventSpec* key, UnkBankEntry** out) {
    UnkBankEntry* entry = gEventDats;
    int found = 0;
    int i;

    i = 0;
    do {
        if (entry->bank != 0 && entry->bank->b9 == key->b2 && entry->bank->b8 == key->b3) {
            *out = entry;
            found = 1;
            break;
        }
        i++;
        entry++;
    } while (i < 8);
    return found;
}

/* iSPCH_SearchEventDat, also inlined into iSPCH_FindEvent. */
static __inline unsigned short* UnkBank_findRecord(VoxDat* b, unsigned int id) {
    unsigned short* record;
    int count = b->count;
    int i;

    for (i = 0; i < count; i++) {
        record = (unsigned short*)((char*)b + b->index[i] * 4);
        if (*record == id) {
            return record;
        }
    }
    return 0;
}

/* A record: an 8-byte head, a header of (b4 >> 2) entry bytes at 0x8 rounded to words, b6 words, then count words. */
typedef struct {
    char pad0[4];
    unsigned char b4;     /* 0x4: >> 2 = header byte (entry) count */
    unsigned char count;  /* 0x5 */
    unsigned char b6;     /* 0x6 */
    char pad7;
    unsigned char hdr[4]; /* 0x8: word offsets of the patterns */
} VoxSentence;

#define RECORD_WORDS(r) ((unsigned int*)((unsigned char*)(r) + (((((r)->b4 >> 2) + 3) & ~3) + 8) + (r)->b6 * 4))

/* A match pattern: up to 8 ids (0xFE = from the slot bitmap, 0 and 0xFF = any), indices into the record's words. */
typedef struct {
    char pad0[2];
    unsigned char b2;     /* 0x2: iSPCH_RuleSet matches it against a triple's id */
    char pad3;
    signed char count;    /* 0x4 */
    char pad5[3];
    unsigned char ids[8]; /* 0x8 */
    unsigned char idx[4]; /* 0x10: 0x80 = index into the record's words */
    unsigned int mask[4]; /* 0x14 */
} VoxPhrase;

/* A sound record (iSPCH_FindEvent's result) as the voice code reads it. */
typedef struct {
    char pad0[2];
    unsigned short timeout; /* 0x2: 0 = never times out */
    unsigned short level;   /* 0x4 */
    char pad6[3];
    signed char priority;   /* 0x9: 100 = top */
    unsigned char flags;    /* 0xA: 0x1 = bank-level lock, 0x4 = don't steal, 0x20 = linked */
} VoxEvent;

typedef struct {
    unsigned int age;     /* 0x0 */
    unsigned short sub;   /* 0x4 */
    unsigned char active; /* 0x6 */
    unsigned char slot;   /* 0x7: index into UnkVoiceState.counts/a/b */
    short busy;           /* 0x8 */
    short next;           /* 0xA: next voice in the chain, -1 = end */
    VoxEvent* sound;      /* 0xC */
    int data[24];         /* 0x10. ONLINE: 24, as many as are read (iSPCH_ChooseSingleSentence) */
} UnkVoice;

/* The voice state gVoxEvents. */
typedef struct {
    int counts[8];        /* 0x00 */
    int a[8];             /* 0x20 */
    int b[8];             /* 0x40 */
    int stolen;           /* 0x60 */
    UnkVoice voices[16];  /* 0x64 */
} UnkVoiceState;

extern UnkVoiceState gVoxEvents;

/* The state block at gChosenKey. */
typedef struct {
    short a;    /* 0x0 */
    short b;    /* 0x2 */
    short c;    /* 0x4 */
    short d;    /* 0x6 */
} UnkStateEntry;

typedef struct {
    void* w0;        /* 0x00: PORT: the event record (iSPCH_RuleSet's table); was an int */
    void* w4;        /* 0x04 */
    char b8;         /* 0x08 */
    char b9;         /* 0x09 */
    char padA;
    char bB;         /* 0x0B */
    int data[24];    /* 0x0C. ONLINE: as the voices' */
} UnkStateRecord;

typedef struct {
    int key;                   /* 0x000 */
    int value;                 /* 0x004 */
    int w8;                    /* 0x008 */
    UnkStateEntry entries[48]; /* 0x00C */
    UnkStateRecord records[8]; /* 0x18C */
} UnkState;

/* gChosenKey stays an int array: accessing it through this cast reloads the base on each use, as retail does. */
#define STATE (*(UnkState*)gChosenKey)

extern int gSPCH_Initialized;                 /* gp+0x1730: SN114LIB_INIT_MAGIC once initialised */
extern VOXBANKHDR** gVoxBanks;  /* gp+0x1734: slot table */
extern int gNumBanks;                 /* gp+0x1738: slot count */
extern void (*gSPCH_AddEvent)(int first, int count, ...); /* gp+0x173C: callback, set to SPCH_AddEventV */
extern int gGameNum;                 /* gp+0x1744 */
extern int gDataRate;                 /* gp+0x1748: divisor for iSPCH_ConvertTime's percentage */
extern int gPreLoadTicks;                 /* gp+0x174C: set by SPCH_SetPreLoadTicks */
extern int gSPCHPlayStatus;                 /* gp+0x175C: re-entry guard */

/* PORT: SPCH_GetExtVecs's table (snd.h's SPCHType_ExtVecs), which the game fills with function pointers; it was an
   int[3], so natively the game's write of the tick callback (at +0x10) went past it and SPCHEXT_gettick read half of
   the print callback. */
typedef struct {
    void (*spchAbortMessage)(const char*, ...); /* 0x0 */
    int (*spchPrint)(const char*, ...);         /* 0x4 */
    int (*spchGetTick)(void);                   /* 0x8: read by SPCHEXT_gettick */
} SPCHExtVecs;
extern SPCHExtVecs gExtVecs;
extern int multiple[];               /* 8 per-range scales for iSPCH_DecodeWeight */
extern int gChosenKey[];               /* {key, value} checked by iSPCH_OneChosen */
/* PORT: the library's callbacks (the play callback, the two rule callbacks, the event rule callback and the reparm
   callback), each cast to its own type where it is called; they were ints. */
typedef void (*SPCHCallback)(void);
extern SPCHCallback gCallbacks[];
extern UnkEntry_00450660 gVoxInGame[];

void iSPCH_DisposeBanks(void);
void iSPCH_InitBanks(void);
void iSPCH_SetCycleBits(VOXBANKHDR* slot);
void iSPCH_ClearCycleBits(VOXBANKHDR* slot);
void iSPCH_InitEventQueue(void);
void SPCH_AddEventV(int first, int count, ...);
void iSPCH_InitEventDat(void);
void iSPCH_InitSentenceChoice(void);
void SPCH_SetPreLoadTicks(int a);
void iSPCH_ClearEvent(unsigned int index);
int SPCH_Choose(int a);
int iSPCH_PlayChosen(int a);
int iSPCH_OneChosen(int a);
int iSPCH_ChooseSingleSentence(unsigned int a);
void iSPCH_InitRandom(int a);
int iSPCH_Rand(int a, int b);
unsigned int SPCHEXT_gettick(void);

#endif
