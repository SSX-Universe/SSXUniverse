// Copied from SSX 3 (the decomp's src/be/beintbagt.cpp).
#include "common.h"
#include "be/beintbagt.h"
#include "outside.h"

namespace ssx::online::ssx3::game {

cBEBAGTInterface* cBEBAGTInterface::getThis()
{
    if (instance == 0) {
        instance = new cBEBAGTInterface;
    }
    return instance;
}

int cBEBAGTInterface::setSecondUber(int rider, int grab, int variant)
{
    SSXApp->UberChoices[rider].Slots[grab].UberVar[1] = variant;
    return 1;
}

int cBEBAGTInterface::clearUberVariantNew(int rider, int grab, int variant)
{
    SSXApp->UberChoices[rider].Slots[grab].Unknown2 &= ~(1 << variant);
    return 1;
}

int cBEBAGTInterface::chooseUberVar(int rider, int grab, bool secondUber) const
{
    if (kGrabDB[grab].numUbers == 0)
        return -1;
    int result;
    if (secondUber)
        result = SSXApp->UberChoices[rider].Slots[grab].UberVar[1];
    else
        result = SSXApp->UberChoices[rider].Slots[grab].UberVar[0];
    return result;
}

tBEUber* cBEBAGTInterface::getUberVariants(int rider, int grab, int* count) const
{
    tBEUber* vars = kGrabDB[grab].UberVars;
    unsigned short num;
    num = kGrabDB[grab].numUbers;
    *count = num;
    // The PSP asserts count != 0 here; the release build leaves an empty do/while whose loop notes keep retail's register choice.
    do {
    } while (0);
    return vars;
}

int cBEBAGTInterface::isUberVariantNew(int rider, int grab, int variant) const
{
    return (SSXApp->UberChoices[rider].Slots[grab].Unknown2 >> variant) & 1;
}

int cBEBAGTInterface::isUberVariantAvailable(int rider, int grab, int variant) const
{
    return (SSXApp->UberChoices[rider].Slots[grab].Unknown4 >> variant) & 1;
}

tAIAnimID cBEBAGTInterface::getGrabAnim(int aiIndex, int grab) const
{
    return (tAIAnimID)kGrabDB[grab].Anim;
}

int cBEBAGTInterface::getGrabCycleAnim(int aiIndex, int grab) const
{
    return kGrabDB[grab].Unknown02;
}

int cBEBAGTInterface::getGrabName(int aiIndex, int grab) const
{
    return kGrabDB[grab].Unknown04;
}

tAIAnimID cBEBAGTInterface::getTweakAnim(int aiIndex, int grab) const
{
    return static_cast<tAIAnimID>(kGrabDB[grab].TweakAnim);
}

int cBEBAGTInterface::getTweakCycleAnim(int aiIndex, int grab) const
{
    return kGrabDB[grab].Unknown08;
}

int cBEBAGTInterface::getTweakName(int aiIndex, int grab) const
{
    return kGrabDB[grab].Unknown0A;
}

tAIAnimID cBEBAGTInterface::getUberAnim(int rider, int grab, bool secondUber) const
{
    // Cheat characters have their own ubers.
    int cheat = cBELibrary::getCheatCharacterID(rider);
    if (cheat) {
        switch (cheat) {
        case 0x14:
            if (grab == 4)
                return static_cast<tAIAnimID>(0xA0);
            break;
        case 0x18:
            if (grab == 4)
                return static_cast<tAIAnimID>(0x9F);
            break;
        case 0x19:
            if (grab == 9)
                return static_cast<tAIAnimID>(0xA2);
            break;
        case 0x1C:
            if (grab == 4)
                return static_cast<tAIAnimID>(0xA1);
            break;
        }
    }
    int variant = chooseUberVar(rider, grab, secondUber);
    return variant >= 0 ? static_cast<tAIAnimID>(kGrabDB[grab].UberVars[variant].Anim) : kAID_Invalid;
}

tAIAnimID cBEBAGTInterface::getUberCycleAnim(int rider, int grab, bool secondUber) const
{
    // Cheat characters have their own ubers.
    int cheat = cBELibrary::getCheatCharacterID(rider);
    if (cheat) {
        switch (cheat) {
        case 0x14:
            if (grab == 4)
                return static_cast<tAIAnimID>(0xD2);
            break;
        case 0x18:
            if (grab == 4)
                return static_cast<tAIAnimID>(0xD1);
            break;
        case 0x19:
            if (grab == 9)
                return static_cast<tAIAnimID>(0xD4);
            break;
        case 0x1C:
            if (grab == 4)
                return static_cast<tAIAnimID>(0xD3);
            break;
        }
    }
    int variant = chooseUberVar(rider, grab, secondUber);
    return variant >= 0 ? static_cast<tAIAnimID>(kGrabDB[grab].UberVars[variant].CycleAnim) : kAID_Invalid;
}

eTrickNameGrab cBEBAGTInterface::getUberName(int rider, int grab, bool secondUber) const
{
    // Cheat characters have their own ubers.
    int cheat = cBELibrary::getCheatCharacterID(rider);
    if (cheat) {
        switch (cheat) {
        case 0x14:
            if (grab == 4)
                return static_cast<eTrickNameGrab>(0x52);
            break;
        case 0x18:
            if (grab == 4)
                return static_cast<eTrickNameGrab>(0x51);
            break;
        case 0x19:
            if (grab == 9)
                return static_cast<eTrickNameGrab>(0x54);
            break;
        case 0x1C:
            if (grab == 4)
                return static_cast<eTrickNameGrab>(0x53);
            break;
        }
    }
    int variant = chooseUberVar(rider, grab, secondUber);
    return variant >= 0 ? static_cast<eTrickNameGrab>(kGrabDB[grab].UberVars[variant].Name) : kGrab_None;
}

int cBEBAGTInterface::getGrabPoints(eTrickNameGrab grab) const
{
    return cBELibrary::grabPointsDB[grab].pointsPerGrab;
}

int cBEBAGTInterface::getGrabPointsPerSec(eTrickNameGrab grab) const
{
    return cBELibrary::grabPointsDB[grab].pointsPerSec;
}

// Sets up a character's default uber variant choices for the first 15 grab slots, then marks every variant
// of each slot available except the first two and the chosen second uber's.
void initDefaultUberVariants(int character, tBEBAGTData* data)
{
    int i;
    MEM_fill(data, 0, sizeof(tBEBAGTData::tSlot) * 15);
    switch (character) {
    case 0:
        data->Slots[0].UberVar[0] = 1;
        data->Slots[0].UberVar[1] = 3;
        data->Slots[1].UberVar[0] = 0;
        data->Slots[1].UberVar[1] = 2;
        data->Slots[2].UberVar[0] = 0;
        data->Slots[2].UberVar[1] = 2;
        data->Slots[3].UberVar[0] = 1;
        data->Slots[3].UberVar[1] = 2;
        data->Slots[4].UberVar[0] = 0;
        data->Slots[4].UberVar[1] = 7;
        data->Slots[9].UberVar[0] = 1;
        data->Slots[9].UberVar[1] = 3;
        break;
    case 1:
        data->Slots[0].UberVar[0] = 0;
        data->Slots[0].UberVar[1] = 2;
        data->Slots[1].UberVar[0] = 0;
        data->Slots[1].UberVar[1] = 2;
        data->Slots[2].UberVar[0] = 1;
        data->Slots[2].UberVar[1] = 3;
        data->Slots[3].UberVar[0] = 0;
        data->Slots[3].UberVar[1] = 3;
        data->Slots[4].UberVar[0] = 1;
        data->Slots[4].UberVar[1] = 2;
        data->Slots[9].UberVar[0] = 0;
        data->Slots[9].UberVar[1] = 9;
        break;
    case 2:
        data->Slots[0].UberVar[0] = 1;
        data->Slots[0].UberVar[1] = 3;
        data->Slots[1].UberVar[0] = 1;
        data->Slots[1].UberVar[1] = 3;
        data->Slots[2].UberVar[0] = 0;
        data->Slots[2].UberVar[1] = 2;
        data->Slots[3].UberVar[0] = 0;
        data->Slots[3].UberVar[1] = 2;
        data->Slots[4].UberVar[0] = 0;
        data->Slots[4].UberVar[1] = 8;
        data->Slots[9].UberVar[0] = 1;
        data->Slots[9].UberVar[1] = 3;
        break;
    case 3:
        data->Slots[0].UberVar[0] = 1;
        data->Slots[0].UberVar[1] = 2;
        data->Slots[1].UberVar[0] = 0;
        data->Slots[1].UberVar[1] = 3;
        data->Slots[2].UberVar[0] = 0;
        data->Slots[2].UberVar[1] = 3;
        data->Slots[3].UberVar[0] = 1;
        data->Slots[3].UberVar[1] = 2;
        data->Slots[4].UberVar[0] = 0;
        data->Slots[4].UberVar[1] = 2;
        data->Slots[9].UberVar[0] = 1;
        data->Slots[9].UberVar[1] = 6;
        break;
    case 4:
        data->Slots[0].UberVar[0] = 1;
        data->Slots[0].UberVar[1] = 3;
        data->Slots[1].UberVar[0] = 1;
        data->Slots[1].UberVar[1] = 2;
        data->Slots[2].UberVar[0] = 0;
        data->Slots[2].UberVar[1] = 2;
        data->Slots[3].UberVar[0] = 1;
        data->Slots[3].UberVar[1] = 2;
        data->Slots[4].UberVar[0] = 1;
        data->Slots[4].UberVar[1] = 10;
        data->Slots[9].UberVar[0] = 1;
        data->Slots[9].UberVar[1] = 3;
        break;
    case 5:
        data->Slots[0].UberVar[0] = 0;
        data->Slots[0].UberVar[1] = 2;
        data->Slots[1].UberVar[0] = 0;
        data->Slots[1].UberVar[1] = 3;
        data->Slots[2].UberVar[0] = 0;
        data->Slots[2].UberVar[1] = 2;
        data->Slots[3].UberVar[0] = 0;
        data->Slots[3].UberVar[1] = 2;
        data->Slots[4].UberVar[0] = 0;
        data->Slots[4].UberVar[1] = 3;
        data->Slots[9].UberVar[0] = 1;
        data->Slots[9].UberVar[1] = 7;
        break;
    case 6:
        data->Slots[0].UberVar[0] = 0;
        data->Slots[0].UberVar[1] = 2;
        data->Slots[1].UberVar[0] = 0;
        data->Slots[1].UberVar[1] = 2;
        data->Slots[2].UberVar[0] = 1;
        data->Slots[2].UberVar[1] = 3;
        data->Slots[3].UberVar[0] = 0;
        data->Slots[3].UberVar[1] = 3;
        data->Slots[4].UberVar[0] = 1;
        data->Slots[4].UberVar[1] = 2;
        data->Slots[9].UberVar[0] = 0;
        data->Slots[9].UberVar[1] = 8;
        break;
    case 7:
        data->Slots[0].UberVar[0] = 1;
        data->Slots[0].UberVar[1] = 3;
        data->Slots[1].UberVar[0] = 1;
        data->Slots[1].UberVar[1] = 2;
        data->Slots[2].UberVar[0] = 0;
        data->Slots[2].UberVar[1] = 2;
        data->Slots[3].UberVar[0] = 1;
        data->Slots[3].UberVar[1] = 3;
        data->Slots[4].UberVar[0] = 0;
        data->Slots[4].UberVar[1] = 9;
        data->Slots[9].UberVar[0] = 0;
        data->Slots[9].UberVar[1] = 2;
        break;
    case 8:
        data->Slots[0].UberVar[0] = 1;
        data->Slots[0].UberVar[1] = 3;
        data->Slots[1].UberVar[0] = 1;
        data->Slots[1].UberVar[1] = 2;
        data->Slots[2].UberVar[0] = 0;
        data->Slots[2].UberVar[1] = 3;
        data->Slots[3].UberVar[0] = 1;
        data->Slots[3].UberVar[1] = 2;
        data->Slots[4].UberVar[0] = 0;
        data->Slots[4].UberVar[1] = 3;
        data->Slots[9].UberVar[0] = 0;
        data->Slots[9].UberVar[1] = 10;
        break;
    default:
        data->Slots[0].UberVar[0] = 0;
        data->Slots[0].UberVar[1] = 2;
        data->Slots[1].UberVar[0] = 1;
        data->Slots[1].UberVar[1] = 3;
        data->Slots[2].UberVar[0] = 0;
        data->Slots[2].UberVar[1] = 3;
        data->Slots[3].UberVar[0] = 1;
        data->Slots[3].UberVar[1] = 3;
        data->Slots[4].UberVar[0] = 1;
        data->Slots[4].UberVar[1] = 6;
        data->Slots[9].UberVar[0] = 1;
        data->Slots[9].UberVar[1] = 2;
        break;
    }
    tBEBAGTData::tSlot* slots = data->Slots;
    for (i = 0; i < 15; i++) {
        int j;
        slots[i].Unknown2 = 0;
        slots[i].Unknown4 = 0;
        for (j = 0; j < kGrabDB[i].numUbers; j++) {
            slots[i].Unknown2 |= 1 << j;
            slots[i].Unknown4 |= 1 << j;
        }
        slots[i].Unknown4 &= 0xFFFC;
        slots[i].Unknown2 = (slots[i].Unknown2 & 0xFFFC) & ~(1 << slots[i].UberVar[1]);
    }
}

cBEBAGTInterface* cBEBAGTInterface::instance = 0;

} // namespace ssx::online::ssx3::game
