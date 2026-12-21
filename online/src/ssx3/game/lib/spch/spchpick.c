// Copied from SSX 3 (the decomp's src/lib/spch/spchpick.c).
#include "lib/spch/spchpriv.h"

int iSPCH_GetGlobalMatchParmsArray(EventSpec* key, void** out);

int iSPCH_MatchSample(VoxSentence* r, VoxPhrase* pat, int* vals, unsigned char* bits) {
    int ok = 1;
    int n = pat->count;
    int i;

    if (n >= 5) {
        ok = 0;
    } else {
        for (i = 0; i < n; i++) {
            unsigned int id = bits[i];
            unsigned int bit;
            int v;
            unsigned int* mp;

            ok = 0;
            if (id < 32) {
                bit = 1 << id;
                v = pat->ids[i];
                mp = &pat->mask[i];
                if (bit & *mp) {
                    if (v == 0 || v == 0xFE) {
                        ok = 1;
                    } else if (v == 0xFF) {
                        unsigned int c = pat->idx[i];
                        if (c & 0x80) {
                            unsigned char* words;
                            c &= 0x7F;
                            words = (unsigned char*)r + ((((r->b4 >> 2) + 3) & 0xFFFFFFFC) + 8) + ((r->b6 * 4 + 3) & 0xFFFFFFFC);
                            ok = 0;
                            if (bit & ((int*)words)[c]) ok = 1;
                        } else {
                            EventSpec key;
                            unsigned char* out;
                            key = *(EventSpec*)vals;
                            if (iSPCH_GetGlobalMatchParmsArray(&key, (void**)&out)) {
                                ok = 0;
                                if (id == out[c]) ok = 1;
                            }
                        }
                    } else {
                        ok = 0;
                        if (v < 24 && (bit & *(vals + v))) ok = 1; /* ONLINE: within the words */
                    }
                }
            } else {
                break;
            }
            if (!ok) break;
        }
    }
    return ok;
}

int iSPCH_TestBit(unsigned char* map, int bit) {
    unsigned char mask = 1 << (bit % 8);
    return map[bit / 8] & mask;
}

int iSPCH_CheckTemplateSample(PhrasePickInfo* ref, VOXBANKHDR* s, int col) {
    int current = ref->row;
    int res = 0;

    if (current < s->limit) {
        int k = 0;
        unsigned char* matrix;
        unsigned char* rowsEnd;
        col += s->width * current;
        rowsEnd = SLOT_DATA(s);
        if (s->flags & 0x80) {
            k = (s->width + 7) / 8 + 1;
        }
        matrix = rowsEnd + k;
        if (s->count) {
            matrix += s->count + 1;
        }
        res = iSPCH_TestBit(matrix, col);
    }
    return res;
}

int iSPCH_SampleExists(PhrasePickInfo* ref, VOXBANKHDR* s, int col) {
    int result = 1;
    int width = s->width;

    if (width < col) {
        result = 0;
        goto end;
    }
    if (ref->row != -1) {
        result = iSPCH_CheckTemplateSample(ref, s, col);
        if (!result) {
            goto end;
        }
    }
    if (s->flags & 0x80) {
        unsigned char* map = SLOT_DATA(s) + 1;
        result = iSPCH_TestBit(map, col);
    }
end:
    return result;
}

int iSPCHBank_GetSampleTimeInQueue(VOXBANKHDR* s, int sample);

/* Public inline functions: inlined here, their out-of-line copies are written at the end of the file (where retail
   has them, uncalled). */
int iSPCH_HasMatchParmToPost(VoxPhrase* pat) {
    int i = 0;
    int result = 0;
    int n = pat->count;

    for (; i < n; i++) {
        if (pat->ids[i] == 0xFE) {
            result = 1;
            break;
        }
    }
    return result;
}

int iSPCH_BankHasValidSamples(VoxPhrase* pat, VOXBANKHDR* s, unsigned int* masks) {
    int n = s->flags & 0xF;
    int result = 1;
    int i = 0;
    unsigned int* words = (unsigned int*)((unsigned char*)s + ((s->width * (n + 2) + 15) & 0x3FFC));

    for (; i < n; i++) {
        int id = pat->ids[i];
        if (id == 0 || id == 0xFF) {
            continue;
        }
        if (id != 0xFE) {
            if (id >= 24 || !(words[i] & masks[id])) { /* ONLINE: as above */
                result = 0;
                goto end;
            }
        }
    }
end:
    return result;
}

int iSPCH_AddSampleToValidPicks(SentencePickInfo* q, int value) {
    int result = 0;

    if (q->used < 200) {
        result = 1;
        q->buf[q->used] = value;
        q->used++;
    }
    return result;
}

/* iSPCH_PostMatchParmValue as the loop in iSPCH_ChooseSamples inlines it: retail's mask register there needs the
   b6 word count rounded up as well. Calling iSPCH_PostMatchParmValue in the loop scores 95.16%, and rounding inside
   iSPCH_PostMatchParmValue breaks its out-of-line copy (83.7%). */
static __inline void Unk_postMatchParm(VoxSentence* r, VoxPhrase* pat, unsigned char* bits) {
    int i = 0;
    unsigned int* words =
        (unsigned int*)((unsigned char*)r + ((((r->b4 >> 2) + 3) & 0xFFFFFFFC) + 8) + ((r->b6 * 4 + 3) & 0xFFFFFFFC));
    int n = pat->count;

    for (; i < n; i++) {
        if (pat->ids[i] == 0xFE) {
            unsigned int c = pat->idx[i];
            if (c & 0x80) {
                words[c & 0x7F] |= 1 << bits[i];
            }
        }
    }
}

