// Copied from SSX 3 (the decomp's src/sound/ssxSpeech.cpp).
#include "sound/ssxaudio.h"
#include "lib/spch/spch.h"

namespace ssx::online::ssx3::game {

int cSSXAudio::IsPASpeechOn()
{
    if (GetCurrSetVolume(keVolumeControl_PA) == 0.0f) {
        return 0;
    }
    if (SoundWorld->Location < 0) { // ONLINE: another game's course has its own game's announcer
        return 0;
    }
    return 1;
}

int cSSXAudio::IsArcadeSpeechOn()
{
    if (GetCurrSetVolume(keVolumeControl_ArcadeSpeech) == 0.0f) {
        return 0;
    }
    return 1;
}

int cSSXAudio::GetSpeechLanguageMask()
{
    return 0x1; // ONLINE: English, the speech the install has (ENGLISH.BIG)
}

int cSSXAudio::GetLocationBit(int location, int unknown)
{
    switch (location) {
    case 0:
        return 0x1;
    case 1:
        return 0x2;
    case 2:
        return 0x4;
    case 3:
        return 0x8;
    case 4:
        return 0x10;
    case 5:
        return 0x40;
    case 6:
        return 0x80;
    case 7:
        return 0x100;
    case 8:
        return 0x200;
    case 9:
        return 0x400;
    case 10:
        return 0x800;
    case 11:
        return 0x1000;
    case 12:
        return 0x2000;
    case 13:
        return 0x4000;
    case 14:
        return 0x8000;
    case 15:
        return 0x10000;
    case 16:
        return 0x20000;
    }
    if (unknown != -1) {
        if (location == 0x11) {
            if (unknown == 0xe) {
                return 0x1;
            }
            if (unknown == 0xf) {
                return 0x40;
            }
            if (unknown == 0x10) {
                return 0x200;
            }
        } else if (location == 0x12) {
            if (unknown == 0xe) {
                return 0x2;
            }
            if (unknown == 0x11) {
                return 0x1000;
            }
        } else if (location == 0x13) {
            if (unknown == 0xe) {
                return 0x4;
            }
            if (unknown == 0x10) {
                return 0x400;
            }
            if (unknown == 0x11) {
                return 0x2000;
            }
        } else if (location == 0x14) {
            if (unknown == 0xe) {
                return 0x8;
            }
            if (unknown == 0xf) {
                return 0x80;
            }
        } else if (location == 0x15) {
            if (unknown == 0xe) {
                return 0x10;
            }
            if (unknown == 0xf) {
                return 0x100;
            }
            if (unknown == 0x10) {
                return 0x800;
            }
            if (unknown == 0x11) {
                return 0x4000;
            }
        }
    }
    return 0;
}

int cSSXAudio::GetRiderSubjectBit(cSoundRider* rider)
{
    int identity = rider->getIdentity();
    return GetSubjectBit(identity, rider->getCheatIdentity());
}

int cSSXAudio::GetSubjectBit(int identity, int flag)
{
    if (flag == 0) {
        switch (identity) {
        case 6:
            return 0x1;
        case 3:
            return 0x2;
        case 0:
            return 0x4;
        case 8:
            return 0x8;
        case 1:
            return 0x10;
        case 4:
            return 0x20;
        case 9:
            return 0x40;
        case 7:
            return 0x80;
        case 5:
            return 0x100;
        case 2:
            return 0x200;
        }
    }
    return 0x1000;
}

// The speech event bit for the rider's finishing place: in a multiplayer race, 1 to 0x10 for the first five
// (0x200 beyond, and 1 or 2 outside a race event).
int cSSXAudio::GetRiderPlaceBit(cSoundRider* rider)
{
    int bit;
    int place;

    // ONLINE: everybody's race is one of several players (the game's multiplayer path).
    if (SoundWorld->Race) {
        place = rider->RaceRanking;
        if (place == 0) {
            bit = 0x1;
        } else if (place == 1) {
            bit = 0x2;
        } else if (place == 2) {
            bit = 0x4;
        } else if (place == 3) {
            bit = 0x8;
        } else {
            bit = place == 4 ? 0x10 : 0x200;
        }
    } else {
        place = rider->RaceRanking;
        bit = place == 0 ? 0x1 : 0x2;
    }
    return bit;
}

bool cSSXAudio::FinishPASpeech(cSoundRider* rider, bool flag, int viewPort)
{
    if (!IsPASpeechOn()) {
        return true;
    }
    if (flag && !GetSpeechSys()->SPEECH_IsReady(0)) {
        return false;
    }
    bool given = true;
    if (!rider) {
        if (!SoundWorld->Race) {
            return true;
        }
        rider = GetFocusRider(viewPort);
        given = false;
    }
    if (rider->getIdentity() >= 10) { // ONLINE: guests as the cheat characters, as the PA has no name for them
        return true;
    }
    if (GetSpeechSys()->SPEECH_AddEntry(0, 0x20C4, 0, 0xB, 0.0f, 0, false)) {
        int speaker = GetSpeechLanguageMask();
        int identity = GetRiderSubjectBit(rider);
        int place;
        if (given) {
            place = GetRiderPlaceBit(rider);
        } else {
            switch (rider->RaceRanking) {
            case 0:
                place = 0x1;
                break;
            case 1:
                place = 0x2;
                break;
            case 2:
                place = 0x4;
                break;
            case 3:
                place = 0x8;
                break;
            case 4:
                place = 0x10;
                break;
            case 5:
                place = 0x200;
                break;
            default:
                place = 0;
                break;
            }
        }
        gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x20C4), 3, speaker, identity, place);
    }
    return true;
}

