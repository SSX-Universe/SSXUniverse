// Copied from SSX Tricky's decomp (include/spch_internal.h): changed only to run in SSX Online (// ONLINE:).
#ifndef TRICKY_SOUND_SPCH_INTERNAL_H
#define TRICKY_SOUND_SPCH_INTERNAL_H

#include "spch.h"
#include "spchpriv.h"

namespace ssx::online::tricky::sound {
struct FollowList;
struct BankRef;

VoxEvent* iSPCH_FindEvent(EventKey* key);
void SPCH_AddEventV(int first, int count, ...);
void SPCH_ClearEventQueue(void);
void SPCH_PlayLastEvent(int index);
int iSPCH_AddEvent(int* data);
int iSPCH_ChooseSingleSentence(int index);
int iSPCH_BindData(VoxDat* bank, int channel);
int SPCH_AddEventDB(VoxDat* bank, unsigned int channel);
int SPCH_ResolveData(VoxDat* bank);
void iSPCH_InitBanks(void);
void iSPCH_DisposeBanks(void);
VOXBANKHDR* SPCH_GetBankPtr(int index);
int iSPCH_FindInsertPosition(void);
int iSPCH_FindBank(unsigned short id);
int iSPCH_FindSubBank(unsigned short id, unsigned short subId);
int iSPCH_TestSubBankBounds(int bankIndex, unsigned int row);
void iSPCHBank_AddToQueue(VOXBANKHDR* bank, int sample);
int iSPCHBank_GetSampleTimeInQueue(VOXBANKHDR* bank, int sample);
int SPCH_Choose(int channel);
int iSPCH_PlayChosen(int channel);
int iSPCH_OneChosen(int channel);
unsigned int SPCHEXT_gettick(void);
void iSPCH_ClearEvent(unsigned int index);
VoxEvent* iSPCH_SearchEventDat(VoxDat* dat, unsigned int id);
int iSPCH_FindEventDatInfo(EventKey* key, EventDat** out);
int iSPCH_FindEventChannel(EventKey* key, int* channel);
int iSPCH_GetDatID(EventKey* key, int* datId);
int iSPCH_GetFilterLength(EventKey* key);
void iSPCH_InitEventQueue(void);
int iSPCH_FindEventSlot(unsigned int level, int channel, int linked);
int iSPCH_CheckLastEventIndex(int index);
void iSPCH_InitFollowData(FollowList* list);
int iSPCH_EventInFollowGroup(unsigned short id, FollowList* list);
int SPCH_GetEventCount(int channel);
int iSPCH_Callback_EventRule(int key);
void SPCH_PlaySpeech(void);
int SPCH_ChooseSpeech(void);
void SPCH_SetFilter(int filter, int channel);
void SPCH_GetEventDatInfo(VoxDat* bank, int* unknown08, int* datId);
// The value, as a bit, of a parameter that a phrase has posted for the later ones. One at a time; descriptive names.
void iSPCH_PostParm(int parm, int mask);
int iSPCH_GetPostedParm(int parm);
void iSPCH_ClearPostedParm(void);
void iSPCH_InitEventDat(void);
void iSPCH_InitInGame(void);
void iSPCH_ClearExtVecs(void);   // descriptive name
void iSPCH_ClearCallbacks(void); // descriptive name
int iSPCH_Rand(int range, int tag);
int iSPCH_GetPhraseBank(PhraseKey* key, unsigned int* table, BankRef* out);
void iSPCH_ClearCycleBit(VOXBANKHDR* bank, int bit);
int iSPCH_TestBit(unsigned char* map, int bit);
int iSPCH_ConvertTime(int size);
int iSPCH_DecodeWeight(unsigned char weight);
int iSPCH_RepeatEvent(VoxEvent* rec, int channel);
int iSPCH_ShortRuleStatus(VoxSentence* sentence, int filter);
void iSPCH_ShufflePicks(unsigned char* order, int count); // descriptive name
int iSPCH_IterateChoice(VoxSentence* sentence, PhrasePickInfo* entries);
void iSPCH_InitSentencePickInfo(SentencePickInfo* pickInfo);
void iSPCH_InitSentenceChoice(void);
void iSPCH_SaveChosenSentence(SentencePickInfo* pickInfo, int channel, VoxEvent* event, VoxSentence* sentence, int index,
                              int* data);
int iSPCH_ParmFitsContext(unsigned int context, unsigned int value, int parm); // descriptive name
void SPCH_SetPreLoadTicks(int ticks);
unsigned int iSPCH_EACrandom(void);
// Descriptive names, of these three.
void iSPCH_SeedRandom(unsigned int seed);
int iSPCH_FindRecentRand(unsigned short value, int count, unsigned short tag);
void iSPCH_AddRecentRand(unsigned short value, unsigned short tag);
void iSPCH_InitRandom(unsigned int seed);
int iSPCH_GetRuleID(VoxEvent* rec, unsigned int index);
int iSPCH_TestRuleBits(unsigned char bits, unsigned char ignore, EventSpec* key);
void iSPCH_InitSampleRequest(SampleRequest* sample);
int iSPCH_GetSampleSizeData(VOXBANKHDR* bank, int index, SampleRequest* out);
void iSPCH_SetCycleBits(VOXBANKHDR* bank);
int iSPCH_ChooseEventSearch(FollowList* follow, int channel);
int iSPCH_ChooseEvent(int channel);
void iSPCH_ClearOldEvents(int index);
int iSPCH_SentenceUsesParm(VoxSentence* sentence, int id);
void iSPCH_RuleSet(EventKey* key, VoxEvent* rec, int sentenceIndex, int* args);
int iSPCH_GetRuleSettings(EventKey* key, VoxEvent* rec, int* args, unsigned char* missed);
int iSPCH_MatchSample(int bank, SampleRequest* sample, VoxPhrase* phrase, int* values);
int iSPCH_CheckTemplateSample(PhrasePickInfo* pick, VOXBANKHDR* bank, int sample);
int iSPCH_SampleExists(PhrasePickInfo* pick, VOXBANKHDR* bank, int sample);
int iSPCH_ChooseSamples(SentencePickInfo* pickInfo, PhrasePickInfo* pick, VoxPhrase* phrase, int* values);
int iSPCH_SentenceLength(VoxSentence* sentence, SentencePickInfo* pickInfo);
void iSPCH_OrderSentences(VoxEvent* rec, unsigned char* order);
int iSPCH_GetBankParm(int bank, int column); // descriptive name
int iSPCH_SentenceGetChoices(SentencePickInfo* pickInfo, VoxSentence* sentence, int* values, int settings, int missed, int mode);
void iSPCH_RandomizeSentencePicks(VoxSentence* sentence, SentencePickInfo* pickInfo);
int iSPCH_ChooseSentenceIteratively(VoxSentence* sentence, SentencePickInfo* pickInfo, int limit);
int iSPCH_PickPhraseSample(SentencePickInfo* pickInfo, VoxPhrase* phrase, PhrasePickInfo* pick);
int iSPCH_SentenceMakeChoice(SentencePickInfo* pickInfo, VoxSentence* sentence, int mode, int limit);
void iSPCH_ConstantRuleSet(EventKey* key, VoxEvent* rec, VoxSentence* sentence, int first);
int iSPCH_MakeSampleRequests(VoxSentence* sentence, EventKey* key, int first);
int iSPCH_ChooseSentence(int* data);
extern unsigned int gLastTick;
extern unsigned short gLastSubTick;

} // namespace ssx::online::tricky::sound

#endif /* TRICKY_SOUND_SPCH_INTERNAL_H */