void iSPCH_PostMatchParmValue(VoxSentence* r, VoxPhrase* pat, unsigned char* bits) {
    int i = 0;
    unsigned int* words = RECORD_WORDS(r);
    int n = pat->count;

    for (; i < n; i++) {
        if (pat->ids[i] == 0xFE) {
            unsigned int c = pat->idx[i];
            if (c & 0x80) {
                words[c & 0x7F] |= 1 << bits[i];
            }
        }
    }
}

// 98.28%: same behaviour, see docs/problematic_functions.md.
int iSPCH_ChooseSamples(SentencePickInfo* q, VoxSentence* r, PhrasePickInfo* e, VoxPhrase* pat, int* data) {
    int count = 0;
    int width;
    int bestTime = 0;
    int best = -1;
    int stride;
    int hasPost = iSPCH_HasMatchParmToPost(pat);
    VOXBANKHDR* s = gVoxBanks[e->id];

    width = s->width;
    if (iSPCH_BankHasValidSamples(pat, s, data)) {
        unsigned char* rows = s->rows;
        unsigned char* p = rows + 2;
        int i;

        stride = (s->flags & 0xF) + 2;
        for (i = 0; i < width; i++) {
            if (iSPCH_MatchSample(r, pat, data, p) && iSPCH_SampleExists(e, s, i)) {
                int time = iSPCHBank_GetSampleTimeInQueue(s, i);

                if (time > 0) {
                    if (time > bestTime) {
                        bestTime = time;
                        best = i;
                    }
                } else {
                    count += iSPCH_AddSampleToValidPicks(q, i);
                    if (hasPost) {
                        Unk_postMatchParm(r, pat, p);
                    }
                }
            }
            p += stride;
        }
        if (count == 0 && best != -1) {
            count = iSPCH_AddSampleToValidPicks(q, best);
            if (hasPost) {
                // Passed straight in, not through p: that keeps retail's size and spill slots.
                iSPCH_PostMatchParmValue(r, pat, rows + best * stride + 2);
            }
        }
    }
    return count;
}

typedef struct {
    char pad0[6];
    unsigned char count;     /* 0x6 */
    char pad7[5];
    unsigned short index[1]; /* 0xC: count entries, word offsets of the weight bytes */
} UnkWeights;

/* A weight byte: the low 5 bits scaled by multiple[top 3 bits]. */
int iSPCH_DecodeWeight(unsigned char a) {
    return (a & 0x1F) * multiple[a >> 5];
}

void iSPCH_OrderSentences(UnkWeights* w, unsigned char* out) {
    int weights[100];
    int n = w->count < 100 ? w->count : 100; /* ONLINE: as many as there is room for */
    int total = 0;
    int k;
    int i;
    int r;
    int* p;
    unsigned short* idx;
    unsigned char* e;

    if (n != 0) {
        p = weights;
        idx = w->index;
        i = n;
        do {
            e = (unsigned char*)w + *idx * 4;
            *p = iSPCH_DecodeWeight(*e);
            p++;
            total += iSPCH_DecodeWeight(*e);
            idx++;
        } while (--i != 0);
    }
    for (k = 0; total > 0; k++) {
        r = iSPCH_Rand(total, -1);
        for (i = 0; i < n; i++) {
            r -= weights[i];
            if (r < 0) {
                break;
            }
        }
        out[k] = i;
        total -= weights[i];
        weights[i] = 0;
    }
    for (i = 0; i < n; i++) {
        e = (unsigned char*)w + w->index[i] * 4;
        if (iSPCH_DecodeWeight(*e) == 0) {
            out[k] = i;
            k++;
        }
    }
}

// Checks a sentence's chosen samples against its shared variables (k clears the variable words); 1 when they agree.
// A phrase needing a variable nothing has bound yet waits for the next pass.
int iSPCH_TestMatchParms(SentencePickInfo* q, VoxSentence* r) {
    UnkSpan span;
    int ok = 1;
    int i;
    int k;
    int j;
    int n;
    int again;
    int cnt;
    unsigned int* words;
    VoxPhrase* p;
    int c;
    int m;
    unsigned char* list;

    words = RECORD_WORDS(r);
    for (k = 0; k < r->count; k++) {
        words[k] = 0;
    }
    for (i = 11; i >= 0; i--) {
        q->entries[i].flag = 0;
    }
    n = r->b4 >> 2;
    do {
        again = 1;
        i = 0;
        if (n != 0) {
            list = r->hdr;
            do {
            if (q->entries[i].flag == 0) {
                q->entries[i].flag = 1;
                p = (VoxPhrase*)((int*)r + list[i]);
                cnt = p->count < 4 ? p->count : 4; /* ONLINE: a sample has four parameters (span.ids) */
                if (!iSPCH_GetSampleSizeData(gVoxBanks[q->entries[i].id], q->buf[q->entries[i].sel], &span)) {
                    ok = 0;
                    goto end;
                }
                for (j = 0; j < cnt; j++) {
                    c = p->idx[j];
                    if (c == 0xFF) {
                        continue;
                    }
                    if (!(c & 0x80)) {
                        continue;
                    }
                    c &= 0x7F;
                    if (p->ids[j] == 0xFF) {
                        m = words[c];
                        if (m == 0) {
                            q->entries[i].flag = 0;
                            again = 0;
                            continue;
                        }
                        if (!((m >> span.ids[j]) & 1)) {
                            ok = 0;
                            goto end;
                        }
                    } else if (p->ids[j] == 0xFE) {
                        words[c] = 1 << span.ids[j];
                    }
                }
            }
                i++;
            } while (i < n);
        }
    } while (!again);
end:
    return ok;
}