void cSSXAudio::PlayPAFinishLine(cSoundRider* rider)
{
    if (IsPASpeechOn() && rider->getIdentity() < 10) {
        if (GetSpeechSys()->SPEECH_AddEntry(0, 0x20C5, 0, 0xB, 0.0f, 0, false)) {
            int speaker = GetSpeechLanguageMask();
            int identity = GetRiderSubjectBit(rider);
            int place = GetRiderPlaceBit(rider);
            gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x20C5), 3, speaker, identity, place);
        }
    }
}

void cSSXAudio::PlayPAVenueIntro()
{
    if (IsPASpeechOn()) {
        if (GetSpeechSys()->SPEECH_AddEntry(0, 0x20BB, 0, 0xB, 0.0f, 0, false)) {
            int speaker = GetSpeechLanguageMask();
            int location = SoundWorld->Location;
            int place = GetLocationBit(location, -1);
            gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x20BB), 2, speaker, place);
        }
    }
}

void cSSXAudio::PlayBoostSpeech(cSoundRider* rider, int value)
{
    if (IsArcadeSpeechOn()) {
        if (rider) {
            bool finished = rider->PostFinishSec >= 0.0f;
            if (!finished && rider == GetFocusRider(-1)) {
                if (GetSpeechSys()->SPEECH_AddEntry(0, 0x20A7, 0, 12, 0.0f, 0, false)) {
                    gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x20A7), 1, value);
                }
            }
        }
    }
}

void cSSXAudio::PlayFinishSpeech(cSoundRider* rider, int value)
{
    if (IsArcadeSpeechOn()) {
        if (rider) {
            if (value != 2) {
                bool finished = rider->PostFinishSec >= 0.0f;
                if (finished) {
                    return;
                }
            }
            if (rider == GetFocusRider(-1)) {
                if (GetSpeechSys()->SPEECH_AddEntry(0, 0x20A8, 0, 12, 0.0f, 0, false)) {
                    gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x20A8), 1, value);
                }
            }
        }
    }
}

void cSSXAudio::PlayCheckpointSpeech(cSoundRider* rider, int value)
{
    if (IsArcadeSpeechOn()) {
        if (rider) {
            bool finished = rider->PostFinishSec >= 0.0f;
            if (!finished) {
                if (value == 1 || rider == GetFocusRider(-1)) {
                    if (value != 0) {
                        if (GetSpeechSys()->SPEECH_AddEntry(0, 0x20A9, 0, 12, 0.0f, 0, false)) {
                            gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x20A9), 1, value);
                        }
                    }
                }
            }
        }
    }
}

