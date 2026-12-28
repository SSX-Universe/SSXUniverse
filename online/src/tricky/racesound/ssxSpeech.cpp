// Copied from SSX Tricky's decomp (sound/ssxSpeech.cpp): changed only to run in SSX Online (// ONLINE:).
#include "ssxSpeech.h"

namespace ssx::online::tricky::sound {
// Descriptive name: Plays the narrator's line for the result of a race or showoff and returns whether it did.
int SayEventResult(cBXAudio* audio);
// Descriptive name: Plays the narrator's line for the player's race result once.
int SayRaceResult(cBXAudio* audio);
// Descriptive name: Plays the narrator's line for a single player's showoff medal once.
int SayShowoffResult(cBXAudio* audio);
// Descriptive name: Rates a player's result against the track's limits, as speech bits.
int GetResultBits(cBXAudio* audio, int id);
// Descriptive name: Returns the speech bit of the rider's character as the speaker.
int GetRiderSpeakerBit(cBoarder* rider);
// Descriptive name: Returns the speech bit of the rider's character as the one spoken to.
int GetRiderSubjectBit(cBoarder* rider);
// Descriptive name: whether a rider dislikes another, or was made angry by them not long ago.
int IsAngryAt(cBXAudio* audio, cBoarder* rider, cBoarder* opponent);

// Descriptive name: the announcer's kinds of remarks, the rows of kLineChances.
enum tRemarkKind {
    REMARK_TRICK_SMALL, REMARK_TRICK_GOOD, REMARK_TRICK_BIG, REMARK_SCORE_EVENT, REMARK_REPEATED_TRICK,
    REMARK_EVENT_START, REMARK_RANKING_CHANGE, REMARK_PUNCH, REMARK_WIPEOUT, REMARK_TURBO_USE,
    REMARK_TURBO_DENY, REMARK_CHECKPOINT, REMARK_TEN_SECONDS, REMARK_TIME_UP, REMARK_SHORTCUT_START,
    REMARK_SHORTCUT_COMPLETE, REMARK_SHOWOFF_REMARK, REMARK_RIDER_ANGRY, REMARK_PATH_BIG_JUMP, REMARK_UBER_START,
    REMARK_KNOCKDOWN, REMARK_BIG_JUMP, REMARK_RESET, REMARK_UBER_TRICK, NUM_REMARKS
};

// Descriptive name: The chance out of 1024 of each kind of line, for each of ten levels of talkativeness.
static const int kLineChances[NUM_REMARKS][10] = {
    { 1024, 1024, 1024, 1024, 1024, 0, 0, 0, 0, 0 },
    { 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024, 0, 0 },
    { 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024 },
    { 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024 },
    { 1024, 1024, 512, 512, 512, 0, 0, 0, 0, 0 },
    { 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024 },
    { 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024 },
    { 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024 },
    { 0, 0, 255, 255, 255, 512, 512, 512, 1024, 1024 },
    { 1024, 1024, 512, 512, 512, 0, 0, 0, 0, 0 },
    { 1024, 1024, 512, 512, 512, 0, 0, 0, 0, 0 },
    { 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024 },
    { 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024 },
    { 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024 },
    { 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024 },
    { 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024 },
    { 0, 0, 0, 255, 255, 512, 512, 512, 1024, 1024 },
    { 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024 },
    { 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024 },
    { 1024, 1024, 512, 512, 512, 0, 0, 0, 0, 0 },
    { 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024 },
    { 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024 },
    { 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024 },
    { 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024 },
};

// Descriptive name: The points a trick needs for each kind of remark.
static const int kTrickRemarkPoints[3] = {
    0, 4000, 10000,
};

float gRiderHearingRadius = 30.0f;
const char* kpNarratorScriptFilename = "data/config/nascript.inf";

// Descriptive name: Returns the speech bit of a character.
int GetSpeakerBit(int character)
{
    switch (character) {
    case RIDER_EDDIE:
        return kSpeechRider_Eddie;
    case RIDER_KAORI:
        return kSpeechRider_Kaori;
    case RIDER_LUTHER:
        return kSpeechRider_Luther;
    case RIDER_MAC:
        return kSpeechRider_Mac;
    case RIDER_MOBY:
        return kSpeechRider_Moby;
    case RIDER_ZOE:
        return kSpeechRider_Zoe;
    case RIDER_JP:
        return kSpeechRider_JP;
    case RIDER_ELISE:
        return kSpeechRider_Elise;
    case RIDER_PSYMON:
        return kSpeechRider_Psymon;
    case RIDER_SEEIAH:
        return kSpeechRider_Seeiah;
    case RIDER_BRODI:
        return kSpeechRider_Brodi;
    case RIDER_MARISOL:
        return kSpeechRider_Marisol;
    default:
        return 0;
    }
}

// Descriptive name: the bit of a rider (0 to 11) in the mask that the relation line takes.
int GetRelationBit(int character)
{
    switch (character) {
    case RIDER_EDDIE:
        return kSpeechRider_Eddie;
    case RIDER_KAORI:
        return kSpeechRider_Kaori;
    case RIDER_LUTHER:
        return kSpeechRider_Luther;
    case RIDER_MAC:
        return kSpeechRider_Mac;
    case RIDER_MOBY:
        return kSpeechRider_Moby;
    case RIDER_ZOE:
        return kSpeechRider_Zoe;
    case RIDER_JP:
        return kSpeechRider_JP;
    case RIDER_ELISE:
        return kSpeechRider_Elise;
    case RIDER_PSYMON:
        return kSpeechRider_Psymon;
    case RIDER_SEEIAH:
        return kSpeechRider_Seeiah;
    case RIDER_BRODI:
        return kSpeechRider_Brodi;
    case RIDER_MARISOL:
        return kSpeechRider_Marisol;
    default:
        return kSpeechRider_None;
    }
}

// Descriptive name: Returns the narrator's speech bit for the current track.
int GetTrackBit()
{
    switch (gGameData.Roster.Course) {
    case kVenueGaribaldi:
        return kSpeechTrack_Garibaldi;
    case kVenueSnowdream:
        return kSpeechTrack_Snowdream;
    case kVenueElysiumAlps:
        return kSpeechTrack_ElysiumAlps;
    case kVenueMesablanca:
        return kSpeechTrack_Mesablanca;
    case kVenueMerquryCity:
        return kSpeechTrack_MerquryCity;
    case kVenueTokyoMegaplex:
        return kSpeechTrack_TokyoMegaplex;
    case kVenueAlohaIceJam:
        return kSpeechTrack_AlohaIceJam;
    case kVenuePipedream:
        return kSpeechTrack_Pipedream;
    case kVenueUntracked:
        return kSpeechTrack_Untracked;
    case kVenueAlaska:
        return kSpeechTrack_Alaska;
    case kVenueBigAirDome:
    case kVenueTrickTutorial:
    default:
        return kSpeechTrack_Garibaldi;
    }
}

// Descriptive name: Keeps the sample handle of the narrator line that was requested last.
void StoreNarratorHandle(int handle)
{
    gpBXAudio->LastNarratorHandle = handle;
}

// Descriptive name: Returns the speech bit of the game's language.
int GetSpeechLanguageMask(cBXAudio* audio)
{
    switch (cAppMan::TheAppMan->Language) {
    case kLanguageAmerican:
    case kLanguageBritish:
        return kSpeechLanguage_English;
    case kLanguageJapanese:
        return kSpeechLanguage_Japanese;
    case kLanguageGerman:
        return kSpeechLanguage_German;
    case kLanguageFrench:
        return kSpeechLanguage_French;
    default:
        return kSpeechLanguage_English;
    }
}

// Reads the narrator's lines from its script: the section `name`, then the one of the language.
void cBXAudio::LoadNarratorBreakpoints(const char* name)
{
    NarratorHandles = new cCircBuffer(10);
    NarratorSentences = new tSpokenSequence[15];
    NumNarratorSentences = 0;
    MEM_clear(NarratorSentences, 15 * sizeof(tSpokenSequence));
    FileParser parser(kpNarratorScriptFilename, MEMF_FROMTOP);
    for (int pass = 0; pass < 2; pass++) {
        const char* suffixes[5] = {"_ENG", "_ENG", "_GER", "_FRE", "_JAP"};
        char localName[0x40];
        const char* section = 0;
        parser.mCursor = parser.mStart;
        switch (pass) {
        case 0:
            section = name;
            break;
        case 1:
            snprintf(localName, sizeof(localName), "%s%s", name, suffixes[cAppMan::TheAppMan->Language]);
            section = localName;
            break;
        }
        if (parser.FindSection(section)) {
            while (!parser.IsEOF() && NumNarratorSentences < 15) { // ONLINE: there is no room for more, here and below
                tSpokenSequence* line = &NarratorSentences[NumNarratorSentences++];
                int count = 0;
                char* id = parser.GetName();
                sscanf(id, "%d", &line->Id);
                char value[0x400];
                parser.AssignString(id, value);
                int length = strlen(value) + 1;
                char token[0x40];
                int used = 0;
                for (int i = 0; i < length && count < 29; i++) {
                    if (value[i] == ' ' || value[i] == '\t') {
                        continue;
                    }
                    if (value[i] == ',' || value[i] == 0) {
                        if (used == 1 && (token[0] == 'b' || token[0] == 'B')) {
                            line->Sentences[count] = -1;
                        } else {
                            token[used] = 0;
                            sscanf(token, "%d", &line->Sentences[count]);
                        }
                        count++;
                        used = 0;
                    } else {
                        if (used < static_cast<int>(sizeof(token)) - 1) {
                            token[used++] = value[i];
                        }
                    }
                }
                line->Sentences[count] = 0;
            }
        }
    }
}

// Descriptive name: Frees the breakpoints of the narrator's sentences.
void FreeNarratorBreakpoints(cBXAudio* audio)
{
    if (audio->NarratorHandles) {
        delete audio->NarratorHandles;
        audio->NarratorHandles = 0;
    }
    if (audio->NarratorSentences) {
        delete[] audio->NarratorSentences;
        audio->NarratorSentences = 0;
    }
    audio->NumNarratorSentences = 0;
}

// Descriptive name: speaks a numbered sentence. Each thousand is another kind, but the fifth is only silence.
void AddNarratorLine(cBXAudio* audio, int line)
{
    if (line >= 1000) {
        const int language = GetSpeechLanguageMask(audio);
        if (line < 2000) {
            addLocationEvent(line - 1000, language);
        } else if (line < 3000) {
            addTransitionLocationEvent(line - 2000, language);
        } else if (line < 4000) {
            addLocationMomentsEvent(line - 3000, language);
        } else if (line < 5000) {
            addTransitionStagingAreaEvent(line - 4000, language);
        } else if (line < 6000) {
            int silence = 1 << (line - 5001);
            addSilenceEvent(silence);
        } else if (line < 7000) {
            addTransitionStartgateEvent(line - 6000, language);
        }
        audio->SPEECH_SetRequest(SPEECH_NARRATOR, 0, StoreNarratorHandle, NARRATOR_CAN_STOP, 0.0f);
    }
}

// Descriptive name: Requests the narrator lines listed under this id.
void PlayNarratorLines(cBXAudio* audio, int id)
{
    tSpokenSequence* line = 0;
    for (int i = 0; i < audio->NumNarratorSentences; i++) {
        if (audio->NarratorSentences[i].Id == id) {
            line = &audio->NarratorSentences[i];
        }
    }
    if (line) {
        audio->LastNarratorHandle = -1;
        int sentence;
        for (int i = 0; (sentence = line->Sentences[i]) != 0; i++) {
            if (sentence == -1) {
                Push(audio->NarratorHandles, audio->LastNarratorHandle);
            } else {
                AddNarratorLine(audio, sentence);
            }
        }
    }
}

// Descriptive name: Removes the narrator lines that have been played from the queue and returns how many
// there were, or 1 if none waited.
int PopPlayedNarratorLines(cBXAudio* audio)
{
    if (!audio->NarratorHandles || Empty(audio->NarratorHandles)) {
        return 1;
    }
    int count = 0;
    while (!Empty(audio->NarratorHandles) && // ONLINE: an empty queue has no end in the game
           (audio->STREAM_IsRequestedDequeued(audio->NarratorHandles->Array[audio->NarratorHandles->Tail]) ||
            Peek(audio->NarratorHandles) < 0)) {
        Pop(audio->NarratorHandles);
        count++;
    }
    return count;
}

// Descriptive name: has the announcer tell whom a rider likes or dislikes, or that there is nobody.
void SayRelations(cBXAudio* audio, cBoarder* rider, int kind)
{
    if (gGameData.Roster.Mode == kGameModeCircuitRace && gGameData.getHeat() == kHeat_QuarterFinal) {
        int track = GetTrackBit() | 0x400;
        const int speaker = GetSpeakerBit(rider->Entry->Speaker);
        const int language = GetSpeechLanguageMask(audio);
        int others = 0;
        switch (kind) {
        case kSayRelations_None:
            others = kSpeechRider_None;
            break;
        case kSayRelations_Rivals:
            for (int i = 0; i < RIDER_COUNT; i++) {
                if (gpAggressionManager->getRelation(rider->Entry->Rider, i) == RELATION_RIVAL) {
                    others |= GetRelationBit(i);
                }
            }
            break;
        case kSayRelations_Friends:
            for (int i = 0; i < RIDER_COUNT; i++) {
                if (gpAggressionManager->getRelation(rider->Entry->Rider, i) == RELATION_FRIEND) {
                    others |= GetRelationBit(i);
                }
            }
            break;
        }
        addRelationsEvent(track, others, speaker, language);
        audio->SPEECH_SetRequest(SPEECH_NARRATOR, 0, 0, NARRATOR_CAN_STOP, 0.0f);
    }
}

// Descriptive name: Tells whether the narrator is speaking.
int IsNarratorPlaying(cBXAudio* audio)
{
    int handle = audio->STREAM_GetCurrActiveSampleHandle(audio->SPEECH_GetStreamHandle(SPEECH_NARRATOR));
    if (handle < 0) {
        return 0;
    }
    cBankMonitorInstance* instance = audio->BANKMONITOR_GetHandle(handle, MONITOR_STREAM);
    if (!instance) {
        return 1;
    }
    return static_cast<int>(reinterpret_cast<intptr_t>(instance->mPtr)) == NARRATOR_CAN_STOP;
}

void cBXAudio::StopNarrator()
{
    int handle = STREAM_GetCurrActiveSampleHandle(SPEECH_GetStreamHandle(SPEECH_NARRATOR));
    if (handle >= 0) {
        cBankMonitorInstance* instance = BANKMONITOR_GetHandle(handle, MONITOR_STREAM);
        if (instance && static_cast<int>(reinterpret_cast<intptr_t>(instance->mPtr)) == NARRATOR_CAN_STOP) {
            ClearAndPurge(SPEECH_NARRATOR);
            if (NarratorHandles) {
                NarratorHandles->Tail = NarratorHandles->Head;
            }
        }
    }
}

void cBXAudio::SayPlayerRank(int rank)
{
    int rankBit = kPlayerRankBits[rank < 0 ? 0 : rank > 9 ? 9 : rank]; // ONLINE: kept within it
    addPlayerRankEvent(rankBit, GetSpeechLanguageMask(this));
    SPEECH_SetRequest(SPEECH_NARRATOR, 0, 0, 0, 0.0f);
}

extern const int kPlayerRankBits[10] = {
    1, 2, 4, 8, 0x10, 0x20, 0x40, 0x80, 0x100, 0x200,
};

// Says the line for how the player did, after a race or a showoff.
int SayEventResult(cBXAudio* audio)
{
    if (audio->LinesSaid & LINE_SAID_RESULT) {
        return 0;
    }
    if (audio->ReplayMode()) {
        return 0;
    }
    switch (gGameData.Roster.Mode) {
    case kGameModePracticeRace:
    case kGameModeCircuitRace:
        return SayRaceResult(audio);
    case kGameModePracticeShowoff:
    case kGameModeCircuitShowoff:
        return SayShowoffResult(audio);
    case kGameModeLesson:
    case kGameModePracticeTimedRace:
    default:
        return 0;
    }
}

// Descriptive name: the limits of one course for GetResultBits, which uses it for 11 of them.
#define COURSE_LIMITS(roster, course, quick, quickTicks, slow, slowTicks, resets, numResets, wipeouts, numWipeouts) \
    if (roster->Course == course) { \
        quick = quickTicks; \
        slow = slowTicks; \
        resets = numResets; \
        wipeouts = numWipeouts; \
    }

// What is worth saying about the results of the rider with character id.
int GetResultBits(cBXAudio* audio, int id)
{
    int result = 0;
    tRaceRoster* roster = gGameData.getRoster();
    tRaceResults* results = &gGameData.Results;
    for (int i = 0; i < roster->Count; i++) {
        if (roster->Entries[i].SlotId == id) {
            tRiderStats* record = &results->Records[i];
            int quick = 0;
            int slow = 0;
            int resets = 0;
            int wipeouts = 0;
            COURSE_LIMITS(roster, kVenueGaribaldi, quick, 30000, slow, 90000, resets, 5, wipeouts, 10)
            COURSE_LIMITS(roster, kVenueSnowdream, quick, 25000, slow, 75000, resets, 4, wipeouts, 8)
            COURSE_LIMITS(roster, kVenueMesablanca, quick, 27000, slow, 81000, resets, 4, wipeouts, 9)
            COURSE_LIMITS(roster, kVenueAlaska, quick, 34500, slow, 103500, resets, 5, wipeouts, 11)
            COURSE_LIMITS(roster, kVenuePipedream, quick, 7715, slow, 23145, resets, 1, wipeouts, 2)
            COURSE_LIMITS(roster, kVenueTokyoMegaplex, quick, 32000, slow, 96000, resets, 5, wipeouts, 10)
            COURSE_LIMITS(roster, kVenueElysiumAlps, quick, 38500, slow, 115500, resets, 6, wipeouts, 12)
            COURSE_LIMITS(roster, kVenueAlohaIceJam, quick, 21000, slow, 63000, resets, 3, wipeouts, 7)
            COURSE_LIMITS(roster, kVenueBigAirDome, quick, 7715, slow, 23145, resets, 1, wipeouts, 2)
            COURSE_LIMITS(roster, kVenueMerquryCity, quick, 32000, slow, 96000, resets, 5, wipeouts, 10)
            COURSE_LIMITS(roster, kVenueUntracked, quick, 7715, slow, 23145, resets, 1, wipeouts, 2)
            if (roster->Course < 0) { // ONLINE: no limits are known for another game's course
                quick = -1;
                slow = resets = wipeouts = 0x7FFFFFFF;
            }
            if (record->SumTick <= quick) {
                result |= kSpeechResult_Quick;
            }
            if (record->SumTick >= slow) {
                result |= kSpeechResult_Slow;
            }
            if (record->NumResets >= resets) {
                result |= kSpeechResult_ManyResets;
            }
            if (record->NumWipeouts >= wipeouts) {
                result |= kSpeechResult_ManyWipeouts;
            }
            if (record->NumFrags == 0) {
                result |= kSpeechResult_NoKnockdowns;
            }
            if (record->NumFrags >= 2) {
                result |= kSpeechResult_Knockdowns;
            }
            if (result == 0) {
                result |= kSpeechResult_Nothing;
            }
        }
    }
    return result;
}

// Says the line for the player's place in a race, and after the final of a circuit the one for the medal.
int SayRaceResult(cBXAudio* audio)
{
    if (audio->LinesSaid & LINE_SAID_RESULT) {
        return 0;
    }
    if (audio->ReplayMode()) {
        return 0;
    }
    int place = -1;
    int id = -1;
    tRaceRoster* roster = gGameData.getRoster();
    tRaceResults* results = &gGameData.Results;
    for (int i = 0; i < roster->Count; i++) {
        int current = roster->Entries[results->Order[i]].SlotId;
        if (current >= 0) {
            place = i;
            id = current;
            break;
        }
    }
    int position = 0;
    if (place != 0 && place == roster->Count - 1) {
        position = kSpeechPlace_Last;
    } else {
        switch (place) {
        case 0:
            position = kSpeechPlace_First;
            break;
        case 1:
            position = kSpeechPlace_Second;
            break;
        case 2:
            position = kSpeechPlace_Third;
            break;
        case 3:
            position = kSpeechPlace_Fourth;
            break;
        case 4:
            position = kSpeechPlace_Fifth;
            break;
        }
    }
    int beatenRecord = 1;
    tHiScoreRecord* records = gBeatenRecords;
    for (int i = 0; records[i].Rider >= 0; i++) {
        if (records[i].Rider == id) {
            beatenRecord = 2;
            break;
        }
    }
    beatenRecord |= 4;
    const int language = GetSpeechLanguageMask(audio);
    const int resultBits = GetResultBits(audio, id);
    addRaceResultEvent(position, beatenRecord, language, resultBits, 1);
    if (gGameData.Roster.Mode == kGameModeCircuitRace && gGameData.getHeat() == kHeat_Final) {
        int medal = 0;
        switch (place) {
        case 0:
            medal = kSpeechMedal_Gold;
            break;
        case 1:
            medal = kSpeechMedal_Silver;
            break;
        case 2:
            medal = kSpeechMedal_Bronze;
            break;
        default:
            medal = kSpeechMedal_None;
            break;
        }
        addRaceMedalEvent(medal, 2, language, resultBits, 1);
    }
    audio->SPEECH_SetRequest(SPEECH_NARRATOR, 0, 0, 0, 0.0f);
    audio->LinesSaid |= LINE_SAID_RESULT;
    return 1;
}

int SayShowoffResult(cBXAudio* audio)
{
    if (audio->LinesSaid & LINE_SAID_RESULT) {
        return 0;
    }
    if (audio->ReplayMode()) {
        return 0;
    }
    tRaceRoster* roster = gGameData.getRoster();
    if (roster->Count >= 2) {
        return 0;
    }
    int id = roster->Entries[0].SlotId;
    int place = getShowoffMedal(gGameData.Results.Records[0].TotalPoints, roster->Course);
    int medal = 0;
    switch (place) {
    case kMedalGold:
        medal = kSpeechMedal_Gold;
        break;
    case kMedalSilver:
        medal = kSpeechMedal_Silver;
        break;
    case kMedalBronze:
        medal = kSpeechMedal_Bronze;
        break;
    default:
        medal = kSpeechMedal_None;
        break;
    }
    const int language = GetSpeechLanguageMask(audio);
    int resultBits = GetResultBits(audio, id) & kSpeechResult_Showoff;
    audio->ClearAndPurge(SPEECH_NARRATOR);
    addShowoffResultEvent(medal, 3, language, resultBits, 0x11, 1);
    audio->SPEECH_SetRequest(SPEECH_NARRATOR, 0, 0, 0, 0.0f);
    audio->LinesSaid |= LINE_SAID_RESULT;
    return 1;
}

// Sums up the race once it is over.
void cBXAudio::SayResultsScreen()
{
    if (LinesSaid & LINE_SAID_RESULTS_SCREEN) {
        return;
    }
    LinesSaid |= LINE_SAID_RESULTS_SCREEN;
    if (SayEventResult(this)) {
        addSilenceEvent(2);
        SPEECH_SetRequest(SPEECH_NARRATOR, 0, 0, 0, 0.0f);
    }
    cGameData* gameData = &gGameData;
    const int language = GetSpeechLanguageMask(this);
    int kind = 2;
    tRaceRoster* roster = gameData->getRoster();
    tRaceResults* results = &gameData->Results;
    if (roster->Mode == kGameModeCircuitRace) {
        int id = -1;
        int qualified = 0;
        for (int i = 0; i < gGameData.Roster.Count; i++) {
            int current = gGameData.getRoster()->Entries[results->Order[i]].SlotId;
            if (current >= 0) {
                if (id <= -1) {
                    id = current;
                }
                if (i < gGameData.Roster.Count / 2) {
                    qualified = 1;
                    break;
                }
            }
        }
        if (qualified) {
            int heat = gGameData.getHeat();
            int next = kSpeechNext_Any;
            switch (heat) {
            case kHeat_QuarterFinal:
                next = kSpeechNext_Any | kSpeechNext_SemiFinal;
                break;
            case kHeat_SemiFinal:
                next = kSpeechNext_Any | kSpeechNext_Final;
                break;
            case kHeat_Final:
                next = kSpeechNext_NextEvent;
                break;
            }
            addNextLevelEvent(0xB, next, language, kind);
            SPEECH_SetRequest(SPEECH_NARRATOR, 0, 0, 0, 0.0f);
            int best = 0;
            int player = 0;
            for (int i = 0; i < gGameData.Roster.Count; i++) {
                int other = gGameData.getRoster()->Entries[i].SlotId;
                if (other >= 0) {
                    player += other < id;
                }
            }
            int count = gGameData.Roster.Count / 2;
            if (heat == kHeat_Final) {
                count = gGameData.Roster.Count;
            }
            int mostPoints = 2;
            for (int i = 0; i < count; i++) {
                int entry = results->Order[i];
                int points = results->Records[entry].AttackPoints[player];
                if (points >= mostPoints) {
                    mostPoints = points;
                    best = GetSpeakerBit(gGameData.Roster.Entries[entry].Rider);
                }
            }
            if (best) {
                if (!SPEECH_IsReady(SPEECH_NARRATOR)) {
                    addSilenceEvent(2);
                    SPEECH_SetRequest(SPEECH_NARRATOR, 0, 0, 0, 0.0f);
                }
                addTopAttackerEvent(best, language);
                SPEECH_SetRequest(SPEECH_NARRATOR, 0, 0, 0, 0.0f);
            }
        }
    } else if (roster->Mode == kGameModeCircuitShowoff) {
        bool medal = getShowoffMedal(results->Records[0].TotalPoints, roster->Course) != kMedalNone;
        if (medal) {
            addNextLevelEvent(0x11, kSpeechNext_NextEvent, language, kind);
            SPEECH_SetRequest(SPEECH_NARRATOR, 0, 0, 0, 0.0f);
        }
    }
    SPEECH_SetRequest(SPEECH_NARRATOR, 0, 0, 0, 0.0f);
}

// Has the announcer comment on a trick, and name it if NumTrickNamesSaid is still 0. A mistake of the original: the
// last switch looks up a second grab as if it were a special trick, and the line it finds is never spoken.
void cBXAudio::SayTrick(cBoarder* rider, const tTrickNameDef* trick, int points)
{
    if (!ReplayMode() && TrickSpeechAccepted && rider->FinishTime < 0) {
        int kind = 2;
        while (kind >= 0 && points < kTrickRemarkPoints[kind]) {
            kind--;
        }
        if (ShouldSay(this, kind)) {
            addTrickRemarkEvent(4, 2, 2, points < 4000 ? 1 : 2);
            if (NumTrickNamesSaid == 0) {
                int sideBits = 0;
                int spinBit = 0;
                int railBit = 0;
                int flipBit = 0;
                int offAxisFlipBit = 0;
                int flipCountBit = 0;
                int grabLine = -1;
                int specialLine = -1;
                switch (trick->takeoff) {
                case kTakeoff_None:
                    railBit = kSpeechRail_None;
                    break;
                case kTakeoff_Switch:
                    railBit = kSpeechRail_None;
                    break;
                case kTakeoff_RailTo:
                    railBit = kSpeechRail_Rail;
                    break;
                case kTakeoff_RailToSwitch:
                    railBit = kSpeechRail_Rail;
                    break;
                }
                if (trick->railSpin || trick->rail || trick->spin || trick->flip ||
                    trick->special || trick->grab) {
                    switch (trick->orient) {
                    case kOrient_None:
                        break;
                    case kOrient_FS:
                        sideBits = kSpeechSide_FS;
                        break;
                    case kOrient_BS:
                        sideBits = kSpeechSide_BS;
                        break;
                    }
                    switch (trick->rail) {
                    case kRail_None:
                        railBit = kSpeechRail_None;
                        break;
                    case kRail_5050:
                        railBit = kSpeechRail_5050;
                        sideBits |= kSpeechSide_Rail;
                        break;
                    case kRail_Switch5050:
                        railBit = kSpeechRail_Rail;
                        sideBits |= kSpeechSide_Rail;
                        break;
                    case kRail_BS:
                        railBit = kSpeechRail_Rail;
                        sideBits |= kSpeechSide_Rail;
                        break;
                    case kRail_FS:
                        railBit = kSpeechRail_Rail;
                        sideBits |= kSpeechSide_Rail;
                        break;
                    }
                    switch (trick->spin) {
                    case 0:
                        spinBit = kSpeechSpin_None;
                        break;
                    case 1:
                        spinBit = kSpeechSpin_180;
                        break;
                    case 2:
                        spinBit = kSpeechSpin_360;
                        break;
                    case 3:
                        spinBit = kSpeechSpin_540;
                        break;
                    case 4:
                        spinBit = kSpeechSpin_720;
                        break;
                    case 5:
                        spinBit = kSpeechSpin_900;
                        break;
                    case 6:
                        spinBit = kSpeechSpin_1080;
                        break;
                    case 7:
                        spinBit = kSpeechSpin_1260;
                        break;
                    case 8:
                        spinBit = kSpeechSpin_1440;
                        break;
                    case 9:
                        spinBit = kSpeechSpin_1620;
                        break;
                    case 10:
                        spinBit = kSpeechSpin_1800;
                        break;
                    }
                    switch (trick->reps) {
                    case 0:
                        flipCountBit = kSpeechFlips_None;
                        break;
                    case 1:
                        flipCountBit = kSpeechFlips_Single;
                        break;
                    case 2:
                        flipCountBit = kSpeechFlips_Double;
                        break;
                    case 3:
                        flipCountBit = kSpeechFlips_Triple;
                        break;
                    }
                    switch (trick->flip) {
                    case kFlip_None:
                        break;
                    case kFlip_Front:
                        flipBit = kSpeechFlip_Front;
                        break;
                    case kFlip_Back:
                        flipBit = kSpeechFlip_Back;
                        break;
                    case kFlip_Rodeo:
                        offAxisFlipBit = kSpeechFlip_Rodeo;
                        break;
                    case kFlip_Misty:
                        offAxisFlipBit = kSpeechFlip_Misty;
                        break;
                    }
                    switch (trick->grab) {
                    case kGrab_None:
                        break;
                    case kGrab_Combo:
                        grabLine = kSpeechGrab_Combo;
                        break;
                    case kGrab_CanadianBacon:
                        grabLine = kSpeechGrab_CanadianBacon;
                        break;
                    case kGrab_ChickenSalad:
                        grabLine = kSpeechGrab_ChickenSalad;
                        break;
                    case kGrab_Crail:
                        grabLine = kSpeechGrab_Crail;
                        break;
                    case kGrab_Cross:
                        grabLine = kSpeechGrab_Cross;
                        break;
                    case kGrab_Experimental:
                        grabLine = kSpeechGrab_Experimental;
                        break;
                    case kGrab_FlyingSquirrel:
                        grabLine = kSpeechGrab_FlyingSquirrel;
                        break;
                    case kGrab_Iguana:
                        grabLine = kSpeechGrab_Iguana;
                        break;
                    case kGrab_Indy:
                        grabLine = kSpeechGrab_Indy;
                        break;
                    case kGrab_Japan:
                        grabLine = kSpeechGrab_Japan;
                        break;
                    case kGrab_Lein:
                        grabLine = kSpeechGrab_Lein;
                        break;
                    case kGrab_Melancholy:
                        grabLine = kSpeechGrab_Melancholy;
                        break;
                    case kGrab_Method:
                        grabLine = kSpeechGrab_Method;
                        break;
                    case kGrab_Mute:
                        grabLine = kSpeechGrab_Mute;
                        break;
                    case kGrab_Nosegrab:
                        grabLine = kSpeechGrab_Nosegrab;
                        break;
                    case kGrab_Nuclear:
                        grabLine = kSpeechGrab_Nuclear;
                        break;
                    case kGrab_RoastBeef:
                        grabLine = kSpeechGrab_RoastBeef;
                        break;
                    case kGrab_Rocket:
                        grabLine = kSpeechGrab_Rocket;
                        break;
                    case kGrab_Seatbelt:
                        grabLine = kSpeechGrab_Seatbelt;
                        break;
                    case kGrab_Skunk:
                        grabLine = kSpeechGrab_Skunk;
                        break;
                    case kGrab_Slob:
                        grabLine = kSpeechGrab_Slob;
                        break;
                    case kGrab_Spaghetti:
                        grabLine = kSpeechGrab_Spaghetti;
                        break;
                    case kGrab_Stiffy:
                        grabLine = kSpeechGrab_Stiffy;
                        break;
                    case kGrab_Stalefish:
                        grabLine = kSpeechGrab_Stalefish;
                        break;
                    case kGrab_Stalemaskey:
                        grabLine = kSpeechGrab_Stalemaskey;
                        break;
                    case kGrab_SwissCheese:
                        grabLine = kSpeechGrab_SwissCheese;
                        break;
                    case kGrab_Tailgrab:
                        grabLine = kSpeechGrab_Tailgrab;
                        break;
                    case kGrab_CanadianBackBacon:
                        grabLine = kSpeechGrab_CanadianBackBacon;
                        break;
                    case kGrab_RubberChickenSalad:
                        grabLine = kSpeechGrab_RubberChickenSalad;
                        break;
                    case kGrab_HolyCrail:
                        grabLine = kSpeechGrab_HolyCrail;
                        break;
                    case kGrab_CrossTheRoad:
                        grabLine = kSpeechGrab_CrossTheRoad;
                        break;
                    case kGrab_UnethicalExperimental:
                        grabLine = kSpeechGrab_UnethicalExperimental;
                        break;
                    case kGrab_SkinnedFlyingSquirrel:
                        grabLine = kSpeechGrab_SkinnedFlyingSquirrel;
                        break;
                    case kGrab_IguanaKabob:
                        grabLine = kSpeechGrab_IguanaKabob;
                        break;
                    case kGrab_SinfulIndy:
                        grabLine = kSpeechGrab_SinfulIndy;
                        break;
                    case kGrab_MadeInJapan:
                        grabLine = kSpeechGrab_MadeInJapan;
                        break;
                    case kGrab_MeanLein:
                        grabLine = kSpeechGrab_MeanLein;
                        break;
                    case kGrab_GleefulMelancholy:
                        grabLine = kSpeechGrab_GleefulMelancholy;
                        break;
                    case kGrab_MethodMadness:
                        grabLine = kSpeechGrab_MethodMadness;
                        break;
                    case kGrab_Mutation:
                        grabLine = kSpeechGrab_Mutation;
                        break;
                    case kGrab_Nosebleed:
                        grabLine = kSpeechGrab_Nosebleed;
                        break;
                    case kGrab_NuclearReactor:
                        grabLine = kSpeechGrab_NuclearReactor;
                        break;
                    case kGrab_RoastBeefJerky:
                        grabLine = kSpeechGrab_RoastBeefJerky;
                        break;
                    case kGrab_RocketBooster:
                        grabLine = kSpeechGrab_RocketBooster;
                        break;
                    case kGrab_BuckledSeatbelt:
                        grabLine = kSpeechGrab_BuckledSeatbelt;
                        break;
                    case kGrab_FunkySkunk:
                        grabLine = kSpeechGrab_FunkySkunk;
                        break;
                    case kGrab_TotalSlob:
                        grabLine = kSpeechGrab_TotalSlob;
                        break;
                    case kGrab_MeatballedSpaghetti:
                        grabLine = kSpeechGrab_MeatballedSpaghetti;
                        break;
                    case kGrab_IffyStiffy:
                        grabLine = kSpeechGrab_IffyStiffy;
                        break;
                    case kGrab_FiletOStalefish:
                        grabLine = kSpeechGrab_FiletOStalefish;
                        break;
                    case kGrab_FreshStalemaskey:
                        grabLine = kSpeechGrab_FreshStalemaskey;
                        break;
                    case kGrab_RipeSwissCheese:
                        grabLine = kSpeechGrab_RipeSwissCheese;
                        break;
                    case kGrab_TailWag:
                        grabLine = kSpeechGrab_TailWag;
                        break;
                    case kGrab_CanCan:
                        grabLine = kSpeechGrab_CanCan;
                        break;
                    case kGrab_HeelClicker:
                        grabLine = kSpeechGrab_HeelClicker;
                        break;
                    case kGrab_CliffHanger:
                        grabLine = kSpeechGrab_CliffHanger;
                        break;
                    case kGrab_SuperMan:
                        grabLine = kSpeechGrab_SuperMan;
                        break;
                    case kGrab_SadSack:
                        grabLine = kSpeechGrab_SadSack;
                        break;
                    case kGrab_HandInHand:
                        grabLine = kSpeechGrab_HandInHand;
                        break;
                    case kGrab_PaddleWheel:
                        grabLine = kSpeechGrab_PaddleWheel;
                        break;
                    case kGrab_Scooter:
                        grabLine = kSpeechGrab_Scooter;
                        break;
                    case kGrab_GutBuster:
                        grabLine = kSpeechGrab_GutBuster;
                        break;
                    case kGrab_Magician:
                        grabLine = kSpeechGrab_Magician;
                        break;
                    case kGrab_ProperPropeller:
                        grabLine = kSpeechGrab_ProperPropeller;
                        break;
                    case kGrab_BodyBoard:
                        grabLine = kSpeechGrab_BodyBoard;
                        break;
                    case kGrab_NacNac:
                        grabLine = kSpeechGrab_NacNac;
                        break;
                    case kGrab_Indian:
                        grabLine = kSpeechGrab_Indian;
                        break;
                    case kGrab_BarHop:
                        grabLine = kSpeechGrab_BarHop;
                        break;
                    case kGrab_Nothing:
                        grabLine = kSpeechGrab_Nothing;
                        break;
                    case kGrab_Blender:
                        grabLine = kSpeechGrab_Blender;
                        break;
                    case kGrab_Judo:
                        grabLine = kSpeechGrab_Judo;
                        break;
                    case kGrab_Footloose:
                        grabLine = kSpeechGrab_Footloose;
                        break;
                    case kGrab_Benihana:
                        grabLine = kSpeechGrab_Benihana;
                        break;
                    case kGrab_TheRake:
                        grabLine = kSpeechGrab_TheRake;
                        break;
                    case kGrab_FrogHop:
                        grabLine = kSpeechGrab_FrogHop;
                        break;
                    case kGrab_Torpedo:
                        grabLine = kSpeechGrab_Torpedo;
                        break;
                    case kGrab_NearMiss:
                        grabLine = kSpeechGrab_NearMiss;
                        break;
                    case kGrab_Cordova:
                        grabLine = kSpeechGrab_Cordova;
                        break;
                    case kGrab_HartAttack:
                        grabLine = kSpeechGrab_HartAttack;
                        break;
                    case kGrab_Mulisha:
                        grabLine = kSpeechGrab_Mulisha;
                        break;
                    case kGrab_LazyBoy:
                        grabLine = kSpeechGrab_LazyBoy;
                        break;
                    case kGrab_Madonna:
                        grabLine = kSpeechGrab_Madonna;
                        break;
                    case kGrab_Airwalk:
                        grabLine = kSpeechGrab_Airwalk;
                        break;
                    case kGrab_IronCross:
                        grabLine = kSpeechGrab_IronCross;
                        break;
                    case kGrab_Dervish:
                        grabLine = kSpeechGrab_Dervish;
                        break;
                    case kGrab_TripleH:
                        grabLine = kSpeechGrab_TripleH;
                        break;
                    case kGrab_FloorBoard:
                        grabLine = kSpeechGrab_FloorBoard;
                        break;
                    case kGrab_CoffinRoll:
                        grabLine = kSpeechGrab_CoffinRoll;
                        break;
                    case kGrab_StuntMan:
                        grabLine = kSpeechGrab_StuntMan;
                        break;
                    case kGrab_Worm:
                        grabLine = kSpeechGrab_Worm;
                        break;
                    case kGrab_PirouetteGrind:
                        grabLine = kSpeechGrab_PirouetteGrind;
                        break;
                    case kGrab_BroncoBuster:
                        grabLine = kSpeechGrab_BroncoBuster;
                        break;
                    case kGrab_WalkingTheDog:
                        grabLine = kSpeechGrab_WalkingTheDog;
                        break;
                    case kGrab_SuperManBarspin:
                        grabLine = kSpeechGrab_SuperManBarspin;
                        break;
                    case kGrab_PommelMe:
                        grabLine = kSpeechGrab_PommelMe;
                        break;
                    case kGrab_HeadSpin2Poseur:
                        grabLine = kSpeechGrab_HeadSpin2Poseur;
                        break;
                    case kGrab_LaLaLaLockStep:
                        grabLine = kSpeechGrab_LaLaLaLockStep;
                        break;
                    case kGrab_Guillotine:
                        grabLine = kSpeechGrab_Guillotine;
                        break;
                    case kGrab_SoulGrind:
                        grabLine = kSpeechGrab_SoulGrind;
                        break;
                    case kGrab_Hang10Backflip:
                        grabLine = kSpeechGrab_Hang10Backflip;
                        break;
                    case kGrab_AerialSpock540:
                        grabLine = kSpeechGrab_AerialSpock540;
                        break;
                    }
                    switch (trick->special) {
                    case kSpecial_Crippler:
                        specialLine = kSpeechSpecial_Crippler;
                        break;
                    case kSpecial_EggFlip:
                        specialLine = kSpeechSpecial_EggFlip;
                        break;
                    case kSpecial_McTwist:
                        specialLine = kSpeechSpecial_McTwist;
                        break;
                    case kSpecial_HaakonFlip:
                        specialLine = kSpeechSpecial_HaakonFlip;
                        break;
                    case kSpecial_Wetcat:
                        specialLine = kSpeechSpecial_Wetcat;
                        break;
                    case kSpecial_FullOn:
                        specialLine = kSpeechSpecial_FullOn;
                        break;
                    case kSpecial_Breakdancer:
                        specialLine = kSpeechSpecial_Breakdancer;
                        break;
                    case kSpecial_ScratchArtist:
                        specialLine = kSpeechSpecial_ScratchArtist;
                        break;
                    case kSpecial_Famous:
                        specialLine = kSpeechSpecial_Famous;
                        break;
                    case kSpecial_DJ:
                        specialLine = kSpeechSpecial_DJ;
                        break;
                    case kSpecial_Mindless:
                        specialLine = kSpeechSpecial_Mindless;
                        break;
                    case kSpecial_Banzai:
                        specialLine = kSpeechSpecial_Banzai;
                        break;
                    case kSpecial_Shiny:
                        specialLine = kSpeechSpecial_Shiny;
                        break;
                    case kSpecial_Torpedo:
                        specialLine = kSpeechSpecial_Torpedo;
                        break;
                    case kSpecial_Twister:
                        specialLine = kSpeechSpecial_Twister;
                        break;
                    case kSpecial_NosePicker:
                        specialLine = kSpeechSpecial_NosePicker;
                        break;
                    case kSpecial_Horrifying:
                        specialLine = kSpeechSpecial_Horrifying;
                        break;
                    case kSpecial_Gross:
                        specialLine = kSpeechSpecial_Gross;
                        break;
                    case kSpecial_Backwash:
                        specialLine = kSpeechSpecial_Backwash;
                        break;
                    case kSpecial_AmbulanceTrip:
                        specialLine = kSpeechSpecial_AmbulanceTrip;
                        break;
                    case kSpecial_Ligament:
                        specialLine = kSpeechSpecial_Ligament;
                        break;
                    case kSpecial_Cartilage:
                        specialLine = kSpeechSpecial_Cartilage;
                        break;
                    case kSpecial_Hospitalized:
                        specialLine = kSpeechSpecial_Hospitalized;
                        break;
                    case kSpecial_LifeInsurance:
                        specialLine = kSpeechSpecial_LifeInsurance;
                        break;
                    case kSpecial_TrippedOut:
                        specialLine = kSpeechSpecial_TrippedOut;
                        break;
                    case kSpecial_PlainBrownWrapper:
                        specialLine = kSpeechSpecial_PlainBrownWrapper;
                        break;
                    case kSpecial_BrownBag:
                        specialLine = kSpeechSpecial_BrownBag;
                        break;
                    case kSpecial_LunchBox:
                        specialLine = kSpeechSpecial_LunchBox;
                        break;
                    case kSpecial_GrabBag:
                        specialLine = kSpeechSpecial_GrabBag;
                        break;
                    case kSpecial_CrippledSquirrel:
                        specialLine = kSpeechSpecial_CrippledSquirrel;
                        break;
                    case kSpecial_Montezuma:
                        specialLine = kSpeechSpecial_Montezuma;
                        break;
                    case kSpecial_Homesick:
                        specialLine = kSpeechSpecial_Homesick;
                        break;
                    case kSpecial_DoubleJointed:
                        specialLine = kSpeechSpecial_DoubleJointed;
                        break;
                    case kSpecial_Spider:
                        specialLine = kSpeechSpecial_Spider;
                        break;
                    case kSpecial_Chunks:
                        specialLine = kSpeechSpecial_Chunks;
                        break;
                    case kSpecial_Heimlich:
                        specialLine = kSpeechSpecial_Heimlich;
                        break;
                    case kSpecial_Gargle:
                        specialLine = kSpeechSpecial_Gargle;
                        break;
                    case kSpecial_Sick:
                        specialLine = kSpeechSpecial_Sick;
                        break;
                    case kSpecial_ShellCracker:
                        specialLine = kSpeechSpecial_ShellCracker;
                        break;
                    case kSpecial_Deathwish:
                        specialLine = kSpeechSpecial_Deathwish;
                        break;
                    case kSpecial_IronLung:
                        specialLine = kSpeechSpecial_IronLung;
                        break;
                    case kSpecial_MultipleFracture:
                        specialLine = kSpeechSpecial_MultipleFracture;
                        break;
                    case kSpecial_Roadkill:
                        specialLine = kSpeechSpecial_Roadkill;
                        break;
                    case kSpecial_None:
                    case kSpecial_Unnamed:
                        specialLine = -1;
                        break;
                    }
                    if (trick->special == kSpecial_Unnamed) {
                        specialLine = kSpeechSpecial_Sick;
                    }
                    if (trick->postSpin) {
                        switch (trick->postSpin) {
                        case 0:
                            spinBit = kSpeechSpin_None;
                            break;
                        case 1:
                            spinBit = kSpeechSpin_180;
                            break;
                        case 2:
                            spinBit = kSpeechSpin_360;
                            break;
                        case 3:
                            spinBit = kSpeechSpin_540;
                            break;
                        case 4:
                            spinBit = kSpeechSpin_720;
                            break;
                        case 5:
                            spinBit = kSpeechSpin_900;
                            break;
                        case 6:
                            spinBit = kSpeechSpin_1080;
                            break;
                        case 7:
                            spinBit = kSpeechSpin_1260;
                            break;
                        case 8:
                            spinBit = kSpeechSpin_1440;
                            break;
                        case 9:
                            spinBit = kSpeechSpin_1620;
                            break;
                        case 10:
                            spinBit = kSpeechSpin_1800;
                            break;
                        }
                    }
                    TrickSpeechAccepted = addTrickNameEvent(spinBit, railBit, flipBit, offAxisFlipBit, flipCountBit,
                        grabLine, specialLine, sideBits);
                    if (TrickSpeechAccepted) {
                        NumTrickNamesSaid++;
                        if (trick->lateGrab) {
                            grabLine = -1;
                            switch (trick->lateGrab) {
                            case kGrab_None:
                                break;
                            case kGrab_Combo:
                                grabLine = kSpeechGrab_Combo;
                                break;
                            case kGrab_CanadianBacon:
                                grabLine = kSpeechGrab_CanadianBacon;
                                break;
                            case kGrab_ChickenSalad:
                                grabLine = kSpeechGrab_ChickenSalad;
                                break;
                            case kGrab_Crail:
                                grabLine = kSpeechGrab_Crail;
                                break;
                            case kGrab_Cross:
                                grabLine = kSpeechGrab_Cross;
                                break;
                            case kGrab_Experimental:
                                grabLine = kSpeechGrab_Experimental;
                                break;
                            case kGrab_FlyingSquirrel:
                                grabLine = kSpeechGrab_FlyingSquirrel;
                                break;
                            case kGrab_Iguana:
                                grabLine = kSpeechGrab_Iguana;
                                break;
                            case kGrab_Indy:
                                grabLine = kSpeechGrab_Indy;
                                break;
                            case kGrab_Japan:
                                grabLine = kSpeechGrab_Japan;
                                break;
                            case kGrab_Lein:
                                grabLine = kSpeechGrab_Lein;
                                break;
                            case kGrab_Melancholy:
                                grabLine = kSpeechGrab_Melancholy;
                                break;
                            case kGrab_Method:
                                grabLine = kSpeechGrab_Method;
                                break;
                            case kGrab_Mute:
                                grabLine = kSpeechGrab_Mute;
                                break;
                            case kGrab_Nosegrab:
                                grabLine = kSpeechGrab_Nosegrab;
                                break;
                            case kGrab_Nuclear:
                                grabLine = kSpeechGrab_Nuclear;
                                break;
                            case kGrab_RoastBeef:
                                grabLine = kSpeechGrab_RoastBeef;
                                break;
                            case kGrab_Rocket:
                                grabLine = kSpeechGrab_Rocket;
                                break;
                            case kGrab_Seatbelt:
                                grabLine = kSpeechGrab_Seatbelt;
                                break;
                            case kGrab_Skunk:
                                grabLine = kSpeechGrab_Skunk;
                                break;
                            case kGrab_Slob:
                                grabLine = kSpeechGrab_Slob;
                                break;
                            case kGrab_Spaghetti:
                                grabLine = kSpeechGrab_Spaghetti;
                                break;
                            case kGrab_Stiffy:
                                grabLine = kSpeechGrab_Stiffy;
                                break;
                            case kGrab_Stalefish:
                                grabLine = kSpeechGrab_Stalefish;
                                break;
                            case kGrab_Stalemaskey:
                                grabLine = kSpeechGrab_Stalemaskey;
                                break;
                            case kGrab_SwissCheese:
                                grabLine = kSpeechGrab_SwissCheese;
                                break;
                            case kGrab_Tailgrab:
                                grabLine = kSpeechGrab_Tailgrab;
                                break;
                            case kGrab_CanadianBackBacon:
                                grabLine = kSpeechGrab_CanadianBackBacon;
                                break;
                            case kGrab_RubberChickenSalad:
                                grabLine = kSpeechGrab_RubberChickenSalad;
                                break;
                            case kGrab_HolyCrail:
                                grabLine = kSpeechGrab_HolyCrail;
                                break;
                            case kGrab_CrossTheRoad:
                                grabLine = kSpeechGrab_CrossTheRoad;
                                break;
                            case kGrab_UnethicalExperimental:
                                grabLine = kSpeechGrab_UnethicalExperimental;
                                break;
                            case kGrab_SkinnedFlyingSquirrel:
                                grabLine = kSpeechGrab_SkinnedFlyingSquirrel;
                                break;
                            case kGrab_IguanaKabob:
                                grabLine = kSpeechGrab_IguanaKabob;
                                break;
                            case kGrab_SinfulIndy:
                                grabLine = kSpeechGrab_SinfulIndy;
                                break;
                            case kGrab_MadeInJapan:
                                grabLine = kSpeechGrab_MadeInJapan;
                                break;
                            case kGrab_MeanLein:
                                grabLine = kSpeechGrab_MeanLein;
                                break;
                            case kGrab_GleefulMelancholy:
                                grabLine = kSpeechGrab_GleefulMelancholy;
                                break;
                            case kGrab_MethodMadness:
                                grabLine = kSpeechGrab_MethodMadness;
                                break;
                            case kGrab_Mutation:
                                grabLine = kSpeechGrab_Mutation;
                                break;
                            case kGrab_Nosebleed:
                                grabLine = kSpeechGrab_Nosebleed;
                                break;
                            case kGrab_NuclearReactor:
                                grabLine = kSpeechGrab_NuclearReactor;
                                break;
                            case kGrab_RoastBeefJerky:
                                grabLine = kSpeechGrab_RoastBeefJerky;
                                break;
                            case kGrab_RocketBooster:
                                grabLine = kSpeechGrab_RocketBooster;
                                break;
                            case kGrab_BuckledSeatbelt:
                                grabLine = kSpeechGrab_BuckledSeatbelt;
                                break;
                            case kGrab_FunkySkunk:
                                grabLine = kSpeechGrab_FunkySkunk;
                                break;
                            case kGrab_TotalSlob:
                                grabLine = kSpeechGrab_TotalSlob;
                                break;
                            case kGrab_MeatballedSpaghetti:
                                grabLine = kSpeechGrab_MeatballedSpaghetti;
                                break;
                            case kGrab_IffyStiffy:
                                grabLine = kSpeechGrab_IffyStiffy;
                                break;
                            case kGrab_FiletOStalefish:
                                grabLine = kSpeechGrab_FiletOStalefish;
                                break;
                            case kGrab_FreshStalemaskey:
                                grabLine = kSpeechGrab_FreshStalemaskey;
                                break;
                            case kGrab_RipeSwissCheese:
                                grabLine = kSpeechGrab_RipeSwissCheese;
                                break;
                            case kGrab_TailWag:
                                grabLine = kSpeechGrab_TailWag;
                                break;
                            case kGrab_CanCan:
                                grabLine = kSpeechGrab_CanCan;
                                break;
                            case kGrab_HeelClicker:
                                grabLine = kSpeechGrab_HeelClicker;
                                break;
                            case kGrab_CliffHanger:
                                grabLine = kSpeechGrab_CliffHanger;
                                break;
                            case kGrab_SuperMan:
                                grabLine = kSpeechGrab_SuperMan;
                                break;
                            case kGrab_SadSack:
                                grabLine = kSpeechGrab_SadSack;
                                break;
                            case kGrab_HandInHand:
                                grabLine = kSpeechGrab_HandInHand;
                                break;
                            case kGrab_PaddleWheel:
                                grabLine = kSpeechGrab_PaddleWheel;
                                break;
                            case kGrab_Scooter:
                                grabLine = kSpeechGrab_Scooter;
                                break;
                            case kGrab_GutBuster:
                                grabLine = kSpeechGrab_GutBuster;
                                break;
                            case kGrab_Magician:
                                grabLine = kSpeechGrab_Magician;
                                break;
                            case kGrab_ProperPropeller:
                                grabLine = kSpeechGrab_ProperPropeller;
                                break;
                            case kGrab_BodyBoard:
                                grabLine = kSpeechGrab_BodyBoard;
                                break;
                            case kGrab_NacNac:
                                grabLine = kSpeechGrab_NacNac;
                                break;
                            case kGrab_Indian:
                                grabLine = kSpeechGrab_Indian;
                                break;
                            case kGrab_BarHop:
                                grabLine = kSpeechGrab_BarHop;
                                break;
                            case kGrab_Nothing:
                                grabLine = kSpeechGrab_Nothing;
                                break;
                            case kGrab_Blender:
                                grabLine = kSpeechGrab_Blender;
                                break;
                            case kGrab_Judo:
                                grabLine = kSpeechGrab_Judo;
                                break;
                            case kGrab_Footloose:
                                grabLine = kSpeechGrab_Footloose;
                                break;
                            case kGrab_Benihana:
                                grabLine = kSpeechGrab_Benihana;
                                break;
                            case kGrab_TheRake:
                                grabLine = kSpeechGrab_TheRake;
                                break;
                            case kGrab_FrogHop:
                                grabLine = kSpeechGrab_FrogHop;
                                break;
                            case kGrab_Torpedo:
                                grabLine = kSpeechGrab_Torpedo;
                                break;
                            case kGrab_NearMiss:
                                grabLine = kSpeechGrab_NearMiss;
                                break;
                            case kGrab_Cordova:
                                grabLine = kSpeechGrab_Cordova;
                                break;
                            case kGrab_HartAttack:
                                grabLine = kSpeechGrab_HartAttack;
                                break;
                            case kGrab_Mulisha:
                                grabLine = kSpeechGrab_Mulisha;
                                break;
                            case kGrab_LazyBoy:
                                grabLine = kSpeechGrab_LazyBoy;
                                break;
                            case kGrab_Madonna:
                                grabLine = kSpeechGrab_Madonna;
                                break;
                            case kGrab_Airwalk:
                                grabLine = kSpeechGrab_Airwalk;
                                break;
                            case kGrab_IronCross:
                                grabLine = kSpeechGrab_IronCross;
                                break;
                            case kGrab_Dervish:
                                grabLine = kSpeechGrab_Dervish;
                                break;
                            case kGrab_TripleH:
                                grabLine = kSpeechGrab_TripleH;
                                break;
                            case kGrab_FloorBoard:
                                grabLine = kSpeechGrab_FloorBoard;
                                break;
                            case kGrab_CoffinRoll:
                                grabLine = kSpeechGrab_CoffinRoll;
                                break;
                            case kGrab_StuntMan:
                                grabLine = kSpeechGrab_StuntMan;
                                break;
                            case kGrab_Worm:
                                grabLine = kSpeechGrab_Worm;
                                break;
                            case kGrab_PirouetteGrind:
                                grabLine = kSpeechGrab_PirouetteGrind;
                                break;
                            case kGrab_BroncoBuster:
                                grabLine = kSpeechGrab_BroncoBuster;
                                break;
                            case kGrab_WalkingTheDog:
                                grabLine = kSpeechGrab_WalkingTheDog;
                                break;
                            case kGrab_SuperManBarspin:
                                grabLine = kSpeechGrab_SuperManBarspin;
                                break;
                            case kGrab_PommelMe:
                                grabLine = kSpeechGrab_PommelMe;
                                break;
                            case kGrab_HeadSpin2Poseur:
                                grabLine = kSpeechGrab_HeadSpin2Poseur;
                                break;
                            case kGrab_LaLaLaLockStep:
                                grabLine = kSpeechGrab_LaLaLaLockStep;
                                break;
                            case kGrab_Guillotine:
                                grabLine = kSpeechGrab_Guillotine;
                                break;
                            case kGrab_SoulGrind:
                                grabLine = kSpeechGrab_SoulGrind;
                                break;
                            case kGrab_Hang10Backflip:
                                grabLine = kSpeechGrab_Hang10Backflip;
                                break;
                            case kGrab_AerialSpock540:
                                grabLine = kSpeechGrab_AerialSpock540;
                                break;
                            }
                            if (grabLine == -1) {
                                switch (trick->lateGrab) {
                                case kSpecial_Crippler:
                                    specialLine = kSpeechSpecial_Crippler;
                                    break;
                                case kSpecial_EggFlip:
                                    specialLine = kSpeechSpecial_EggFlip;
                                    break;
                                case kSpecial_McTwist:
                                    specialLine = kSpeechSpecial_McTwist;
                                    break;
                                case kSpecial_HaakonFlip:
                                    specialLine = kSpeechSpecial_HaakonFlip;
                                    break;
                                case kSpecial_Wetcat:
                                    specialLine = kSpeechSpecial_Wetcat;
                                    break;
                                case kSpecial_FullOn:
                                    specialLine = kSpeechSpecial_FullOn;
                                    break;
                                case kSpecial_Breakdancer:
                                    specialLine = kSpeechSpecial_Breakdancer;
                                    break;
                                case kSpecial_ScratchArtist:
                                    specialLine = kSpeechSpecial_ScratchArtist;
                                    break;
                                case kSpecial_Famous:
                                    specialLine = kSpeechSpecial_Famous;
                                    break;
                                case kSpecial_DJ:
                                    specialLine = kSpeechSpecial_DJ;
                                    break;
                                case kSpecial_Mindless:
                                    specialLine = kSpeechSpecial_Mindless;
                                    break;
                                case kSpecial_Banzai:
                                    specialLine = kSpeechSpecial_Banzai;
                                    break;
                                case kSpecial_Shiny:
                                    specialLine = kSpeechSpecial_Shiny;
                                    break;
                                case kSpecial_Torpedo:
                                    specialLine = kSpeechSpecial_Torpedo;
                                    break;
                                case kSpecial_Twister:
                                    specialLine = kSpeechSpecial_Twister;
                                    break;
                                case kSpecial_NosePicker:
                                    specialLine = kSpeechSpecial_NosePicker;
                                    break;
                                case kSpecial_Horrifying:
                                    specialLine = kSpeechSpecial_Horrifying;
                                    break;
                                case kSpecial_Gross:
                                    specialLine = kSpeechSpecial_Gross;
                                    break;
                                case kSpecial_Backwash:
                                    specialLine = kSpeechSpecial_Backwash;
                                    break;
                                case kSpecial_AmbulanceTrip:
                                    specialLine = kSpeechSpecial_AmbulanceTrip;
                                    break;
                                case kSpecial_Ligament:
                                    specialLine = kSpeechSpecial_Ligament;
                                    break;
                                case kSpecial_Cartilage:
                                    specialLine = kSpeechSpecial_Cartilage;
                                    break;
                                case kSpecial_Hospitalized:
                                    specialLine = kSpeechSpecial_Hospitalized;
                                    break;
                                case kSpecial_LifeInsurance:
                                    specialLine = kSpeechSpecial_LifeInsurance;
                                    break;
                                case kSpecial_TrippedOut:
                                    specialLine = kSpeechSpecial_TrippedOut;
                                    break;
                                case kSpecial_PlainBrownWrapper:
                                    specialLine = kSpeechSpecial_PlainBrownWrapper;
                                    break;
                                case kSpecial_BrownBag:
                                    specialLine = kSpeechSpecial_BrownBag;
                                    break;
                                case kSpecial_LunchBox:
                                    specialLine = kSpeechSpecial_LunchBox;
                                    break;
                                case kSpecial_GrabBag:
                                    specialLine = kSpeechSpecial_GrabBag;
                                    break;
                                case kSpecial_CrippledSquirrel:
                                    specialLine = kSpeechSpecial_CrippledSquirrel;
                                    break;
                                case kSpecial_Montezuma:
                                    specialLine = kSpeechSpecial_Montezuma;
                                    break;
                                case kSpecial_Homesick:
                                    specialLine = kSpeechSpecial_Homesick;
                                    break;
                                case kSpecial_DoubleJointed:
                                    specialLine = kSpeechSpecial_DoubleJointed;
                                    break;
                                case kSpecial_Spider:
                                    specialLine = kSpeechSpecial_Spider;
                                    break;
                                case kSpecial_Chunks:
                                    specialLine = kSpeechSpecial_Chunks;
                                    break;
                                case kSpecial_Heimlich:
                                    specialLine = kSpeechSpecial_Heimlich;
                                    break;
                                case kSpecial_Gargle:
                                    specialLine = kSpeechSpecial_Gargle;
                                    break;
                                case kSpecial_Sick:
                                    specialLine = kSpeechSpecial_Sick;
                                    break;
                                case kSpecial_ShellCracker:
                                    specialLine = kSpeechSpecial_ShellCracker;
                                    break;
                                case kSpecial_Deathwish:
                                    specialLine = kSpeechSpecial_Deathwish;
                                    break;
                                case kSpecial_IronLung:
                                    specialLine = kSpeechSpecial_IronLung;
                                    break;
                                case kSpecial_MultipleFracture:
                                    specialLine = kSpeechSpecial_MultipleFracture;
                                    break;
                                case kSpecial_Roadkill:
                                    specialLine = kSpeechSpecial_Roadkill;
                                    break;
                                case kSpecial_None:
                                case kSpecial_Unnamed:
                                    specialLine = -1;
                                    break;
                                }
                            }
                            addLateGrabEvent(grabLine);
                        }
                    }
                }
            }
        }
        if (ShouldSay(this, REMARK_SHOWOFF_REMARK) &&
            (gGameData.Roster.Mode == kGameModeCircuitShowoff || gGameData.Roster.Mode == kGameModePracticeShowoff)) {
            addShowoffRemarkEvent(1);
        }
    }
}

// Descriptive name: Works out the announcer's speech bits for the heat, the course and the mode.
void SetRoundBits(int* mask, int heat, int course, int mode)
{
    switch (mode) {
    case kGameModeCircuitRace:
        switch (heat) {
        case kHeat_QuarterFinal:
            *mask = kSpeechRound_First;
            break;
        case kHeat_SemiFinal:
            *mask = kSpeechRound_SemiFinal;
            break;
        case kHeat_Final:
            if (course == kVenueAlohaIceJam) {
                *mask = kSpeechRound_FinalAlohaIceJam;
            } else {
                *mask = kSpeechRound_Final;
            }
            break;
        default:
            *mask = 0;
            break;
        }
        if (mode == kGameModeCircuitRace) {
            *mask |= kSpeechRound_CircuitRace;
        }
        break;
    case kGameModeCircuitShowoff:
        if (course == kVenuePipedream) {
            *mask = kSpeechRound_ShowoffPipedream;
        } else {
            *mask = kSpeechRound_Showoff;
        }
        if (mode == kGameModeCircuitShowoff) {
            *mask |= kSpeechRound_CircuitShowoff;
        }
        break;
    case kGameModePracticeRace:
    case kGameModePracticeShowoff:
    case kGameModePracticeTimedRace:
        *mask = kSpeechRound_First;
        break;
    case kGameModeLesson:
    default:
        *mask = 0;
        break;
    }
    *mask |= kSpeechRound_Any;
}

void SayScoreEvent(cBXAudio* audio, cBoarder* rider, int type, int value)
{
    if (rider && rider->FinishTime < 0 && gGameData.Roster.Mode != kGameModeLesson &&
        gGameData.Roster.Mode != kGameModePracticeFreeride &&
        rider == audio->GetFocusRider(-1) && !audio->ReplayMode() && ShouldSay(audio, REMARK_SCORE_EVENT)) {
        int event = 0;
        switch (type) {
        case kHFX_TrickMultiplier:
            switch (value) {
            case 2:
                event |= kSpeechScore_Times2;
                break;
            case 3:
                event |= kSpeechScore_Times3;
                break;
            case 5:
                event |= kSpeechScore_Times5;
                break;
            }
            break;
        case kHFX_CheckpointTime:
            event |= kSpeechScore_CheckpointTime;
            break;
        case kHFX_EarnAirTimePoints:
            event |= kSpeechScore_AirTime;
            break;
        case kHFX_Frag:
            event |= kSpeechScore_Knockdown;
            break;
        case kHFX_None:
        case kHFX_LosePoints:
        case kHFX_EarnPoints:
        case kHFX_EarnRepeatPoints:
            break;
        }
        if (event) {
            addScoreLineEvent(event);
        }
        if (type == kHFX_Combo || type == kHFX_EarnComboPoints) {
            int amount = 0;
            switch (value) {
            case 0:
                break;
            case 1:
                amount = 1;
                break;
            case 2:
                amount = 2;
                break;
            case 3:
                amount = 4;
                break;
            default:
                amount |= 8;
                break;
            }
            addComboEvent(amount);
        }
    }
}

void SayRepeatedTrick(cBXAudio* audio, cBoarder* rider)
{
    if (rider->FinishTime < 0 &&
        ShouldSay(audio, REMARK_REPEATED_TRICK) &&
        gGameData.Roster.Mode != kGameModeLesson &&
        !audio->ReplayMode()) {
        addRepeatedTrickEvent();
    }
}

void SayUberTrick(cBXAudio* audio, cBoarder* rider)
{
    if (rider->FinishTime < 0 &&
        ShouldSay(audio, REMARK_UBER_TRICK) &&
        gGameData.Roster.Mode != kGameModeLesson &&
        !audio->ReplayMode()) {
        addUberTrickEvent();
    }
}

// Descriptive name: Sends the announcer's speech events for the start of an event, by its type, track and round.
// ONLINE: What the announcer says of Untracked as it is chosen in the game's menus (kFELine_Untracked in sound/fespeech.cpp),
// the only lines on the disc that introduce it. Only one of the lines that wait at the same time is said, so this one waits
// for "Go!" to be over.
void SayWaitingIntro(cBXAudio* audio)
{
    if (audio->IntroWait > 0 && ++audio->IntroWait > 10 && audio->SPEECH_IsReady(SPEECH_NARRATOR)) {
        audio->IntroWait = 0;
        AddSpeechEvent0(0x100, 0x100, GetSpeechLanguageMask(audio));
    }
}

void SayEventStart(cBXAudio* audio)
{
    if (!ShouldSay(audio, REMARK_EVENT_START)) {
        return;
    }
    tRaceRoster* roster = gGameData.getRoster();
    if (roster->Mode != kGameModeLesson && !audio->ReplayMode()) {
        int round;
        int event;
        int track;
        int kind;
        switch (roster->Mode) {
        case kGameModePracticeRace:
            event = kSpeechEvent_Single;
            kind = kSpeechEventType_Race;
            break;
        case kGameModePracticeTimedRace:
            event = kSpeechEvent_Single;
            kind = kSpeechEventType_Race;
            break;
        case kGameModePracticeShowoff:
            event = kSpeechEvent_Single;
            kind = kSpeechEventType_Showoff;
            break;
        case kGameModeCircuitRace:
            event = kSpeechEvent_Circuit;
            kind = kSpeechEventType_Race;
            break;
        case kGameModeCircuitShowoff:
            event = kSpeechEvent_Circuit;
            kind = kSpeechEventType_Showoff;
            break;
        case kGameModeLesson:
        default:
            event = 0;
            kind = 0;
            break;
        }
        event |= kSpeechEvent_Any;
        switch (gGameData.getRoster()->Course) {
        case kVenueGaribaldi:
            track = kSpeechIntroTrack_Garibaldi;
            break;
        case kVenueSnowdream:
            track = kSpeechIntroTrack_Snowdream;
            break;
        case kVenueElysiumAlps:
            track = kSpeechIntroTrack_ElysiumAlps;
            break;
        case kVenueMesablanca:
            track = kSpeechIntroTrack_Mesablanca;
            break;
        case kVenueMerquryCity:
            track = kSpeechIntroTrack_MerquryCity;
            break;
        case kVenueTokyoMegaplex:
            track = kSpeechIntroTrack_TokyoMegaplex;
            break;
        case kVenueAlohaIceJam:
            track = kSpeechIntroTrack_AlohaIceJam;
            break;
        case kVenuePipedream:
            track = kSpeechIntroTrack_Pipedream;
            break;
        case kVenueUntracked:
            track = kSpeechIntroTrack_Untracked;
            break;
        case kVenueAlaska:
            track = kSpeechIntroTrack_Alaska;
            break;
        case kVenueBigAirDome:
        case kVenueTrickTutorial:
        default:
            track = 0;
            break;
        }
        SetRoundBits(&round, gGameData.getHeat(), gGameData.getRoster()->Course,
                      gGameData.getRoster()->Mode);
        // ONLINE: a course that the announcer has no word for isn't introduced: another game's, or one without races there.
        const bool known = gGameData.getRoster()->Course >= 0 && gGameData.getRoster()->Course != kVenueUntracked;
        if (known) {
            addEventIntroEvent(event, track, kind);
        }
        if (round & kSpeechRound_First && !known) {
            if (kind) {
                addGoEvent();
                if (gGameData.getRoster()->Course == kVenueUntracked) {
                    audio->IntroWait = 1; // said in SayWaitingIntro
                }
            }
        } else if (round & kSpeechRound_First) {
            addFirstRoundEvent(event, track, kind);
        } else {
            addRoundEvent(event, kind, round);
        }
    }
}

void cBXAudio::SayRiderAngry(cBoarder* rider, cBoarder* opponent)
{
    if (rider->FinishTime < 0 &&
        !ReplayMode() &&
        gGameData.Roster.Mode != kGameModeLesson &&
        ShouldSay(this, REMARK_RIDER_ANGRY) &&
        opponent->Driver == kDriver_Player) {
        addRiderAngryEvent();
    }
}

void cBXAudio::SayPathBigJump(cBoarder* rider)
{
    if (rider->FinishTime < 0 &&
        !ReplayMode() &&
        gGameData.Roster.Mode != kGameModeLesson &&
        ShouldSay(this, REMARK_PATH_BIG_JUMP) &&
        rider == GetFocusRider(-1)) {
        addPathBigJumpEvent();
    }
}

// Descriptive name: queues the line, a step of its own as in the original.
static inline int sayUberStartEvent()
{
    return addUberStartEvent();
}

void cBXAudio::SayUberStart(cBoarder* rider)
{
    if (rider->FinishTime < 0 &&
        !ReplayMode() &&
        gGameData.Roster.Mode != kGameModeLesson &&
        ShouldSay(this, REMARK_UBER_START) &&
        rider == GetFocusRider(-1) &&
        rider->RiderMetrix.Totals.NumUberTricks < 6) {
        sayUberStartEvent();
    }
}

// Descriptive name: has the announcer comment that the focused rider was knocked down, by how the two get on.
void SayKnockdown(cBXAudio* audio, cBoarder* rider, cBoarder* opponent)
{
    if (opponent->FinishTime < 0 &&
        !audio->ReplayMode() &&
        gGameData.Roster.Mode != kGameModeLesson &&
        ShouldSay(audio, REMARK_KNOCKDOWN) &&
        rider == audio->GetFocusRider(-1)) {
        int relation = gpAggressionManager->getRelation(rider->Entry->Rider, opponent->Entry->Rider);
        int relationBit = 0;
        switch (relation) {
        case RELATION_NEUTRAL:
            relationBit = kSpeechRelation_Neutral;
            break;
        case RELATION_RIVAL:
            relationBit = kSpeechRelation_Rival;
            break;
        case RELATION_FRIEND:
            relationBit = kSpeechRelation_Friend;
            break;
        }
        addKnockdownEvent(relationBit);
    }
}

void cBXAudio::SayBigJump(cBoarder* rider, int isNaturalAir)
{
    if (rider->FinishTime < 0 &&
        !ReplayMode() &&
        gGameData.Roster.Mode != kGameModeLesson &&
        ShouldSay(this, REMARK_BIG_JUMP) &&
        !(rider->Velocity.Vector.Z < 30.0f * 44.704f) && // 30 mph in cm/s
        rider == GetFocusRider(-1)) {
        addBigJumpEvent(isNaturalAir == 1 ? 2 : 1);
    }
}

void cBXAudio::SayReset(cBoarder* rider)
{
    if (rider->FinishTime < 0 &&
        !ReplayMode() &&
        gGameData.Roster.Mode != kGameModeLesson &&
        rider == GetFocusRider(-1) &&
        MusicSection &&
        ShouldSay(this, REMARK_RESET)) {
        addResetEvent();
    }
}

// Descriptive name: sets the bits for a change from the ranking previous to current.
void SetRankingBits(int* mask, int previous, int current)
{
    previous++; // counts from 1 from here on, current from 0
    switch (current) {
    case 0:
        *mask = kSpeechRanking_First;
        if (previous == 6) {
            *mask = kSpeechRanking_LastToFirst | kSpeechRanking_First;
        }
        *mask |= kSpeechRanking_TopThree;
        break;
    case 1:
        *mask = kSpeechRanking_Second;
        if (previous == 1) {
            *mask = kSpeechRanking_FirstToSecond | kSpeechRanking_Second;
        }
        *mask |= kSpeechRanking_TopThree;
        break;
    case 2:
        *mask = kSpeechRanking_TopThree | kSpeechRanking_Third;
        break;
    case 3:
        *mask = kSpeechRanking_Fourth;
        break;
    case 4:
        *mask = kSpeechRanking_Fifth;
        break;
    case 5:
        *mask = kSpeechRanking_Last;
        if (previous == 1) {
            *mask = kSpeechRanking_Last | kSpeechRanking_FirstToLast;
        }
        break;
    default:
        *mask = 0;
        break;
    }
}

// Descriptive name: the speech bits for a rider's rank (0 to 9): one of 1, 2 and 4, and 8 for every rank.
int GetRankSpeechParm(cBoarder* rider)
{
    int rankBits;
    if (rider->Entry->Rank >= 5) {
        rankBits = 8 | 1;
    } else if (rider->Entry->Rank >= 2) {
        rankBits = 8 | 2;
    } else {
        rankBits = 8 | 4;
    }
    return rankBits;
}

// Descriptive name: queues the line, a step of its own as in the original.
static inline int sayRankingEvent(const int& player, const int& ranking, const int& rank)
{
    return addRankingEvent(player, ranking, rank);
}

void cBXAudio::SayRankingChange(cBoarder* rider, int previous, int current)
{
    if (rider->FinishTime < 0 &&
        ShouldSay(this, REMARK_RANKING_CHANGE) &&
        gGameData.Roster.Mode != kGameModeLesson &&
        !ReplayMode() &&
        cAppMan::TheAppMan->Game->AI->NumberOfRidersAllocated >= 2 &&
        rider == GetFocusRider(-1)) {
        int player = 0;
        if (cAppMan::TheAppMan->Game->getView(0)->Boarder == rider) {
            player = 1;
        } else if (cAppMan::TheAppMan->Game->getView(1)->Boarder == rider) {
            player = 2;
        }
        int ranking;
        SetRankingBits(&ranking, previous, current);
        sayRankingEvent(player, ranking, GetRankSpeechParm(rider));
    }
}

// Descriptive name: queues the line, a step of its own as in the original.
static inline int sayPunchEvent()
{
    return addPunchEvent();
}

void SayPunch(cBXAudio* audio, cBoarder* rider)
{
    if (rider->FinishTime < 0 &&
        ShouldSay(audio, REMARK_PUNCH) &&
        gGameData.Roster.Mode != kGameModeLesson &&
        !audio->ReplayMode() &&
        rider == audio->GetFocusRider(-1)) {
        sayPunchEvent();
    }
}

void cBXAudio::SayWipeout(cBoarder* rider)
{
    if (rider->FinishTime < 0 && !ReplayMode()) {
        tRaceRoster* roster = gGameData.getRoster();
        if (roster->Mode != kGameModeLesson && rider == GetFocusRider(-1)) {
            if (ShouldSay(this, REMARK_WIPEOUT)) {
                addWipeoutEvent(GetRankSpeechParm(rider));
            }
            if (ShouldSay(this, REMARK_SHOWOFF_REMARK) &&
                (roster->Mode == kGameModeCircuitShowoff || roster->Mode == kGameModePracticeShowoff)) {
                addShowoffRemarkEvent(2);
            }
        }
    }
}

void cBXAudio::SayTurboUse(cBoarder* rider)
{
    if (rider->FinishTime < 0 &&
        ShouldSay(this, REMARK_TURBO_USE) &&
        gGameData.Roster.Mode != kGameModeLesson &&
        !ReplayMode()) {
        addTurboUseEvent(1);
    }
}

void cBXAudio::SayTurboDeny(cBoarder* rider)
{
    if (rider->FinishTime < 0 &&
        ShouldSay(this, REMARK_TURBO_DENY) &&
        gGameData.Roster.Mode != kGameModeLesson &&
        !ReplayMode()) {
        addTurboDenyEvent(2);
    }
}

void cBXAudio::SayCheckpoint(cBoarder* rider)
{
    if (rider->FinishTime < 0 && !ReplayMode()) {
        tRaceRoster* roster = gGameData.getRoster();
        if (roster->Mode != kGameModeLesson && rider->Driver == kDriver_Player) {
            NumCheckpoints[rider->ViewIndex]++;
            if (rider == GetFocusRider(-1) && ShouldSay(this, REMARK_CHECKPOINT) &&
                roster->Mode >= kGameModePracticeRace &&
                roster->Mode < kGameModeLesson) {
                addCheckpointEvent(1, (1 << (NumCheckpoints[rider->ViewIndex] + 1)) | 1);
            }
        }
    }
}

void SayTenSecondsLeft(cBXAudio* audio, cBoarder* rider)
{
    if (rider->FinishTime < 0 &&
        ShouldSay(audio, REMARK_TEN_SECONDS) &&
        gGameData.Roster.Mode != kGameModeLesson &&
        !audio->ReplayMode()) {
        addTenSecondsLeftEvent();
    }
}

void cBXAudio::SayTimeUp()
{
    if (ShouldSay(this, REMARK_TIME_UP) &&
        gGameData.Roster.Mode != kGameModeLesson &&
        !ReplayMode()) {
        addTimeUpEvent();
    }
}

void PlaySpeedBoost(cBXAudio* audio, cBoarder* rider)
{
    if (!audio->ReplayMode() && rider->Driver == kDriver_Player) {
        audio->SFX_Begin(SOUND_BANK_MAIN, kRaceSound_SpeedBoost);
        audio->OPTS_VolControl(audio->GetCurrAppliedVolumePtr(keVolumeControl_SFX));
        audio->SFX_End();
        addSpeedBoostEvent(2);
    }
}

void PlayTrickBoost(cBXAudio* audio, cBoarder* rider)
{
    if (!audio->ReplayMode() && rider->Driver == kDriver_Player) {
        audio->SFX_Begin(SOUND_BANK_MAIN, kRaceSound_TrickBoost);
        audio->OPTS_VolControl(audio->GetCurrAppliedVolumePtr(keVolumeControl_SFX));
        audio->SFX_End();
        addTrickBoostEvent(1);
    }
}

void cBXAudio::SayShortcutStart(cBoarder* rider, int shortcut)
{
    if (!ReplayMode() &&
        rider->FinishTime < 0 &&
        rider->Driver == kDriver_Player &&
        gGameData.Roster.Mode != kGameModeLesson &&
        ShouldSay(this, REMARK_SHORTCUT_START)) {
        int shortcutBit = 0;
        switch (shortcut) {
        case 1:
            shortcutBit = 2;
            break;
        case 0:
        default:
            shortcutBit |= 1;
            break;
        }
        addShortcutStartEvent(shortcutBit);
    }
}

void cBXAudio::SayShortcutComplete(cBoarder* rider, int)
{
    if (!ReplayMode() &&
        rider->FinishTime < 0 &&
        rider->Driver == kDriver_Player &&
        gGameData.Roster.Mode != kGameModeLesson &&
        ShouldSay(this, REMARK_SHORTCUT_COMPLETE)) {
        addShortcutCompleteEvent();
    }
}

// The rider's character as the speaker of a sentence.
int GetRiderSpeakerBit(cBoarder* rider)
{
    switch (rider->Entry->Speaker) {
    case RIDER_EDDIE:
        return kSpeechCharacter_Eddie;
    case RIDER_KAORI:
        return kSpeechCharacter_Kaori;
    case RIDER_LUTHER:
        return kSpeechCharacter_Luther;
    case RIDER_MAC:
        return kSpeechCharacter_Mac;
    case RIDER_MOBY:
        return kSpeechCharacter_Moby;
    case RIDER_ZOE:
        return kSpeechCharacter_Zoe;
    case RIDER_JP:
        return kSpeechCharacter_JP;
    case RIDER_ELISE:
        return kSpeechCharacter_Elise;
    case RIDER_PSYMON:
        return kSpeechCharacter_Psymon;
    case RIDER_SEEIAH:
        return kSpeechCharacter_Seeiah;
    case RIDER_BRODI:
        return kSpeechCharacter_Brodi;
    case RIDER_MARISOL:
        return kSpeechCharacter_Marisol;
    default:
        return 0;
    }
}

// The rider's character as the one spoken to.
int GetRiderSubjectBit(cBoarder* rider)
{
    switch (rider->Entry->Speaker) {
    case RIDER_EDDIE:
        return kSpeechCharacter_Eddie;
    case RIDER_KAORI:
        return kSpeechCharacter_Kaori;
    case RIDER_LUTHER:
        return kSpeechCharacter_Luther;
    case RIDER_MAC:
        return kSpeechCharacter_Mac;
    case RIDER_MOBY:
        return kSpeechCharacter_Moby;
    case RIDER_ZOE:
        return kSpeechCharacter_Zoe;
    case RIDER_JP:
        return kSpeechCharacter_JP;
    case RIDER_ELISE:
        return kSpeechCharacter_Elise;
    case RIDER_PSYMON:
        return kSpeechCharacter_Psymon;
    case RIDER_SEEIAH:
        return kSpeechCharacter_Seeiah;
    case RIDER_BRODI:
        return kSpeechCharacter_Brodi;
    case RIDER_MARISOL:
        return kSpeechCharacter_Marisol;
    default:
        return 0;
    }
}

// Two riders near each other meet: one of them talks to the other.
void cBXAudio::PositionChangeSpeech(cBoarder* rider, cBoarder* opponent)
{
    if (cAppMan::TheAppMan->Game->AI->Tick - EventStartTick < 600) {
        return;
    }
    if (rider->FinishTime >= 0 || opponent->FinishTime >= 0) {
        return;
    }
    cBoarder* focus = GetFocusRider(-1);
    if ((rider->Driver == kDriver_Player || opponent->Driver == kDriver_Player || rider == focus ||
         opponent == focus) &&
        SPEECH_IsReady(SPEECH_CHARACTER)) {
        int view = CameraInRange(rider->Position, gRiderHearingRadius);
        if (view >= 0 && view == CameraInRange(opponent->Position, gRiderHearingRadius)) {
            int riderTalks = 0;
            int opponentTalks = 0;
            if (rider->Driver == kDriver_Player || rider == focus) {
                riderTalks = 1;
            } else if (gpAggressionManager->getRelation(rider->Entry->Rider,
                opponent->Entry->Rider) == RELATION_FRIEND ||
                (rider->Slots[opponent->AIIndex].Anger > 60.0f && rider->Slots[opponent->AIIndex].AttackPoints > 0)) {
                riderTalks = 1;
            }
            if (opponent->Driver == kDriver_Player || opponent == focus) {
                opponentTalks = 1;
            } else if (gpAggressionManager->getRelation(opponent->Entry->Rider,
                rider->Entry->Rider) == RELATION_FRIEND || opponent->Slots[rider->AIIndex].Anger > 60.0f) {
                opponentTalks = 1;
            }
            if (opponentTalks || riderTalks) {
                int riderFirst = 1;
                if (opponentTalks && riderTalks) {
                    riderFirst = BXrand() & 1;
                } else if (opponentTalks) {
                    riderFirst = 0;
                }
                t3Vector direction = opponent->PathHeading; // ONLINE: it is one already
                const auto along = [&](const t3Vector& v) {
                    return direction.x() * v.x() + direction.y() * v.y() + direction.z() * v.z();
                };
                float closingSpeed = along(rider->Velocity) - along(opponent->Velocity);
                // Only if they pass each other neither too slowly nor too fast: by 15 to 40 mph, in cm/s.
                if (closingSpeed > 15.0f * 44.704f && closingSpeed < 40.0f * 44.704f) {
                    if (riderFirst) {
                        int angry = IsAngryAt(this, rider, opponent);
                        int speaker = GetRiderSpeakerBit(rider);
                        int listener = GetRiderSubjectBit(opponent);
                        if (angry) {
                            addAngryPassingEvent(speaker, listener);
                        } else {
                            addPassingEvent(speaker, listener);
                        }
                        SPEECH_SetRequest(SPEECH_CHARACTER, &rider->Position, 0, rider->Entry->Speaker, 0.0f);
                    } else {
                        int angry = IsAngryAt(this, opponent, rider);
                        int speaker = GetRiderSpeakerBit(opponent);
                        int listener = GetRiderSubjectBit(rider);
                        if (angry) {
                            addAngryPassedEvent(speaker, listener);
                        } else {
                            addPassedEvent(speaker, listener);
                        }
                        SPEECH_SetRequest(SPEECH_CHARACTER, &opponent->Position, 0, opponent->Entry->Speaker, 0.0f);
                    }
                }
            }
        }
    }
}

// Descriptive name: stops the riders' speech if `speaker` is the one speaking. Returns whether the channel is free.
int PurgeSpeechIfPlaying(cBXAudio* audio, int speaker)
{
    int handle = audio->STREAM_GetCurrActiveSampleHandle(audio->SPEECH_GetStreamHandle(SPEECH_CHARACTER));
    if (handle < 0) {
        return 1;
    }
    cBankMonitorInstance* instance = audio->BANKMONITOR_GetHandle(handle, MONITOR_STREAM);
    if (instance && static_cast<int>(reinterpret_cast<intptr_t>(instance->mPtr)) == speaker) {
        audio->ClearAndPurge(SPEECH_CHARACTER);
        return 1;
    }
    return 0;
}

int IsAngryAt(cBXAudio* audio, cBoarder* rider, cBoarder* opponent)
{
    int relation = gpAggressionManager->getRelation(rider->Entry->Rider, opponent->Entry->Rider);
    int result = 0;
    switch (relation) {
    case RELATION_NEUTRAL:
    case RELATION_FRIEND:
        if ((rider->PissedOff && rider->PissedAIIndex == opponent->AIIndex) ||
            rider->Slots[opponent->AIIndex].Anger > 60.0f) {
            result = 1;
        }
        break;
    case RELATION_RIVAL:
        result = 1;
        break;
    }
    return result;
}

// Descriptive name: Lets one of two riders speak after one hits the other.
void PlayBumpSpeech(cBXAudio* audio, cBoarder* rider, cBoarder* opponent, int hard, int quiet, int talker)
{
    if (rider->FinishTime >= 0 || opponent->FinishTime >= 0) {
        return;
    }
    PurgeSpeechIfPlaying(audio, opponent->Entry->Speaker);
    if (!audio->SPEECH_IsReady(SPEECH_CHARACTER)) {
        return;
    }
    int opponentHeard = audio->CameraInRange(opponent->Position, gRiderHearingRadius) >= 0;
    int riderHeard = audio->CameraInRange(rider->Position, gRiderHearingRadius) >= 0;
    if (!opponentHeard && !riderHeard) {
        return;
    }
    if (quiet && opponentHeard) {
        audio->SayHurt(opponent);
        return;
    }
    int opponentTalks = 0;
    if (opponentHeard && riderHeard) {
        opponentTalks = BXrand() & 1;
    } else if (riderHeard) {
        opponentTalks = 0; // already 0, set again in the original too
    }
    if (talker >= 0) {
        opponentTalks = talker;
    }
    cBoarder* focus = audio->GetFocusRider(-1);
    if (rider->Driver != kDriver_Player && opponent->Driver != kDriver_Player && rider != focus && opponent != focus) {
        if (opponentTalks) {
            audio->SayHurt(opponent);
        } else {
            audio->SayHurt(rider);
        }
        return;
    }
    int speakerBit;
    int line = kSpeechBump_Any;
    t4vect* position;
    int speaker;
    if (!opponentTalks) {
        int angry = IsAngryAt(audio, rider, opponent);
        position = &rider->Position;
        speakerBit = GetRiderSpeakerBit(rider);
        speaker = rider->Entry->Speaker;
        if (!angry) {
            if (hard) {
                line |= kSpeechBump_Hard;
            } else {
                line |= kSpeechBump_Soft;
            }
        } else {
            if (hard) {
                line |= kSpeechBump_AngryHard;
            } else {
                line |= kSpeechBump_AngrySoft;
            }
        }
    }
    if (opponentTalks || line == 0) {
        int angry = IsAngryAt(audio, opponent, rider);
        position = &opponent->Position;
        speaker = SPEAKER_ANSWER;
        speakerBit = GetRiderSpeakerBit(opponent);
        if (angry) {
            line |= kSpeechBump_AngryVictim;
        } else {
            line |= kSpeechBump_Victim;
        }
    }
    addBumpEvent(speakerBit, line);
    audio->SPEECH_SetRequest(SPEECH_CHARACTER, position, 0, speaker, 0.0f);
}

// One rider talks to another.
void SayToRider(cBXAudio* audio, cBoarder* rider, cBoarder* opponent)
{
    if (rider->FinishTime < 0 && opponent->FinishTime < 0 && audio->SPEECH_IsReady(SPEECH_CHARACTER)) {
        cBoarder* focus = audio->GetFocusRider(-1);
        if (rider->Driver == kDriver_Player || opponent->Driver == kDriver_Player || rider == focus ||
            opponent == focus) {
            int view = audio->CameraInRange(rider->Position, gRiderHearingRadius);
            if (view >= 0 &&
                view == audio->CameraInRange(opponent->Position, gRiderHearingRadius)) {
                addRiderToRiderEvent(GetRiderSpeakerBit(rider), GetRiderSubjectBit(opponent));
                audio->SPEECH_SetRequest(SPEECH_CHARACTER, &rider->Position, 0, rider->Entry->Speaker, 0.0f);
            }
        }
    }
}

void cBXAudio::SayHurt(cBoarder* rider)
{
    if (rider->FinishTime < 0) {
        PurgeSpeechIfPlaying(this, rider->Entry->Speaker);
        PurgeSpeechIfPlaying(this, SPEAKER_ANSWER);
        if (SPEECH_IsReady(SPEECH_CHARACTER) &&
            CameraInRange(rider->Position, gRiderHearingRadius) >= 0) {
            int speaker = GetRiderSpeakerBit(rider);
            int line = 0x40;
            if (BXrand() & 1) {
                addHurtEvent(speaker, line);
            } else {
                addHurtEvent2(speaker, line);
            }
            SPEECH_SetRequest(SPEECH_CHARACTER, &rider->Position, 0, SPEAKER_HURT, 0.0f);
        }
    }
}

void cBXAudio::SayJumpRemark(cBoarder* rider, int isNaturalAir)
{
    if (rider->FinishTime < 0 && !(rider->AirPredictor.getTotalAirTime() < 3.0f) &&
        (rider->Driver == kDriver_Player || GetFocusRider(-1) == rider) && rider->FinishTime < 0 &&
        SPEECH_IsReady(SPEECH_CHARACTER)) {
        int speaker = GetRiderSpeakerBit(rider);
        if (CameraInRange(rider->Position, gRiderHearingRadius) >= 0) {
            switch (isNaturalAir) {
            case 0:
                addLongJumpEvent(speaker);
                break;
            case 1:
                addNaturalAirEvent(speaker);
                break;
            }
            SPEECH_SetRequest(SPEECH_CHARACTER, &rider->Position, 0, rider->Entry->Speaker, 0.0f);
        }
    }
}

// Descriptive name: the rider's remark for a good reaction, stronger from 0.65 up.
void SayGoodReaction(cBXAudio* audio, cBoarder* rider, float amount)
{
    if (rider->FinishTime < 0 && (rider->Driver == kDriver_Player || audio->GetFocusRider(-1) == rider) &&
        audio->SPEECH_IsReady(SPEECH_CHARACTER)) {
        int speaker = GetRiderSpeakerBit(rider);
        if (audio->CameraInRange(rider->Position, gRiderHearingRadius) >= 0) {
            if (amount >= 0.65f) {
                addGreatReactionEvent(speaker);
            } else {
                addGoodReactionEvent(speaker);
            }
            audio->SPEECH_SetRequest(SPEECH_CHARACTER, &rider->Position, 0, rider->Entry->Speaker, 0.0f);
        }
    }
}

void SayBumped(cBXAudio* audio, cBoarder* rider, int isSpun)
{
    if (rider->FinishTime < 0) {
        PurgeSpeechIfPlaying(audio, rider->Entry->Speaker);
        if (audio->SPEECH_IsReady(SPEECH_CHARACTER) &&
            audio->CameraInRange(rider->Position, gRiderHearingRadius) >= 0) {
            if (isSpun) {
                addBumpedEvent(GetRiderSpeakerBit(rider));
                audio->SPEECH_SetRequest(SPEECH_CHARACTER, &rider->Position, 0, SPEAKER_HURT, 0.0f);
            } else {
                audio->SayHurt(rider);
            }
        }
    }
}

// Descriptive name: the rider's remark for a bad reaction.
void SayBadReaction(cBXAudio* audio, cBoarder* rider)
{
    if (rider->FinishTime < 0 && (rider->Driver == kDriver_Player || audio->GetFocusRider(-1) == rider) &&
        audio->SPEECH_IsReady(SPEECH_CHARACTER)) {
        int speaker = GetRiderSpeakerBit(rider);
        if (audio->CameraInRange(rider->Position, gRiderHearingRadius) >= 0) {
            addBadReactionEvent(speaker);
            audio->SPEECH_SetRequest(SPEECH_CHARACTER, &rider->Position, 0, rider->Entry->Speaker, 0.0f);
        }
    }
}

// Queues the handle of a script's sentence.
void StoreScriptHandle(int handle)
{
    Push(gpBXAudio->ScriptHandles, handle);
    gpBXAudio->SPEECH_SetHold(SPEECH_CHARACTER, 0);
    gpBXAudio->ScriptHandleStored = 1;
}

void cBXAudio::InitScriptSpeech()
{
    if (!ScriptSpeechReady) {
        ScriptSpeechReady = 1;
        ScriptHandles = new cCircBuffer(20);
        ClearAndPurge(SPEECH_CHARACTER);
    }
}

// Stops the speech and frees its queue.
void cBXAudio::PurgeScriptSpeech()
{
    if (ScriptSpeechReady) {
        ClearAndPurge(SPEECH_CHARACTER);
        ScriptSpeechReady = 0;
        delete ScriptHandles;
        ScriptHandles = 0;
    }
}

// Queues a line for no rider; the lower numbers are sounds, which need no queue.
void cBXAudio::QueueScriptLine(int line)
{
    if (line < SCRIPT_LINES) {
        return;
    }
    SayScriptLine(this, 0, line, 1);
}

bool cBXAudio::IsScriptLineReady()
{
    if (!ScriptSpeechReady) {
        return 1;
    }
    int handle = SPEECH_GetStreamHandle(SPEECH_CHARACTER);
    if (!STREAM_Requests(handle)) {
        return 1;
    }
    return STREAM_IsBufferFilled(handle, 500); // ms
}

void cBXAudio::OnAnimStarted(int)
{
}

// Plays what a rider says or does: a sound of the character, the sound of the bindings or a line of speech, by the
// event's number. When there is a speech queue, the lines waiting in it are given the rider's position and started.
void cBXAudio::PlayScriptEvent(cBoarder* rider, int event)
{
    if (!ScriptEventsOn) {
        return;
    }
    if (event < SCRIPT_LINES) {
        if (event < SCRIPT_BOARD_SOUNDS) {
            SFX_Begin(SOUND_BANK_CHARACTER, event);
            OPTS_Viewport(GetClosestCamera(rider));
            OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_Character));
            OPTS_Radius(gRiderHearingRadius, -1.0f);
            OPTS_Position(&rider->Position);
            ScriptSoundHandle = SFX_End();
        } else if (event < SCRIPT_BOARD_SOUNDS_END) {
            int sound = event - SCRIPT_BOARD_SOUNDS;
            if (sound == kBoardSound_BindingsOn) {
                BindingsOn(rider);
            } else if (sound == kBoardSound_BindingsOff) {
                BindingsOff(rider);
            }
        }
    } else if (!ScriptSpeechReady) {
        SayScriptLine(this, rider, event, 0);
    } else if (ScriptHandles->Head != ScriptHandles->Tail) {
        int handle = Pop(ScriptHandles);
        while (handle != SCRIPT_LINE_END && !(handle < 0 && Empty(ScriptHandles))) { // ONLINE: nor past the last
            if (handle >= 0) {
                BANKMONITOR_GetHandle(handle, MONITOR_STREAM)->mPosition = &rider->Position;
                STREAM_ReleaseHold(SPEECH_GetStreamHandle(SPEECH_CHARACTER), handle);
            }
            handle = Pop(ScriptHandles);
        }
    }
}

