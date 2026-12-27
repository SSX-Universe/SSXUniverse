// Copied from SSX (2000)'s decomp (sound/bxspeech.h): changed only to run in SSX Online (// ONLINE:).
// The events sound/bxspeech and the file after it (sound/speechintros) send to the speech library.
#pragma once

#include "spch.h"
#include "spch_internal.h"

namespace ssx::online::ssx1::sound {
// The speech library's events. The top three bits of a number are the event file's (the sections of
// data/config/speech.inf have one each), and the file says which banks an event's sentences are made of: the names are
// those of the banks. The values an event takes are mostly bits: a sample fits when the bit of its own number is set.
enum eSpeechEvent {
    // The narrator of the menus and the announcer of the races ([FE] and [AMATEUR]).
    kSpeechEvent_FrontEndLine = 0x0,
    kSpeechEvent_TrickName = 0xF,
    kSpeechEvent_LateGrab = 0x10,
    kSpeechEvent_SweetTakeoff = 0x12,
    kSpeechEvent_Land = 0x13,
    kSpeechEvent_RepeatedTrick = 0x1A,
    kSpeechEvent_UnknownTrick = 0x1B,
    kSpeechEvent_LandingRemark = 0x1C,
    kSpeechEvent_Go = 0x1E,
    kSpeechEvent_Round = 0x1F,
    kSpeechEvent_VenueIntro = 0x20,
    kSpeechEvent_Holeshot = 0x21,
    kSpeechEvent_Pass = 0x2A,
    kSpeechEvent_Positioning = 0x2B,
    kSpeechEvent_RideClose = 0x2C,
    kSpeechEvent_RideApproach = 0x2D,
    kSpeechEvent_Wipeout = 0x2E,
    kSpeechEvent_Slow = 0x2F,
    kSpeechEvent_BigAir = 0x30,
    kSpeechEvent_ComboTrick = 0x31,
    kSpeechEvent_BigComboTrick = 0x32,
    kSpeechEvent_TurboDeny = 0x33,
    kSpeechEvent_Checkpoint = 0x34,
    kSpeechEvent_CheckpointRecord = 0x35,
    kSpeechEvent_TimeRunningOut = 0x36,
    kSpeechEvent_TimeRunOut = 0x37,
    kSpeechEvent_RecordTime = 0x38,
    kSpeechEvent_RecordScore = 0x39,
    kSpeechEvent_Replay = 0x3A,
    kSpeechEvent_RaceStatus = 0x3B,
    kSpeechEvent_Advance = 0x3D,
    kSpeechEvent_Lose = 0x3E,
    kSpeechEvent_NextVenue = 0x3F,
    kSpeechEvent_Unlock = 0x40,
    kSpeechEvent_Experience = 0x41,
    kSpeechEvent_MedalReward = 0x43,
    kSpeechEvent_Position = 0x44,
    kSpeechEvent_TurboUse = 0x46,
    kSpeechEvent_SpeedBoost = 0x47,
    kSpeechEvent_TrickBoost = 0x48,
    // The courses' own announcers (their files in data/speech/pa).
    kSpeechEvent_PAIntro = 0x400C,
    kSpeechEvent_PARaceStart = 0x400D,
    kSpeechEvent_PAVenueIntro = 0x400E,
    kSpeechEvent_PASignOff = 0x4018,
    kSpeechEvent_PACheckpointStatus = 0x4019,
    // The riders ([CHARSPCH]).
    kSpeechEvent_Passing = 0x6000,
    kSpeechEvent_PassedBy = 0x6001,
    kSpeechEvent_Bump = 0x6002,
    kSpeechEvent_HugeAir = 0x6003,
    kSpeechEvent_SuccessfulTrick = 0x6004,
    kSpeechEvent_ObjectCollision = 0x6005,
    kSpeechEvent_PostWipeout = 0x6006,
    kSpeechEvent_SpinGrunt = 0x6008,
    kSpeechEvent_WarmUp = 0x6009,
    // The circuit's, which isn't on the disc ([CIRCUIT]).
    kSpeechEvent_Circuit0 = 0x8000,
    kSpeechEvent_Circuit1 = 0x8001,
    kSpeechEvent_Circuit2 = 0x8002,
    kSpeechEvent_Circuit3 = 0x8003,
    kSpeechEvent_Circuit4 = 0x8004,
    kSpeechEvent_Circuit5 = 0x8005,
};

// The values of the announcer's events (descriptive names, from the samples that the banks have for each).
enum eSpeechVenue { // banks venueintro and nextvenue
    kSpeechVenue_Snowdream = 1 << 0,
    kSpeechVenue_ElysiumAlps = 1 << 1,
    kSpeechVenue_Mesablanca = 1 << 2,
    kSpeechVenue_MerquryCity = 1 << 3,
    kSpeechVenue_TokyoMegaplex = 1 << 4,
    kSpeechVenue_AlohaIceJam = 1 << 5,
    kSpeechVenue_Pipedream = 1 << 6,
    kSpeechVenue_Untracked = 1 << 7,
};
enum eSpeechEventKind { kSpeechKind_Any = 1 << 0, kSpeechKind_Single = 1 << 1, kSpeechKind_Circuit = 1 << 2 };
enum eSpeechMode { kSpeechMode_Race = 1 << 0, kSpeechMode_Showoff = 1 << 1 };
enum eSpeechRound { // banks qfinal, sfinal, ffinal, showoff and lose
    kSpeechRound_Any = 1 << 0,
    kSpeechRound_QuarterFinal = 1 << 1,
    kSpeechRound_SemiFinal = 1 << 2,
    kSpeechRound_Final = 1 << 3,
    kSpeechRound_AlohaFinal = 1 << 4, // in place of Final
    kSpeechRound_Showoff = 1 << 5,
    kSpeechRound_PipedreamShowoff = 1 << 6, // in place of Showoff
    kSpeechRound_CircuitRace = 1 << 9,
    kSpeechRound_CircuitShowoff = 1 << 10,
};
enum eSpeechAdvance { // bank advance
    kSpeechAdvance_QuarterFinal = 1 << 2,
    kSpeechAdvance_SemiFinal = 1 << 3,
    kSpeechAdvance_TokyoFinal = 1 << 4,
    kSpeechAdvance_Showoff = 1 << 5,
    kSpeechAdvance_TokyoShowoff = 1 << 6,
    kSpeechAdvance_Heat = 1 << 7, // a quarter or a semi-final
    kSpeechAdvance_Course = 1 << 8, // a course's last round, not Tokyo's
    kSpeechAdvance_Any = 1 << 10,
};
enum eSpeechPlace { // banks position, metalreward and advance
    kSpeechPlace_First = 1 << 0,
    kSpeechPlace_Second = 1 << 1,
    kSpeechPlace_Third = 1 << 2,
    kSpeechPlace_Fourth = 1 << 3,
    kSpeechPlace_Last = 1 << 4,
    kSpeechPlace_FirstToSecond = 1 << 5,
    kSpeechPlace_FirstToLast = 1 << 7,
    kSpeechPlace_LastToFirst = 1 << 8,
    kSpeechPlace_Fifth = 1 << 13,
    kSpeechPlace_Sixth = 1 << 14,
    kSpeechPlace_Medal = 1 << 22,
};
enum eSpeechUnlock { // bank unlock
    kSpeechUnlock_Board = 1 << 1,
    kSpeechUnlock_Outfit = 1 << 2,
    kSpeechUnlock_Venue = 1 << 3,
    kSpeechUnlock_Rider = 1 << 4,
};
enum eSpeechTurbo { kSpeechTurbo_Use = 1 << 0, kSpeechTurbo_Deny = 1 << 1 }; // bank turbo
enum eSpeechBoost { kSpeechBoost_Trick = 1 << 0, kSpeechBoost_Speed = 1 << 1 }; // bank boost_icon

// The riders' voices (tRosterEntry::Speaker, from gRiderRecords), and the bit of each in the riders' events.
enum eSpeaker {
    kSpeaker_None = 0,
    kSpeaker_Moby = 1,
    kSpeaker_Kaori = 2,
    kSpeaker_JP = 3,
    kSpeaker_Zoe = 4,
    kSpeaker_Hiro = 5,
    kSpeaker_Elise = 6,
    kSpeaker_Mac = 7,
    kSpeaker_Jurgen = 8,
};
enum eSpeakerBit {
    kSpeakerBit_Mac = 1 << 0,
    kSpeakerBit_Moby = 1 << 1,
    kSpeakerBit_Elise = 1 << 2,
    kSpeakerBit_Zoe = 1 << 3,
    kSpeakerBit_Hiro = 1 << 4,
    kSpeakerBit_Kaori = 1 << 5,
    kSpeakerBit_Jurgen = 1 << 6,
    kSpeakerBit_JP = 1 << 7,
    kSpeakerBit_None = 1 << 8,
};

// The part of bank grab that names a grab: a grab and its tweaked form share one. (The special tricks' follow no
// order that can be named: they are in bxspeech.cpp's TRICK_SPEECH_SPECIAL.)
enum eSpeechGrab {
    kSpeechGrab_Nosegrab = 0x1,
    kSpeechGrab_Tailgrab = 0x2,
    kSpeechGrab_Mute = 0x3,
    kSpeechGrab_Indy = 0x4,
    kSpeechGrab_Method = 0x5,
    kSpeechGrab_Stalefish = 0x6,
    kSpeechGrab_FlyingSquirrel = 0x7,
    kSpeechGrab_Stiffy = 0x8,
    kSpeechGrab_Seatbelt = 0x9,
    kSpeechGrab_Japan = 0xA,
    kSpeechGrab_Rocket = 0xB,
    kSpeechGrab_Slob = 0xC,
    kSpeechGrab_SwissCheese = 0xE,
    kSpeechGrab_CanadianBacon = 0xF,
    kSpeechGrab_Crail = 0x10,
    kSpeechGrab_Iguana = 0x11,
    kSpeechGrab_Lein = 0x12,
    kSpeechGrab_Melancholy = 0x13,
    kSpeechGrab_Stalemaskey = 0x14,
    kSpeechGrab_ChickenSalad = 0x15,
    kSpeechGrab_Nuclear = 0x16,
    kSpeechGrab_RoastBeef = 0x17,
    kSpeechGrab_Spaghetti = 0x18,
    kSpeechGrab_Experimental = 0x19,
    kSpeechGrab_Combo = 0x1E,
    kSpeechGrab_Cross = 0x2C,
    kSpeechGrab_Skunk = 0x68,
};

// An event for the speech library: its number, then up to eleven values. (The real name isn't known.)
struct tSpeechEvent {
    tSpeechEvent()
    {
        for (int i = 11; i >= 0; i--) {
            Data[i] = 0;
        }
    }

    /* 0x00 */ int Data[12];
};

inline int iSPCH_AddEvent(tSpeechEvent* event) { return iSPCH_AddEvent(event->Data); } // ONLINE: a cast in the game // the speech library takes an event (unnamed)

class cBXAudio;
void sayDifficultyLine(cBXAudio* unused, int line); // the first argument isn't read
void sayModeLine(cBXAudio* unused, int line);

} // namespace ssx::online::ssx1::sound