void cSSXAudio::ArcadeUberSpeech(cSoundRider* rider, int value)
{
    if (IsArcadeSpeechOn()) {
        if (rider) {
            bool finished = rider->PostFinishSec >= 0.0f;
            if (!finished) {
                if (GetSpeechSys()->SPEECH_AddEntry(0, 0x2133, 0, 12, 0.0f, 0, false)) {
                    gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x2133), 1, value);
                }
            }
        }
    }
}

void cSSXAudio::ArcadeIconSpeech(cSoundRider* rider, int value)
{
    if (IsArcadeSpeechOn()) {
        if (rider) {
            bool finished = rider->PostFinishSec >= 0.0f;
            if (!finished) {
                if (GetSpeechSys()->SPEECH_AddEntry(0, 0x2145, 0, 12, 0.0f, 0, false)) {
                    gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x2145), 1, value);
                }
            }
        }
    }
}

// ---- What riders say. PSP name (a tweakable there): cfm_sav::Audio_Speech_kBigAirMinFlightTime (confman/cmaudio.h).
static const float kBigAirMinFlightTime = 4.00025606f;
extern float gSpeechRepeatDelay; // sound/ssxSFX.cpp

int cSSXAudio::IsCharacterSpeechOn()
{
    if (GetCurrSetVolume(keVolumeControl_Character) == 0.0f) {
        return 0;
    }
    return 1;
}

int GetSpeakerBit(int identity, int flag)
{
    if (flag == 0) {
        switch (identity) {
        case 6:
            return 0x1;
        case 3:
            return 0x2;
        case 0:
            return 0x4;
        case 8:
            return 0x8;
        case 1:
            return 0x10;
        case 4:
            return 0x20;
        case 9:
            return 0x80;
        case 7:
            return 0x40;
        case 5:
            return 0x100;
        case 2:
            return 0x200;
        }
    }
    return 0;
}

int GetRiderSpeakerBit(cSoundRider* rider)
{
    int identity = rider->getIdentity();
    return GetSpeakerBit(identity, rider->getCheatIdentity());
}

// A rider about to be in the air for a long time (unnamed).
void cSSXAudio::BigAirSpeech(cSoundRider* rider)
{
    if (IsCharacterSpeechOn() && !IsBackcountryLocation(SoundWorld->Location)) {
        bool finished = rider->PostFinishSec >= 0.0f;
        if (finished) {
            return;
        }
        if (rider->AirPredictor.TotalAirTime < kBigAirMinFlightTime) {
            return;
        }
        bool other = false;
        if (rider->isComputer() || !rider->Local) {
            other = true;
        }
        if (other && GetFocusRider(-1) != rider) {
            return;
        }
        bool done = rider->PostFinishSec >= 0.0f;
        if (done) {
            return;
        }
        cSSXAudio* speech = GetSpeechSys();
        if (speech->SPEECH_IsReady(0)) {
            int speaker = GetRiderSpeakerBit(rider);
            if (CameraInRange(rider->getPosition(), gSpeechRepeatDelay) >= 0) {
                int track = GetLocationPeak(SoundWorld->Location);
                if (track == 1) {
                    if (speech->SPEECH_AddEntry(0, 0x2084, rider, rider->getIdentity(), 0.0f, 0, false)) {
                        gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x2084), 2, speaker, 3);
                    }
                } else if (track == 2) {
                    if (speech->SPEECH_AddEntry(0, 0x2083, rider, rider->getIdentity(), 0.0f, 0, false)) {
                        gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x2083), 2, speaker, 3);
                    }
                } else {
                    if (speech->SPEECH_AddEntry(0, 0x2091, rider, rider->getIdentity(), 0.0f, 0, false)) {
                        gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x2091), 2, speaker, 3);
                    }
                }
            }
        }
    }
}