int iSPCH_TestRuleBits(unsigned char value, unsigned char ignore, EventSpec* key);
int iSPCH_FindBank(unsigned short id);
int iSPCH_FindSubBank(unsigned short id, unsigned short subId);
int iSPCH_TestSubBankBounds(int index, unsigned int value);
int iSPCH_ChooseSamples(SentencePickInfo* q, VoxSentence* r, PhrasePickInfo* e, VoxPhrase* pat, int* data);

/* The record's words, as RECORD_WORDS but with the b6 words' size rounded up too. */
static __inline unsigned int* Unk_words(VoxSentence* r) {
    return (unsigned int*)((unsigned char*)r + ((((r->b4 >> 2) + 3) & 0xFFFFFFFC) + 8) + ((r->b6 * 4 + 3) & 0xFFFFFFFC));
}

/* The sentence's kind (b4 & 3) against the filter mode: 1 = only mode 2, 2 = never mode 2. */
int iSPCH_ShortRuleStatus(VoxSentence* r, int kind) {
    unsigned int mode = r->b4 & 3;

    if ((mode == 1 && kind == 2) || (mode == 2 && kind != 2)) {
        return 1;
    }
    return mode == 0;
}

/* The first two fields of a PhrasePickInfo. */
typedef struct {
    short slot;
    short sub;
} UnkBankRef;

/* iSPCH_GetPhraseBank, inlined here: the out-of-line copy is at the end of the file. No single body matches both:
   the inlined test needs `slot = out->slot; if (slot <= -1) return 0;` (with the end copy's form the jump becomes
   slti/movn, 98.2%), the out-of-line copy needs `if (out->slot > -1) return 1;` (92.9% with this form). */
static __inline int Unk_getPhraseBank(EventSpec* key, int* table, UnkBankRef* out) {
    unsigned short id = key->id;
    unsigned int mode = key->b3;
    unsigned int sel = key->b2;
    int slot;
    int none = -1;

    out->sub = none;
    out->slot = none;
    switch (mode) {
    case 0:
        out->slot = iSPCH_FindBank(id);
        break;
    case 1:
        if (sel >= 20) {
            out->slot = none;
        } else {
            out->slot = iSPCH_FindSubBank(id, *(unsigned short*)&table[sel]);
        }
        break;
    case 2: {
        int* entry;
        int bank = iSPCH_FindBank(id);
        if (sel >= 20) { /* ONLINE: within the words, as in case 1 */
            break;
        }
        entry = &table[sel];
        if (iSPCH_TestSubBankBounds(bank, *entry)) {
            out->sub = *(unsigned short*)entry;
        } else {
            bank = -1;
        }
        out->slot = bank;
        break;
    }
    }
    slot = out->slot;
    if (slot <= -1) {
        return 0;
    }
    return 1;
}

// Fills in the candidate samples of every phrase of a sentence, in up to 200 passes so a phrase can wait for a
// variable another one binds; 1 on success.
int iSPCH_SentenceGetChoices(SentencePickInfo* q, VoxSentence* r, int* data, int settings, int missed, int mode) {
    int result = 1;
    int done;
    int tries;
    int n = r->b4 >> 2;
    int i;

    tries = 200;
    if (n > 12 || !iSPCH_ShortRuleStatus(r, mode) || !iSPCH_TestRuleBits(settings, missed, (EventSpec*)r)) {
    fail:
        result = 0;
        goto end;
    }
    {
        unsigned int* words = RECORD_WORDS(r);
        int k;

        for (k = 0; k < r->count; k++) {
            words[k] = 0;
        }
    }
    q->b60 = n;
    do {
        unsigned char* list;

        done = 1;
        tries--;
        i = 0;
        if (n != 0) {
            list = r->hdr;
            do {
            PhrasePickInfo* e = &q->entries[i];
            VoxPhrase* pat = (VoxPhrase*)((int*)r + list[i]);
            int ok = 1;
            int j;
            int total = pat->count;

            for (j = 0; j < total; j++) {
                if (pat->ids[j] == 0xFF) {
                    int idx = pat->idx[j];

                    if (idx != 0xFF && (idx & 0x80)) {
                        unsigned int* words = Unk_words(r);

                        if (words != 0) {
                            idx &= 0x7F;
                            if (words[idx] == 0) {
                                ok = 0;
                                break;
                            }
                        }
                    }
                }
            }
            if (!ok) {
                done = 0;
            } else if (e->flag == 0) {
                int count;

                e->start = q->used;
                if (!Unk_getPhraseBank((EventSpec*)pat, data, (UnkBankRef*)e)) {
                    goto fail;
                }
                count = iSPCH_ChooseSamples(q, r, e, pat, data);
                if (count == 0) {
                    result = 0;
                    goto end;
                }
                e->count = count;
                e->flag = 1;
            }
                i++;
            } while (i < n);
        }
    } while (!done && tries > 0);
    if (tries == 0) {
        result = 0;
    }
end:
    return result;
}

int iSPCH_TestMatchParms(SentencePickInfo* q, VoxSentence* r);

