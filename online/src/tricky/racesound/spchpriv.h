// Copied from SSX Tricky's decomp (lib/spch/spchpriv.h): changed only to run in SSX Online (// ONLINE:).
#ifndef TRICKY_SOUND_LIB_SPCH_SPCHPRIV_H
#define TRICKY_SOUND_LIB_SPCH_SPCHPRIV_H

#include "soundworld.h"

namespace ssx::online::tricky::sound {
// The speech library's data. Apart from the globals, VOXBANKHDR and the names that are said to be the library's, the names
// are descriptive.

const int SN114LIB_INIT_MAGIC = 0x1789A34;
extern int gSPCH_Initialized; // SN114LIB_INIT_MAGIC while the library is up

#define SPCH_MAXCHANNELS 8
#define SPCH_MAXEVENTDATS 8
#define SPCH_MAXEVENTS 16  // queued at a time
#define SPCH_MAXPARMS 20   // words of an event: its key and its parameters
#define SPCH_MAXPHRASES 12 // of a sentence
#define SPCH_MAXPICKS 100

// What a channel's filter setting says. SPCH_SetFilter sets it.
#define SPCHFILTER_NONE 0
#define SPCHFILTER_LIMIT 1 // the events that are filtered need a level, and their sentences have a longest time
#define SPCHFILTER_SHORT 2 // only the short sentences, as another event has to be played soon

#define VOXDAT_FORMAT 0x803

// A file of events (the library's name).
struct VoxDat {
    unsigned short Format; // VOXDAT_FORMAT
    char Unknown02[6]; // nothing reads it
    unsigned char Unknown08; // files with the same datId are told apart by it
    unsigned char datId;
    char Unknown0A[6]; // nothing reads it
    unsigned short count; // events
    char Unknown12[2]; // nothing reads it
    unsigned short filterLength; // sentences have to be shorter with SPCHFILTER_LIMIT
    unsigned short level;        // events have to reach it with SPCHFILTER_LIMIT
    unsigned short index[1];     // word offsets of the events
};

// An event's id and the file it is in; the first word of an event's data.
struct EventKey {
    unsigned short id;
    unsigned char datId;     // VoxDat::datId
    unsigned char Unknown03; // VoxDat::Unknown08
};

// PhraseKey::lookup: how the event's parameter picks the bank.
#define PHRASEBANK_ANY 0     // not at all
#define PHRASEBANK_SUBBANK 1 // it is the sub-bank's id
#define PHRASEBANK_ROW 2     // it is a row of the bank

// Names a phrase's bank.
struct PhraseKey {
    unsigned short id;
    unsigned char parm;
    unsigned char lookup;
};

// A sentence's weight and the rule bits it needs (the library's name).
struct EventSpec {
    unsigned char weight; // see iSPCH_DecodeWeight
    unsigned char mask;
    unsigned char value;
};

// VoxSentence::countAndUse
#define NUMPHRASES(sentence) ((sentence)->countAndUse >> 2)
#define SENTENCEUSE_MASK 3
#define SENTENCEUSE_ALWAYS 0
#define SENTENCEUSE_SHORT 1    // only with SPCHFILTER_SHORT
#define SENTENCEUSE_NOTSHORT 2 // only without

// A sentence of an event (the library's name).
struct VoxSentence {
    EventSpec rule;
    unsigned char countAndUse;
    unsigned char phrases[1]; // word offsets of the phrases
};

// VoxPhrase::parms, when it isn't the number of one of the event's parameters
#define PHRASEPARM_ANY 0
#define PHRASEPARM_POST 0xFE   // any, but the later phrases have to match it
#define PHRASEPARM_POSTED 0xFF // what an earlier phrase posted

// One phrase of a sentence: up to four sample parameters to match (the library's name).
struct VoxPhrase {
    PhraseKey key;
    signed char numparms;
    char Unknown05[3]; // nothing reads it
    unsigned char parms[4];
    unsigned char rules[4]; // the rule that is told the parameter, 0xFF for none
    unsigned int mask[4];   // the values that fit, as bits
};

// The bit numbers of VoxEvent::flags
#define VOXEVENT_FILTERED 0 // SPCHFILTER_LIMIT counts for it
#define VOXEVENT_KEEP 2     // stays when a newer event is chosen
#define VOXEVENT_CONTEXT 3  // has context data
#define VOXEVENT_FOLLOW 4   // has a list of the events that may follow it
#define VOXEVENT_LINKED 5   // played after the event that was added before it

// An event of a file (the library's name).
struct VoxEvent {
    unsigned short id;
    unsigned short timeout; // 0: never times out
    unsigned short level;
    unsigned char numsentences;
    signed char numrules;
    signed char maxrepeats; // 0: may be repeated for ever
    signed char priority;   // the chance that it is queued, in percent
    unsigned char flags;    // VOXEVENT_...
    char Unknown0B; // nothing reads it
    unsigned short index[1]; // word offsets of the sentences; the rules follow them
};

// RuleEntry::kind; the others are not used here
#define RULEKIND_PARMSET 4 // whether the event's parameter isn't 0; the game isn't asked

// A question that an event asks the game, with one of its parameters.
struct RuleEntry {
    unsigned char id, parm, kind;
};

// The same in ints: how the code reads an entry.
struct RuleValues {
    int id, parm, kind;
};

// The rule entries after an event's sentence offsets.
inline RuleEntry* eventRules(VoxEvent* event)
{
    return ps2_ptr_cast<RuleEntry*>(ps2_ptr_cast<char*>(event) + (((event->numsentences * 2 + 3) & 0x3FC) + 0xC));
}

// Descriptive name: a sentence of an event.
inline VoxSentence* sentenceAt(VoxEvent* event, int index)
{
    return ps2_ptr_cast<VoxSentence*>(ps2_ptr_cast<char*>(event) + event->index[index] * 4);
}

// The size and parameters of one sample in a bank.
struct SampleRequest {
    int length;
    int start;
    int count;
    unsigned char ids[4]; // the parameters, 0xFF for none
};

// One phrase's pick while a sentence is chosen (the library's name).
struct PhrasePickInfo {
    short bank;
    short row; // of the bank, -1 for none
    unsigned char start; // the first of the phrase's samples in SentencePickInfo::picks
    unsigned char count;
    unsigned char sel;   // the one that is picked
    unsigned char Unknown07; // nothing uses it
};

// The samples that fit a sentence, phrase after phrase (the library's name).
struct SentencePickInfo {
    PhrasePickInfo entries[SPCH_MAXPHRASES];
    unsigned char numphrases;
    unsigned char used;
    unsigned char picks[SPCH_MAXPICKS];
};

// An event in the queue.
struct QueuedEvent {
    unsigned int time;      // when it was added
    unsigned short subtime; // counts the events of the same tick
    unsigned char active;
    unsigned char channel;
    short linked; // belongs to the event before it
    short next;   // the event linked to it, or -1
    VoxEvent* event;
    int data[SPCH_MAXPARMS];
};

struct VoxEvents {
    int counts[SPCH_MAXCHANNELS];
    int lastlinked[SPCH_MAXCHANNELS]; // the event added last, linked or not
    int last[SPCH_MAXCHANNELS];       // the last one that isn't linked
    int urgent; // an event of priority 100 is waiting
    QueuedEvent events[SPCH_MAXEVENTS];
};

extern VoxEvents gVoxEvents;

// What the sample callback gets.
struct SamplePlayInfo {
    int bank;
    int pos;
    int length;
    EventKey key;
    int channel;
    int subId;
    int datId;
};

struct SpchCallbacks {
    int (*sample)(SamplePlayInfo* info);
    int (*getRule)(EventKey* key, int rule, int value, int datId); // negative when the game doesn't know
    void (*setRule)(EventKey* key, int rule, int value, int datId);
    int (*eventRule)(int key);
    int (*reparm)(int attempt, int* data); // changes an event that has no sentence
};

extern SpchCallbacks gCallbacks;

struct EventDat {
    VoxDat* bank;
    int channel;
};

extern EventDat gEventDats[];

// The event that a channel played last.
struct VoxInGame {
    unsigned short id;
    int repeats;
};

extern VoxInGame gVoxInGame[SPCH_MAXCHANNELS];

extern int gClearCycle;
extern int gGameNum;         // seed
extern int gDataRate;        // sample data rate
extern int gFilterSetting[]; // by channel: SPCHFILTER_...
extern int gPreLoadTicks;

// VOXBANKHDR::flags
#define VOXBANK_NUMPARMS 0x0F    // the number of parameters of a sample
#define VOXBANK_NUMTIEDPARMS 0x70 // the number of words after the rows, see iSPCH_GetBankParm
#define VOXBANK_CYCLED 0x80      // has cycle bits: each game uses other samples first

// A bank of samples: the contents of a .hdr file (the library's name). After the rows and the tied parameters come the
// cycle bits (a count, then a bit for each sample), the queue of the samples played last (a position, then count numbers)
// and a bit for each row and sample.
struct VOXBANKHDR {
    unsigned short id;
    unsigned short subId;
    unsigned char flags; // VOXBANK_...
    unsigned char width; // samples
    unsigned char count; // the length of the queue
    unsigned char scale; // offsets are in units of (scale + 1) * 256 bytes
    unsigned short end;  // of the last sample
    unsigned short limit; // rows that the parameter can pick, 0xFFFF for none
    unsigned char rows[1]; // per sample: big-endian offset (0x80 = the same data as sample [1]), parameters
};

extern VOXBANKHDR** gVoxBanks;
extern int gNumBanks;

// What follows the rows and the tied parameters.
inline unsigned char* bankData(VOXBANKHDR* bank)
{
    unsigned char* data = ps2_ptr_cast<unsigned char*>(bank) + (bank->width * ((bank->flags & VOXBANK_NUMPARMS) + 2) + 12);
    return data + ((bank->flags & VOXBANK_NUMTIEDPARMS) >> 3);
}

} // namespace ssx::online::tricky::sound

#endif /* TRICKY_SOUND_LIB_SPCH_SPCHPRIV_H */