void cSSXAudio::PlayReactionSpeech(cSoundRider* rider, int flag)
{
    if (IsCharacterSpeechOn()) {
        bool finished = rider->PostFinishSec >= 0.0f;
        if (finished) {
            return;
        }
        bool other = false;
        if (rider->isComputer() || !rider->Local) {
            other = true;
        }
        if (other && GetFocusRider(-1) != rider) {
            return;
        }
        int speaker = GetRiderSpeakerBit(rider);
        if (CameraInRange(rider->getPosition(), gSpeechRepeatDelay) >= 0) {
            if (flag) {
                int track = GetLocationPeak(SoundWorld->Location);
                if (track == 1) {
                    if (GetSpeechSys()->SPEECH_AddEntry(0, 0x2090, rider, rider->getIdentity(), 0.0f, 0,
                                                     false)) {
                        gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x2090), 1, speaker);
                    }
                } else if (track == 2) {
                    if (GetSpeechSys()->SPEECH_AddEntry(0, 0x209B, rider, rider->getIdentity(), 0.0f, 0,
                                                     false)) {
                        gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x209B), 1, speaker);
                    }
                } else {
                    if (GetSpeechSys()->SPEECH_AddEntry(0, 0x209D, rider, rider->getIdentity(), 0.0f, 0,
                                                     false)) {
                        gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x209D), 1, speaker);
                    }
                }
            } else {
                int track = GetLocationPeak(SoundWorld->Location);
                if (track == 1) {
                    if (GetSpeechSys()->SPEECH_AddEntry(0, 0x2082, rider, rider->getIdentity(), 0.0f, 0,
                                                     false)) {
                        gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x2082), 1, speaker);
                    }
                } else if (track == 2) {
                    if (GetSpeechSys()->SPEECH_AddEntry(0, 0x209A, rider, rider->getIdentity(), 0.0f, 0,
                                                     false)) {
                        gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x209A), 1, speaker);
                    }
                } else {
                    if (GetSpeechSys()->SPEECH_AddEntry(0, 0x209C, rider, rider->getIdentity(), 0.0f, 0,
                                                     false)) {
                        gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x209C), 1, speaker);
                    }
                }
            }
        }
    }
}

void cSSXAudio::PlayWipeoutEndSpeech(cSoundRider* rider)
{
    if (IsCharacterSpeechOn()) {
        bool finished = rider->PostFinishSec >= 0.0f;
        if (finished) {
            return;
        }
        bool other = false;
        if (rider->isComputer() || !rider->Local) {
            other = true;
        }
        if (other && GetFocusRider(-1) != rider) {
            return;
        }
        if (GetSpeechSys()->SPEECH_IsReady(0)) {
            int speaker = GetRiderSpeakerBit(rider);
            int kind = IsHubLocation(SoundWorld->Location) ? 1 : 3;
            if (CameraInRange(rider->getPosition(), gSpeechRepeatDelay) >= 0) {
                int track = GetLocationPeak(SoundWorld->Location);
                if (track == 1) {
                    if (GetSpeechSys()->SPEECH_AddEntry(0, 0x2088, rider, rider->getIdentity(), 0.0f,
                                              0, false)) {
                        gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x2088), 2, speaker, kind);
                    }
                } else if (track == 2) {
                    if (GetSpeechSys()->SPEECH_AddEntry(0, 0x20A0, rider, rider->getIdentity(), 0.0f,
                                              0, false)) {
                        gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x20A0), 2, speaker, kind);
                    }
                } else {
                    if (GetSpeechSys()->SPEECH_AddEntry(0, 0x20A1, rider, rider->getIdentity(), 0.0f,
                                              0, false)) {
                        gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x20A1), 2, speaker, kind);
                    }
                }
            }
        }
    }
}

