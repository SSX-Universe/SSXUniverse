// Copied from SSX Tricky's decomp (sound/speechevents.cpp): changed only to run in SSX Online (// ONLINE:).
#include "speechevents.h"
#include "spch_internal.h"

namespace ssx::online::tricky::sound {
// The events of the speech library's banks, one function each. This looks like the output of EA's speech tool: the
// functions differ only in the event's key (the bank in the upper half, the event's number, counting up from function
// to function, in the lower) and in the number of parameters.

// Descriptive name: starts an event: its key, and every parameter 0. The functions below repeat it 85 times.
#define BEGIN_SPEECH_EVENT(key) \
    int event[20]; \
    memset(event, 0, sizeof(event)); \
    event[0] = key

int addTrickNameEvent(const int& spin, const int& rail, const int& flip, const int& offAxisFlip,
    const int& flipCount, int grabLine, int specialLine, const int& side)
{
    BEGIN_SPEECH_EVENT(0x100200F);
    event[1] = spin;
    event[2] = rail;
    event[3] = flip;
    event[4] = offAxisFlip;
    event[5] = flipCount;
    event[6] = grabLine;
    event[7] = specialLine;
    event[8] = side;
    return iSPCH_AddEvent(event);
}

int addLateGrabEvent(int line)
{
    BEGIN_SPEECH_EVENT(0x1002010);
    event[1] = line;
    return iSPCH_AddEvent(event);
}

int addSweetTakeoffEvent(const int& choice1, const int& choice2, const int& choice3)
{
    BEGIN_SPEECH_EVENT(0x1002012);
    event[1] = choice1;
    event[2] = choice2;
    event[3] = choice3;
    return iSPCH_AddEvent(event);
}

int addLandEvent(const int& choice1, const int& choice2, const int& choice3, const int& choice4)
{
    BEGIN_SPEECH_EVENT(0x1002013);
    event[1] = choice1;
    event[2] = choice2;
    event[3] = choice3;
    event[4] = choice4;
    return iSPCH_AddEvent(event);
}

int addRepeatedTrickEvent()
{
    BEGIN_SPEECH_EVENT(0x100201A);
    return iSPCH_AddEvent(event);
}

int addTrickRemarkEvent(const int& choice1, const int& choice2, const int& choice3, const int& choice4)
{
    BEGIN_SPEECH_EVENT(0x100201C);
    event[1] = choice1;
    event[2] = choice2;
    event[3] = choice3;
    event[4] = choice4;
    return iSPCH_AddEvent(event);
}

// ONLINE: from sound/speechevents_fe.cpp.
int AddSpeechEvent0(const int& sentence, const int& choice, const int& language)
{
    BEGIN_SPEECH_EVENT(0);
    event[1] = sentence;
    event[2] = choice;
    event[3] = language;
    return iSPCH_AddEvent(event);
}

int addGoEvent()
{
    BEGIN_SPEECH_EVENT(0x100201E);
    return iSPCH_AddEvent(event);
}

int addRoundEvent(const int& eventKind, const int& kind, const int& round)
{
    BEGIN_SPEECH_EVENT(0x100201F);
    event[1] = eventKind;
    event[2] = kind;
    event[3] = round;
    return iSPCH_AddEvent(event);
}

int addFirstRoundEvent(const int& eventKind, const int& track, const int& kind)
{
    BEGIN_SPEECH_EVENT(0x1002020);
    event[1] = eventKind;
    event[2] = track;
    event[3] = kind;
    return iSPCH_AddEvent(event);
}

int addPassEvent()
{
    BEGIN_SPEECH_EVENT(0x100202A);
    return iSPCH_AddEvent(event);
}

int addPositioningEvent(const int& choice)
{
    BEGIN_SPEECH_EVENT(0x100202B);
    event[1] = choice;
    return iSPCH_AddEvent(event);
}

int addPunchEvent()
{
    BEGIN_SPEECH_EVENT(0x100202C);
    return iSPCH_AddEvent(event);
}

int addRideApproachEvent(const int& choice)
{
    BEGIN_SPEECH_EVENT(0x100202D);
    event[1] = choice;
    return iSPCH_AddEvent(event);
}

int addWipeoutEvent(const int& rank)
{
    BEGIN_SPEECH_EVENT(0x100202E);
    event[1] = rank;
    return iSPCH_AddEvent(event);
}

int addSlowEvent()
{
    BEGIN_SPEECH_EVENT(0x100202F);
    return iSPCH_AddEvent(event);
}

int addBigJumpEvent(const int& choice)
{
    BEGIN_SPEECH_EVENT(0x1002030);
    event[1] = choice;
    return iSPCH_AddEvent(event);
}

int addComboEvent(const int& size)
{
    BEGIN_SPEECH_EVENT(0x1002031);
    event[1] = size;
    return iSPCH_AddEvent(event);
}

int addTurboDenyEvent(const int& choice)
{
    BEGIN_SPEECH_EVENT(0x1002033);
    event[1] = choice;
    return iSPCH_AddEvent(event);
}

int addCheckpointEvent(const int& choice1, const int& choice2)
{
    BEGIN_SPEECH_EVENT(0x1002034);
    event[1] = choice1;
    event[2] = choice2;
    return iSPCH_AddEvent(event);
}

int addCheckpointRecordEvent()
{
    BEGIN_SPEECH_EVENT(0x1002035);
    return iSPCH_AddEvent(event);
}

int addTenSecondsLeftEvent()
{
    BEGIN_SPEECH_EVENT(0x1002036);
    return iSPCH_AddEvent(event);
}

int addTimeUpEvent()
{
    BEGIN_SPEECH_EVENT(0x1002037);
    return iSPCH_AddEvent(event);
}

int addTurboUseEvent(const int& choice)
{
    BEGIN_SPEECH_EVENT(0x1002046);
    event[1] = choice;
    return iSPCH_AddEvent(event);
}

int addSpeedBoostEvent(const int& choice)
{
    BEGIN_SPEECH_EVENT(0x1002047);
    event[1] = choice;
    return iSPCH_AddEvent(event);
}

int addTrickBoostEvent(const int& choice)
{
    BEGIN_SPEECH_EVENT(0x1002048);
    event[1] = choice;
    return iSPCH_AddEvent(event);
}

int addRankingEvent(const int& player, const int& ranking, const int& rank)
{
    BEGIN_SPEECH_EVENT(0x1002049);
    event[1] = player;
    event[2] = ranking;
    event[3] = rank;
    return iSPCH_AddEvent(event);
}

int addEventIntroEvent(const int& eventKind, const int& track, const int& kind)
{
    BEGIN_SPEECH_EVENT(0x100204A);
    event[1] = eventKind;
    event[2] = track;
    event[3] = kind;
    return iSPCH_AddEvent(event);
}

int addCheckpointTimeAttackEvent(const int& choice)
{
    BEGIN_SPEECH_EVENT(0x100204B);
    event[1] = choice;
    return iSPCH_AddEvent(event);
}

int addUberStartEvent()
{
    BEGIN_SPEECH_EVENT(0x100204C);
    return iSPCH_AddEvent(event);
}

int addUberTrickEvent()
{
    BEGIN_SPEECH_EVENT(0x100204D);
    return iSPCH_AddEvent(event);
}

int addScoreLineEvent(const int& score)
{
    BEGIN_SPEECH_EVENT(0x100204E);
    event[1] = score;
    return iSPCH_AddEvent(event);
}

int addRiderAngryEvent()
{
    BEGIN_SPEECH_EVENT(0x100204F);
    return iSPCH_AddEvent(event);
}

int addKnockdownEvent(const int& relation)
{
    BEGIN_SPEECH_EVENT(0x1002050);
    event[1] = relation;
    return iSPCH_AddEvent(event);
}

int addShortcutStartEvent(const int& shortcut)
{
    BEGIN_SPEECH_EVENT(0x1002051);
    event[1] = shortcut;
    return iSPCH_AddEvent(event);
}

int addResetEvent()
{
    BEGIN_SPEECH_EVENT(0x1002052);
    return iSPCH_AddEvent(event);
}

int addShortcutCompleteEvent()
{
    BEGIN_SPEECH_EVENT(0x1002053);
    return iSPCH_AddEvent(event);
}

int addShowoffRemarkEvent(const int& choice)
{
    BEGIN_SPEECH_EVENT(0x1002054);
    event[1] = choice;
    return iSPCH_AddEvent(event);
}

int addLandTrickAttackEvent()
{
    BEGIN_SPEECH_EVENT(0x1002055);
    return iSPCH_AddEvent(event);
}

int addPathBigJumpEvent()
{
    BEGIN_SPEECH_EVENT(0x1002056);
    return iSPCH_AddEvent(event);
}

int addRiderToRiderEvent(const int& speaker, const int& listener)
{
    BEGIN_SPEECH_EVENT(0x300600F);
    event[1] = speaker;
    event[2] = listener;
    return iSPCH_AddEvent(event);
}

int addAngryPassingEvent(const int& speaker, const int& listener)
{
    BEGIN_SPEECH_EVENT(0x3006019);
    event[1] = speaker;
    event[2] = listener;
    return iSPCH_AddEvent(event);
}

int addPassingEvent(const int& speaker, const int& listener)
{
    BEGIN_SPEECH_EVENT(0x300601A);
    event[1] = speaker;
    event[2] = listener;
    return iSPCH_AddEvent(event);
}

int addAngryPassedEvent(const int& speaker, const int& listener)
{
    BEGIN_SPEECH_EVENT(0x300601B);
    event[1] = speaker;
    event[2] = listener;
    return iSPCH_AddEvent(event);
}

int addPassedEvent(const int& speaker, const int& listener)
{
    BEGIN_SPEECH_EVENT(0x300601C);
    event[1] = speaker;
    event[2] = listener;
    return iSPCH_AddEvent(event);
}

int func_0022F510(const int& choice1, const int& choice2)
{
    BEGIN_SPEECH_EVENT(0x3006020);
    event[1] = choice1;
    event[2] = choice2;
    return iSPCH_AddEvent(event);
}

int func_0022F570(const int& choice1, const int& choice2)
{
    BEGIN_SPEECH_EVENT(0x3006021);
    event[1] = choice1;
    event[2] = choice2;
    return iSPCH_AddEvent(event);
}

int addBumpedEvent(const int& speaker)
{
    BEGIN_SPEECH_EVENT(0x3006022);
    event[1] = speaker;
    return iSPCH_AddEvent(event);
}

int addHurtEvent(const int& speaker, const int& line)
{
    BEGIN_SPEECH_EVENT(0x3006023);
    event[1] = speaker;
    event[2] = line;
    return iSPCH_AddEvent(event);
}

int addHurtEvent2(const int& speaker, const int& line)
{
    BEGIN_SPEECH_EVENT(0x3006024);
    event[1] = speaker;
    event[2] = line;
    return iSPCH_AddEvent(event);
}

int addNaturalAirEvent(const int& speaker)
{
    BEGIN_SPEECH_EVENT(0x3006025);
    event[1] = speaker;
    return iSPCH_AddEvent(event);
}

int addLongJumpEvent(const int& speaker)
{
    BEGIN_SPEECH_EVENT(0x3006026);
    event[1] = speaker;
    return iSPCH_AddEvent(event);
}

int addGoodReactionEvent(const int& speaker)
{
    BEGIN_SPEECH_EVENT(0x3006027);
    event[1] = speaker;
    return iSPCH_AddEvent(event);
}

int addGreatReactionEvent(const int& speaker)
{
    BEGIN_SPEECH_EVENT(0x3006028);
    event[1] = speaker;
    return iSPCH_AddEvent(event);
}

int addBadReactionEvent(const int& speaker)
{
    BEGIN_SPEECH_EVENT(0x300602B);
    event[1] = speaker;
    return iSPCH_AddEvent(event);
}

int func_0022F870(const int& choice1, const int& choice2)
{
    BEGIN_SPEECH_EVENT(0x3006030);
    event[1] = choice1;
    event[2] = choice2;
    return iSPCH_AddEvent(event);
}

int func_0022F8D0(const int& choice1, const int& choice2)
{
    BEGIN_SPEECH_EVENT(0x3006031);
    event[1] = choice1;
    event[2] = choice2;
    return iSPCH_AddEvent(event);
}

int func_0022F930(const int& choice1, const int& choice2)
{
    BEGIN_SPEECH_EVENT(0x3006032);
    event[1] = choice1;
    event[2] = choice2;
    return iSPCH_AddEvent(event);
}

int func_0022F990(const int& choice)
{
    BEGIN_SPEECH_EVENT(0x3006033);
    event[1] = choice;
    return iSPCH_AddEvent(event);
}

int func_0022F9E0(const int& choice)
{
    BEGIN_SPEECH_EVENT(0x3006034);
    event[1] = choice;
    return iSPCH_AddEvent(event);
}

int addBumpEvent(const int& speaker, const int& line)
{
    BEGIN_SPEECH_EVENT(0x3006036);
    event[1] = speaker;
    event[2] = line;
    return iSPCH_AddEvent(event);
}

int func_0022FA90(const int& choice)
{
    BEGIN_SPEECH_EVENT(0x3006038);
    event[1] = choice;
    return iSPCH_AddEvent(event);
}

int func_0022FAE0(const int& choice)
{
    int event[20];
    for (int i = 0; i < 20; i++) {
        event[i] = 0;
    }
    event[0] = 0x8000;
    event[1] = choice;
    return iSPCH_AddEvent(event);
}

int func_0022FB38(const int& choice1, const int& choice2)
{
    int event[20];
    for (int i = 0; i < 20; i++) {
        event[i] = 0;
    }
    event[0] = 0x8001;
    event[1] = choice1;
    event[2] = choice2;
    return iSPCH_AddEvent(event);
}

int func_0022FB90(const int& choice1, const int& choice2)
{
    int event[20];
    for (int i = 0; i < 20; i++) {
        event[i] = 0;
    }
    event[0] = 0x8002;
    event[1] = choice1;
    event[2] = choice2;
    return iSPCH_AddEvent(event);
}

int func_0022FBE8(const int& choice1, const int& choice2, const int& choice3)
{
    int event[20];
    for (int i = 0; i < 20; i++) {
        event[i] = 0;
    }
    event[0] = 0x8003;
    event[1] = choice1;
    event[2] = choice2;
    event[3] = choice3;
    return iSPCH_AddEvent(event);
}

int func_0022FC50(const int& choice)
{
    int event[20];
    for (int i = 0; i < 20; i++) {
        event[i] = 0;
    }
    event[0] = 0x8004;
    event[1] = choice;
    return iSPCH_AddEvent(event);
}

int func_0022FCA8(const int& choice1, const int& choice2)
{
    int event[20];
    for (int i = 0; i < 20; i++) {
        event[i] = 0;
    }
    event[0] = 0x8005;
    event[1] = choice1;
    event[2] = choice2;
    return iSPCH_AddEvent(event);
}

int addScriptLineEvent(int line)
{
    BEGIN_SPEECH_EVENT(0x500A000);
    event[1] = line;
    return iSPCH_AddEvent(event);
}

int addChampionshipIntroEvent(const int& choice1, const int& choice2)
{
    BEGIN_SPEECH_EVENT(0x4008000);
    event[1] = choice1;
    event[2] = choice2;
    return iSPCH_AddEvent(event);
}

int addLocationEvent(int line, const int& language)
{
    BEGIN_SPEECH_EVENT(0x4008002);
    event[1] = line;
    event[2] = language;
    return iSPCH_AddEvent(event);
}

int addLocationMomentsEvent(int line, const int& language)
{
    BEGIN_SPEECH_EVENT(0x4008003);
    event[1] = line;
    event[2] = language;
    return iSPCH_AddEvent(event);
}

int addTransitionLocationEvent(int line, const int& language)
{
    BEGIN_SPEECH_EVENT(0x4008004);
    event[1] = line;
    event[2] = language;
    return iSPCH_AddEvent(event);
}

int addTransitionStagingAreaEvent(int line, const int& language)
{
    BEGIN_SPEECH_EVENT(0x4008005);
    event[1] = line;
    event[2] = language;
    return iSPCH_AddEvent(event);
}

int addRelationsEvent(const int& track, const int& others, const int& speaker, const int& language)
{
    BEGIN_SPEECH_EVENT(0x4008006);
    event[1] = track;
    event[2] = others;
    event[3] = speaker;
    event[4] = language;
    return iSPCH_AddEvent(event);
}

int addRaceResultEvent(const int& position, const int& beatenRecord, const int& language, const int& resultBits,
    const int& choice5)
{
    BEGIN_SPEECH_EVENT(0x4008007);
    event[1] = position;
    event[2] = beatenRecord;
    event[3] = language;
    event[4] = resultBits;
    event[5] = choice5;
    return iSPCH_AddEvent(event);
}

int addRepeatWinEvent(const int& choice1, const int& choice2, const int& choice3)
{
    BEGIN_SPEECH_EVENT(0x4008008);
    event[1] = choice1;
    event[2] = choice2;
    event[3] = choice3;
    return iSPCH_AddEvent(event);
}

int addRaceMedalEvent(const int& medal, const int& choice2, const int& language, const int& resultBits,
                      const int& choice5)
{
    BEGIN_SPEECH_EVENT(0x4008009);
    event[1] = medal;
    event[2] = choice2;
    event[3] = language;
    event[4] = resultBits;
    event[5] = choice5;
    return iSPCH_AddEvent(event);
}

int addTopAttackerEvent(const int& rider, const int& language)
{
    BEGIN_SPEECH_EVENT(0x400800A);
    event[1] = rider;
    event[2] = language;
    return iSPCH_AddEvent(event);
}

int addNewRecordEvent(const int& recordKind, const int& list, const int& language)
{
    BEGIN_SPEECH_EVENT(0x400800B);
    event[1] = recordKind;
    event[2] = list;
    event[3] = language;
    return iSPCH_AddEvent(event);
}

int addNextLevelEvent(const int& choice1, const int& next, const int& language, const int& kind)
{
    BEGIN_SPEECH_EVENT(0x400800C);
    event[1] = choice1;
    event[2] = next;
    event[3] = language;
    event[4] = kind;
    return iSPCH_AddEvent(event);
}

int addTrackUnlockedEvent(const int& track, const int& language)
{
    BEGIN_SPEECH_EVENT(0x400800D);
    event[1] = track;
    event[2] = language;
    return iSPCH_AddEvent(event);
}

int addChampionshipWinEvent(const int& choice1, const int& choice2)
{
    BEGIN_SPEECH_EVENT(0x400800E);
    event[1] = choice1;
    event[2] = choice2;
    return iSPCH_AddEvent(event);
}

int addLessonLineEvent(const int& line, const int& language, const int& choice3)
{
    BEGIN_SPEECH_EVENT(0x400800F);
    event[1] = line;
    event[2] = language;
    event[3] = choice3;
    return iSPCH_AddEvent(event);
}

int addPlayerRankEvent(const int& rank, const int& language)
{
    BEGIN_SPEECH_EVENT(0x4008010);
    event[1] = rank;
    event[2] = language;
    return iSPCH_AddEvent(event);
}

int addGameFinishEvent(const int& choice)
{
    BEGIN_SPEECH_EVENT(0x4008011);
    event[1] = choice;
    return iSPCH_AddEvent(event);
}

int addFinalShowdownEvent(const int& choice)
{
    BEGIN_SPEECH_EVENT(0x4008012);
    event[1] = choice;
    return iSPCH_AddEvent(event);
}

int addShowoffResultEvent(const int& medal, const int& choice2, const int& language, const int& resultBits,
    const int& choice5, const int& choice6)
{
    BEGIN_SPEECH_EVENT(0x4008013);
    event[1] = medal;
    event[2] = choice2;
    event[3] = language;
    event[4] = resultBits;
    event[5] = choice5;
    event[6] = choice6;
    return iSPCH_AddEvent(event);
}

int addRaceFollowupEvent(const int& choice1, const int& choice2)
{
    BEGIN_SPEECH_EVENT(0x4008014);
    event[1] = choice1;
    event[2] = choice2;
    return iSPCH_AddEvent(event);
}

int addSilenceEvent(const int& silence)
{
    BEGIN_SPEECH_EVENT(0x4008015);
    event[1] = silence;
    return iSPCH_AddEvent(event);
}

int addTransitionStartgateEvent(int line, const int& language)
{
    BEGIN_SPEECH_EVENT(0x4008016);
    event[1] = line;
    event[2] = language;
    return iSPCH_AddEvent(event);
}

int addOpponentMoodEvent(const int& mood, const int& language)
{
    BEGIN_SPEECH_EVENT(0x4008017);
    event[1] = mood;
    event[2] = language;
    return iSPCH_AddEvent(event);
}

int func_00230720(int choice)
{
    switch (choice) {
    case 0:
        return 1;
    case 1:
        return 2;
    case 2:
        return 4;
    case 3:
        return 0x20;
    default:
        return 0;
    }
}

int getChoiceBit(int choice)
{
    switch (choice) {
    case 0:
        return 1;
    case 1:
        return 2;
    case 2:
        return 4;
    case 3:
        return 8;
    default:
        return 0;
    }
}

} // namespace ssx::online::tricky::sound
