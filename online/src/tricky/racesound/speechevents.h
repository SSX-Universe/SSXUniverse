// Copied from SSX Tricky's decomp (sound/speechevents.h): changed only to run in SSX Online (// ONLINE:).
#ifndef TRICKY_SOUND_SOUND_SPEECHEVENTS_H
#define TRICKY_SOUND_SOUND_SPEECHEVENTS_H

#include "soundworld.h"

namespace ssx::online::tricky::sound {
// Descriptive names: the bits an event's parameter picks its lines with. The rider who speaks or is spoken of.
enum tSpeechRider {
    kSpeechRider_Mac = 0x1,
    kSpeechRider_Elise = 0x2,
    kSpeechRider_Zoe = 0x4,
    kSpeechRider_Seeiah = 0x8,
    kSpeechRider_Eddie = 0x10,
    kSpeechRider_JP = 0x20,
    kSpeechRider_Luther = 0x40,
    kSpeechRider_Brodi = 0x80,
    kSpeechRider_Kaori = 0x100,
    kSpeechRider_Marisol = 0x200,
    kSpeechRider_Psymon = 0x400,
    kSpeechRider_Moby = 0x800,
    kSpeechRider_None = 0x2000,
};

// The rider in the riders' own lines, as the one who speaks or the one spoken to. Not the same bits as the narrator's.
enum tSpeechCharacter {
    kSpeechCharacter_Mac = 0x1,
    kSpeechCharacter_Moby = 0x2,
    kSpeechCharacter_Elise = 0x4,
    kSpeechCharacter_Zoe = 0x8,
    kSpeechCharacter_Kaori = 0x10,
    kSpeechCharacter_Luther = 0x20,
    kSpeechCharacter_Eddie = 0x40,
    kSpeechCharacter_Brodi = 0x80,
    kSpeechCharacter_Psymon = 0x100,
    kSpeechCharacter_Marisol = 0x200,
    kSpeechCharacter_JP = 0x400,
    kSpeechCharacter_Seeiah = 0x800,
};

// The place a rider moves to, and some of the places they come from.
enum tSpeechRanking {
    kSpeechRanking_First = 0x1,
    kSpeechRanking_Second = 0x2,
    kSpeechRanking_Third = 0x4,
    kSpeechRanking_Fourth = 0x8,
    kSpeechRanking_FirstToSecond = 0x20,
    kSpeechRanking_FirstToLast = 0x80,
    kSpeechRanking_LastToFirst = 0x100,
    kSpeechRanking_Fifth = 0x2000,
    kSpeechRanking_Last = 0x4010, // two bits that always go together
    kSpeechRanking_TopThree = 0x400000,
};

// The course.
enum tSpeechTrack {
    kSpeechTrack_MerquryCity = 0x1,
    kSpeechTrack_Snowdream = 0x2,
    kSpeechTrack_Mesablanca = 0x4,
    kSpeechTrack_ElysiumAlps = 0x8,
    kSpeechTrack_Garibaldi = 0x10,
    kSpeechTrack_TokyoMegaplex = 0x20,
    kSpeechTrack_AlohaIceJam = 0x40,
    kSpeechTrack_Pipedream = 0x80,
    kSpeechTrack_Alaska = 0x100,
    kSpeechTrack_Untracked = 0x200,
};

// The language of the line.
enum tSpeechLanguage {
    kSpeechLanguage_English = 0x1,
    kSpeechLanguage_German = 0x2,
    kSpeechLanguage_Japanese = 0x4,
    kSpeechLanguage_French = 0x8,
};

// The medal that was won.
enum tSpeechMedal {
    kSpeechMedal_None = 0x1,
    kSpeechMedal_Bronze = 0x2,
    kSpeechMedal_Silver = 0x4,
    kSpeechMedal_Gold = 0x8,
};

// How the others feel about the player: many means two or more of them, divided that both are many.
enum tSpeechMood {
    kSpeechMood_ManyCalm = 0x1,
    kSpeechMood_NoneAngry = 0x2,
    kSpeechMood_ManyAngry = 0x4,
    kSpeechMood_NoneCalm = 0x8,
    kSpeechMood_Divided = 0x10,
};

// Where the player finished.
enum tSpeechPlace {
    kSpeechPlace_First = 0x1,
    kSpeechPlace_Second = 0x2,
    kSpeechPlace_Third = 0x4,
    kSpeechPlace_Fourth = 0x8,
    kSpeechPlace_Fifth = 0x10,
    kSpeechPlace_Last = 0x20,
};

// What an event is: the bit for any event goes with the others.
enum tSpeechEvent {
    kSpeechEvent_Any = 0x1,
    kSpeechEvent_Single = 0x2,
    kSpeechEvent_Circuit = 0x4,
};

// Whether an event is a race or a showoff.
enum tSpeechEventType {
    kSpeechEventType_Race = 0x1,
    kSpeechEventType_Showoff = 0x2,
};

// The round an event is in: the bit for any round goes with the others.
enum tSpeechRound {
    kSpeechRound_Any = 0x1,
    kSpeechRound_First = 0x2, // a quarter-final, or a single event
    kSpeechRound_SemiFinal = 0x4,
    kSpeechRound_Final = 0x8,
    kSpeechRound_FinalAlohaIceJam = 0x10,
    kSpeechRound_Showoff = 0x20,
    kSpeechRound_ShowoffPipedream = 0x40,
    kSpeechRound_CircuitRace = 0x200, // with the round
    kSpeechRound_CircuitShowoff = 0x400,
};

// What brought points, a multiplier or time.
enum tSpeechScore {
    kSpeechScore_AirTime = 0x1,
    kSpeechScore_CheckpointTime = 0x4,
    kSpeechScore_Times2 = 0x8,
    kSpeechScore_Times3 = 0x10,
    kSpeechScore_Times5 = 0x20,
    kSpeechScore_Knockdown = 0x40,
};

// How a rider gets on with the one they run into.
enum tSpeechRelation {
    kSpeechRelation_Neutral = 0x1,
    kSpeechRelation_Rival = 0x2,
    kSpeechRelation_Friend = 0x4,
};

// How a rider did in a race (GetResultBits). Each has the bit 0x100 or 0x200 too; what those two pick isn't known.
enum tSpeechResult {
    kSpeechResult_NoKnockdowns = 0x101,
    kSpeechResult_Knockdowns = 0x202, // two or more
    kSpeechResult_Quick = 0x10C,
    kSpeechResult_Slow = 0x230,
    kSpeechResult_ManyResets = 0x240,
    kSpeechResult_ManyWipeouts = 0x280,
    kSpeechResult_Nothing = 0x300, // none of the others
    kSpeechResult_Showoff = 0x3C0, // the bits that count in a showoff
};

// The course an event's introduction names; not tSpeechTrack's bits.
enum tSpeechIntroTrack {
    kSpeechIntroTrack_Snowdream = 0x1,
    kSpeechIntroTrack_ElysiumAlps = 0x2,
    kSpeechIntroTrack_Mesablanca = 0x4,
    kSpeechIntroTrack_MerquryCity = 0x8,
    kSpeechIntroTrack_TokyoMegaplex = 0x10,
    kSpeechIntroTrack_AlohaIceJam = 0x20,
    kSpeechIntroTrack_Pipedream = 0x40,
    kSpeechIntroTrack_Untracked = 0x80,
    kSpeechIntroTrack_Garibaldi = 0x400,
    kSpeechIntroTrack_Alaska = 0x800,
};

// What a player who got through a round of a circuit goes on to.
enum tSpeechNext {
    kSpeechNext_Any = 0x1,
    kSpeechNext_SemiFinal = 0x2,
    kSpeechNext_NextEvent = 0x4, // after the final, or a medal in a showoff
    kSpeechNext_Final = 0x8,
};

// What a new record is: the bit for any record goes with the others.
enum tSpeechRecord {
    kSpeechRecord_Any = 0x1,
    kSpeechRecord_Circuit = 0x2,
    kSpeechRecord_Race = 0x8,
    kSpeechRecord_Showoff = 0x10,
};

// The list a new record is in: the bit for any list goes with the others.
enum tSpeechRecordList {
    kSpeechRecordList_Any = 0x1,
    kSpeechRecordList_TopFive = 0x2, // of a race
    kSpeechRecordList_TopTen = 0x4, // of a showoff
};

// Who speaks after one rider hits another, and how: the one who hit, or the victim.
enum tSpeechBump {
    kSpeechBump_AngryHard = 0x1,
    kSpeechBump_Hard = 0x2,
    kSpeechBump_AngryVictim = 0x4,
    kSpeechBump_Victim = 0x8,
    kSpeechBump_Soft = 0x10,
    kSpeechBump_AngrySoft = 0x20,
    kSpeechBump_Any = 0x40,
};

// The parts of a trick's name, as bits. Each is named after the part in ai/trickname.h that sets it.
enum tSpeechSpin {
    kSpeechSpin_None = 0x1,
    kSpeechSpin_180 = 0x2,
    kSpeechSpin_360 = 0x4,
    kSpeechSpin_540 = 0x8,
    kSpeechSpin_720 = 0x10,
    kSpeechSpin_900 = 0x20,
    kSpeechSpin_1080 = 0x40,
    kSpeechSpin_1260 = 0x80,
    kSpeechSpin_1440 = 0x100,
    kSpeechSpin_1620 = 0x200,
    kSpeechSpin_1800 = 0x400,
};
enum tSpeechRail {
    kSpeechRail_Rail = 0x1, // any rail but a plain 50/50, or a takeoff from one
    kSpeechRail_None = 0x2,
    kSpeechRail_5050 = 0x4,
};
enum tSpeechSide {
    kSpeechSide_FS = 0x1,
    kSpeechSide_BS = 0x2,
    kSpeechSide_Rail = 0x4,
};
enum tSpeechFlip {
    kSpeechFlip_Front = 0x1,
    kSpeechFlip_Back = 0x2,
};
enum tSpeechOffAxisFlip {
    kSpeechFlip_Rodeo = 0x1,
    kSpeechFlip_Misty = 0x2,
};
enum tSpeechFlips {
    kSpeechFlips_None = 0x1,
    kSpeechFlips_Single = 0x2,
    kSpeechFlips_Double = 0x4,
    kSpeechFlips_Triple = 0x8,
};

// The lines of the grabs and special tricks, by their number in the sentence file Grab. The file has no names, so each
// is named after the trick that SayTrick speaks it for; it doesn't use the numbers left out.
enum tSpeechTrick {
    kSpeechGrab_Nosegrab = 1,
    kSpeechGrab_Tailgrab = 2,
    kSpeechGrab_Mute = 3,
    kSpeechGrab_Indy = 4,
    kSpeechGrab_Method = 5,
    kSpeechGrab_Stalefish = 6,
    kSpeechGrab_FlyingSquirrel = 7,
    kSpeechGrab_Stiffy = 8,
    kSpeechGrab_Seatbelt = 9,
    kSpeechGrab_Japan = 10,
    kSpeechGrab_Rocket = 11,
    kSpeechGrab_Slob = 12,
    kSpeechGrab_SwissCheese = 14,
    kSpeechGrab_CanadianBacon = 15,
    kSpeechGrab_Crail = 16,
    kSpeechGrab_Iguana = 17,
    kSpeechGrab_Lein = 18,
    kSpeechGrab_Melancholy = 19,
    kSpeechGrab_Stalemaskey = 20,
    kSpeechGrab_ChickenSalad = 21,
    kSpeechGrab_Nuclear = 22,
    kSpeechGrab_RoastBeef = 23,
    kSpeechGrab_Spaghetti = 24,
    kSpeechGrab_Experimental = 25,
    kSpeechGrab_Combo = 30,
    kSpeechGrab_HolyCrail = 35,
    kSpeechSpecial_Banzai = 36,
    kSpeechSpecial_Torpedo = 37,
    kSpeechSpecial_NosePicker = 38,
    kSpeechSpecial_Montezuma = 39,
    kSpeechSpecial_Horrifying = 40,
    kSpeechSpecial_Roadkill = 41,
    kSpeechSpecial_CrippledSquirrel = 42,
    kSpeechGrab_Cross = 44,
    kSpeechSpecial_Heimlich = 46,
    kSpeechSpecial_Backwash = 47,
    kSpeechSpecial_Gargle = 48,
    kSpeechSpecial_Chunks = 49,
    kSpeechSpecial_Twister = 52,
    kSpeechSpecial_Ligament = 53,
    kSpeechSpecial_Cartilage = 54,
    kSpeechSpecial_DoubleJointed = 55,
    kSpeechSpecial_Spider = 56,
    kSpeechSpecial_Famous = 58,
    kSpeechSpecial_Shiny = 59,
    kSpeechSpecial_Gross = 60,
    kSpeechSpecial_Sick = 61,
    kSpeechSpecial_Deathwish = 62,
    kSpeechSpecial_ShellCracker = 63,
    kSpeechSpecial_LifeInsurance = 64,
    kSpeechSpecial_AmbulanceTrip = 65,
    kSpeechSpecial_Hospitalized = 66,
    kSpeechSpecial_MultipleFracture = 67,
    kSpeechSpecial_Breakdancer = 68,
    kSpeechSpecial_ScratchArtist = 69,
    kSpeechSpecial_DJ = 70,
    kSpeechSpecial_TrippedOut = 71,
    kSpeechSpecial_FullOn = 72,
    kSpeechSpecial_Mindless = 73,
    kSpeechSpecial_IronLung = 74,
    kSpeechSpecial_GrabBag = 75,
    kSpeechSpecial_LunchBox = 76,
    kSpeechSpecial_BrownBag = 77,
    kSpeechSpecial_PlainBrownWrapper = 78,
    kSpeechSpecial_Homesick = 79,
    kSpeechSpecial_Crippler = 103,
    kSpeechGrab_Skunk = 104,
    kSpeechSpecial_EggFlip = 105,
    kSpeechSpecial_McTwist = 106,
    kSpeechSpecial_HaakonFlip = 107,
    kSpeechSpecial_Wetcat = 108,
    kSpeechGrab_CanadianBackBacon = 111,
    kSpeechGrab_RubberChickenSalad = 112,
    kSpeechGrab_CrossTheRoad = 113,
    kSpeechGrab_UnethicalExperimental = 114,
    kSpeechGrab_SkinnedFlyingSquirrel = 115,
    kSpeechGrab_IguanaKabob = 116,
    kSpeechGrab_SinfulIndy = 117,
    kSpeechGrab_MadeInJapan = 118,
    kSpeechGrab_MeanLein = 119,
    kSpeechGrab_GleefulMelancholy = 120,
    kSpeechGrab_MethodMadness = 121,
    kSpeechGrab_Mutation = 122,
    kSpeechGrab_Nosebleed = 123,
    kSpeechGrab_NuclearReactor = 124,
    kSpeechGrab_RoastBeefJerky = 125,
    kSpeechGrab_RocketBooster = 126,
    kSpeechGrab_BuckledSeatbelt = 127,
    kSpeechGrab_FunkySkunk = 128,
    kSpeechGrab_TotalSlob = 129,
    kSpeechGrab_MeatballedSpaghetti = 130,
    kSpeechGrab_IffyStiffy = 131,
    kSpeechGrab_FiletOStalefish = 132,
    kSpeechGrab_FreshStalemaskey = 133,
    kSpeechGrab_RipeSwissCheese = 134,
    kSpeechGrab_TailWag = 135,
    kSpeechGrab_CanCan = 136,
    kSpeechGrab_HeelClicker = 137,
    kSpeechGrab_CliffHanger = 138,
    kSpeechGrab_SuperMan = 139,
    kSpeechGrab_SadSack = 140,
    kSpeechGrab_HandInHand = 141,
    kSpeechGrab_PaddleWheel = 142,
    kSpeechGrab_Scooter = 143,
    kSpeechGrab_GutBuster = 144,
    kSpeechGrab_Magician = 145,
    kSpeechGrab_ProperPropeller = 146,
    kSpeechGrab_BodyBoard = 147,
    kSpeechGrab_NacNac = 148,
    kSpeechGrab_Indian = 149,
    kSpeechGrab_BarHop = 150,
    kSpeechGrab_Nothing = 151,
    kSpeechGrab_Blender = 152,
    kSpeechGrab_Judo = 153,
    kSpeechGrab_Footloose = 154,
    kSpeechGrab_Benihana = 155,
    kSpeechGrab_TheRake = 156,
    kSpeechGrab_FrogHop = 157,
    kSpeechGrab_Torpedo = 158,
    kSpeechGrab_NearMiss = 159,
    kSpeechGrab_Cordova = 160,
    kSpeechGrab_HartAttack = 161,
    kSpeechGrab_Mulisha = 162,
    kSpeechGrab_LazyBoy = 163,
    kSpeechGrab_Madonna = 164,
    kSpeechGrab_Airwalk = 165,
    kSpeechGrab_IronCross = 166,
    kSpeechGrab_Dervish = 167,
    kSpeechGrab_TripleH = 168,
    kSpeechGrab_FloorBoard = 169,
    kSpeechGrab_CoffinRoll = 170,
    kSpeechGrab_StuntMan = 171,
    kSpeechGrab_Worm = 172,
    kSpeechGrab_PirouetteGrind = 173,
    kSpeechGrab_BroncoBuster = 174,
    kSpeechGrab_WalkingTheDog = 175,
    kSpeechGrab_SuperManBarspin = 176,
    kSpeechGrab_PommelMe = 177,
    kSpeechGrab_HeadSpin2Poseur = 178,
    kSpeechGrab_LaLaLaLockStep = 179,
    kSpeechGrab_Guillotine = 180,
    kSpeechGrab_SoulGrind = 181,
    kSpeechGrab_Hang10Backflip = 182,
    kSpeechGrab_AerialSpock540 = 183,
};

// The generated sentence functions: each fills in an event from its parameters, bit masks of the choices for a word,
// and returns what the speech library makes of it. An event's lines are from the sentence files that
// Events.evt gives for it, both in the disc's data/audio/speech.big: "Named after its lines" is a descriptive name that
// a file's name proves, "Lines" one from the caller, with the file to compare. The rest are named from the caller only,
// and their files have only numbers. An event without a name has no caller, in retail either, and no file with a name.
// Descriptive name: sends the speech event 0, which has the announcer's lines in the menus (sound/speechevents_fe).
int AddSpeechEvent0(const int& sentence, const int& choice, const int& language);
// Descriptive name: queues the name of a trick, by its parts. Lines: Spins, Flip, RodeoMisty, Grab.
int addTrickNameEvent(const int& spin, const int& rail, const int& flip, const int& offAxisFlip,
    const int& flipCount, int grabLine, int specialLine, const int& side);
// Descriptive name: queues the late grab of a trick. Lines: Grab.
int addLateGrabEvent(int line);
// Named after its lines: Sweet and Takeoff. No caller found.
int addSweetTakeoffEvent(const int& choice1, const int& choice2, const int& choice3);
// Named after its lines: Land. No caller found.
int addLandEvent(const int& choice1, const int& choice2, const int& choice3, const int& choice4);
// Descriptive name: the line for a trick done before. Lines: TrickRepeat.
int addRepeatedTrickEvent();
// Descriptive name: the remark before a trick's name. Lines: Land.
int addTrickRemarkEvent(const int& choice1, const int& choice2, const int& choice3, const int& choice4);
// Named after its lines: Go. No caller found.
int addGoEvent();
// Descriptive name: queues the round an event is in. Lines: SFinal, Ffinal, showoff.
int addRoundEvent(const int& eventKind, const int& kind, const int& round);
// Descriptive name: introduces the first round of a circuit's event. Lines: VenueIntro.
int addFirstRoundEvent(const int& eventKind, const int& track, const int& kind);
// Named after its lines: Pass. No caller found.
int addPassEvent();
// Named after its lines: Positioning. No caller found.
int addPositioningEvent(const int& choice);
// Descriptive name: queues the line for a rider who is hit by another. Lines: RideClose, which doesn't say punch.
int addPunchEvent();
// Named after its lines: RideAproach. No caller found.
int addRideApproachEvent(const int& choice);
// Descriptive name: queues the line for a wipeout. Lines: Wipeout, MS_Wipeout.
int addWipeoutEvent(const int& rank);
// Named after its lines: Slow. No caller found.
int addSlowEvent();
// Descriptive name: queues the line for a big jump. Lines: Big_Air, MS_Big_Air.
int addBigJumpEvent(const int& choice);
// Descriptive name: the line for a combo, by its size. Lines: Combo_Trick.
int addComboEvent(const int& size);
// Descriptive name: queues the line for a boost that is refused. Lines: Turbo.
int addTurboDenyEvent(const int& choice);
// Descriptive name: queues the line for a checkpoint. Lines: CheckPoint_WC.
int addCheckpointEvent(const int& choice1, const int& choice2);
// Named after its lines: CheckPoint_Record. No caller found.
int addCheckpointRecordEvent();
// Descriptive name: queues the line for the last ten seconds. Lines: Time_Running_Out.
int addTenSecondsLeftEvent();
// Descriptive name: queues the line for the end of the time. Lines: Time_Run_Out.
int addTimeUpEvent();
// Descriptive name: queues the line for a boost. Lines: Turbo, MS_Powerbar_Deplete.
int addTurboUseEvent(const int& choice);
// Descriptive name: queues the line for a speed boost. Lines: Boost_Icon.
int addSpeedBoostEvent(const int& choice);
// Descriptive name: queues the line for a trick boost. Lines: Boost_Icon.
int addTrickBoostEvent(const int& choice);
// Descriptive name: queues a change of the ranking. Lines: PlayerID, Position.
int addRankingEvent(const int& player, const int& ranking, const int& rank);
// Descriptive name: queues the introduction of an event. Lines: VenueIntro.
int addEventIntroEvent(const int& eventKind, const int& track, const int& kind);
// Named after its lines: Checkpoint_TimeAttack. No caller found.
int addCheckpointTimeAttackEvent(const int& choice);
// Descriptive name: queues the line for a full boost bar. Lines: Uber.
int addUberStartEvent();
// Descriptive name: queues the line for an uber trick that is landed. Lines: Tricky.
int addUberTrickEvent();
// Descriptive name: the line for a multiplier, a time or other points. Lines: Bonus, TrickBonus.
int addScoreLineEvent(const int& score);
// Descriptive name: queues the line for a rider who gets angry. Lines: Agression.
int addRiderAngryEvent();
// Descriptive name: queues the line for the player's knockdown, by how the two riders get on. Named after its lines:
// Knockdown, MS_Knockdown.
int addKnockdownEvent(const int& relation);
// Descriptive name: queues the line for the start of a shortcut, path event 19 (choice 1) or 20 (choice 2). Named after
// its lines: StartShortcut, MS_StartShortcut.
int addShortcutStartEvent(const int& shortcut);
// Descriptive name: queues the line for a rider who is put back on the path. Named after its lines: MS_Shortcut_Reset.
int addResetEvent();
// Descriptive name: queues the line for a shortcut that is done, path event 21. Named after its lines:
// MS_Shortcut-Complete.
int addShortcutCompleteEvent();
// Descriptive name: a remark in a show-off, after a trick or a wipeout. Lines: MS_ShowOff.
int addShowoffRemarkEvent(const int& choice);
// Named after its lines: Land_TrickAttack. No caller found.
int addLandTrickAttackEvent();
// Descriptive name: queues the line for a big jump of the path, path event 22. Named after its lines: Big_Jump.
int addPathBigJumpEvent();
// Descriptive name: queues what a rider says to another.
int addRiderToRiderEvent(const int& speaker, const int& listener);
// Descriptive name: queues what a rider says who passes one they are angry at.
int addAngryPassingEvent(const int& speaker, const int& listener);
// Descriptive name: queues what a rider says who passes another.
int addPassingEvent(const int& speaker, const int& listener);
// Descriptive name: queues what a rider says who is passed by one they are angry at.
int addAngryPassedEvent(const int& speaker, const int& listener);
// Descriptive name: queues what a rider says who is passed by another.
int addPassedEvent(const int& speaker, const int& listener);
// Two more events of the riders' own lines. No caller found.
int func_0022F510(const int& choice1, const int& choice2);
int func_0022F570(const int& choice1, const int& choice2);
// Descriptive name: a rider's words when bumped into a spin.
int addBumpedEvent(const int& speaker);
// Descriptive name: a rider's words when hurt.
int addHurtEvent(const int& speaker, const int& line);
// Descriptive name: the other words of a rider who is hurt.
int addHurtEvent2(const int& speaker, const int& line);
// Descriptive name: queues a rider's remark on a long flight they didn't jump for.
int addNaturalAirEvent(const int& speaker);
// Descriptive name: queues a rider's remark on their long jump.
int addLongJumpEvent(const int& speaker);
// Descriptive name: queues a rider's good reaction.
int addGoodReactionEvent(const int& speaker);
// Descriptive name: queues a rider's good reaction, of 0.65 and more.
int addGreatReactionEvent(const int& speaker);
// Descriptive name: queues a rider's bad reaction.
int addBadReactionEvent(const int& speaker);
// Five more events of the riders' own lines. No caller found.
int func_0022F870(const int& choice1, const int& choice2);
int func_0022F8D0(const int& choice1, const int& choice2);
int func_0022F930(const int& choice1, const int& choice2);
int func_0022F990(const int& choice);
int func_0022F9E0(const int& choice);
// Descriptive name: queues what a rider says at a bump.
int addBumpEvent(const int& speaker, const int& line);
// Another event of the riders' own lines. No caller found.
int func_0022FA90(const int& choice);
// Six events whose keys have no bank number. No caller found.
int func_0022FAE0(const int& choice);
int func_0022FB38(const int& choice1, const int& choice2);
int func_0022FB90(const int& choice1, const int& choice2);
int func_0022FBE8(const int& choice1, const int& choice2, const int& choice3);
int func_0022FC50(const int& choice);
int func_0022FCA8(const int& choice1, const int& choice2);
// Descriptive name: queues a line that a script asks for.
int addScriptLineEvent(int line);
// Named after its lines: Championship_Intro_01. No caller found.
int addChampionshipIntroEvent(const int& choice1, const int& choice2);
// Descriptive name: queues a line of the narrator, of the numbers from 1000. Named after its lines: Location_01.
int addLocationEvent(int line, const int& language);
// Descriptive name: queues a line of the narrator, of the numbers from 3000. Named after its lines:
// Location_Moments_01.
int addLocationMomentsEvent(int line, const int& language);
// Descriptive name: queues a line of the narrator, of the numbers from 2000. Named after its lines:
// Transition_Location_01.
int addTransitionLocationEvent(int line, const int& language);
// Descriptive name: queues a line of the narrator, of the numbers from 4000. Named after its lines:
// Transition_Staging_Area_01.
int addTransitionStagingAreaEvent(int line, const int& language);
// Descriptive name: queues whom a rider likes or dislikes. Lines: Staging_Area_01.
int addRelationsEvent(const int& track, const int& others, const int& speaker, const int& language);
// Descriptive name: queues the place in a race. Lines: End_Race_Placement_01.
int addRaceResultEvent(const int& position, const int& beatenRecord, const int& language, const int& resultBits,
    const int& choice5);
// Named after its lines: End_Race_Repeat_Win_01. No caller found.
int addRepeatWinEvent(const int& choice1, const int& choice2, const int& choice3);
// Descriptive name: queues the medal of a race. Lines: End_Race_WC_01.
int addRaceMedalEvent(const int& medal, const int& choice2, const int& language, const int& resultBits,
                      const int& choice5);
// Descriptive name: queues the rider who attacked the player most in the race. Lines: Tolerance_level_01.
int addTopAttackerEvent(const int& rider, const int& language);
// Descriptive name: queues a new record. Lines: Track_Record_01.
int addNewRecordEvent(const int& recordKind, const int& list, const int& language);
// Descriptive name: queues a line for the results of a circuit's race or showoff. Named after its lines:
// Proceed_Next_Level_01.
int addNextLevelEvent(const int& choice1, const int& next, const int& language, const int& kind);
// Descriptive name: queues a track that is now open. Lines: Unlock_Venue_01.
int addTrackUnlockedEvent(const int& track, const int& language);
// Named after its lines: Championship_Win_01. No caller found.
int addChampionshipWinEvent(const int& choice1, const int& choice2);
// Descriptive name: queues a line of a lesson. Lines: Tutorial_Mode_01.
int addLessonLineEvent(const int& line, const int& language, const int& choice3);
// Descriptive name: queues the line for the player's rank. Named after its lines: Player_Ranking_01.
int addPlayerRankEvent(const int& rank, const int& language);
// Named after its lines: Game_Finish_01. No caller found.
int addGameFinishEvent(const int& choice);
// Named after its lines: Final_Showdown_01. No caller found.
int addFinalShowdownEvent(const int& choice);
// Descriptive name: queues the result of a showoff. Lines: End_Race_SO_01.
int addShowoffResultEvent(const int& medal, const int& choice2, const int& language, const int& resultBits,
    const int& choice5, const int& choice6);
// Named after its lines: End_Race_Followup_01. No caller found.
int addRaceFollowupEvent(const int& choice1, const int& choice2);
// Descriptive name: queues a pause of the narrator, also for the numbers from 5000. Named after its lines: Silence_01.
int addSilenceEvent(const int& silence);
// Descriptive name: queues a line of the narrator, of the numbers from 6000. Named after its lines:
// Transition_Startgate_01.
int addTransitionStartgateEvent(int line, const int& language);
// Descriptive name: queues how the opponents feel about the player. Lines: Pre_Race_Overlay_01.
int addOpponentMoodEvent(const int& mood, const int& language);

// Gives 1, 2, 4 and 0x20 for 0 to 3, 0 for others. No caller found, so what the bits are for is unknown.
int func_00230720(int choice);
// Descriptive name: the bit of a choice from 0 to 3, 0 for others. No caller found.
int getChoiceBit(int choice);

} // namespace ssx::online::tricky::sound

#endif /* TRICKY_SOUND_SOUND_SPEECHEVENTS_H */