// A rider passing another one close by, going somewhat faster (unnamed).
void cSSXAudio::PositionChangeSpeech(cSoundRider* rider, cSoundRider* other)
{
    if (IsCharacterSpeechOn()) {
        if (rider->getCheatIdentity() || other->getCheatIdentity()) {
            return;
        }
        if (SoundWorld->RaceTicks < 600) { // ONLINE: the race's first ten seconds (Unknown582C is the gate's tick)
            return;
        }
        bool finished = rider->PostFinishSec >= 0.0f;
        if (finished) {
            return;
        }
        bool otherFinished = other->PostFinishSec >= 0.0f;
        if (otherFinished) {
            return;
        }
        bool riderAway = false;
        if (rider->isComputer() || !rider->Local) {
            riderAway = true;
        }
        bool otherAway = false;
        if (other->isComputer() || !other->Local) {
            otherAway = true;
        }
        cSoundRider* focus = GetFocusRider(-1);
        if (riderAway && otherAway && rider != focus && other != focus) {
            return;
        }
        cSSXAudio* speech = GetSpeechSys();
        if (speech->SPEECH_IsReady(0)) {
            int view = CameraInRange(rider->getPosition(), gSpeechRepeatDelay);
            if (view < 0) {
                return;
            }
            if (view != CameraInRange(other->getPosition(), gSpeechRepeatDelay)) {
                return;
            }
            float sine;
            float cosine;
            EA::Math::fSinCos(other->PathHeading, sine, cosine);
            t4Vector heading(cosine, sine, 0.0f, 0.0f);
            float closing = heading * rider->getVelocity() - heading * other->getVelocity();
            // 15, 40 and 30 miles per hour in cm/s.
            if (closing > 15.0f * 44.704f && closing < 40.0f * 44.704f) {
                int speaker = GetRiderSpeakerBit(rider);
                int level = 1;
                int name = GetRiderSubjectBit(other);
                int listener = GetRiderSpeakerBit(other);
                if (closing >= 30.0f * 44.704f) {
                    level = 2;
                }
                int type = GetRiderRelationship(rider, other);
                if (type == 2) {
                    if (speech->SPEECH_AddEntry(0, 0x2081, rider, rider->getIdentity(), 0.0f, 0,
                                             false)) {
                        gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x2081), 2, speaker, level);
                    }
                    if (speech->SPEECH_AddEntry(0, 0x207F, other, other->getIdentity(), 0.0f, 0,
                                             false)) {
                        gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x207F), 2, listener, level);
                    }
                } else if (type == 0 || type == 1) {
                    if (speech->SPEECH_AddEntry(0, 0x2080, rider, rider->getIdentity(), 0.0f, 0,
                                             false)) {
                        name |= 0x1000;
                        gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x2080), 3, speaker, level, name);
                    }
                    if (speech->SPEECH_AddEntry(0, 0x207D, other, other->getIdentity(), 0.0f, 0,
                                             false)) {
                        gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x207D), 2, listener, level);
                    }
                }
            }
        }
    }
}

