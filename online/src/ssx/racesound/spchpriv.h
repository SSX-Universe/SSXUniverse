// Copied from SSX (2000)'s decomp (lib/spch/spchpriv.h): changed only to run in SSX Online (// ONLINE:).
#pragma once

#include "spch.h"

namespace ssx::online::ssx1::sound {
const int SN114LIB_INIT_MAGIC = 0x1789A34;
extern int gSPCH_Initialized;

// The library's data. The names are descriptive, from the SSX Tricky decomp, which has a later version of the library, unless
// they are said to be the library's.

#define SPCH_MAXCHANNELS 4
#define SPCH_MAXEVENTDATS 4
#define SPCH_MAXEVENTS 16  // queued at a time
#define SPCH_MAXPARMS 12   // words of an event: its key and its parameters
#define SPCH_MAXPHRASES 12 // of a sentence
#define SPCH_MAXPICKS 100

// What the filter setting says. SPCH_SetFilter sets it.
#define SPCHFILTER_NONE 0
#define SPCHFILTER_LIMIT 1 // the events that are filtered need a level, and their sentences have a longest time
#define SPCHFILTER_SHORT 2 // only the short sentences, as another event has to be played soon

#define VOXDAT_FORMAT 0x403

// A file of events (the library's name).
struct VoxDat {
    /* 0x00 */ unsigned short Format; // VOXDAT_FORMAT
    /* 0x02 */ char Unknown02[6]; // nothing reads it
    /* 0x08 */ unsigned char datId; // the high 3 bits of its events' keys
    /* 0x09 */ unsigned char Unknown09; // nothing reads it
    /* 0x0A */ unsigned short count; // events
    /* 0x0C */ unsigned short filterLength; // sentences have to be shorter with SPCHFILTER_LIMIT
    /* 0x0E */ unsigned short level;        // events have to reach it with SPCHFILTER_LIMIT
    /* 0x10 */ unsigned short index[1];     // word offsets of the events
};

// The high 4 bits of PhraseKey::bankParm: how the event's parameter picks the bank.
#define PHRASEBANK_ANY 0     // not at all
#define PHRASEBANK_SUBBANK 1 // it is the bank's place in the table
#define PHRASEBANK_ROW 2     // it is a row of the bank

// Names a phrase's bank.
struct PhraseKey {
    /* 0x00 */ unsigned short id;
    /* 0x02 */ unsigned char bankParm; // PHRASEBANK_... << 4, then the number of the parameter
    /* 0x03 */ signed char numparms;   // of the phrase's samples
};

// A sentence's weight and the rule bits it needs (the library's name).
struct EventSpec {
    /* 0x00 */ unsigned char weight; // see iSPCH_DecodeWeight
    /* 0x01 */ unsigned char mask;
    /* 0x02 */ unsigned char value;
};

// VoxSentence::countAndUse
#define NUMPHRASES(sentence) ((sentence)->countAndUse >> 2)
#define SENTENCEUSE_MASK 3
#define SENTENCEUSE_ALWAYS 0
#define SENTENCEUSE_SHORT 1    // only with SPCHFILTER_SHORT
#define SENTENCEUSE_NOTSHORT 2 // only without

// A sentence of an event (the library's name).
struct VoxSentence {
    /* 0x00 */ EventSpec rule;
    /* 0x03 */ unsigned char countAndUse;
    /* 0x04 */ unsigned char phrases[1]; // word offsets of the phrases
};

// One phrase of a sentence: up to four sample parameters to match.
struct VoxPhrase {
    /* 0x00 */ PhraseKey key;
    // The low 4 bits are the event's parameter to match, 0 for any; the high 4 the rule that is told the value, 15 for none.
    /* 0x04 */ unsigned char parms[4];
    /* 0x08 */ unsigned int mask[4]; // the values that fit, as bits
};

// The bit numbers of VoxEvent::flags
#define VOXEVENT_FILTERED 0 // SPCHFILTER_LIMIT counts for it
#define VOXEVENT_KEEP 2     // stays when a newer event is chosen
#define VOXEVENT_CONTEXT 3  // has context data
#define VOXEVENT_FOLLOW 4   // has a list of the events that may follow it
#define VOXEVENT_LINKED 5   // played after the event that was added before it

// An event of a file (the library's name).
struct VoxEvent {
    /* 0x00 */ unsigned short id;
    /* 0x02 */ unsigned short timeout; // 0: never times out
    /* 0x04 */ unsigned short level;
    /* 0x06 */ unsigned char numsentences;
    /* 0x07 */ signed char numrules;
    /* 0x08 */ signed char maxrepeats; // 0: may be repeated for ever
    /* 0x09 */ signed char priority;   // the chance that it is queued, in percent
    /* 0x0A */ unsigned char flags;    // VOXEVENT_...
    /* 0x0B */ char Unknown0B; // nothing reads it
    /* 0x0C */ unsigned short index[1]; // word offsets of the sentences; the rules follow them
};

// RuleEntry::kind; what the others stand for isn't known
#define RULEKIND_PARMSET 4 // whether the event's parameter isn't 0; the game isn't asked

// A question that an event asks the game, with one of its parameters.
struct RuleEntry {
    unsigned char id;
    unsigned char parm : 4;
    unsigned char kind : 4;
};

// The same in ints: how the code reads an entry.
struct RuleValues {
    int id, parm, kind;
};

// The rule entries after an event's sentence offsets.
// Descriptive name: eventRules (SSX 3 has the same helper).
inline RuleEntry* eventRules(VoxEvent* rec)
{
    return ps2_ptr_cast<RuleEntry*>(ps2_ptr_cast<char*>(rec) + (((rec->numsentences * 2 + 3) & ~3) + 0xC));
}

// The size and parameters of one sample in a bank.
struct SampleRequest {
    /* 0x00 */ int length;
    /* 0x04 */ int start;
    /* 0x08 */ int count;
    /* 0x0C */ unsigned char ids[4]; // the parameters, 0xFF for none
};

// One phrase's pick while a sentence is chosen (the library's name).
struct PhrasePickInfo {
    /* 0x00 */ short bank; // its place in the bank table
    /* 0x02 */ short row;  // of the bank, -1 for none
    /* 0x04 */ unsigned char start; // the first of the phrase's samples in SentencePickInfo::picks
    /* 0x05 */ unsigned char count;
    /* 0x06 */ unsigned char sel;   // the one that is picked
    /* 0x07 */ unsigned char Unknown07; // nothing uses it
};

// The samples that fit a sentence, phrase after phrase (the library's name).
struct SentencePickInfo {
    /* 0x00 */ PhrasePickInfo entries[SPCH_MAXPHRASES];
    /* 0x60 */ unsigned char numphrases;
    /* 0x61 */ unsigned char used;
    /* 0x62 */ unsigned char picks[SPCH_MAXPICKS];
};

// An event in the queue.
struct QueuedEvent {
    /* 0x00 */ unsigned int time;      // when it was added
    /* 0x04 */ unsigned short subtime; // counts the events of the same tick
    /* 0x06 */ unsigned char active;
    /* 0x07 */ unsigned char channel;
    /* 0x08 */ short linked; // belongs to the event before it
    /* 0x0A */ short next;   // the event linked to it, or -1
    /* 0x0C */ VoxEvent* event;
    /* 0x10 */ int data[SPCH_MAXPARMS];
};

struct VoxEvents {
    /* 0x00 */ int counts[SPCH_MAXCHANNELS];
    /* 0x10 */ int lastlinked[SPCH_MAXCHANNELS]; // the event added last, linked or not
    /* 0x20 */ int last[SPCH_MAXCHANNELS];       // the last one that isn't linked
    /* 0x30 */ int urgent; // an event of priority 100 is waiting
    /* 0x34 */ QueuedEvent events[SPCH_MAXEVENTS];
};

extern VoxEvents gVoxEvents;

// What the sample callback gets.
struct SamplePlayInfo {
    /* 0x00 */ int bank;
    /* 0x04 */ int pos;
    /* 0x08 */ int length;
    /* 0x0C */ int key;
    /* 0x10 */ int channel;
    /* 0x14 */ int subId;
};

// The callbacks the game gives the library: separate small globals in this game.
extern int (*gSampleRequestCallback)(SamplePlayInfo* info);                          // sample request
extern int (*gGetRuleCallback)(int event, int rule, int value);  // negative when the game doesn't know
extern void (*gSetRuleCallback)(int event, int rule, int value);                // set rule
extern int (*gReparmCallback)(int attempt, int* data); // changes an event that has no sentence
extern int (*gEventRuleCallback)(int key);                                       // event rule

struct EventDat {
    /* 0x00 */ VoxDat* bank;
    /* 0x04 */ int channel;
};

extern EventDat gEventDats[SPCH_MAXEVENTDATS];

// The event that a channel played last.
struct VoxInGame {
    /* 0x00 */ int id; // -1 for none
    /* 0x04 */ int repeats;
};

extern VoxInGame gVoxInGame[SPCH_MAXCHANNELS];

extern int gClearCycle; // whether iSPCH_MakeSampleRequests marks the samples of cycled banks as used; always 1
extern int gGameNum;   // seed
extern int gDataRate;   // sample data rate
extern int gFilterSetting; // SPCHFILTER_..., for every channel
extern int gPreLoadTicks;   // preload ticks

// VOXBANKHDR::flags
#define VOXBANK_NUMPARMS 0x0F // the number of parameters of a sample
#define VOXBANK_CYCLED 0xF0   // has cycle bits: each game uses other samples first

// A bank of samples: the contents of a .hdr file (the library's name). After the rows come the cycle bits (a count, then a
// bit for each sample), the queue of the samples played last (a position, then count numbers) and a bit for each row and
// sample.
struct VOXBANKHDR {
    /* 0x00 */ unsigned short id;
    /* 0x02 */ unsigned short subId;
    /* 0x04 */ unsigned char flags; // VOXBANK_...
    /* 0x05 */ unsigned char width; // samples
    /* 0x06 */ unsigned char count; // the length of the queue
    /* 0x07 */ unsigned char scale; // offsets are in units of (scale + 1) * 256 bytes
    /* 0x08 */ unsigned short end;  // of the last sample
    /* 0x0A */ unsigned short limit; // rows that the parameter can pick, 0xFFFF for none
    /* 0x0C */ unsigned char rows[1]; // per sample: big-endian offset (0x80 = the same data as sample [1]), parameters
};

extern VOXBANKHDR** gVoxBanks;
extern int gNumBanks;

// What follows the rows.
inline unsigned char* bankData(VOXBANKHDR* bank)
{
    unsigned char* data = ps2_ptr_cast<unsigned char*>(bank) + (bank->width * ((bank->flags & VOXBANK_NUMPARMS) + 2) + 12);
    return data;
}

} // namespace ssx::online::ssx1::sound