// Stops the rider's sound and the speech.
void cBXAudio::StopAISpeech()
{
    BANKMONITOR_StopHandle(ScriptSoundHandle, 0.0f, MONITOR_BANK);
    ClearAndPurge(SPEECH_CHARACTER);
}

// Starts a line of speech at a rider, or at the first one when the line is queued without a rider.
void SayScriptLine(cBXAudio* audio, cBoarder* rider, int line, int queue)
{
    if (line < SCRIPT_LINES) {
        return;
    }
    addScriptLineEvent(line);
    t4vect* position = 0;
    if (rider) {
        position = &rider->Position;
    } else if (queue) {
        position = &cAppMan::TheAppMan->Game->getRider(0)->Position;
    }
    if (queue) {
        audio->SPEECH_SetHold(SPEECH_CHARACTER, -1);
        audio->ScriptHandleStored = 0;
        audio->SPEECH_SetRequest(SPEECH_CHARACTER, position, StoreScriptHandle, 0, 1500.0f);
        if (!audio->ScriptHandleStored) {
            Push(audio->ScriptHandles, SCRIPT_NO_HANDLE);
        }
        Push(audio->ScriptHandles, SCRIPT_LINE_END);
        audio->SPEECH_SetHold(SPEECH_CHARACTER, 0);
    } else {
        audio->SPEECH_SetRequest(SPEECH_CHARACTER, position, 0, 0, 1500.0f);
    }
}

int ShouldSay(cBXAudio* audio, int kind)
{
    int level = audio->SpeechAmount;
    if (audio->SpeechAmountLimit < level) {
        level = audio->SpeechAmountLimit;
    }
    return static_cast<int>(BXrand() & 0x3FF) < kLineChances[kind][level];
}

} // namespace ssx::online::tricky::sound