void cSSXAudio::PlayBumpSpeech(cSoundRider* attacker, cSoundRider* victim, int arg3, int knockdown)
{
    if (IsCharacterSpeechOn()) {
        if (attacker->getCheatIdentity() || victim->getCheatIdentity()) {
            return;
        }
        bool finished = attacker->PostFinishSec >= 0.0f;
        if (finished) {
            return;
        }
        bool otherFinished = victim->PostFinishSec >= 0.0f;
        if (otherFinished) {
            return;
        }
        bool riderAway = false;
        if (attacker->isComputer() || !attacker->Local) {
            riderAway = true;
        }
        bool otherAway = false;
        if (victim->isComputer() || !victim->Local) {
            otherAway = true;
        }
        cSoundRider* focus = GetFocusRider(-1);
        if (riderAway && otherAway && attacker != focus && victim != focus) {
            return;
        }
        PlayGrunt(victim, keCharGruntLength_Short, 1);
        cSSXAudio* speech = GetSpeechSys();
        if (speech->SPEECH_IsReady(0)) {
            bool otherSeen = CameraInRange(victim->getPosition(), gSpeechRepeatDelay) >= 0;
            bool riderSeen = CameraInRange(attacker->getPosition(), gSpeechRepeatDelay) >= 0;
            if (!otherSeen && !riderSeen) {
                return;
            }
            int speaker = GetRiderSpeakerBit(attacker);
            int listener = GetRiderSpeakerBit(victim);
            if (!knockdown && !arg3) {
                int type = GetRiderRelationship(attacker, victim);
                if (type == 2) {
                    if (speech->SPEECH_AddEntry(0, 0x208F, victim, victim->getIdentity(),
                                              0.0f, 0, false)) {
                        gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x208F), 2, listener, 3);
                    }
                    if (speech->SPEECH_AddEntry(0, 0x208A, attacker, attacker->getIdentity(),
                                              0.0f, 0, false)) {
                        gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x208A), 2, speaker, 3);
                    }
                } else if (type == 1) {
                    if (speech->SPEECH_AddEntry(0, 0x207E, victim, victim->getIdentity(),
                                              0.0f, 0, false)) {
                        gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x207E), 2, listener, 3);
                    }
                    if (speech->SPEECH_AddEntry(0, 0x208A, attacker, attacker->getIdentity(),
                                              0.0f, 0, false)) {
                        gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x208A), 2, speaker, 3);
                    }
                } else if (type == 0) {
                    if (speech->SPEECH_AddEntry(0, 0x2078, victim, victim->getIdentity(),
                                              0.0f, 0, false)) {
                        gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x2078), 2, listener, 3);
                    }
                    if (speech->SPEECH_AddEntry(0, 0x208E, attacker, attacker->getIdentity(),
                                              0.0f, 0, false)) {
                        gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x208E), 2, speaker, 3);
                    }
                }
            }
        }
    }
}

void cSSXAudio::PlayBoardPressWipeoutSpeech(cSoundRider* rider)
{
    if (IsCharacterSpeechOn()) {
        bool other = false;
        if (rider->isComputer() || !rider->Local) {
            other = true;
        }
        if (other && GetFocusRider(-1) != rider) {
            return;
        }
        if (GetSpeechSys()->SPEECH_IsReady(0)) {
            if (CameraInRange(rider->getPosition(), gSpeechRepeatDelay) >= 0) {
                if (GetSpeechSys()->SPEECH_AddEntry(0, 0x20B8, rider, rider->getIdentity(), 0.0f,
                                                 0, false)) {
                    int speaker = GetRiderSpeakerBit(rider);
                    gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x20B8), 1, speaker);
                }
            }
        }
    }
}

int cSSXAudio::GetRiderRelationship(cSoundRider* rider, cSoundRider* other)
{
    if (SoundWorld->getNumRiders() == 2) {
        return 2;
    }
    if (rider->isLocalHuman() && other->isLocalHuman()) {
        return 2;
    }
    // ONLINE: who is friends with whom is the computer riders' own (cBEAggressionInterface), unknown to the sounds.
    return 1;
}

int cSSXAudio::GetLocationPeak(int index)
{
    switch (index) {
    case 0:
    case 1:
    case 5:
    case 8:
    case 11:
    case 14:
    case 17:
    case 18:
        return 1;
    case 2:
    case 3:
    case 6:
    case 9:
    case 12:
    case 15:
    case 19:
    case 20:
        return 2;
    case 4:
    case 7:
    case 10:
    case 13:
    case 16:
    case 21:
        return 4;
    }
    return 0;
}

bool cSSXAudio::IsHubLocation(int location)
{
    return location >= 17 && location <= 21;
}

bool cSSXAudio::IsBackcountryLocation(int location)
{
    return location >= 14 && location <= 16;
}

// ---- The radio's DJ

int cSSXAudio::IsDJSpeechOn()
{
    if (!SoundWorld->DJ || GetCurrSetVolume(keVolumeControl_DJ) == 0.0f) { // ONLINE: the player's setting
        return 0;
    }
    return 1;
}

int cSSXAudio::IsSpeechPlaying(int value)
{
    // ONLINE: only ever asked for the DJ's entries (10), by the kind of what was said last.
    return value == 10 && mSpeechVolumeID == 2 && (STREAM_Playing(0) || STREAM_Requests(0) > 0);
}