/* The sentence's queued sample data as a percentage of gDataRate. */
int iSPCH_SentenceLength(VoxSentence* r, SentencePickInfo* q) {
    int v;
    int total = 0;
    int i;
    int result;
    int n = r->b4 >> 2;

    for (i = 0; i < n; i++) {
        if (iSPCH_GetSampleSizeData(gVoxBanks[q->entries[i].id], q->buf[q->entries[i].sel], &v)) {
            total += v;
        }
    }
    result = 0;
    if (gDataRate != 0) {
        result = total * 100 / gDataRate;
    }
    return result;
}

/* Steps the selections to the next combination like an odometer; returns 1 when it wraps. */
int iSPCH_IterateChoice(VoxSentence* r, PhrasePickInfo* entries) {
    int wrapped = 0;
    int stop = 0;
    int k = (r->b4 >> 2) - 1;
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
            e = &entries[k];
            t = e->count;
            end = e->start + t;
        }
    } while (!stop);
    return wrapped;
}

int iSPCH_ChooseSentenceIteratively(VoxSentence* r, SentencePickInfo* q, int limit) {
    int ok = 0;
    int done = 0;
    int i;
    int n;
    int pct;
    n = r->b4 >> 2;
    for (i = 0; i < n; i++) {
        q->entries[i].sel = q->entries[i].start;
    }
    do {
        ok = 1;
        pct = 0;
        if (limit != 0) {
            pct = iSPCH_SentenceLength(r, q);
            if (limit < pct) ok = 0;
        }
        if (ok) {
            if (r->count != 0) {
                if (iSPCH_TestMatchParms(q, r) == 0) ok = 0;
            }
        }
        if (!ok) {
            done = iSPCH_IterateChoice(r, q->entries);
        }
    } while (!done && !ok);
    return ok;
}

int iSPCH_GetGlobalMatchParmsArray(EventSpec* key, void** out);
int iSPCH_ChooseSentenceIteratively(VoxSentence* r, SentencePickInfo* q, int limit);

int iSPCH_SentenceMakeChoice(EventSpec* key, SentencePickInfo* q, VoxSentence* r, int mode, int limit) {
    unsigned char* map;
    int result;

    if (mode == 1 || r->count != 0) {
        int n = r->b4 >> 2;
        int i;

        for (i = 0; i < n; i++) {
            unsigned char* b = &q->buf[q->entries[i].start];
            int k = q->entries[i].count;

            for (; k >= 2; k--) {
                int x = iSPCH_Rand(k, -1);
                unsigned char t = b[k - 1];
                b[k - 1] = b[x];
                b[x] = t;
            }
        }
        result = iSPCH_ChooseSentenceIteratively(r, q, mode != 2 ? limit : 0);
    } else {
        int n = r->b4 >> 2;
        int i;

        result = 1;
        for (i = 0; i < n; i++) {
            if (q->entries[i].count == 0) {
                result = 0;
                goto end;
            }
            q->entries[i].sel = q->entries[i].start + iSPCH_Rand(q->entries[i].count, q->entries[i].id);
        }
    }
    if (iSPCH_GetGlobalMatchParmsArray(key, (void**)&map)) {
        int n = r->b4 >> 2;
        int i;

        for (i = 0; i < n; i++) {
            VoxPhrase* p = (VoxPhrase*)((unsigned char*)r + r->hdr[i] * 4);
            int j;

            for (j = 0; j < p->count && j < 4; j++) { /* ONLINE: four parameters */
                UnkSpan span;

                if (p->ids[j] != 0xFE || (p->idx[j] & 0x80)) {
                    continue;
                }
                if (iSPCH_GetSampleSizeData(gVoxBanks[q->entries[i].id], q->buf[q->entries[i].sel], &span)) {
                    map[p->idx[j]] = span.ids[j];
                }
            }
        }
    }
end:
    return result;
}

/* What the gCallbacks[0] callback gets. */
typedef struct {
    int id;      /* 0x00 */
    int pos;     /* 0x04 */
    int length;  /* 0x08 */
    EventSpec key;  /* 0x0C */
    int value;   /* 0x10: iSPCH_FindEventChannel's */
    int subId;   /* 0x14 */
    int keyVal;  /* 0x18: iSPCH_GetDatID's */
} UnkPlayInfo;

extern int gClearCycle; /* gp+0x1740 */

int iSPCH_GetDatID(EventSpec* key, int* out);
int iSPCH_FindEventChannel(EventSpec* key, int* value);
void iSPCHBank_AddToQueue(VOXBANKHDR* slot, int value);

int iSPCH_MakeSampleRequests(VoxSentence* r, EventSpec* key, int first) {
    UnkSpan span;
    UnkPlayInfo info;
    int keyVal;
    int value;
    int total;
    int cnt;
    int n;
    int result;
    int pos;
    int t;
    int id;
    int sub;
    UnkStateEntry* e;
    VOXBANKHDR* slot;

    total = 0;
    result = 0;
    value = 0;
    if (gCallbacks[0] != 0) {
        iSPCH_GetDatID(key, &keyVal);
        iSPCH_FindEventChannel(key, &value);
        n = r->b4 >> 2;
        if (n != 0) {
            cnt = n;
            e = &STATE.entries[first];
            do {
                id = e->a;
                slot = (VOXBANKHDR*)gVoxBanks[id];
                sub = (unsigned short)e->c;
                if ((slot->flags & 0x80) && gClearCycle != 0) {
                    int q = sub / 8;
                    unsigned char* p = SLOT_DATA(slot) + (q + 1);
                    *p &= ~(1 << (sub - q * 8));
                }
                if (iSPCH_GetSampleSizeData(slot, sub, &span)) {
                    t = slot->end * ((slot->scale + 1) << 8);
                    pos = span.start;
                    if (e->b != -1) {
                        pos = e->b * t + pos;
                    }
                    info.pos = pos;
                    info.id = id;
                    total += span.length;
                    info.length = span.length;
                    info.key = *key;
                    info.keyVal = keyVal;
                    info.value = value;
                    info.subId = slot->subId;
                    ((int (*)(UnkPlayInfo*))gCallbacks[0])(&info); /* the play callback returns an int, unused here */
                    iSPCHBank_AddToQueue(slot, sub);
                }
                cnt--;
                e++;
            } while (cnt != 0);
        }
        result = 0;
        if (gDataRate != 0) {
            result = total * 100 / gDataRate;
        }
    }
    return result;
}

