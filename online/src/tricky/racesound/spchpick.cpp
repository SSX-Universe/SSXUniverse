// Copied from SSX Tricky's decomp (lib/spch/spchpick.cpp): changed only to run in SSX Online (// ONLINE:).
#include "spch_internal.h"

namespace ssx::online::tricky::sound {
// The sentences that have been chosen and are to be played, all of one channel. Descriptive names.
#define MAXCHOSENSAMPLES 48
#define MAXCHOSENSENTENCES 8

struct ChoiceEntry {
    short bank, row, sample;
    short Unknown06; // only ever cleared
};

struct ChoiceRecord {
    VoxEvent* event;
    VoxSentence* sentence;
    unsigned char index; // the sentence's number
    char used, Unknown0A;
    char Unknown0B; // only ever cleared
    int data[SPCH_MAXPARMS];
};

struct ChoiceState {
    int channel; // -1 for none
    int count;   // of the records
    int numentries;
    ChoiceEntry entries[MAXCHOSENSAMPLES];
    ChoiceRecord records[MAXCHOSENSENTENCES];
};

struct BankRef {
    short bank;
    short row;
};

extern int multiple[8];
// Descriptive name.
extern ChoiceState gChosenKey;

inline int iSPCH_AddSampleToValidPicks(SentencePickInfo* pickInfo, int sample)
{
    int result = 0;

    if (pickInfo->used < SPCH_MAXPICKS) {
        result = 1;
        pickInfo->picks[pickInfo->used] = sample;
        pickInfo->used++;
    }
    return result;
}

// The context data after an event's sentence offsets and rules.
inline char* contextData(VoxEvent* rec)
{
    return ps2_ptr_cast<char*>(eventRules(rec)) + ((rec->numrules * 3 + 3) & ~3);
}

// One bit per event value that fits what the event's context data asks for.
inline int validParmsMask(VoxEvent* rec, int* data)
{
    unsigned int word = *ps2_ptr_cast<unsigned int*>(contextData(rec));
    unsigned short bit = 1;
    unsigned short bits = 0;

    for (int i = 0; i < SPCH_MAXPARMS; i++) {
        if (iSPCH_ParmFitsContext(word, i + 1 < SPCH_MAXPARMS ? data[i + 1] : 0, i)) { // ONLINE: within the words
            bits |= bit;
        }
        bit <<= 1;
    }
    return bits;
}

// Whether a sample's parameters are among those that a phrase asks for.
int iSPCH_MatchSample(int bank, SampleRequest* sample, VoxPhrase* phrase, int* values)
{
    int ok = 1;
    int numparms = phrase->numparms;

    if (numparms >= 5) {
        ok = 0;
    } else {
        for (int i = 0; i < numparms; i++) {
            unsigned int id = sample->ids[i];

            ok = 0;
            if (id < 32) {
                unsigned int bit = 1 << id;
                unsigned int parm = phrase->parms[i];

                if (bit & phrase->mask[i]) {
                    if (parm == PHRASEPARM_ANY || parm == PHRASEPARM_POSTED || parm == PHRASEPARM_POST) {
                        ok = 1;
                    } else if (parm < SPCH_MAXPARMS && (bit & values[parm])) { // ONLINE: within the words
                        ok = 1;
                    }
                }
            } else {
                break;
            }
            if (!ok) {
                break;
            }
        }
    }
    return ok;
}

// Finds the bank that a phrase takes its samples from, and the bank's row if a parameter picks one.
int iSPCH_GetPhraseBank(PhraseKey* key, unsigned int* table, BankRef* out)
{
    unsigned int parm = key->parm;
    unsigned int mode = key->lookup;
    unsigned int id = key->id;
    int bank;
    int none = -1;

    out->row = none;
    out->bank = none;
    switch (mode) {
    case PHRASEBANK_ANY:
        out->bank = iSPCH_FindBank(id);
        break;
    case PHRASEBANK_SUBBANK:
        if (parm >= SPCH_MAXPARMS) {
            out->bank = none;
        } else {
            out->bank = iSPCH_FindSubBank(id, *ps2_ptr_cast<unsigned short*>(&table[parm]));
        }
        break;
    case PHRASEBANK_ROW:
        bank = iSPCH_FindBank(id);
        if (parm < SPCH_MAXPARMS && iSPCH_TestSubBankBounds(bank, table[parm])) { // ONLINE: as above
            out->row = *ps2_ptr_cast<unsigned short*>(&table[parm]);
        } else {
            bank = -1;
        }
        out->bank = bank;
        break;
    }
    if (out->bank <= -1) {
        return 0;
    }
    return 1;
}

void iSPCH_ClearCycleBit(VOXBANKHDR* bank, int bit)
{
    unsigned char* data = bankData(bank);
    data += (bit / 8 + 1); // behind the count
    *data &= ~(1 << (bit % 8));
}

int iSPCH_TestBit(unsigned char* map, int bit)
{
    unsigned char mask = 1 << (bit % 8);
    return map[bit / 8] & mask;
}

// Whether the sub-bank row picked for a phrase has the sample.
int iSPCH_CheckTemplateSample(PhrasePickInfo* pick, VOXBANKHDR* bank, int sample)
{
    int row = pick->row;
    int result = 0;

    if (row < bank->limit) {
        int skip = 0;
        unsigned char* data;

        sample += bank->width * row;
        data = bankData(bank);
        if (bank->flags & VOXBANK_CYCLED) {
            skip = (bank->width + 7) / 8 + 1;
        }
        unsigned char* matrix = data + skip;
        if (bank->count) {
            matrix += bank->count + 1;
        }
        result = iSPCH_TestBit(matrix, sample);
    }
    return result;
}

// Whether a sample is in the phrase's row and, in a bank with cycle bits, still to be used.
int iSPCH_SampleExists(PhrasePickInfo* pick, VOXBANKHDR* bank, int sample)
{
    int result = 1;

    if (bank->width < sample) {
        result = 0;
    } else if (pick->row == -1 || (result = iSPCH_CheckTemplateSample(pick, bank, sample)) != 0) {
        if (bank->flags & VOXBANK_CYCLED) {
            result = iSPCH_TestBit(bankData(bank) + 1, sample);
        }
    }
    return result;
}

// Lists the samples of a phrase's bank that fit; when all of them were played recently, the oldest one.
int iSPCH_ChooseSamples(SentencePickInfo* pickInfo, PhrasePickInfo* pick, VoxPhrase* phrase, int* values)
{
    int count = 0;
    int bestTime = 0;
    int best = -1;
    int id = pick->bank;
    VOXBANKHDR* bank = gVoxBanks[id];
    int width = bank->width;

    for (int i = 0; i < width; i++) {
        SampleRequest sample;

        if (iSPCH_GetSampleSizeData(bank, i, &sample) && iSPCH_MatchSample(id, &sample, phrase, values) &&
            iSPCH_SampleExists(pick, bank, i)) {
            int time = iSPCHBank_GetSampleTimeInQueue(bank, i);

            if (time > 0) {
                if (time > bestTime) {
                    bestTime = time;
                    best = i;
                }
            } else {
                count += iSPCH_AddSampleToValidPicks(pickInfo, i);
            }
        }
    }
    if (count == 0 && best != -1) {
        count = iSPCH_AddSampleToValidPicks(pickInfo, best);
    }
    return count;
}

// The time that size bytes of samples take, in 1/100 s.
int iSPCH_ConvertTime(int size)
{
    int result = 0;

    if (gDataRate != 0) {
        result = size * 100 / gDataRate;
    }
    return result;
}

// The time that the picked samples of a sentence take, in 1/100 s.
int iSPCH_SentenceLength(VoxSentence* sentence, SentencePickInfo* pickInfo)
{
    int total = 0;
    int numphrases = NUMPHRASES(sentence);

    for (int i = 0; i < numphrases; i++) {
        SampleRequest sample;
        int picked = pickInfo->picks[pickInfo->entries[i].sel];
        VOXBANKHDR* bank = gVoxBanks[pickInfo->entries[i].bank];

        if (iSPCH_GetSampleSizeData(bank, picked, &sample)) {
            total += sample.length;
        }
    }
    return iSPCH_ConvertTime(total);
}

int iSPCH_DecodeWeight(unsigned char weight)
{
    return (weight & 0x1F) * multiple[weight >> 5];
}

// A weighted random order of an event's sentences; those without weight come last.
void iSPCH_OrderSentences(VoxEvent* rec, unsigned char* order)
{
    int weights[100];
    int numsentences = rec->numsentences < 100 ? rec->numsentences : 100; // ONLINE: as many as there is room for
    int total = 0;
    unsigned char* sentence;
    int placed;
    int i;

    for (i = 0; i < numsentences; i++) {
        sentence = ps2_ptr_cast<unsigned char*>(sentenceAt(rec, i));

        weights[i] = iSPCH_DecodeWeight(*sentence);
        total += iSPCH_DecodeWeight(*sentence);
    }
    for (placed = 0; total > 0; placed++) {
        int pick = iSPCH_Rand(total, -1);

        for (i = 0; i < numsentences; i++) {
            pick -= weights[i];
            if (pick < 0) {
                break;
            }
        }
        order[placed] = i;
        total -= weights[i];
        weights[i] = 0;
    }
    for (i = 0; i < numsentences; i++) {
        sentence = ps2_ptr_cast<unsigned char*>(sentenceAt(rec, i));

        if (iSPCH_DecodeWeight(*sentence) == 0) {
            order[placed] = i;
            placed++;
        }
    }
}

// Whether an event may be played, or has already been repeated as often as it may.
int iSPCH_RepeatEvent(VoxEvent* rec, int channel)
{
    int result = 1;

    if (rec->id == gVoxInGame[channel].id) {
        int need = rec->maxrepeats;
        if (need > 0 && gVoxInGame[channel].repeats >= need) {
            result = 0;
        }
    }
    return result;
}

// Whether a sentence may be used with a filter setting.
int iSPCH_ShortRuleStatus(VoxSentence* sentence, int filter)
{
    int use = sentence->countAndUse & SENTENCEUSE_MASK;
    int result = 0;

    if (use == SENTENCEUSE_SHORT && filter == SPCHFILTER_SHORT) {
        result = 1;
    } else if (use == SENTENCEUSE_NOTSHORT && filter != SPCHFILTER_SHORT) {
        result = 1;
    } else if (use == SENTENCEUSE_ALWAYS) {
        result = 1;
    }
    return result;
}

// The parameter a bank ties one of its sample columns to, or -1.
int iSPCH_GetBankParm(int index, int column)
{
    VOXBANKHDR* bank = gVoxBanks[index];
    int result = -1;
    unsigned char* parms = bank->rows + bank->width * ((bank->flags & VOXBANK_NUMPARMS) + 2);
    int numtied = (bank->flags & VOXBANK_NUMTIEDPARMS) >> 4;

    for (int i = 0; i < numtied; i++) {
        unsigned int parm = parms[i * 2 + 1] | (parms[i * 2] << 8);

        if (parm >> 13 == column) { // three bits for the column, the others for the parameter
            result = parm & 0x1FFF;
            break;
        }
    }
    return result;
}

// Lists the candidate samples of every phrase of a sentence; 1 when each phrase has some.
int iSPCH_SentenceGetChoices(SentencePickInfo* pickInfo, VoxSentence* sentence, int* values, int settings,
                             int missed, int mode)
{
    int result = 1;
    int numphrases = NUMPHRASES(sentence);

    if (numphrases > SPCH_MAXPHRASES) {
        result = 0;
    } else if (!iSPCH_ShortRuleStatus(sentence, mode)) {
        result = 0;
    } else if (!iSPCH_TestRuleBits(settings, missed, &sentence->rule)) {
        result = 0;
    } else {
        pickInfo->numphrases = numphrases;
        for (int i = 0; i < numphrases; i++) {
            PhrasePickInfo* pick = &pickInfo->entries[i];

            pick->start = pickInfo->used;
            VoxPhrase* phrase = ps2_ptr_cast<VoxPhrase*>(ps2_ptr_cast<char*>(sentence) + sentence->phrases[i] * 4);
            if (!iSPCH_GetPhraseBank(&phrase->key, ps2_ptr_cast<unsigned int*>(values),
                                     ps2_ptr_cast<BankRef*>(pick))) {
                result = 0;
                break;
            }
            int count = iSPCH_ChooseSamples(pickInfo, pick, phrase, values);
            if (count == 0) {
                result = 0;
                return result;
            }
            pick->count = count;
        }
    }
    return result;
}

void iSPCH_ShufflePicks(unsigned char* order, int count)
{
    for (int i = 0; i < count / 2; i++) {
        int other = iSPCH_Rand(count, count);
        unsigned char tmp = order[i];
        order[i] = order[other];
        order[other] = tmp;
    }
}

void iSPCH_RandomizeSentencePicks(VoxSentence* sentence, SentencePickInfo* pickInfo)
{
    int numphrases = NUMPHRASES(sentence);

    for (int i = 0; i < numphrases; i++) {
        PhrasePickInfo* pick = &pickInfo->entries[i];
        unsigned int count = pick->count;
        unsigned char* picks = &pickInfo->picks[pick->start];
        int half = count / 2;

        for (int j = 0; j < half; j++) {
            int other = iSPCH_Rand(count, pick->bank);
            unsigned char tmp = picks[j];

            picks[j] = picks[other];
            picks[other] = tmp;
        }
    }
}

// Goes on to the next combination of samples. Returns 1 after the last one.
int iSPCH_IterateChoice(VoxSentence* sentence, PhrasePickInfo* entries)
{
    int wrapped = 0;
    int stop = 0;
    int phrase = NUMPHRASES(sentence) - 1;
    PhrasePickInfo* pick = &entries[phrase];
    int count = pick->count;
    int end = pick->start + count;
    do {
        if (++pick->sel < end) {
            stop = 1;
        } else {
            pick->sel = pick->start;
            if (--phrase < 0) {
                stop = 1;
                wrapped = 1;
            }
            pick = &entries[phrase];
            count = pick->count;
            end = pick->start + count;
        }
    } while (!stop);
    return wrapped;
}

// Steps through the combinations until the sentence is shorter than the limit.
int iSPCH_ChooseSentenceIteratively(VoxSentence* sentence, SentencePickInfo* pickInfo, int limit)
{
    int ok = 0;
    int done = 0;
    int numphrases = NUMPHRASES(sentence);

    for (int i = 0; i < numphrases; i++) {
        pickInfo->entries[i].sel = pickInfo->entries[i].start;
    }
    while (!done && !ok) {
        if (iSPCH_SentenceLength(sentence, pickInfo) < limit) {
            ok = 1;
            done = 1;
        } else {
            done = iSPCH_IterateChoice(sentence, pickInfo->entries);
        }
    }
    return ok;
}

// Picks one of a phrase's samples: any one, storing a parameter for later phrases, or one that matches a stored
// parameter.
int iSPCH_PickPhraseSample(SentencePickInfo* pickInfo, VoxPhrase* phrase, PhrasePickInfo* pick)
{
    int ok = 0;
    VOXBANKHDR* bank = gVoxBanks[pick->bank];
    int numparms = phrase->numparms;
    int bound = 0;

    for (int i = 0; i < numparms && i < 4 && !ok; i++) { // ONLINE: a sample has four parameters
        SampleRequest sample;
        int bit;

        if (phrase->parms[i] == PHRASEPARM_POST) {
            bound = 1;
            int picked = pick->sel = pick->start + iSPCH_Rand(pick->count, pick->bank);
            picked = pickInfo->picks[picked];
            int parm = iSPCH_GetBankParm(pick->bank, i);
            if (iSPCH_GetSampleSizeData(bank, picked, &sample)) {
                bit = sample.ids[i];
                if (bit == 0xFF) {
                    bit = 0;
                } else {
                    bit = bit < 32 ? 1 << bit : 0;
                }
                iSPCH_PostParm(parm, bit);
            }
            ok = 1;
        } else if (phrase->parms[i] == PHRASEPARM_POSTED) {
            bound = 1;
            int mask = iSPCH_GetPostedParm(iSPCH_GetBankParm(pick->bank, i));
            int count = pick->count;
            if (count > SPCH_MAXPICKS) {
                count = 0;
            }
            iSPCH_ShufflePicks(&pickInfo->picks[pick->start], count);
            for (int j = 0; j < count; j++) {
                unsigned char sel = pick->start + j;

                if (iSPCH_GetSampleSizeData(bank, pickInfo->picks[sel], &sample)) {
                    bit = sample.ids[i];
                    if (bit == 0xFF) {
                        bit = 0;
                    } else {
                        bit = bit < 32 ? 1 << bit : 0;
                    }
                    if (bit & mask) {
                        pick->sel = sel;
                        ok = 1;
                    }
                }
            }
        }
    }
    if (!ok && !bound) {
        ok = 1;
        pick->sel = pick->start + iSPCH_Rand(pick->count, pick->bank);
    }
    return ok;
}

// Picks a sample for each phrase of a sentence.
int iSPCH_SentenceMakeChoice(SentencePickInfo* pickInfo, VoxSentence* sentence, int mode, int limit)
{
    int result;

    iSPCH_ClearPostedParm();
    if (mode == SPCHFILTER_LIMIT) {
        iSPCH_RandomizeSentencePicks(sentence, pickInfo);
        result = iSPCH_ChooseSentenceIteratively(sentence, pickInfo, limit);
    } else {
        int numphrases = NUMPHRASES(sentence);

        result = 1;
        for (int i = 0; i < numphrases; i++) {
            if (pickInfo->entries[i].count == 0) {
                result = 0;
                return result;
            }
            if (!iSPCH_PickPhraseSample(
                    pickInfo, ps2_ptr_cast<VoxPhrase*>(ps2_ptr_cast<char*>(sentence) + sentence->phrases[i] * 4),
                    &pickInfo->entries[i])) {
                result = 0;
                return result;
            }
        }
    }
    return result;
}

// Reports the parameters of a sentence's chosen samples, as bits, for the rules that its phrases name.
void iSPCH_ConstantRuleSet(EventKey* key, VoxEvent* rec, VoxSentence* sentence, int first)
{
    int datId;
    int numphrases;
    int i;

    if (gCallbacks.setRule == 0) {
        return;
    }
    iSPCH_GetDatID(key, &datId);
    numphrases = NUMPHRASES(sentence);
    for (i = 0; i < numphrases; i++) {
        unsigned char* rules = ps2_ptr_cast<unsigned char*>(sentence) + sentence->phrases[i] * 4 + 0xC; // VoxPhrase::rules
        int j;

        for (j = 0; j < 4; j++) {
            SampleRequest sample;
            unsigned char rule = rules[j];

            if (rule != 0xFF) {
                int id = iSPCH_GetRuleID(rec, rule);
                int picked = static_cast<unsigned short>(gChosenKey.entries[i + first].sample);

                if (iSPCH_GetSampleSizeData(gVoxBanks[gChosenKey.entries[i + first].bank], picked, &sample)) {
                    long long bit = sample.ids[j] < 32 ? 1 << sample.ids[j] : 0;
                    gCallbacks.setRule(key, id, static_cast<int>(bit), datId);
                }
            }
        }
    }
}

// Hands the chosen samples of a sentence to the game; returns their length in 1/100 s.
int iSPCH_MakeSampleRequests(VoxSentence* sentence, EventKey* key, int first)
{
    int total = 0;
    int result = 0;
    int channel = 0;
    int datId;

    if (gCallbacks.sample != 0) {
        iSPCH_GetDatID(key, &datId);
        iSPCH_FindEventChannel(key, &channel);
        int numphrases = NUMPHRASES(sentence);
        for (int i = 0; i < numphrases; i++) {
            SampleRequest sample;
            SamplePlayInfo info;
            ChoiceEntry* entry = &gChosenKey.entries[first + i];
            int id = entry->bank;
            int picked = static_cast<unsigned short>(entry->sample);
            VOXBANKHDR* bank = gVoxBanks[id];

            if ((bank->flags & VOXBANK_CYCLED) && gClearCycle != 0) {
                iSPCH_ClearCycleBit(bank, picked);
            }
            if (iSPCH_GetSampleSizeData(bank, picked, &sample)) {
                int size = bank->end * ((bank->scale + 1) << 8);
                int pos = sample.start;

                if (entry->row != -1) {
                    pos = entry->row * size + pos;
                }
                info.pos = pos;
                info.bank = id;
                total += sample.length;
                info.length = sample.length;
                info.key = *key;
                info.datId = datId;
                info.channel = channel;
                info.subId = bank->subId;
                gCallbacks.sample(&info);
                iSPCHBank_AddToQueue(bank, picked);
            }
        }
        result = iSPCH_ConvertTime(total);
    }
    return result;
}

void iSPCH_InitSentencePickInfo(SentencePickInfo* pickInfo)
{
    pickInfo->used = 0;
    pickInfo->numphrases = 0;
}

void iSPCH_InitSentenceChoice(void)
{
    int i;

    gChosenKey.channel = -1;
    gChosenKey.count = 0;
    gChosenKey.numentries = 0;
    for (i = 0; i < MAXCHOSENSENTENCES; i++) {
        gChosenKey.records[i].event = 0;
        gChosenKey.records[i].sentence = 0;
        gChosenKey.records[i].index = 0;
        gChosenKey.records[i].used = 0;
        gChosenKey.records[i].Unknown0B = 0;
    }
    for (i = 0; i < MAXCHOSENSAMPLES; i++) {
        gChosenKey.entries[i].bank = -1;
        gChosenKey.entries[i].row = -1;
        gChosenKey.entries[i].sample = 0;
        gChosenKey.entries[i].Unknown06 = 0;
    }
}

// Adds a sentence to the ones to be played, unless they are another channel's.
void iSPCH_SaveChosenSentence(SentencePickInfo* pickInfo, int channel, VoxEvent* event, VoxSentence* sentence, int index,
                              int* data)
{
    int record;
    int i;
    int numphrases;
    int firstentry;

    if (gChosenKey.count >= MAXCHOSENSENTENCES || gChosenKey.numentries + NUMPHRASES(sentence) > MAXCHOSENSAMPLES) {
        return; // ONLINE: as many as there is room for
    }
    if (gChosenKey.channel < 0 || gChosenKey.channel == channel) {
        record = gChosenKey.count++;
        if (record < MAXCHOSENSENTENCES) {
            gChosenKey.channel = channel;
            gChosenKey.records[record].event = event;
            gChosenKey.records[record].sentence = sentence;
            gChosenKey.records[record].index = index;
            for (i = 0; i < SPCH_MAXPARMS; i++) {
                gChosenKey.records[record].data[i] = data[i];
            }
            gChosenKey.records[record].used = 1;
            numphrases = NUMPHRASES(sentence);
            firstentry = gChosenKey.numentries;
            for (i = 0; i < numphrases; i++) {
                gChosenKey.entries[firstentry + i].bank = pickInfo->entries[i].bank;
                gChosenKey.entries[firstentry + i].row = pickInfo->entries[i].row;
                gChosenKey.entries[firstentry + i].sample = pickInfo->picks[pickInfo->entries[i].sel];
            }
            gChosenKey.numentries += numphrases;
        }
    }
}

int iSPCH_OneChosen(int channel)
{
    int result = 0;

    if (gChosenKey.channel == channel) {
        result = gChosenKey.count > 0;
    }
    return result;
}

// Plays the chosen sentences of a channel. Returns the number of their samples.
int iSPCH_PlayChosen(int channel)
{
    int total = 0;

    if (iSPCH_OneChosen(channel)) {
        int numsentences = gChosenKey.count;

        for (int i = 0; i < numsentences; i++) {
            EventKey key = *ps2_ptr_cast<EventKey*>(gChosenKey.records[i].data);

            iSPCH_RuleSet(&key, gChosenKey.records[i].event, gChosenKey.records[i].index, gChosenKey.records[i].data);
            iSPCH_ConstantRuleSet(&key, gChosenKey.records[i].event, gChosenKey.records[i].sentence, total);
            iSPCH_MakeSampleRequests(gChosenKey.records[i].sentence, &key, total);
            total += NUMPHRASES(gChosenKey.records[i].sentence);
            if (i == 0) {
                if (key.id == gVoxInGame[channel].id) {
                    gVoxInGame[channel].repeats++;
                } else {
                    *ps2_ptr_cast<EventKey*>(&gVoxInGame[channel]) = key;
                    gVoxInGame[channel].repeats = 1;
                }
            }
        }
    }
    iSPCH_InitSentenceChoice();
    return total;
}

// Whether a parameter is what the context data asks for, 2 bits for each: 1 for not 0, 2 for not -1.
int iSPCH_ParmFitsContext(unsigned int context, unsigned int value, int parm)
{
    int match = 0;

    switch ((context >> (parm * 2)) & 3) {
    case 1:
        if (value != 0) {
            match = 1;
        }
        break;
    case 2:
        if (~value != 0) {
            match = 1;
        }
        break;
    }
    return match;
}

// Chooses a sentence for an event: tries them in a random order until one has samples for all of its phrases.
// Returns 1 if there is one, or -1 if the event has no sentences.
int iSPCH_ChooseSentence(int* data)
{
    unsigned char order[100];
    SentencePickInfo pickInfo;
    EventKey key;
    unsigned char missed = 0;
    int channel;
    int i = 0;
    int settings;
    int mask = 0;
    int hasContext;
    int filterLength = 0;
    int result = 0;
    int mode;
    int numsentences;
    VoxEvent* rec;

    key = *ps2_ptr_cast<EventKey*>(data);
    rec = iSPCH_FindEvent(&key);
    if (rec != 0 && iSPCH_FindEventChannel(&key, &channel) && iSPCH_RepeatEvent(rec, channel)) {
        mode = gFilterSetting[channel];
        if (gVoxEvents.urgent == 1) {
            mode++;
            if (mode > SPCHFILTER_SHORT) {
                mode = SPCHFILTER_SHORT;
            }
        }
        if ((rec->flags & (1 << VOXEVENT_FILTERED)) == 0 && mode == SPCHFILTER_LIMIT) {
            mode = SPCHFILTER_NONE;
        }
        if (mode != SPCHFILTER_NONE) {
            filterLength = iSPCH_GetFilterLength(&key);
        }
        settings = iSPCH_GetRuleSettings(&key, rec, data, &missed);
        iSPCH_OrderSentences(rec, order);
        numsentences = rec->numsentences < 100 ? rec->numsentences : 100; // ONLINE: as iSPCH_OrderSentences
        if (numsentences <= 0) {
            result = -1;
        } else {
            hasContext = (rec->flags >> VOXEVENT_CONTEXT) & 1;
            if (hasContext) {
                mask = validParmsMask(rec, data);
            }
            result = 0;
            while (result == 0 && i < numsentences) {
                int index = order[i];
                int fits = 1;
                VoxSentence* sentence;

                if (index < 0 || index >= numsentences) {
                    return result;
                }
                sentence = sentenceAt(rec, index);
                // Behind the context word stands the mask that each sentence asks for.
                if (hasContext && ps2_ptr_cast<unsigned short*>(contextData(rec) + 4)[index] != mask) {
                    fits = 0;
                }
                if (fits) {
                    iSPCH_InitSentencePickInfo(&pickInfo);
                    if (iSPCH_SentenceGetChoices(&pickInfo, sentence, data, settings, missed, mode) > 0) {
                        result = iSPCH_SentenceMakeChoice(&pickInfo, sentence, mode, filterLength);
                        if (result != 0) {
                            iSPCH_SaveChosenSentence(&pickInfo, channel, rec, sentence, index, data);
                        }
                    }
                }
                i++;
            }
        }
    }
    return result;
}

// Chooses a sentence for a queued event. The game may change the event's parameters when there is none.
int iSPCH_ChooseSingleSentence(int index)
{
    int* data = gVoxEvents.events[index].data;
    int result = iSPCH_ChooseSentence(data);

    if (result == 0 && gCallbacks.reparm != 0) {
        int attempt = 0;
        int status;

        do {
            status = gCallbacks.reparm(attempt, data);
            if (status >= 0) {
                result = iSPCH_ChooseSentence(data);
            }
            attempt++;
        } while (result == 0 && status > 0);
    }
    return result >= 0 ? result : 0;
}

void SPCH_SetPreLoadTicks(int ticks)
{
    gPreLoadTicks = ticks;
}

// The largest weight that each range of iSPCH_DecodeWeight's encoding holds. Nothing reads it.
int gWeightRangeLimit[8] = { 32, 126, 504, 2016, 8064, 32256, 129024, 516096 };
int multiple[8] = { 1, 4, 16, 64, 256, 1024, 4096, 16384 };
ChoiceState gChosenKey = { 0 };

} // namespace ssx::online::tricky::sound