void cSSXAudio::PlayDJHubWeather()
{
    if (IsDJSpeechOn()) {
        if (GetSpeechSys()->SPEECH_AddEntry(0, 0x20C8, 0, 10, 0.0f, 0, false)) {
            int speaker = GetSpeechLanguageMask();
            int location = SoundWorld->Location;
            int place = GetLocationPeak(location);
            gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x20C8), 2, speaker, place);
        }
    }
}

void cSSXAudio::PlayDJHubMtnHistory()
{
    if (IsDJSpeechOn()) {
        if (GetSpeechSys()->SPEECH_AddEntry(0, 0x20C9, 0, 10, 0.0f, 0, false)) {
            int speaker = GetSpeechLanguageMask();
            int location = SoundWorld->Location;
            int place = GetLocationPeak(location);
            gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x20C9), 2, speaker, place);
        }
    }
}

void cSSXAudio::PlayDJHubCharStories()
{
    if (IsDJSpeechOn()) {
        if (GetSpeechSys()->SPEECH_AddEntry(0, 0x20CA, 0, 10, 0.0f, 0, false)) {
            int speaker = GetSpeechLanguageMask();
            int rider = GetRiderSubjectBit(SoundWorld->getRider(0));
            int location = SoundWorld->Location;
            int place = GetLocationPeak(location);
            gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x20CA), 3, speaker, rider, place);
        }
    }
}

void cSSXAudio::PlayDJHubGoingOns()
{
    if (IsDJSpeechOn()) {
        if (GetSpeechSys()->SPEECH_AddEntry(0, 0x20E7, 0, 10, 0.0f, 0, false)) {
            int speaker = GetSpeechLanguageMask();
            int location = SoundWorld->Location;
            int place = GetLocationPeak(location);
            gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x20E7), 2, speaker, place);
        }
    }
}

void cSSXAudio::PlayDJHubLocalStories()
{
    if (IsDJSpeechOn()) {
        if (GetSpeechSys()->SPEECH_AddEntry(0, 0x20E8, 0, 10, 0.0f, 0, false)) {
            int speaker = GetSpeechLanguageMask();
            int location = SoundWorld->Location;
            int place = GetLocationPeak(location);
            gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x20E8), 2, speaker, place);
        }
    }
}

void cSSXAudio::PlayDJHubTerrainInfo(int location)
{
    if (IsDJSpeechOn()) {
        if (GetSpeechSys()->SPEECH_AddEntry(0, 0x20E9, 0, 10, 0.0f, 0, false)) {
            int speaker = GetSpeechLanguageMask();
            int place = location == -1 ? GetLocationPeak(SoundWorld->Location)
                                       : GetLocationPeak(location);
            gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x20E9), 2, speaker, place);
        }
    }
}


int cSSXAudio::IsDJTalking()
{
    return IsDJSpeechOn() && (IsSpeechPlaying(10) || mPlayDJArtistIntro || mPlayDJBanter || mPlayDJZoneBanter || mPlayDJEventIntro || mPlayDJRadioBigOutro);
}

void cSSXAudio::PlayDJEventIntro(int value)
{
    if (IsDJSpeechOn()) {
        if (GetSpeechSys()->SPEECH_AddEntry(0, 0x20CC, 0, 10, 0.0f, 0, false)) {
            int speaker = GetSpeechLanguageMask();
            int location = SoundWorld->Location;
            int place = GetLocationBit(location, value);
            gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x20CC), 3, speaker, place, 3);
        }
    }
}

void cSSXAudio::PlayDJRadioBigIntro(int arg1, int arg2)
{
    if (IsDJSpeechOn()) {
        GetSpeechSys()->SPEECH_Purge(0);
        if (GetSpeechSys()->SPEECH_AddEntry(0, 0x20E5, 0, 10, 0.0f, 0, false)) {
            int speaker = GetSpeechLanguageMask();
            int first = arg1 ? 1 : 2;
            int second = !arg2 ? 1 : 2;
            gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x20E5), 3, speaker, first, second);
        }
    }
}

