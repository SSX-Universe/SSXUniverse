// Copied from SSX (2000)'s decomp (include/spch_internal.h): changed only to run in SSX Online (// ONLINE:).
#pragma once

#include "spchpriv.h"

namespace ssx::online::ssx1::sound {
struct EventDat;
struct EventSpec;
struct PhraseKey;
struct PhrasePickInfo;
struct SampleRequest;
struct SentencePickInfo;
struct VoxEvent;
struct FollowList;
struct BankRef;
struct VoxDat;
struct VoxPhrase;
struct VoxSentence;

void SPCH_FreeBankTable(void);
void SPCH_ResetBankTable(void);
VOXBANKHDR** SPCH_InitBankMem(int count);
int SPCH_InitBankTable(int count);
unsigned short* iSPCH_FindEvent(int key);
void SPCH_ClearEventQueue(void);
int iSPCH_AddEvent(int* data);
int iSPCH_ChooseSingleSentence(int index);
int iSPCH_AddEventDat(VoxDat* dat, int channel);
int SPCH_AddEventDB(VoxDat* dat, unsigned int channel);
int SPCH_AddDefaultEventDB(VoxDat* dat);
int iSPCH_FindInsertPosition(void);
int iSPCH_FindBank(unsigned short id);
int iSPCH_TestSubBankBounds(int index, int value);
void iSPCHBank_AddToQueue(VOXBANKHDR* bank, int sample);
int iSPCHBank_GetSampleTimeInQueue(VOXBANKHDR* bank, int sample);
int SPCH_Choose(int);
int iSPCH_PlayChosen(int);
int iSPCH_OneChosen(int channel);
// ONLINE: over the sound library in ../../ea/sound
inline int spchGetTick(void) { return TIMER_gettick(); }
inline void* spchAlloc(const char* name, int size) { return REAL__MEM_alloc(name, size, 0); }
inline void spchFree(void* block) { REAL__MEM_free(block); }
void iSPCH_ClearEvent(unsigned int index);
unsigned short* iSPCH_SearchEventDat(VoxDat* dat, unsigned int id);
int iSPCH_FindEventDatInfo(int bank, EventDat** out);
void iSPCH_SplitEventKey(int key, int* bank, int* event);
int iSPCH_MakeEventKey(int bank, int event);
int iSPCH_GetEventDatValue(int key, int* out);
int iSPCH_GetFilterLength(int key);
void iSPCH_InitEventQueue(void);
int iSPCH_FindEventSlot(unsigned int level, int channel, int linked);
int iSPCH_CheckLastEventIndex(int index);
void iSPCH_InitFollowData(FollowList* list);
int iSPCH_EventInFollowGroup(unsigned short id, FollowList* list);
int SPCH_GetEventCount(int index);
int iSPCH_Callback_EventRule(int a);
void SPCH_PlaySpeech(void);
int SPCH_ChooseSpeech(void);
void iSPCH_InitEventDat(void);
void iSPCH_InitInGame(void);
void SPCH_InitRuleCallbacks(int (*a)(int, int, int), void (*b)(int, int, int));
void SPCH_InitReparmCallback(int (*callback)(int, int*));
void SPCH_InitEventRuleCallback(int (*callback)(int));
int iSPCH_Rand(int range, int tag);
int iSPCH_GetPhraseBank(PhraseKey* key, unsigned int* data, BankRef* out);
void iSPCH_ClearCycleBit(VOXBANKHDR* bank, int bit);
int iSPCH_TestBit(unsigned char* map, int bit);
int iSPCH_ConvertTime(int size);
int iSPCH_DecodeWeight(unsigned char a);
int iSPCH_RepeatEvent(VoxEvent* rec, int channel);
int iSPCH_ShortRuleStatus(VoxSentence* sentence, int filter);
int iSPCH_IterateChoice(VoxSentence* r, PhrasePickInfo* entries);
void iSPCH_InitSentencePickInfo(SentencePickInfo* q);
void iSPCH_InitSentenceChoice(void);
void iSPCH_SaveChosenSentence(SentencePickInfo* q, int channel, VoxEvent* event, VoxSentence* sentence, int index, int* data);
void SPCH_SetPreLoadTicks(int value);
unsigned int iSPCH_EACrandom(void);
void iSPCH_SeedRandom(unsigned int seed);
int iSPCH_FindRecentRand(unsigned short v, int n, unsigned short t);
void iSPCH_AddRecentRand(unsigned short value, unsigned short tag);
void iSPCH_InitRandom(unsigned int seed);
int iSPCH_GetRuleID(VoxEvent* event, unsigned int index);
int iSPCH_TestRuleBits(unsigned char value, unsigned char ignore, EventSpec* key);
void iSPCH_InitSampleRequest(SampleRequest* obj);
int iSPCH_GetSampleSizeData(VOXBANKHDR* bank, int index, SampleRequest* out);
void iSPCH_SetCycleBits(VOXBANKHDR* bank);
int iSPCH_ChooseEventSearch(FollowList* follow, int channel);
int iSPCH_ChooseEvent(int channel);
void iSPCH_ClearOldEvents(int index);
int iSPCH_SentenceUsesParm(VoxSentence* sentence, int id);
void iSPCH_RuleSet(VoxEvent* rec, int which, int* args);
int iSPCH_GetRuleSettings(VoxEvent* rec, int* args, unsigned char* missed);
int iSPCH_MatchSample(int bank, SampleRequest* sample, VoxPhrase* phrase, int* values);
int iSPCH_CheckTemplateSample(PhrasePickInfo* pick, VOXBANKHDR* bank, int sample);
int iSPCH_SampleExists(PhrasePickInfo* pick, VOXBANKHDR* bank, int sample);
int iSPCH_ChooseSamples(SentencePickInfo* q, PhrasePickInfo* pick, VoxPhrase* phrase, int* values);
int iSPCH_SentenceLength(VoxSentence* sentence, SentencePickInfo* q);
void iSPCH_OrderSentences(VoxEvent* rec, unsigned char* order);
int iSPCH_SentenceGetChoices(SentencePickInfo* q, VoxSentence* sentence, int* values, int settings, int missed, int mode);
void iSPCH_RandomizeSentencePicks(VoxSentence* sentence, SentencePickInfo* q);
int iSPCH_ChooseSentenceIteratively(VoxSentence* sentence, SentencePickInfo* q, int limit);
int iSPCH_SentenceMakeChoice(SentencePickInfo* q, VoxSentence* sentence, int mode, int limit);
void iSPCH_ConstantRuleSet(VoxEvent* rec, VoxSentence* sentence, int first);
int iSPCH_MakeSampleRequests(VoxSentence* sentence, int key, int first);
int iSPCH_ChooseSentence(int* data);

int iSPCH_GetBankNumber(VoxDat* dat);

} // namespace ssx::online::ssx1::sound