void iSPCH_InitSentenceChoice(void) {
    int i;

    STATE.key = -1;
    STATE.value = 0;
    STATE.w8 = 0;
    for (i = 0; i < 8; i++) {
        STATE.records[i].w0 = 0;
        STATE.records[i].w4 = 0;
        STATE.records[i].b8 = 0;
        STATE.records[i].b9 = 0;
        STATE.records[i].bB = 0;
    }
    for (i = 0; i < 48; i++) {
        STATE.entries[i].a = -1;
        STATE.entries[i].b = -1;
        STATE.entries[i].c = 0;
        STATE.entries[i].d = 0;
    }
}

void iSPCH_SaveChosenSentence(SentencePickInfo* q, int key, void* w0, VoxSentence* rec, int b8, int* data) { /* PORT: w0 (the event record) was an int */
    int n;
    int i;
    int m;
    int j;

    if (STATE.key < 0 || STATE.key == key) {
        n = STATE.value;
        if (n < 8 && STATE.w8 + (rec->b4 >> 2) <= 48) { /* ONLINE: as many as there is room for */
            STATE.value++;
            STATE.key = key;
            STATE.records[n].w0 = w0;
            STATE.records[n].w4 = rec;
            STATE.records[n].b8 = b8;
            for (i = 0; i < 20; i++) {
                STATE.records[n].data[i] = data[i];
            }
            STATE.records[n].b9 = 1;
            m = rec->b4 >> 2;
            j = STATE.w8;
            for (i = 0; i < m; i++) {
                STATE.entries[j + i].a = q->entries[i].id;
                STATE.entries[j + i].b = q->entries[i].row;
                STATE.entries[j + i].c = q->buf[q->entries[i].sel];
            }
            STATE.w8 += m;
        }
    }
}

void iSPCH_RuleSet(EventSpec* key, void* table, int which, int* args);
int iSPCH_GetRuleID(void* table, unsigned int index);

static __inline void iSPCH_ConstantRuleSet(EventSpec* key, void* table, VoxSentence* rec, int first) {
    int keyVal;
    int n;
    int i;

    if (gCallbacks[2] == 0) {
        return;
    }
    iSPCH_GetDatID(key, &keyVal);
    n = rec->b4 >> 2;
    for (i = 0; i < n; i++) {
        unsigned char* ids = (unsigned char*)rec + rec->hdr[i] * 4 + 0xC;
        int j;

        for (j = 0; j < 4; j++) {
            UnkSpan span;
            unsigned char c = ids[j];
            int v;
            int r;
            int64_t bits;

            if (c == 0xFF) {
                continue;
            }
            r = iSPCH_GetRuleID(table, c);
            v = (unsigned short)STATE.entries[i + first].c;
            if (iSPCH_GetSampleSizeData(gVoxBanks[STATE.entries[i + first].a], v, &span)) {
                bits = 1 << span.ids[j];
                ((void (*)(EventSpec*, int, int, int))gCallbacks[2])(key, r, (int)bits, keyVal);
            }
        }
    }
}

int iSPCH_OneChosen(int a) { /* PORT: spchevnt.c calls it, so it needs an external definition */
    int result = 0;

    if (gChosenKey[0] == a) {
        result = gChosenKey[1] > 0;
    }
    return result;
}

int iSPCH_PlayChosen(int a) {
    int total = 0;

    if (iSPCH_OneChosen(a)) {
        int n = STATE.value;
        int i;

        for (i = 0; i < n; i++) {
            EventSpec key = *(EventSpec*)STATE.records[i].data;

            iSPCH_RuleSet(&key, STATE.records[i].w0, (unsigned char)STATE.records[i].b8, STATE.records[i].data);
            iSPCH_ConstantRuleSet(&key, STATE.records[i].w0, (VoxSentence*)STATE.records[i].w4, total);
            iSPCH_MakeSampleRequests((VoxSentence*)STATE.records[i].w4, &key, total);
            total += ((VoxSentence*)STATE.records[i].w4)->b4 >> 2;
            if (i == 0) {
                if (key.id == gVoxInGame[a].id) {
                    gVoxInGame[a].value++;
                } else {
                    *(EventSpec*)&gVoxInGame[a] = key;
                    gVoxInGame[a].value = 1;
                }
            }
        }
    }
    iSPCH_InitSentenceChoice();
    return total;
}

typedef struct {
    char pad0[6];
    unsigned char b6;    /* 0x6 */
    unsigned char lo : 4; /* 0x7 */
    signed char hi : 4;
} UnkTable;

typedef struct {
    int a;
    int b;
    int c;
} UnkTriple;