void cSSXAudio::PlayDJRadioBigOutro()
{
    if (IsDJSpeechOn()) {
        if (GetSpeechSys()->SPEECH_AddEntry(0, 0x20E6, 0, 10, 0.0f, 0, false)) {
            int speaker = GetSpeechLanguageMask();
            gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x20E6), 1, speaker);
        }
    }
}

void cSSXAudio::PlayDJArtistIntro(int index)
{
    if (IsDJSpeechOn()) {
        if (GetSpeechSys()->SPEECH_AddEntry(0, 0x20CF, 0, 10, 0.0f, 0, false)) {
            int speaker = GetSpeechLanguageMask();
            int lowBit = 0;
            int highBit = 0;
            if (index >= 0 && index != 999) {
                if (index < 100) {
                    lowBit = 1 << index;
                } else {
                    index -= 100;
                    highBit = 1 << index;
                }
            }
            gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x20CF), 4, speaker, 3, lowBit, highBit);
        }
    }
}

// Says something of the current rotation that wasn't said yet.
// ONLINE: without the results of a career's events, the peak's rival (3) and the messages on the player's phone (4).
void cSSXAudio::PlayDJBanter()
{
    const int kNone = 1 << 3 | 1 << 4;
    int choice = 0;
    int count = 8;
    mDJBanterPlayedMask |= kNone;
    int left = 0;
    for (int i = 0; i < count; i++) {
        left += ((mDJBanterPlayedMask >> i) ^ 1) & 1;
    }
    if (!left) {
        mDJBanterPlayedMask = kNone;
        left = count - 2;
    }
    int pick = (GetStreamSys()->SndRand() & 0x7FFF) * left / 0x7FFFu + 1;
    pick = pick > left ? left : pick; // ONLINE: the game's can be one too many
    int found = 0;
    while (found < pick) {
        found += ((mDJBanterPlayedMask >> choice) ^ 1) & 1;
        if (found < pick) {
            choice++;
        }
    }
    mDJBanterPlayedMask |= 1 << choice;
    switch (choice) {
    case 0:
        PlayDJHubCharStories();
        break;
    case 1:
        PlayDJHubTerrainInfo(-1);
        break;
    case 2:
        PlayDJHubWeather();
        break;
    case 5:
        PlayDJHubGoingOns();
        break;
    case 6:
        PlayDJHubLocalStories();
        break;
    case 7:
        PlayDJHubMtnHistory();
        break;
    }
    GetSpeechSys()->SPEECH_Choose(0);
}

void cSSXAudio::StartGateDropSpeech()
{
    if (SoundWorld->TalkedOver) { // ONLINE: only on another game's course
        mPlayDJGateDrop = 1;
        return;
    }
    mPlayDJGateDrop = 0;
    PlayDJRadioBigIntro(0, 0);
    GetSpeechSys()->SPEECH_Choose(0);
    mPlayDJArtistIntro = 1;
    mArtistIntroSEDValue = GetMusicSys()->MUSIC_GetSongSEDValue();
}

// ONLINE: without what only a career has.
void cSSXAudio::UpdateQueuedSpeech()
{
    if (SoundWorld->TalkedOver) {
        return;
    }
    if (mPlayDJGateDrop) {
        StartGateDropSpeech();
    } else if (mPlayDJArtistIntro) {
        PlayDJArtistIntro(mArtistIntroSEDValue);
        mPlayDJArtistIntro = 0;
    } else if (mPlayDJBanter) {
        PlayDJBanter();
        mPlayDJBanter = 0;
    } else if (mPlayDJZoneBanter) {
        PlayDJBanter();
        mPlayDJZoneBanter = 0;
    } else if (mPlayDJEventIntro) {
        PlayDJEventIntro(mDJEventIntroCode);
        mPlayDJEventIntro = 0;
    } else if (mPlayDJRadioBigOutro) {
        PlayDJRadioBigOutro();
        mPlayDJRadioBigOutro = 0;
    }
}

} // namespace ssx::online::ssx3::game
