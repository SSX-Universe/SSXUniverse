// Copied from SSX Tricky's decomp (lib/spch/spchrule.cpp): changed only to run in SSX Online (// ONLINE:).
#include "spch_internal.h"

namespace ssx::online::tricky::sound {
// Whether a sentence uses one of its event's parameters.
int iSPCH_SentenceUsesParm(VoxSentence* sentence, int id)
{
    int numphrases = NUMPHRASES(sentence);
    int i = 0;
    int found = 0;

    for (; i < numphrases; i++) {
        VoxPhrase* phrase = ps2_ptr_cast<VoxPhrase*>(ps2_ptr_cast<char*>(sentence) + sentence->phrases[i] * 4);
        int j;

        if (phrase->key.parm == id) {
            found = 1;
            break;
        }
        for (j = 0; j < 4; j++) {
            if (phrase->parms[j] == id) {
                found = 1;
                break;
            }
        }
    }
    return found;
}

// The id of one of an event's rules, or -1.
int iSPCH_GetRuleID(VoxEvent* rec, unsigned int index)
{
    int result = -1;
    RuleValues rule;
    RuleEntry* rules = eventRules(rec);

    if (index < 8) {
        rule.id = rules[index].id;
        rule.parm = rules[index].parm;
        rule.kind = rules[index].kind;
        result = rule.id;
    }
    return result;
}

// Reports the values of the rules the chosen sentence uses.
void iSPCH_RuleSet(EventKey* key, VoxEvent* rec, int sentenceIndex, int* args)
{
    int datId;
    int numrules;
    int i;
    VoxSentence* sentence;
    RuleEntry* rules;

    if (gCallbacks.setRule == 0) {
        return;
    }
    iSPCH_GetDatID(key, &datId);
    numrules = rec->numrules;
    sentence = sentenceAt(rec, sentenceIndex);
    rules = eventRules(rec);
    for (i = 0; i < numrules; i++) {
        RuleValues rule;

        rule.id = rules[i].id;
        rule.parm = rules[i].parm;
        rule.kind = rules[i].kind;
        int id = rule.id;
        int parm = rule.parm;
        // The game is told of the rules of kind 0 and 3 only.
        switch (rule.kind) {
        case 0:
        case 3:
            if (parm < SPCH_MAXPARMS && iSPCH_SentenceUsesParm(sentence, parm)) { // ONLINE: within the words
                gCallbacks.setRule(key, id, args[parm], datId);
            }
            break;
        case 1:
        case 2:
        case RULEKIND_PARMSET:
        case 5:
            break;
        }
    }
}

// Asks the game for each rule of an event; returns the bits that are set and stores the unanswered ones in missed.
int iSPCH_GetRuleSettings(EventKey* key, VoxEvent* rec, int* args, unsigned char* missed)
{
    int datId;
    unsigned char result = 0;
    unsigned char miss = 0;
    int parm;
    int numrules;
    RuleEntry* rules;

    iSPCH_GetDatID(key, &datId);
    numrules = rec->numrules;
    rules = eventRules(rec);
    for (parm = 1; parm <= SPCH_MAXPARMS; parm++) {
        for (int i = 0; i < numrules; i++) {
            RuleValues rule;
            int value;
            int got = 0;

            rule.id = rules[i].id;
            rule.parm = rules[i].parm;
            rule.kind = rules[i].kind;
            int ruleParm = rule.parm;
            if (parm == SPCH_MAXPARMS) {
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

                if (gCallbacks.getRule != 0) {
                    answer = gCallbacks.getRule(key, id, value, datId);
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
int iSPCH_TestRuleBits(unsigned char bits, unsigned char ignore, EventSpec* key)
{
    int care = key->mask & ~ignore;
    return ((key->value ^ bits) & care) == 0;
}

} // namespace ssx::online::tricky::sound
