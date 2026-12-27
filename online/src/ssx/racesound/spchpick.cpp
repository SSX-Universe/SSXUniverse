// Copied from SSX (2000)'s decomp (lib/spch/spchpick.cpp): changed only to run in SSX Online (// ONLINE:).
#include "spch_internal.h"

namespace ssx::online::ssx1::sound {
struct BankRef {
    short bank;
    short row;
};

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

extern int multiple[8];
extern ChoiceState gChosenKey;

inline int iSPCH_AddSampleToValidPicks(SentencePickInfo* q, int value)
{
    int result = 0;

    if (q->used < SPCH_MAXPICKS) {
        result = 1;
        q->picks[q->used] = value;
        q->used++;
    }
    return result;
}

// The context data after an event's sentence offsets and rules.
// Descriptive name: contextData (SSX 3 has the same helper).
inline char* contextData(VoxEvent* rec)
{
    return ps2_ptr_cast<char*>(eventRules(rec)) + ((rec->numrules * 3 + 3) & ~3);
}

// The datId of a file of events.
int iSPCH_GetBankNumber(VoxDat* dat)
{
    return dat->datId;
}

// Whether a sample's parameters are among those that a phrase asks for.
int iSPCH_MatchSample(int bank, SampleRequest* sample, VoxPhrase* phrase, int* values)
{
    int ok = 1;
    int n = phrase->key.numparms;

    if (n >= 5) {
        ok = 0;
    } else {
        for (int i = 0; i < n; i++) {
            unsigned int id = sample->ids[i];

            ok = 0;
            if (id < 32) {
                unsigned int bit = 1 << id;
                unsigned int value = phrase->parms[i] & 0xF;

                if (bit & phrase->mask[i]) {
                    if (value >= SPCH_MAXPARMS) { // ONLINE: an event has no more
                        ok = 0;
                    } else if (value == 0) {
                        ok = 1;
                    } else {
                        if (bit & values[value]) {
                            ok = 1;
                        }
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

// Which bank (and row) a phrase takes its samples from; -2 marks a bank that the event's parameter can't name.
int iSPCH_GetPhraseBank(PhraseKey* key, unsigned int* data, BankRef* out)
{
    unsigned int lookup = key->bankParm >> 4;
    unsigned int parm = key->bankParm & 0xF;
    unsigned int id = key->id;
    int bank;
    int none = -1;

    out->row = none;
    out->bank = none;
    switch (lookup) {
    case PHRASEBANK_ANY:
        out->bank = iSPCH_FindBank(id);
        break;
    case PHRASEBANK_SUBBANK:
        if (parm >= SPCH_MAXPARMS) {
            bank = -2;
        } else {
            bank = data[parm];
        }
        if (bank >= 0) {
            if (bank >= gNumBanks) {
                bank = -2;
            } else if (!gVoxBanks[bank] || gVoxBanks[bank]->id != id) { // ONLINE: or an empty place
                if (bank != -2) {
                    bank = -1;
                }
            }
        }
        out->bank = bank;
        break;
    case PHRASEBANK_ROW:
        bank = iSPCH_FindBank(id);
        if (parm < SPCH_MAXPARMS && iSPCH_TestSubBankBounds(bank, data[parm])) { // ONLINE: one there is
            out->row = data[parm];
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

// Marks a sample as used in this game.
void iSPCH_ClearCycleBit(VOXBANKHDR* bank, int bit)
{
    unsigned char* data = bankData(bank);
    data += (bit / 8 + 1);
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

// Whether the bank has a sample and, with cycle bits, it is still to be used; without them, whether it is in the
// phrase's row.
int iSPCH_SampleExists(PhrasePickInfo* pick, VOXBANKHDR* bank, int sample)
{
    int result = 1;

    if (bank->width < sample) {
        result = 0;
    } else {
        if (pick->row != -1) {
            result = iSPCH_CheckTemplateSample(pick, bank, sample);
        }
        // the repeat bits, when the bank has them, replace the sub-bank row's answer
        if (bank->flags & VOXBANK_CYCLED) {
            result = iSPCH_TestBit(bankData(bank) + 1, sample);
        }
    }
    return result;
}

// Lists the samples of a phrase's bank that fit; when all of them were played recently, the oldest one.
int iSPCH_ChooseSamples(SentencePickInfo* q, PhrasePickInfo* pick, VoxPhrase* phrase, int* values)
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
                count += iSPCH_AddSampleToValidPicks(q, i);
            }
        }
    }
    if (count == 0 && best != -1) {
        count = iSPCH_AddSampleToValidPicks(q, best);
    }
    return count;
}

// The time that so many bytes of samples take, in 1/100 s.
int iSPCH_ConvertTime(int size)
{
    int result = 0;

    if (gDataRate != 0) {
        result = size * 100 / gDataRate;
    }
    return result;
}

// The time that the picked samples of a sentence take, in 1/100 s.
int iSPCH_SentenceLength(VoxSentence* sentence, SentencePickInfo* q)
{
    int total = 0;
    int n = NUMPHRASES(sentence);

    for (int i = 0; i < n; i++) {
        SampleRequest sample;
        int picked = q->picks[q->entries[i].sel];
        VOXBANKHDR* bank = gVoxBanks[q->entries[i].bank];

        if (iSPCH_GetSampleSizeData(bank, picked, &sample)) {
            total += sample.length;
        }
    }
    return iSPCH_ConvertTime(total);
}

// A weight is 5 bits times a power of 4.
int iSPCH_DecodeWeight(unsigned char a)
{
    return (a & 0x1F) * multiple[a >> 5];
}

// A weighted random order of an event's sentences; those without weight come last.
void iSPCH_OrderSentences(VoxEvent* rec, unsigned char* order)
{
    int weights[100];
    int n = rec->numsentences;
    int total = 0;
    unsigned char* sentence;
    int k;
    int i;

    for (i = 0; i < n; i++) {
        sentence = ps2_ptr_cast<unsigned char*>(rec) + rec->index[i] * 4;

        weights[i] = iSPCH_DecodeWeight(*sentence);
        total += iSPCH_DecodeWeight(*sentence);
    }
    for (k = 0; total > 0 && k < n; k++) { // ONLINE: k
        int r = iSPCH_Rand(total, -1);

        for (i = 0; i < n; i++) {
            r -= weights[i];
            if (r < 0) {
                break;
            }
        }
        if (i >= n) { // ONLINE: it can't be
            break;
        }
        order[k] = i;
        total -= weights[i];
        weights[i] = 0;
    }
    for (i = 0; i < n; i++) {
        sentence = ps2_ptr_cast<unsigned char*>(rec) + rec->index[i] * 4;

        if (iSPCH_DecodeWeight(*sentence) == 0 && k < n) {
            order[k] = i;
            k++;
        }
    }
}

// Whether an event may be played, or has already been repeated as often as it may.
int iSPCH_RepeatEvent(VoxEvent* rec, int channel)
{
    int result = 1;

    if (rec->id == gVoxInGame[channel].id) {
        int maxrepeats = rec->maxrepeats;
        if (maxrepeats > 0 && gVoxInGame[channel].repeats >= maxrepeats) {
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

// Lists the candidate samples of every phrase of a sentence; 1 when each phrase has some, -1 for a missing bank.
int iSPCH_SentenceGetChoices(SentencePickInfo* q, VoxSentence* sentence, int* values, int settings,
                                        int missed, int mode)
{
    int result = 1;
    int n = NUMPHRASES(sentence);

    if (n > SPCH_MAXPHRASES || !iSPCH_ShortRuleStatus(sentence, mode) || !iSPCH_TestRuleBits(settings, missed, &sentence->rule)) {
        result = 0;
    } else {
        q->numphrases = n;
        for (int i = 0; i < n; i++) {
            PhrasePickInfo* pick = &q->entries[i];

            pick->start = q->used;
            VoxPhrase* phrase = ps2_ptr_cast<VoxPhrase*>(ps2_ptr_cast<char*>(sentence) + sentence->phrases[i] * 4);
            if (!iSPCH_GetPhraseBank(&phrase->key, ps2_ptr_cast<unsigned int*>(values),
                                     ps2_ptr_cast<BankRef*>(pick))) {
                result = 0;
                if (pick->bank == -2) {
                    result = -1;
                    pick->bank = result;
                }
                break;
            }
            int count = iSPCH_ChooseSamples(q, pick, phrase, values);
            if (count != 0) {
                pick->count = count;
            } else {
                result = 0;
                break;
            }
        }
    }
    return result;
}

// Shuffles the samples that fit each phrase.
void iSPCH_RandomizeSentencePicks(VoxSentence* sentence, SentencePickInfo* q)
{
    int n = NUMPHRASES(sentence);

    for (int i = 0; i < n; i++) {
        PhrasePickInfo* pick = &q->entries[i];
        unsigned int count = pick->count;
        unsigned char* picks = &q->picks[pick->start];
        int half = count / 2;

        for (int j = 0; j < half; j++) {
            int k = iSPCH_Rand(count, pick->bank);
            unsigned char tmp = picks[j];

            picks[j] = picks[k];
            picks[k] = tmp;
        }
    }
}

// Goes on to the next combination of samples. Returns 1 after the last one.
int iSPCH_IterateChoice(VoxSentence* r, PhrasePickInfo* entries)
{
    int wrapped = 0;
    int stop = 0;
    int k = NUMPHRASES(r) - 1;
    PhrasePickInfo* e = &entries[k];
    int t = e->count;
    int end = e->start + t;
    do {
        if (++e->sel < end) {
            stop = 1;
        } else {
            e->sel = e->start;
            if (--k < 0) {
                stop = 1;
                wrapped = 1;
            }
            if (k < 0) { // ONLINE: there is none before the first
                break;
            }
            e = &entries[k];
            t = e->count;
            end = e->start + t;
        }
    } while (!stop);
    return wrapped;
}

// Steps through the combinations until the sentence is shorter than the limit.
int iSPCH_ChooseSentenceIteratively(VoxSentence* sentence, SentencePickInfo* q, int limit)
{
    int ok = 0;
    int done = 0;
    int n = NUMPHRASES(sentence);

    for (int i = 0; i < n; i++) {
        q->entries[i].sel = q->entries[i].start;
    }
    while (!done && !ok) {
        if (iSPCH_SentenceLength(sentence, q) < limit) {
            ok = 1;
            done = 1;
        } else {
            done = iSPCH_IterateChoice(sentence, q->entries);
        }
    }
    return ok;
}

// Picks a sample for each phrase of a sentence.
int iSPCH_SentenceMakeChoice(SentencePickInfo* q, VoxSentence* sentence, int mode, int limit)
{
    int result = 0;

    if (mode == SPCHFILTER_LIMIT) {
        iSPCH_RandomizeSentencePicks(sentence, q);
        result = iSPCH_ChooseSentenceIteratively(sentence, q, limit);
    } else {
        int n = NUMPHRASES(sentence);

        for (int i = 0; i < n; i++) {
            PhrasePickInfo* pick = &q->entries[i];
            if (pick->count == 0) {
                result = 0;
                goto done;
            }
            pick->sel = pick->start + iSPCH_Rand(pick->count, pick->bank);
            result = 1;
        }
    }
done:
    return result;
}

// Reports the rules that the chosen samples of a sentence set.
void iSPCH_ConstantRuleSet(VoxEvent* rec, VoxSentence* sentence, int first)
{
    if (gSetRuleCallback == 0) {
        return;
    }
    int n = NUMPHRASES(sentence);
    for (int i = 0; i < n; i++) {
        VoxPhrase* phrase = ps2_ptr_cast<VoxPhrase*>(ps2_ptr_cast<char*>(sentence) + sentence->phrases[i] * 4);

        for (int j = 0; j < 4; j++) {
            unsigned int rule = phrase->parms[j] >> 4;

            if (rule != 0xF) {
                SampleRequest sample;
                int id = iSPCH_GetRuleID(rec, rule);
                int picked = static_cast<unsigned short>(gChosenKey.entries[i + first].sample);

                if (iSPCH_GetSampleSizeData(gVoxBanks[gChosenKey.entries[first + i].bank], picked, &sample)) {
                    long long bit = sample.ids[j] < 32 ? 1LL << sample.ids[j] : 0; // ONLINE: a sample can have fewer
                    gSetRuleCallback(rec->id, id, static_cast<int>(bit));
                }
            }
        }
    }
}

// Hands the chosen samples of a sentence to the game; returns the time they take, in 1/100 s.
int iSPCH_MakeSampleRequests(VoxSentence* sentence, int key, int first)
{
    int total = 0;
    int value = 0;
    int n = NUMPHRASES(sentence);

    for (int i = 0; i < n; i++) {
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
            int pos = sample.start;
            int size = bank->end * ((bank->scale + 1) << 8);

            if (entry->row != -1) {
                pos = entry->row * size + pos;
            }
            total += sample.length;
            iSPCH_GetEventDatValue(key, &value);
            info.bank = id;
            info.pos = pos;
            info.length = sample.length;
            info.channel = value;
            info.subId = bank->subId;
            info.key = key;
            gSampleRequestCallback(&info);
            iSPCHBank_AddToQueue(bank, picked);
        }
    }
    ASSERT(key >= 0); // compiles to nothing; only with it does the function match
    return iSPCH_ConvertTime(total);
}

void iSPCH_InitSentencePickInfo(SentencePickInfo* q)
{
    q->used = 0;
    q->numphrases = 0;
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
void iSPCH_SaveChosenSentence(SentencePickInfo* q, int channel, VoxEvent* event, VoxSentence* sentence, int index, int* data)
{
    int n;
    int i;
    int m;
    int j;

    if (gChosenKey.channel < 0 || gChosenKey.channel == channel) {
        if (gChosenKey.count >= MAXCHOSENSENTENCES || gChosenKey.numentries + NUMPHRASES(sentence) > MAXCHOSENSAMPLES) { // ONLINE: no more fit
            return;
        }
        n = gChosenKey.count++;
        if (n < MAXCHOSENSENTENCES) {
            gChosenKey.channel = channel;
            gChosenKey.records[n].event = event;
            gChosenKey.records[n].sentence = sentence;
            gChosenKey.records[n].index = index;
            for (i = 0; i < SPCH_MAXPARMS; i++) {
                gChosenKey.records[n].data[i] = data[i];
            }
            gChosenKey.records[n].used = 1;
            m = NUMPHRASES(sentence);
            j = gChosenKey.numentries;
            for (i = 0; i < m; i++) {
                gChosenKey.entries[j + i].bank = q->entries[i].bank;
                gChosenKey.entries[j + i].row = q->entries[i].row;
                gChosenKey.entries[j + i].sample = q->picks[q->entries[i].sel];
            }
            gChosenKey.numentries += m;
        }
    }
}

// Whether there are sentences to be played on a channel.
int iSPCH_OneChosen(int channel)
{
    int result = 0;

    if (gChosenKey.channel == channel) {
        result = gChosenKey.count > 0;
    }
    return result;
}

// Plays the sentences saved for a channel; returns the number of phrases.
int iSPCH_PlayChosen(int channel)
{
    int total = 0;

    if (iSPCH_OneChosen(channel)) {
        int n = gChosenKey.count;

        for (int i = 0; i < n; i++) {
            int key = gChosenKey.records[i].data[0];

            iSPCH_RuleSet(gChosenKey.records[i].event, gChosenKey.records[i].index, gChosenKey.records[i].data);
            iSPCH_ConstantRuleSet(gChosenKey.records[i].event, gChosenKey.records[i].sentence, total);
            iSPCH_MakeSampleRequests(gChosenKey.records[i].sentence, key, total);
            total += gChosenKey.records[i].sentence->countAndUse >> 2;
            if (i == 0) {
                if (key == gVoxInGame[channel].id) {
                    gVoxInGame[channel].repeats++;
                } else {
                    gVoxInGame[channel].id = key;
                    gVoxInGame[channel].repeats = 1;
                }
            }
        }
    }
    iSPCH_InitSentenceChoice();
    return total;
}

inline unsigned short* contextValues(VoxEvent* rec)
{
    return ps2_ptr_cast<unsigned short*>(ps2_ptr_cast<char*>(eventRules(rec)) + ((rec->numrules * 2 + 3) & ~3) + 4);
}
inline unsigned short* sentenceIndex(VoxEvent* rec)
{
    return rec->index;
}
// Whether a parameter is what the context data asks for, 2 bits for each: 1 for not 0, 2 for not -1.
inline int spchParmFits(unsigned int context, unsigned int value, int parm)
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

// One bit per event value that fits what the context word asks for.
inline int spchValidParms(unsigned int word, int* data)
{
    unsigned short bit = 1;
    unsigned short bits = 0;

    for (int i = 0; i < SPCH_MAXPARMS; i++) {
        if (spchParmFits(word, i + 1 < SPCH_MAXPARMS ? data[i + 1] : 0, i)) {
            bits |= bit;
        }
        bit <<= 1;
    }
    return bits;
}
// The order of the declarations decides the stack slots.
// Chooses a sentence of an event and saves it for its channel; -1 when the event has none.
int iSPCH_ChooseSentence(int* data)
{
    unsigned char order[100]; // sentence numbers, best first
    SentencePickInfo q;
    int settings;
    int result = 0;
    int mode;
    int mask = 0;
    int hasContext;
    int channel;
    int i = 0;
    int limit = 0;
    int n;
    unsigned char missed = 0;
    int key = data[0];
    VoxEvent* rec = ps2_ptr_cast<VoxEvent*>(iSPCH_FindEvent(key));

    if (rec != 0 && iSPCH_GetEventDatValue(key, &channel) && iSPCH_RepeatEvent(rec, channel)) {
        mode = gFilterSetting;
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
            limit = iSPCH_GetFilterLength(key);
        }
        settings = iSPCH_GetRuleSettings(rec, data, &missed);
        iSPCH_OrderSentences(rec, order);
        n = rec->numsentences;
        if (n <= 0) {
            result = -1;
        } else {
            hasContext = (rec->flags >> VOXEVENT_CONTEXT) & 1;
            if (hasContext) {
                mask = spchValidParms(*ps2_ptr_cast<unsigned int*>(ps2_ptr_cast<char*>(eventRules(rec)) + ((rec->numrules * 2 + 3) & ~3)), data);
            }
            result = 0;
            while (result == 0 && i < n) {
                int which = order[i];
                int fits = 1;
                VoxSentence* sentence;

                if (which < 0 || which >= n) {
                    return result;
                }
                sentence = ps2_ptr_cast<VoxSentence*>(ps2_ptr_cast<char*>(rec) + sentenceIndex(rec)[which] * 4);
                if (hasContext && contextValues(rec)[which] != mask) {
                    fits = 0;
                }
                if (fits) {
                    iSPCH_InitSentencePickInfo(&q);
                    if (iSPCH_SentenceGetChoices(&q, sentence, data, settings, missed, mode) > 0) {
                        result = iSPCH_SentenceMakeChoice(&q, sentence, mode, limit);
                        if (result != 0) {
                            iSPCH_SaveChosenSentence(&q, channel, rec, sentence, which, data);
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

    if (result == 0 && gReparmCallback != 0) {
        int attempt = 0;
        int status;

        do {
            status = gReparmCallback(attempt, data);
            if (status >= 0) {
                result = iSPCH_ChooseSentence(data);
            }
            attempt++;
        } while (result == 0 && status > 0);
    }
    return result >= 0 ? result : 0;
}

// How long before it is heard a sentence is chosen: events age by it.
void SPCH_SetPreLoadTicks(int value)
{
    gPreLoadTicks = value;
}

// The unit's initialised data (retail's values; scripts/check_data.py compares them).
int multiple[8] = { 1, 4, 0x10, 0x40, 0x100, 0x400, 0x1000, 0x4000 };

// The largest weight each multiple can write, rounded up (SSX 3's name). Nothing in the program refers to it.
int gWeightRangeLimit[8] = { 32, 126, 504, 2016, 8064, 32256, 129024, 516096 };

ChoiceState gChosenKey = { 0 };

// The unit's small variables.
int gClearCycle = 1;

} // namespace ssx::online::ssx1::sound