int iSPCH_SentenceIsContextMatch(UnkTable* t, VoxSentence* r, unsigned int* masks) {
    UnkTriple tr;
    unsigned int* words;
    unsigned char* e;
    int n, ok, i;

    n = t->hi;
    ok = 1;
    if (n != 0) {
        words = (unsigned int*)((unsigned char*)r + ((((r->b4 >> 2) + 3) & 0xFFFFFFFC) + 8));
        e = (unsigned char*)t + (((t->b6 * 2 + 3) & 0xFFFFFFFC) + 0xC) + ((t->lo * 3 + 3) & ~3);
        for (i = 0; i < n; i++) {
            tr.a = e[i * 3];
            tr.b = e[i * 3 + 1];
            tr.c = e[i * 3 + 2];
            if (words[i] != 0 && (tr.b >= 24 || !(words[i] & masks[tr.b]))) { /* ONLINE: within the words */
                ok = 0;
                break;
            }
        }
    }
    return ok;
}

/* 92.15% (same behaviour): see docs/problematic_functions.md. iSPCH_RepeatEvent, iSPCH_InitSentencePickInfo and
   iSPCH_CheckFrequency are inlined here from their real definitions, which are public inline functions: gcc defers
   those to the end of the file, so their out-of-line copies come last in retail and nothing calls them. */

/* An event record as iSPCH_ChooseSentence reads it: count sentences, then the 20 context bits and one u16 per sentence. */
typedef struct {
    unsigned short id;       /* 0x0 */
    char pad2[4];
    unsigned char count;     /* 0x6: sentences */
    signed char extra;       /* 0x7: two nibble counts of 3-byte entries before the context data */
    signed char need;        /* 0x8: repeat limit */
    char pad9;
    unsigned char flags;     /* 0xA: 0x1, 0x8 = has context data */
    char padB;
    unsigned short index[1]; /* 0xC: count entries, word offsets of the sentences */
} UnkEventRec;

/* VoxEvent accessors and the context-mask helpers, named from the NASCAR (GameCube) build's symbol table, where the
   speech library's spchpick.c keeps them out of line; nothing calls an out-of-line copy here, so they were static
   inline. The bodies are the PS2 code's reads. */
static __inline int VoxEvent_GetNumContexts(UnkEventRec* rec) {
    return (rec->flags >> 3) & 1;
}

static __inline char* iSPCH_GetRuleDataAddr(UnkEventRec* rec) {
    return (char*)rec + (((rec->count * 2 + 3) & 0x3FC) + 0xC);
}

static __inline char* iSPCH_GetSentenceRulesAddr(UnkEventRec* rec) {
    return iSPCH_GetRuleDataAddr(rec) + (((rec->extra & 0xF) * 3 + 3) & ~3);
}

/* The context data after the sentence offsets and the two groups of 3-byte entries. */
static __inline char* iSPCH_GetContextDataAddr(UnkEventRec* rec) {
    return iSPCH_GetSentenceRulesAddr(rec) + (((rec->extra >> 4) * 3 + 3) & ~3);
}

extern int gFilterSetting[];

unsigned short* iSPCH_FindEvent(EventSpec* key);
int iSPCH_FindEventChannel(EventSpec* key, int* channel);
unsigned short iSPCH_GetFilterLength(EventSpec* key);
int iSPCH_GetRuleSettings(EventSpec* key, UnkEventRec* rec, int* data, unsigned char* missed);
void iSPCH_OrderSentences(UnkWeights* w, unsigned char* out);
int iSPCH_SentenceIsContextMatch();
int iSPCH_SentenceGetChoices(SentencePickInfo* q, VoxSentence* r, int* data, int settings, int missed, int mode);
int iSPCH_SentenceMakeChoice();
void iSPCH_SaveChosenSentence();

/* Public inline functions: the compiler inlines them here and emits their out-of-line copies at the end of the
   file, which is where retail has them (none of them is called). */
/* 0 when the event has already played its repeat limit on the channel. */
int iSPCH_RepeatEvent(UnkEventRec* rec, int channel) {
    int result = 1;

    if (rec->id == gVoxInGame[channel].id) {
        int need = rec->need;
        if (need > 0 && gVoxInGame[channel].value >= need) {
            result = 0;
        }
    }
    return result;
}

static __inline void iSPCH_InitSentencePickInfo(SentencePickInfo* q) {
    int i;

    q->used = 0;
    q->b60 = 0;
    for (i = 11; i >= 0; i--) {
        q->entries[i].flag = 0;
    }
}

typedef struct {
    char pad0;
    unsigned char level; /* 0x1 */
} UnkLevel;

static __inline int iSPCH_CheckFrequency(UnkLevel* p) {
    return iSPCH_Rand(100, -1) < p->level;
}

static __inline int iSPCH_TestValidParm(unsigned int word, unsigned int v, int j) {
    int match = 0;

    switch ((word >> (j * 2)) & 3) {
    case 1:
        if (v != 0) {
            match = 1;
        }
        break;
    case 2:
        if (~v != 0) {
            match = 1;
        }
        break;
    }
    return match;
}

static __inline unsigned int iSPCH_MakeValidParmsMask(UnkEventRec* rec, unsigned int* data) {
    unsigned int word = *(unsigned int*)iSPCH_GetContextDataAddr(rec);
    unsigned short bits = 0;
    unsigned short bit = 1;
    int j;

    for (j = 0; j < 20; j++) {
        if (iSPCH_TestValidParm(word, data[j + 1], j)) {
            bits |= bit;
        }
        bit <<= 1;
    }
    return bits;
}

