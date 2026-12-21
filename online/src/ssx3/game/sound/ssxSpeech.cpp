// Copied from SSX 3 (the decomp's src/sound/ssxSpeech.cpp).
#include "sound/ssxaudio.h"
#include "lib/spch/spch.h"

namespace ssx::online::ssx3::game {

int cSSXAudio::IsPASpeechOn()
{
    if (GetCurrSetVolume(keVolumeControl_PA) == 0.0f) {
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
    return GetSubjectBit(identity, 0);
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
// (0x200 beyond, and 1 or 2 outside a race event); otherwise from the ranked place (0x200 for the sixth). 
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
    if (IsPASpeechOn()) {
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

} // namespace ssx::online::ssx3::game
