// Copied from SSX (2000)'s decomp (lib/spch/spchrule.cpp): changed only to run in SSX Online (// ONLINE:).
#include "spch_internal.h"

namespace ssx::online::ssx1::sound {
// Whether a sentence uses one of its event's parameters.
int iSPCH_SentenceUsesParm(VoxSentence* sentence, int id)
{
    int n = NUMPHRASES(sentence);
    int i = 0;
    int found = 0;

    for (; i < n; i++) {
        VoxPhrase* phrase = ps2_ptr_cast<VoxPhrase*>(ps2_ptr_cast<char*>(sentence) + sentence->phrases[i] * 4);
        int j;

        if ((phrase->key.bankParm & 0xF) == id) {
            found = 1;
            break;
        }
        for (j = 0; j < 4; j++) {
            if ((phrase->parms[j] & 0xF) == id) {
                found = 1;
                break;
            }
        }
    }
    return found;
}

// The id of one of an event's rules, or -1.
int iSPCH_GetRuleID(VoxEvent* event, unsigned int index)
{
    int result = -1;
    RuleValues entry;
    RuleEntry* rules = ps2_ptr_cast<RuleEntry*>(ps2_ptr_cast<char*>(event) + (((event->numsentences * 2 + 3) & 0x3FC) + 0xC));

    if (index < 8) {
        entry.id = rules[index].id;
        entry.parm = rules[index].parm;
        entry.kind = rules[index].kind;
        result = entry.id;
    }
    return result;
}

// Reports the values of the rules the chosen sentence uses.
void iSPCH_RuleSet(VoxEvent* rec, int which, int* args)
{
    if (gSetRuleCallback == 0) {
        return;
    }
    int n = rec->numrules;
    VoxSentence* sentence = ps2_ptr_cast<VoxSentence*>(ps2_ptr_cast<char*>(rec) + rec->index[which] * 4);
    RuleEntry* rules = eventRules(rec);

    for (int i = 0; i < n; i++) {
        RuleValues rule;

        rule.id = rules[i].id;
        rule.parm = rules[i].parm;
        rule.kind = rules[i].kind;
        int id = rule.id;
        int parm = rule.parm;
        switch (rule.kind) {
        case 0:
        case 3:
            if (parm < SPCH_MAXPARMS && iSPCH_SentenceUsesParm(sentence, parm)) { // ONLINE: one there is
                gSetRuleCallback(rec->id, id, args[parm]);
            }
            break;
        case 1:
        case 2:
        case 4:
            break;
        }
    }
}

// Asks the game for each rule of an event; returns the bits that are set and stores the unanswered ones in missed.
int iSPCH_GetRuleSettings(VoxEvent* rec, int* args, unsigned char* missed)
{
    unsigned char result = 0;
    unsigned char miss = 0;
    int parm;
    int n = rec->numrules;
    RuleEntry* rules = eventRules(rec);

    for (parm = 1; parm < 13; parm++) {
        for (int i = 0; i < n; i++) {
            RuleValues rule;
            int value;
            unsigned char got = 0;

            rule.id = rules[i].id;
            rule.parm = rules[i].parm;
            rule.kind = rules[i].kind;
            int ruleParm = rule.parm;
            if (parm == 12) {
                if (ruleParm != 0) {
                    continue;
                }
                value = 0;
            } else {
                if (ruleParm != parm) {
                    continue;
                }
                value = args[parm];
            }
            unsigned char bit = 1 << (7 - i);
            int id = rule.id;
            if (rule.kind == RULEKIND_PARMSET) {
                if (args[ruleParm] != 0) {
                    got = bit;
                }
            } else {
                int answer;

                if (gGetRuleCallback != 0) {
                    answer = gGetRuleCallback(rec->id, id, value);
                } else {
                    answer = -1;
                }
                if (answer == 0) {
                    got = 0;
                } else if (answer > 0) {
                    got = bit;
                } else {
                    miss |= bit;
                }
            }
            result |= got;
        }
    }
    *missed = miss;
    return result;
}

// Whether the rule bits are the ones a sentence needs; the ones in ignore don't matter.
int iSPCH_TestRuleBits(unsigned char value, unsigned char ignore, EventSpec* key)
{
    int care = key->mask & ~ignore;
    return ((key->value ^ value) & care) == 0;
}

} // namespace ssx::online::ssx1::sound