int iSPCH_ChooseSentence(int* data) {
    unsigned char order[100];
    SentencePickInfo q;
    EventSpec key;
    unsigned char missed = 0;
    int channel;
    int n;
    int result = 0;
    int settings;
    unsigned int mask = 0;
    int hasContext;
    int filterLength = 0;
    UnkEventRec* rec;
    int mode;
    int ok;
    int i = 0;

    key = *(EventSpec*)data;
    rec = (UnkEventRec*)iSPCH_FindEvent(&key);
    if (rec == 0) {
        goto end;
    }
    if (!iSPCH_FindEventChannel(&key, &channel)) {
        goto end;
    }
    if (!iSPCH_RepeatEvent(rec, channel)) {
        goto end;
    }
    mode = gFilterSetting[channel];
    if (!(rec->flags & 1) && mode == 1) {
        mode = 0;
    }
    if (mode != 0) {
        filterLength = iSPCH_GetFilterLength(&key);
    }
    settings = iSPCH_GetRuleSettings(&key, rec, data, &missed);
    iSPCH_OrderSentences((UnkWeights*)rec, order);
    n = rec->count < 100 ? rec->count : 100; /* ONLINE: as iSPCH_OrderSentences */
    if (n <= 0) {
        result = -1;
        goto end;
    }
    ok = 1;
    hasContext = VoxEvent_GetNumContexts(rec);
    if (hasContext) {
        mask = iSPCH_MakeValidParmsMask(rec, (unsigned int*)data);
    }
    if (ok) {
        unsigned short* offsets = rec->index;

        result = 0;
        while (1) {
            int index = order[i];
            unsigned char* sentence;
            int pass = 1;
            int use;

            /* A return, not a break: a break would let expand_end_loop rotate this exit test to the bottom. */
            if (index < 0 || index >= n) {
                return result;
            }
            sentence = (unsigned char*)rec + offsets[index] * 4;
            use = pass;
            if (!iSPCH_CheckFrequency((UnkLevel*)sentence)) {
                use = 0;
            }
            if (use && iSPCH_SentenceIsContextMatch(rec, sentence, data)) {
                if (hasContext && ((unsigned short*)(iSPCH_GetContextDataAddr(rec) + 4))[index] != mask) {
                    pass = 0;
                }
                if (pass) {
                    iSPCH_InitSentencePickInfo(&q);
                    if (iSPCH_SentenceGetChoices(&q, (VoxSentence*)sentence, data, settings, missed, mode) > 0) {
                        result = iSPCH_SentenceMakeChoice(&key, &q, sentence, mode, filterLength);
                        if (result != 0) {
                            iSPCH_SaveChosenSentence(&q, channel, rec, sentence, index, data);
                        }
                    }
                }
            }
            i++;
            if (result != 0 || i >= n) {
                break;
            }
        }
    }
end:
    return result;
}

typedef struct Func003DA3A8Obj {
    /* 0x0 */ char unk0[8];
    /* 0x8 */ unsigned char unk8;
    /* 0x9 */ unsigned char unk9;
} Func003DA3A8Obj;

void SPCH_GetEventDatInfo(const Func003DA3A8Obj* obj, int* out8, int* out9) {
    *out8 = obj->unk8;
    *out9 = obj->unk9;
}

void SPCH_SetPreLoadTicks(int a) {
    gPreLoadTicks = a;
}

/* Defined as a public inline above iSPCH_OrderSentences; this is its out-of-line copy. */

/* Defined as a public inline above iSPCH_PlayChosen; this is its out-of-line copy. */

/* A voice's data words (gVoxEvents.voices[i].data, read past its 20 words). */
typedef struct {
    int words[24];
} UnkVoiceData;

int iSPCH_ChooseSentence(int* data);

int iSPCH_ChooseSingleSentence(unsigned int index) {
    UnkVoiceData* v = (UnkVoiceData*)gVoxEvents.voices[index].data;
    int result = iSPCH_ChooseSentence(v->words);

    if (result == 0 && gCallbacks[4] != 0) {
        int i = 0;
        int status;
        do {
            status = ((int (*)(int, UnkVoiceData*))gCallbacks[4])(i, v);
            if (status >= 0) {
                result = iSPCH_ChooseSentence(v->words);
            }
            i++;
        } while (result == 0 && status > 0);
    }
    if (result > -1) {
        return result;
    }
    return 0;
}

/* Defined as a public inline above iSPCH_ChooseSamples; this is its out-of-line copy. */

/* Defined as a public inline above iSPCH_ChooseSamples; this is its out-of-line copy. */

typedef struct {
    short slot; /* 0x0 */
    short sub;  /* 0x2 */
} UnkSlotRef;

int iSPCH_FindBank(unsigned short id);
int iSPCH_FindSubBank(unsigned short id, unsigned short subId);
int iSPCH_TestSubBankBounds(int index, unsigned int value);

int iSPCH_GetPhraseBank(EventSpec* key, unsigned int* table, UnkSlotRef* out) {
    unsigned int sel = key->b2;
    unsigned int mode = key->b3;
    unsigned int id = key->id;
    int slot;
    int none = -1;

    out->sub = none;
    out->slot = none;
    switch (mode) {
    case 0:
        out->slot = iSPCH_FindBank(id);
        break;
    case 1:
        if (sel >= 20) {
            out->slot = none;
        } else {
            out->slot = iSPCH_FindSubBank(id, *(unsigned short*)&table[sel]);
        }
        break;
    case 2:
        slot = iSPCH_FindBank(id);
        if (sel < 20 && iSPCH_TestSubBankBounds(slot, table[sel])) { /* ONLINE: as above */
            out->sub = *(unsigned short*)&table[sel];
        } else {
            slot = -1;
        }
        out->slot = slot;
        break;
    }
    if (out->slot > -1) {
        return 1;
    }
    return 0;
}

void iSPCH_ClearCycleBit(VOXBANKHDR* s, int bit) {
    unsigned char* p = SLOT_DATA(s) + (bit / 8 + 1);
    *p &= ~(1 << (bit % 8));
}

/* Defined as a public inline above iSPCH_SampleExists; this is its out-of-line copy. */

/* Defined as a public inline above iSPCH_SampleExists; this is its out-of-line copy. */

/* Defined as a public inline above iSPCH_ChooseSamples; this is its out-of-line copy. */

/* Defined as a public inline above iSPCH_ChooseSamples; this is its out-of-line copy. */

int iSPCH_ConvertTime(int a) {
    int result = 0;

    if (gDataRate != 0) {
        result = a * 100 / gDataRate;
    }
    return result;
}

/* Defined as a public inline above iSPCH_ChooseSentenceIteratively; this is its out-of-line copy. */

/* Defined as a public inline above iSPCH_ChooseSentence; this is its out-of-line copy. */

/* Defined as a public inline above iSPCH_SentenceGetChoices; this is its out-of-line copy. */

void iSPCH_InitMatchParmIO(VoxSentence* r) {
    int i = 0;
    unsigned int* words = RECORD_WORDS(r);

    for (; i < r->count; i++) {
        words[i] = 0;
    }
}

int iSPCH_MatchParmInputsSet(VoxSentence* r, VoxPhrase* pat) {
    int i = 0;
    int result = 1;
    int n = pat->count;

    for (; i < n; i++) {
        if (pat->ids[i] == 0xFF) {
            unsigned int c = pat->idx[i];
            if (c != 0xFF && (c & 0x80)) {
                unsigned int* words = (unsigned int*)((unsigned char*)r + ((((r->b4 >> 2) + 3) & 0xFFFFFFFC) + 8) +
                                                      ((r->b6 * 4 + 3) & 0xFFFFFFFC));
                c &= 0x7F;
                if (words != 0 && words[c] == 0) {
                    result = 0;
                    break;
                }
            }
        }
    }
    return result;
}

int iSPCH_Rand(int a, int b);

void iSPCH_RandomizeSentencePicks(VoxSentence* r, SentencePickInfo* q) {
    int n = r->b4 >> 2;
    int i;

    for (i = 0; i < n; i++) {
        int k = q->entries[i].count;
        unsigned char* base = &q->buf[q->entries[i].start];
        for (; k >= 2; k--) {
            int j = iSPCH_Rand(k, -1);
            unsigned char t = base[k - 1];
            base[k - 1] = base[j];
            base[j] = t;
        }
    }
}

/* Defined as a public inline above iSPCH_ChooseSentenceIteratively; this is its out-of-line copy. */

typedef struct {
    short id;           /* 0x0 */
    char pad2[2];
    unsigned char base; /* 0x4 */
    unsigned char kind; /* 0x5 */
    unsigned char value; /* 0x6 */
} UnkRoll;

int iSPCH_PickPhraseSample(UnkRoll* p) {
    p->value = p->base + iSPCH_Rand(p->kind, p->id);
    return 1;
}

int iSPCH_GetGlobalMatchParmsArray(EventSpec* key, void** out);

void iSPCH_PostGlobalMatchParms(EventSpec* key, SentencePickInfo* q, VoxSentence* r) {
    UnkSpan span;
    unsigned char* map;
    int n;
    int i;

    if (iSPCH_GetGlobalMatchParmsArray(key, (void**)&map)) {
        n = r->b4 >> 2;
        for (i = 0; i < n; i++) {
            VoxPhrase* pat = (VoxPhrase*)((unsigned char*)r + r->hdr[i] * 4);
            int j;
            for (j = 0; j < pat->count && j < 4; j++) { /* ONLINE: as above */
                if (pat->ids[j] == 0xFE && !(pat->idx[j] & 0x80)) {
                    if (iSPCH_GetSampleSizeData(gVoxBanks[q->entries[i].id], q->buf[q->entries[i].sel], &span)) {
                        map[pat->idx[j]] = span.ids[j];
                    }
                }
            }
        }
    }
}

/* Defined as a public inline above iSPCH_PlayChosen; this is its out-of-line copy. */

/* Defined as a public inline above iSPCH_ChooseSentence; this is its out-of-line copy. */

int iSPCH_GetRuleID(void* table, unsigned int index);

// .data at this point of the file in retail (the linked build takes it from the asm piece).
// The largest weight each range of iSPCH_DecodeWeight's encoding holds; nothing reads it.
int gWeightRangeLimit[] = {32, 126, 504, 2016, 8064, 32256, 0x1F800, 0x7E000};
/* NASCAR 2005's name (its spchpick.c object has the 32-byte .data "multiple"). */
int multiple[] = {1, 4, 16, 64, 256, 1024, 4096, 16384};
// The whole UnkState block (STATE in spchpriv.h), kept an int array as the code reads it.
int gChosenKey[sizeof(UnkState) / sizeof(int)] = {0};
