// Copied from SSX 3 (the decomp's src/fe/all_in_one_fe2.cpp).
// The second front-end unity translation unit (the ovstate* files, fe/messagecenter, fe/hudradar...). The PSP has only
// __sti__all_in_one_fe_cpp and no July 17 name exists for a second fe unit, so this is a marked descriptive name
// (all_in_one_fe2). It holds the unit's end: deferred helpers and STL instantiations, then the static initialiser
// (named through config/static_inits.txt); the inline copies follow, then fe/all_in_one_fe2_stubs.
#include "common.h"
#include "outside.h"
#include "confman/cfm_def.h"
#include "fe/textpictline.h"
#include "fe/radarriderinfo.h"
#include "confman/cfm_sav.h"
#include "animation/animsequencer.h"

namespace ssx::online::ssx3::game {

// A variadic stub (retail has its debug printing compiled out) that returns its format string.
const char* func_00212680(const char* format, ...)
{
    return format;
}

// The SGI STL algorithm, instantiated for char ranges (its out-of-line linkonce copy; copies of it are in other units).
template <class InputIterator1, class InputIterator2>
bool lexicographical_compare(InputIterator1 first1, InputIterator1 last1, InputIterator2 first2, InputIterator2 last2)
{
    for (; first1 != last1 && first2 != last2; ++first1, ++first2) {
        if (*first1 < *first2) {
            return true;
        }
        if (*first2 < *first1) {
            return false;
        }
    }
    return first1 == last1 && first2 != last2;
}

template bool lexicographical_compare(const char* first1, const char* last1, const char* first2, const char* last2);

// The SGI STL algorithm, instantiated for char ranges (its out-of-line linkonce copy; copies of it are in other units).
template <class InputIterator1, class InputIterator2>
int __lexicographical_compare_3way(InputIterator1 first1, InputIterator1 last1, InputIterator2 first2,
                                   InputIterator2 last2)
{
    while (first1 != last1 && first2 != last2) {
        if (*first1 < *first2)
            return -1;
        if (*first2 < *first1)
            return 1;
        first1++;
        first2++;
    }
    if (first2 == last2)
        return first1 != last1;
    return -1;
}

template int __lexicographical_compare_3way(const char* first1, const char* last1, const char* first2,
                                            const char* last2);

// Empties a list: deletes every node and leaves the head node linked to itself (the STL list clear).
void func_00212788(tList* self)
{
    tListNode* node = self->Head->Next;
    while (node != self->Head) {
        tListNode* dead = node;
        node = node->Next;
        delete (void*)dead;
    }
    self->Head->Next = self->Head;
    self->Head->Prev = self->Head;
}

// The unit's static initialiser (named through config/static_inits.txt), which GCC builds from the objects below.
// PORT: written for the port (retail's body is code GCC generates). Called with 1 and priority 0xFFFF, retail's
// body constructs the unit's static objects; called with 0, it destroys them. The port's compiler constructs and
// destroys the same objects with its own static initialisation, and nothing calls the $I/$D stubs, so it is empty.
void func_002127E8(int unknown1, int unknown2) {}

tMessageRecord gCareerMessageRecords[256] = {
    {0, 1, 0, 3, GetHashValue32("kT_MSGSubjectBCReminder"), GetHashValue32("kT_MSGREMBC1Mac1")},
    {1, 1, 0, 3, GetHashValue32("kT_MSGSubjectBCReminder"), GetHashValue32("kT_MSGREMBC1Mac2")},
    {2, 1, 0, 3, GetHashValue32("kT_MSGSubjectBCReminder"), GetHashValue32("kT_MSGREMBC1Mac3")},
    {3, 1, 0, 5, GetHashValue32("kT_MSGSubjectBCReminder"), GetHashValue32("kT_MSGREMBC1Grif1")},
    {4, 1, 0, 5, GetHashValue32("kT_MSGSubjectBCReminder"), GetHashValue32("kT_MSGREMBC1Grif2")},
    {5, 1, 0, 5, GetHashValue32("kT_MSGSubjectBCReminder"), GetHashValue32("kT_MSGREMBC1Grif3")},
    {6, 2, 0, 7, GetHashValue32("kT_MSGSubjectBCReminder"), GetHashValue32("kT_MSGREMBC2Nate1")},
    {7, 2, 0, 7, GetHashValue32("kT_MSGSubjectBCReminder"), GetHashValue32("kT_MSGREMBC2Nate2")},
    {8, 2, 0, 7, GetHashValue32("kT_MSGSubjectBCReminder"), GetHashValue32("kT_MSGREMBC2Nate3")},
    {9, 2, 0, 4, GetHashValue32("kT_MSGSubjectBCReminder"), GetHashValue32("kT_MSGREMBC2Zoe1")},
    {10, 2, 0, 4, GetHashValue32("kT_MSGSubjectBCReminder"), GetHashValue32("kT_MSGREMBC2Zoe2")},
    {11, 2, 0, 4, GetHashValue32("kT_MSGSubjectBCReminder"), GetHashValue32("kT_MSGREMBC2Zoe3")},
    {12, 3, 0, 8, GetHashValue32("kT_MSGSubjectBCReminder"), GetHashValue32("kT_MSGREMBC3Psy1")},
    {13, 3, 0, 8, GetHashValue32("kT_MSGSubjectBCReminder"), GetHashValue32("kT_MSGREMBC3Psy2")},
    {14, 3, 0, 8, GetHashValue32("kT_MSGSubjectBCReminder"), GetHashValue32("kT_MSGREMBC3Psy3")},
    {15, 3, 0, 6, GetHashValue32("kT_MSGSubjectBCReminder"), GetHashValue32("kT_MSGREMBC3Elise1")},
    {16, 3, 0, 6, GetHashValue32("kT_MSGSubjectBCReminder"), GetHashValue32("kT_MSGREMBC3Elise2")},
    {17, 3, 0, 6, GetHashValue32("kT_MSGSubjectBCReminder"), GetHashValue32("kT_MSGREMBC3Elise3")},
    {18, 4, 0, 3, GetHashValue32("kT_MSGSubjectBCReminder"), GetHashValue32("kT_MSGREMBC1Mac1")},
    {19, 4, 0, 3, GetHashValue32("kT_MSGSubjectBCReminder"), GetHashValue32("kT_MSGREMBC1Mac2")},
    {20, 4, 0, 3, GetHashValue32("kT_MSGSubjectBCReminder"), GetHashValue32("kT_MSGREMBC1Mac3")},
    {21, 4, 0, 5, GetHashValue32("kT_MSGSubjectBCReminder"), GetHashValue32("kT_MSGREMBC1Grif1")},
    {22, 4, 0, 5, GetHashValue32("kT_MSGSubjectBCReminder"), GetHashValue32("kT_MSGREMBC1Grif2")},
    {23, 4, 0, 5, GetHashValue32("kT_MSGSubjectBCReminder"), GetHashValue32("kT_MSGREMBC1Grif3")},
    {24, 5, 0, 7, GetHashValue32("kT_MSGSubjectBCReminder"), GetHashValue32("kT_MSGREMBC2Nate1")},
    {25, 5, 0, 7, GetHashValue32("kT_MSGSubjectBCReminder"), GetHashValue32("kT_MSGREMBC2Nate2")},
    {26, 5, 0, 7, GetHashValue32("kT_MSGSubjectBCReminder"), GetHashValue32("kT_MSGREMBC2Nate3")},
    {27, 5, 0, 4, GetHashValue32("kT_MSGSubjectBCReminder"), GetHashValue32("kT_MSGREMBC2Zoe1")},
    {28, 5, 0, 4, GetHashValue32("kT_MSGSubjectBCReminder"), GetHashValue32("kT_MSGREMBC2Zoe2")},
    {29, 5, 0, 4, GetHashValue32("kT_MSGSubjectBCReminder"), GetHashValue32("kT_MSGREMBC2Zoe3")},
    {30, 6, 0, 8, GetHashValue32("kT_MSGSubjectBCReminder"), GetHashValue32("kT_MSGREMBC3Psy1")},
    {31, 6, 0, 8, GetHashValue32("kT_MSGSubjectBCReminder"), GetHashValue32("kT_MSGREMBC3Psy2")},
    {32, 6, 0, 8, GetHashValue32("kT_MSGSubjectBCReminder"), GetHashValue32("kT_MSGREMBC3Psy3")},
    {33, 6, 0, 6, GetHashValue32("kT_MSGSubjectBCReminder"), GetHashValue32("kT_MSGREMBC3Elise1")},
    {34, 6, 0, 6, GetHashValue32("kT_MSGSubjectBCReminder"), GetHashValue32("kT_MSGREMBC3Elise2")},
    {35, 6, 0, 6, GetHashValue32("kT_MSGSubjectBCReminder"), GetHashValue32("kT_MSGREMBC3Elise3")},
    {36, 7, 0, 12, GetHashValue32("kT_FAQGroupProgression"), GetHashValue32("kT_FAQGroupProgression")},
    {37, 7, 0, 10, GetHashValue32("kT_FAQBEATPKGOALSQ"), GetHashValue32("kT_FAQBEATPKGOALSA")},
    {38, 7, 0, 10, GetHashValue32("kT_FAQPRIMPROGRESSQ"), GetHashValue32("kT_FAQPRIMPROGRESSA")},
    {39, 7, 0, 10, GetHashValue32("kT_FAQTROHIESQ"), GetHashValue32("kT_FAQTROHIESA")},
    {40, 7, 0, 10, GetHashValue32("kT_FAQATTRIBUTEQ"), GetHashValue32("kT_FAQATTRIBUTEA")},
    {41, 7, 0, 10, GetHashValue32("kT_FAQRIDERLVLSQ"), GetHashValue32("kT_FAQRIDERLVLSA")},
    {42, 7, 0, 10, GetHashValue32("kT_FAQCAREERHIGHQ"), GetHashValue32("kT_FAQCAREERHIGHA")},
    {43, 7, 0, 10, GetHashValue32("kT_FAQBOLTONSQ"), GetHashValue32("kT_FAQBOLTONSA")},
    {44, 7, 0, 10, GetHashValue32("kT_FAQREWARDSQ"), GetHashValue32("kT_FAQREWARDSA")},
    {45, 7, 0, 10, GetHashValue32("kT_FAQCASHQ"), GetHashValue32("kT_FAQCASHA")},
    {46, 7, 0, 10, GetHashValue32("kT_FAQBRDSELECTQ"), GetHashValue32("kT_FAQBRDSELECTA")},
    {47, 8, 0, 12, GetHashValue32("kT_FAQGroupBasics"), GetHashValue32("kT_FAQGroupBasics")},
    {48, 8, 0, 10, GetHashValue32("kT_FAQXTOJUMPQ"), GetHashValue32("kT_FAQXTOJUMPA")},
    {49, 8, 0, 10, GetHashValue32("kT_FAQPREWINDQ"), GetHashValue32("kT_FAQPREWINDA")},
    {50, 8, 0, 10, GetHashValue32("kT_FAQBOARDPRSSQ"), GetHashValue32("kT_FAQBOARDPRSSA")},
    {51, 8, 0, 10, GetHashValue32("kT_FAQRAILSLIDEQ"), GetHashValue32("kT_FAQRAILSLIDEA")},
    {52, 8, 0, 10, GetHashValue32("kT_FAQTRKADRENCASHQ"), GetHashValue32("kT_FAQTRKADRENCASHA")},
    {53, 8, 0, 10, GetHashValue32("kT_FAQTRICKSQ"), GetHashValue32("kT_FAQTRICKSA")},
    {54, 8, 0, 10, GetHashValue32("kT_FAQUBERSQ"), GetHashValue32("kT_FAQUBERSA")},
    {55, 8, 0, 10, GetHashValue32("kT_FAQHANDQ"), GetHashValue32("kT_FAQHANDA")},
    {56, 8, 0, 10, GetHashValue32("kT_FAQTRANSITIONQ"), GetHashValue32("kT_FAQTRANSITIONA")},
    {57, 8, 0, 10, GetHashValue32("kT_FAQSTALLQ"), GetHashValue32("kT_FAQSTALLA")},
    {58, 8, 0, 10, GetHashValue32("kT_FAQCOMBATQ"), GetHashValue32("kT_FAQCOMBATA")},
    {59, 8, 0, 10, GetHashValue32("kT_FAQBLOCKQ"), GetHashValue32("kT_FAQBLOCKA")},
    {60, 8, 0, 10, GetHashValue32("kT_FAQUBERGRINDSQ"), GetHashValue32("kT_FAQUBERGRINDSA")},
    {61, 8, 0, 10, GetHashValue32("kT_FAQGETTINGGATEQ"), GetHashValue32("kT_FAQGETTINGGATEA")},
    {62, 8, 0, 10, GetHashValue32("kT_FAQWIPERECOVQ"), GetHashValue32("kT_FAQWIPERECOVA")},
    {63, 8, 0, 10, GetHashValue32("kT_FAQTRICKVARQ"), GetHashValue32("kT_FAQTRICKVARA")},
    {64, 9, 0, 12, GetHashValue32("kT_FAQGroupGameModes"), GetHashValue32("kT_FAQGroupGameModes")},
    {65, 9, 0, 10, GetHashValue32("kT_FAQRACEQ"), GetHashValue32("kT_FAQRACEA")},
    {66, 9, 0, 10, GetHashValue32("kT_FAQREESTCOMPQ"), GetHashValue32("kT_FAQREESTCOMPA")},
    {67, 9, 0, 10, GetHashValue32("kT_FAQBIGCHALLQ"), GetHashValue32("kT_FAQBIGCHALLA")},
    {68, 9, 0, 10, GetHashValue32("kT_FAQRIVALCHALLQ"), GetHashValue32("kT_FAQRIVALCHALLA")},
    {69, 9, 0, 10, GetHashValue32("kT_FAQREERDEXPQ"), GetHashValue32("kT_FAQREERDEXPA")},
    {70, 9, 0, 10, GetHashValue32("kT_FAQCOLLECTQ"), GetHashValue32("kT_FAQCOLLECTA")},
    {71, 10, 0, 12, GetHashValue32("kT_FAQGroupGettingAround"), GetHashValue32("kT_FAQGroupGettingAround")},
    {72, 10, 0, 10, GetHashValue32("kT_FAQMCOMMQ"), GetHashValue32("kT_FAQMCOMMA")},
    {73, 10, 0, 10, GetHashValue32("kT_FAQMAPQ"), GetHashValue32("kT_FAQMAPA")},
    {74, 10, 0, 10, GetHashValue32("kT_FAQMIDSTATIONQ"), GetHashValue32("kT_FAQMIDSTATIONA")},
    {75, 10, 0, 10, GetHashValue32("kT_FAQSESSIONQ"), GetHashValue32("kT_FAQSESSIONA")},
    {76, 10, 0, 10, GetHashValue32("kT_FAQWHERESAVEQ"), GetHashValue32("kT_FAQWHERESAVEA")},
    {77, 11, 0, 12, GetHashValue32("kT_FAQGroupMisc"), GetHashValue32("kT_FAQGroupMisc")},
    {78, 11, 0, 10, GetHashValue32("kT_FAQOUTBNDSQ"), GetHashValue32("kT_FAQOUTBNDSA")},
    {79, 11, 0, 10, GetHashValue32("kT_FAQRADIOBQ"), GetHashValue32("kT_FAQRADIOBA")},
    {80, 11, 0, 10, GetHashValue32("kT_FAQPTICONSXQ"), GetHashValue32("kT_FAQPTICONSXA")},
    {81, 11, 0, 10, GetHashValue32("kT_FAQRIDEPROFQ"), GetHashValue32("kT_FAQRIDEPROFA")},
    {82, 11, 0, 10, GetHashValue32("kT_FAQMYRULESQ"), GetHashValue32("kT_FAQMYRULESA")},
    {83, 11, 0, 10, GetHashValue32("kT_FAQBRAGGINGQ"), GetHashValue32("kT_FAQBRAGGINGA")},
    {84, 11, 0, 10, GetHashValue32("kT_FAQCONFIGUBERQ"), GetHashValue32("kT_FAQCONFIGUBERA")},
    {85, 12, 1, 0, GetHashValue32("kT_OVRCMNAggression"), GetHashValue32("kT_MSGENMoby1")},
    {86, 12, 1, 0, GetHashValue32("kT_OVRCMNAggression"), GetHashValue32("kT_MSGENMoby2")},
    {87, 12, 1, 0, GetHashValue32("kT_OVRCMNAggression"), GetHashValue32("kT_MSGENMoby3")},
    {88, 13, 1, 1, GetHashValue32("kT_OVRCMNAggression"), GetHashValue32("kT_MSGENKaori1")},
    {89, 13, 1, 1, GetHashValue32("kT_OVRCMNAggression"), GetHashValue32("kT_MSGENKaori2")},
    {90, 13, 1, 1, GetHashValue32("kT_OVRCMNAggression"), GetHashValue32("kT_MSGENKaori3")},
    {91, 14, 1, 2, GetHashValue32("kT_OVRCMNAggression"), GetHashValue32("kT_MSGENAllegra1")},
    {92, 14, 1, 2, GetHashValue32("kT_OVRCMNAggression"), GetHashValue32("kT_MSGENAllegra2")},
    {93, 14, 1, 2, GetHashValue32("kT_OVRCMNAggression"), GetHashValue32("kT_MSGENAllegra3")},
    {94, 15, 1, 3, GetHashValue32("kT_OVRCMNAggression"), GetHashValue32("kT_MSGENMac1")},
    {95, 15, 1, 3, GetHashValue32("kT_OVRCMNAggression"), GetHashValue32("kT_MSGENMac2")},
    {96, 15, 1, 3, GetHashValue32("kT_OVRCMNAggression"), GetHashValue32("kT_MSGENMac3")},
    {97, 16, 1, 4, GetHashValue32("kT_OVRCMNAggression"), GetHashValue32("kT_MSGENZoe1")},
    {98, 16, 1, 4, GetHashValue32("kT_OVRCMNAggression"), GetHashValue32("kT_MSGENZoe2")},
    {99, 16, 1, 4, GetHashValue32("kT_OVRCMNAggression"), GetHashValue32("kT_MSGENZoe3")},
    {100, 17, 1, 5, GetHashValue32("kT_OVRCMNAggression"), GetHashValue32("kT_MSGENGriff1")},
    {101, 17, 1, 5, GetHashValue32("kT_OVRCMNAggression"), GetHashValue32("kT_MSGENGriff2")},
    {102, 17, 1, 5, GetHashValue32("kT_OVRCMNAggression"), GetHashValue32("kT_MSGENGriff3")},
    {103, 18, 1, 6, GetHashValue32("kT_OVRCMNAggression"), GetHashValue32("kT_MSGENElise1")},
    {104, 18, 1, 6, GetHashValue32("kT_OVRCMNAggression"), GetHashValue32("kT_MSGENElise2")},
    {105, 18, 1, 6, GetHashValue32("kT_OVRCMNAggression"), GetHashValue32("kT_MSGENElise3")},
    {106, 19, 1, 7, GetHashValue32("kT_OVRCMNAggression"), GetHashValue32("kT_MSGENNate1")},
    {107, 19, 1, 7, GetHashValue32("kT_OVRCMNAggression"), GetHashValue32("kT_MSGENNate2")},
    {108, 19, 1, 7, GetHashValue32("kT_OVRCMNAggression"), GetHashValue32("kT_MSGENNate3")},
    {109, 20, 1, 8, GetHashValue32("kT_OVRCMNAggression"), GetHashValue32("kT_MSGENPsymon1")},
    {110, 20, 1, 8, GetHashValue32("kT_OVRCMNAggression"), GetHashValue32("kT_MSGENPsymon2")},
    {111, 20, 1, 8, GetHashValue32("kT_OVRCMNAggression"), GetHashValue32("kT_MSGENPsymon3")},
    {112, 21, 1, 9, GetHashValue32("kT_OVRCMNAggression"), GetHashValue32("kT_MSGENViggo1")},
    {113, 21, 1, 9, GetHashValue32("kT_OVRCMNAggression"), GetHashValue32("kT_MSGENViggo2")},
    {114, 21, 1, 9, GetHashValue32("kT_OVRCMNAggression"), GetHashValue32("kT_MSGENViggo3")},
    {115, 22, 1, 3, GetHashValue32("kT_CMNBackCountry"), GetHashValue32("kT_MSGBCLOSS1Mac")},
    {116, 22, 1, 3, GetHashValue32("kT_CMNBackCountry"), GetHashValue32("kT_MSGBCWIN1Mac")},
    {117, 22, 1, 5, GetHashValue32("kT_CMNBackCountry"), GetHashValue32("kT_MSGBCLOSS1Griff")},
    {118, 22, 1, 5, GetHashValue32("kT_CMNBackCountry"), GetHashValue32("kT_MSGBCWIN1Griff")},
    {119, 23, 1, 7, GetHashValue32("kT_CMNBackCountry"), GetHashValue32("kT_MSGBCLOSS2Nate")},
    {120, 23, 1, 7, GetHashValue32("kT_CMNBackCountry"), GetHashValue32("kT_MSGBCWIN2Nate")},
    {121, 23, 1, 4, GetHashValue32("kT_CMNBackCountry"), GetHashValue32("kT_MSGBCLOSS2Zoe")},
    {122, 23, 1, 4, GetHashValue32("kT_CMNBackCountry"), GetHashValue32("kT_MSGBCWIN2Zoe")},
    {123, 24, 1, 8, GetHashValue32("kT_CMNBackCountry"), GetHashValue32("kT_MSGBCLOSS3Psy")},
    {124, 24, 1, 8, GetHashValue32("kT_CMNBackCountry"), GetHashValue32("kT_MSGBCWIN3Psy")},
    {125, 24, 1, 6, GetHashValue32("kT_CMNBackCountry"), GetHashValue32("kT_MSGBCLOSS3Elise")},
    {126, 24, 1, 6, GetHashValue32("kT_CMNBackCountry"), GetHashValue32("kT_MSGBCWIN3Elise")},
    {127, 25, 1, 3, GetHashValue32("kT_CMNBackCountry"), GetHashValue32("kT_MSGBCLOSS1Mac")},
    {128, 25, 1, 3, GetHashValue32("kT_CMNBackCountry"), GetHashValue32("kT_MSGBCWIN1Mac")},
    {129, 25, 1, 5, GetHashValue32("kT_CMNBackCountry"), GetHashValue32("kT_MSGBCLOSS1Griff")},
    {130, 25, 1, 5, GetHashValue32("kT_CMNBackCountry"), GetHashValue32("kT_MSGBCWIN1Griff")},
    {131, 26, 1, 7, GetHashValue32("kT_CMNBackCountry"), GetHashValue32("kT_MSGBCLOSS2Nate")},
    {132, 26, 1, 7, GetHashValue32("kT_CMNBackCountry"), GetHashValue32("kT_MSGBCWIN2Nate")},
    {133, 26, 1, 4, GetHashValue32("kT_CMNBackCountry"), GetHashValue32("kT_MSGBCLOSS2Zoe")},
    {134, 26, 1, 4, GetHashValue32("kT_CMNBackCountry"), GetHashValue32("kT_MSGBCWIN2Zoe")},
    {135, 27, 1, 8, GetHashValue32("kT_CMNBackCountry"), GetHashValue32("kT_MSGBCLOSS3Psy")},
    {136, 27, 1, 8, GetHashValue32("kT_CMNBackCountry"), GetHashValue32("kT_MSGBCWIN3Psy")},
    {137, 27, 1, 6, GetHashValue32("kT_CMNBackCountry"), GetHashValue32("kT_MSGBCLOSS3Elise")},
    {138, 27, 1, 6, GetHashValue32("kT_CMNBackCountry"), GetHashValue32("kT_MSGBCWIN3Elise")},
    {139, 28, 1, 4, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTMAC1Zoe2")},
    {140, 28, 1, 4, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTMAC1Zoe1")},
    {141, 28, 1, 9, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTMAC1Vig2")},
    {142, 28, 1, 9, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTMAC1Vig1")},
    {143, 28, 1, 8, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTMAC1Psy2")},
    {144, 28, 1, 8, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTMAC1Psy1")},
    {145, 28, 1, 7, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTMAC1Nate2")},
    {146, 28, 1, 7, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTMAC1Nate1")},
    {147, 28, 1, 0, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTMAC1Moby2")},
    {148, 28, 1, 0, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTMAC1Moby1")},
    {149, 28, 1, 1, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTMAC1Kaori2")},
    {150, 28, 1, 1, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTMAC1Kaori1")},
    {151, 28, 1, 6, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTMAC1Elise2")},
    {152, 28, 1, 6, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTMAC1Elise1")},
    {153, 28, 1, 2, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTMAC1Allegra2")},
    {154, 28, 1, 2, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTMAC1Allegra1")},
    {155, 29, 1, 2, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTGRF1Allegra1")},
    {156, 29, 1, 2, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTGRF1Allegra2")},
    {157, 29, 1, 6, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTGRF1Elise1")},
    {158, 29, 1, 6, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTGRF1Elise2")},
    {159, 29, 1, 1, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTGRF1Kaori1")},
    {160, 29, 1, 1, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTGRF1Kaori2")},
    {161, 29, 1, 0, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTGRF1Moby1")},
    {162, 29, 1, 0, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTGRF1Moby2")},
    {163, 29, 1, 7, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTGRF1Nate1")},
    {164, 29, 1, 7, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTGRF1Nate2")},
    {165, 29, 1, 8, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTGRF1Psy1")},
    {166, 29, 1, 8, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTGRF1Psy2")},
    {167, 29, 1, 9, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTGRF1Vig1")},
    {168, 29, 1, 9, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTGRF1Vig2")},
    {169, 29, 1, 4, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTGRF1Zoe1")},
    {170, 29, 1, 4, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTGRF1Zoe2")},
    {171, 30, 1, 2, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTNATE2Allegra1")},
    {172, 30, 1, 2, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTNATE2Allegra2")},
    {173, 30, 1, 6, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTNATE2Elise1")},
    {174, 30, 1, 6, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTNATE2Elise2")},
    {175, 30, 1, 5, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTNATE2Griff1")},
    {176, 30, 1, 5, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTNATE2Griff2")},
    {177, 30, 1, 1, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTNATE2Kaori1")},
    {178, 30, 1, 1, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTNATE2Kaori2")},
    {179, 30, 1, 3, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTNATE2Mac1")},
    {180, 30, 1, 3, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTNATE2Mac2")},
    {181, 30, 1, 0, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTNATE2Moby1")},
    {182, 30, 1, 0, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTNATE2Moby2")},
    {183, 30, 1, 8, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTNATE2Psy1")},
    {184, 30, 1, 8, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTNATE2Psy2")},
    {185, 30, 1, 9, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTNATE2Vig1")},
    {186, 30, 1, 9, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTNATE2Vig2")},
    {187, 31, 1, 2, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTZOE2Allegra1")},
    {188, 31, 1, 2, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTZOE2Allegra2")},
    {189, 31, 1, 6, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTZOE2Elise1")},
    {190, 31, 1, 6, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTZOE2Elise2")},
    {191, 31, 1, 5, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTZOE2Griff1")},
    {192, 31, 1, 5, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTZOE2Griff2")},
    {193, 31, 1, 1, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTZOE2Kaori1")},
    {194, 31, 1, 1, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTZOE2Kaori2")},
    {195, 31, 1, 3, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTZOE2Mac1")},
    {196, 31, 1, 3, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTZOE2Mac2")},
    {197, 31, 1, 0, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTZOE2Moby1")},
    {198, 31, 1, 0, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTZOE2Moby2")},
    {199, 31, 1, 8, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTZOE2Psy1")},
    {200, 31, 1, 8, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTZOE2Psy2")},
    {201, 31, 1, 9, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTZOE2Vig1")},
    {202, 31, 1, 9, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTZOE2Vig2")},
    {203, 32, 1, 2, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTPSY3Allegra1")},
    {204, 32, 1, 2, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTPSY3Allegra2")},
    {205, 32, 1, 5, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTPSY3Griff1")},
    {206, 32, 1, 5, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTPSY3Griff2")},
    {207, 32, 1, 1, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTPSY3Kaori1")},
    {208, 32, 1, 1, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTPSY3Kaori2")},
    {209, 32, 1, 3, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTPSY3Mac1")},
    {210, 32, 1, 3, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTPSY3Mac2")},
    {211, 32, 1, 0, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTPSY3Moby1")},
    {212, 32, 1, 0, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTPSY3Moby2")},
    {213, 32, 1, 7, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTPSY3Nate1")},
    {214, 32, 1, 7, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTPSY3Nate2")},
    {215, 32, 1, 9, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTPSY3Vig1")},
    {216, 32, 1, 9, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTPSY3Vig2")},
    {217, 32, 1, 4, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTPSY3Zoe1")},
    {218, 32, 1, 4, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTPSY3Zoe2")},
    {219, 33, 1, 2, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTELISE3Allegra1")},
    {220, 33, 1, 2, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTELISE3Allegra2")},
    {221, 33, 1, 5, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTELISE3Griff1")},
    {222, 33, 1, 5, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTELISE3Griff2")},
    {223, 33, 1, 1, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTELISE3Kaori1")},
    {224, 33, 1, 1, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTELISE3Kaori2")},
    {225, 33, 1, 3, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTELISE3Mac1")},
    {226, 33, 1, 3, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTELISE3Mac2")},
    {227, 33, 1, 0, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTELISE3Moby1")},
    {228, 33, 1, 0, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTELISE3Moby2")},
    {229, 33, 1, 7, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTELISE3Nate1")},
    {230, 33, 1, 7, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTELISE3Nate2")},
    {231, 33, 1, 9, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTELISE3Vig1")},
    {232, 33, 1, 9, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTELISE3Vig2")},
    {233, 33, 1, 4, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTELISE3Zoe1")},
    {234, 33, 1, 4, GetHashValue32("kT_TITLERivalChallenge"), GetHashValue32("kT_MSGABTELISE3Zoe2")},
    {235, 34, 0, 11, GetHashValue32("kT_MSGSubjectPeakChallenge"), GetHashValue32("kT_MSGPK1RACEREP1")},
    {236, 34, 0, 11, GetHashValue32("kT_MSGSubjectPeakChallenge"), GetHashValue32("kT_MSGPK1RACEREP2")},
    {237, 35, 0, 11, GetHashValue32("kT_MSGSubjectPeakChallenge"), GetHashValue32("kT_MSGPK1FREEJREP1")},
    {238, 35, 0, 11, GetHashValue32("kT_MSGSubjectPeakChallenge"), GetHashValue32("kT_MSGPK1FREEJREP2")},
    {239, 36, 0, 11, GetHashValue32("kT_MSGSubjectPeakChallenge"), GetHashValue32("kT_MSGPK2RACEREP1")},
    {240, 36, 0, 11, GetHashValue32("kT_MSGSubjectPeakChallenge"), GetHashValue32("kT_MSGPK2RACEREP2")},
    {241, 37, 0, 11, GetHashValue32("kT_MSGSubjectPeakChallenge"), GetHashValue32("kT_MSGPK2FREEJREP1")},
    {242, 37, 0, 11, GetHashValue32("kT_MSGSubjectPeakChallenge"), GetHashValue32("kT_MSGPK2FREEJREP2")},
    {243, 38, 0, 11, GetHashValue32("kT_MSGSubjectPeakChallenge"), GetHashValue32("kT_MSGPK3RACEREP1")},
    {244, 38, 0, 11, GetHashValue32("kT_MSGSubjectPeakChallenge"), GetHashValue32("kT_MSGPK3RACEREP2")},
    {245, 39, 0, 11, GetHashValue32("kT_MSGSubjectPeakChallenge"), GetHashValue32("kT_MSGPK3FREEJREP1")},
    {246, 39, 0, 11, GetHashValue32("kT_MSGSubjectPeakChallenge"), GetHashValue32("kT_MSGPK3FREEJREP2")},
    {247, 52, 1, 11, GetHashValue32("kT_OVRCMNBeatPeak"), GetHashValue32("kT_OVRHELPEarnTropPassEarn")},
    {248, 53, 1, 11, GetHashValue32("kT_OVRCMNBeatPeak"), GetHashValue32("kT_OVRHELPEarnTropPassEarn")},
    {249, 54, 1, 11, GetHashValue32("kT_OVRCMNBeatPeak"), GetHashValue32("kT_OVRHELPEarnTropPassExp")},
    {250, 55, 1, 11, GetHashValue32("kT_OVRCMNBeatPeak"), GetHashValue32("kT_OVRHELPEarnTropPassExp")},
    {251, 56, 1, 11, GetHashValue32("kT_OVRCMNBeatPeak"), GetHashValue32("kT_MSGCONQUER")},
    {252, 57, 1, 11, GetHashValue32("kT_OVRCMNBeatPeak"), GetHashValue32("kT_MSGBEATPK1")},
    {253, 58, 1, 11, GetHashValue32("kT_OVRCMNBeatPeak"), GetHashValue32("kT_MSGBEATPK2")},
    {254, 59, 1, 11, GetHashValue32("kT_OVRCMNBeatPeak"), GetHashValue32("kT_MSGBEATPK3")},
    {255, 60, 1, 11, GetHashValue32("kT_OVRCMNBeatPeak"), GetHashValue32("kT_MSGCOMPLMTN")},
};

static tAnimID kAnimIDInvalid(-1, -1);

tARGB kChatSelectedLineColour(1.0f, 1.0f, 1.0f, 1.0f);
tARGB cfm_def::FE_HUD_Boost_kUberGlowColourLevel1(1.0f, 1.0f, 1.0f, 1.0f);
tARGB kUberGlowColourLevel1 = cfm_sav::FE_HUD_Boost_kUberGlowColourLevel1;
tARGB cfm_def::FE_HUD_Boost_kUberGlowColourLevel2(1.0f, 0.0f, 1.0f, 1.0f);
tARGB kUberGlowColourLevel2 = cfm_sav::FE_HUD_Boost_kUberGlowColourLevel2;
tARGB cfm_def::FE_HUD_Boost_kUberGlowColourLevel3(1.0f, 1.0f, 0.0f, 0.0f);
tARGB kUberGlowColourLevel3 = cfm_sav::FE_HUD_Boost_kUberGlowColourLevel3;
tARGB cfm_def::FE_HUD_Boost_kUberGlowColourLevel4(1.0f, 0.8f, 0.45f, 1.0f);
tARGB kUberGlowColourLevel4 = cfm_sav::FE_HUD_Boost_kUberGlowColourLevel4;
tARGB cfm_def::FE_HUD_Boost_kUberPowerGlowColour(1.0f, 1.0f, 1.0f, 1.0f);
tARGB kUberPowerGlowColour = cfm_sav::FE_HUD_Boost_kUberPowerGlowColour;
tARGB cfm_def::FE_HUD_Boost_kBoostBarLowColour(1.0f, 0.0f, 1.0f, 0.0f);
tARGB kBoostBarLowColour = cfm_sav::FE_HUD_Boost_kBoostBarLowColour;
tARGB cfm_def::FE_HUD_Boost_kBoostBarMidColour(1.0f, 1.0f, 1.0f, 0.0f);
tARGB kBoostBarMidColour = cfm_sav::FE_HUD_Boost_kBoostBarMidColour;
tARGB cfm_def::FE_HUD_Boost_kBoostBarHighColour(1.0f, 1.0f, 0.0f, 0.0f);
tARGB kBoostBarHighColour = cfm_sav::FE_HUD_Boost_kBoostBarHighColour;
tARGB cfm_def::FE_HUD_Trick_kLandTrickPointColourPeak(1.0f, 0.85f, 1.0f, 0.85f);
tARGB kLandTrickPointColourPeak = cfm_sav::FE_HUD_Trick_kLandTrickPointColourPeak;
tARGB cfm_def::FE_HUD_Trick_kLandRepeatTrickPointColourPeak(1.0f, 1.0f, 0.061f, 0.039f);
tARGB kLandRepeatTrickPointColourPeak = cfm_sav::FE_HUD_Trick_kLandRepeatTrickPointColourPeak;
tARGB cfm_def::FE_HUD_Trick_kTrickColourLevel1(1.0f, 1.0f, 1.0f, 0.0f);
tARGB kTrickColourLevel1 = cfm_sav::FE_HUD_Trick_kTrickColourLevel1;
tARGB cfm_def::FE_HUD_Trick_kTrickColourLevel2(1.0f, 1.0f, 0.8f, 0.0f);
tARGB kTrickColourLevel2 = cfm_sav::FE_HUD_Trick_kTrickColourLevel2;
tARGB cfm_def::FE_HUD_Trick_kTrickColourLevel3(1.0f, 1.0f, 0.4f, 0.0f);
tARGB kTrickColourLevel3 = cfm_sav::FE_HUD_Trick_kTrickColourLevel3;
tARGB cfm_def::FE_HUD_Trick_kTrickColourLevel4(1.0f, 1.0f, 0.2f, 0.0f);
tARGB kTrickColourLevel4 = cfm_sav::FE_HUD_Trick_kTrickColourLevel4;
tARGB cfm_def::FE_HUD_Trick_kTrickColourLevel5(1.0f, 1.0f, 0.0f, 0.0f);
tARGB kTrickColourLevel5 = cfm_sav::FE_HUD_Trick_kTrickColourLevel5;
tARGB cfm_def::FE_HUD_Trick_kTrickMultAnimColour(1.0f, 0.0f, 1.0f, 0.0f);
tARGB kTrickMultAnimColour = cfm_sav::FE_HUD_Trick_kTrickMultAnimColour;
tARGB cfm_def::FE_HUD_SlopeStyle_kSSPlayerRankBoxColour(1.0f, 1.0f, 0.0f, 0.0f);
tARGB kSSPlayerRankBoxColour = cfm_sav::FE_HUD_SlopeStyle_kSSPlayerRankBoxColour;
tARGB cfm_def::FE_HUD_Collectibles_kGetCollectibleCountChangeColour(1.0f, 0.0f, 1.0f, 1.0f);
tARGB kGetCollectibleCountChangeColour = cfm_sav::FE_HUD_Collectibles_kGetCollectibleCountChangeColour;
tARGB cfm_def::FE_HUD_WipeoutMeter_kWipeoutRecoverFillColour(1.0f, 1.0f, 0.0f, 0.0f);
tARGB kWipeoutRecoverFillColour = cfm_sav::FE_HUD_WipeoutMeter_kWipeoutRecoverFillColour;
tARGB cfm_def::FE_HUD_Time_kTimeExpiryWarningColour(1.0f, 1.0f, 0.0f, 0.0f);
tARGB kTimeExpiryWarningColour = cfm_sav::FE_HUD_Time_kTimeExpiryWarningColour;
tARGB cfm_def::FE_HUD_BigRadio_kBigRadioTextHeaderColour(1.0f, 1.0f, 0.0f, 0.0f);
tARGB kBigRadioTextHeaderColour = cfm_sav::FE_HUD_BigRadio_kBigRadioTextHeaderColour;
tARGB cfm_def::FE_HUD_BigRadio_kBigRadioTextSongColour(1.0f, 1.0f, 1.0f, 1.0f);
tARGB kBigRadioTextSongColour = cfm_sav::FE_HUD_BigRadio_kBigRadioTextSongColour;
tARGB cfm_def::FE_HUD_BigRadio_kBigRadioTextGeneralColour(1.0f, 1.0f, 1.0f, 1.0f);
tARGB kBigRadioTextGeneralColour = cfm_sav::FE_HUD_BigRadio_kBigRadioTextGeneralColour;
tARGB cfm_def::FE_HUD_PtChallenge_kPtChallengeSuccessColour(1.0f, 1.0f, 0.0f, 0.0f);
tARGB kPtChallengeSuccessColour = cfm_sav::FE_HUD_PtChallenge_kPtChallengeSuccessColour;
tARGB cfm_def::FE_HUD_Bonus_kComboIncreaseAnimColour(1.0f, 0.5f, 1.0f, 0.5f);
tARGB kComboIncreaseAnimColour = cfm_sav::FE_HUD_Bonus_kComboIncreaseAnimColour;
tARGB cfm_def::FE_HUD_Bonus_kBonusIncreaseAnimColour(1.0f, 0.5f, 1.0f, 0.5f);
tARGB kBonusIncreaseAnimColour = cfm_sav::FE_HUD_Bonus_kBonusIncreaseAnimColour;
tARGB cfm_def::FE_HUD_Bonus_kEarnBonusConfirmAnimColour(1.0f, 0.5f, 1.0f, 0.5f);
tARGB kEarnBonusConfirmAnimColour = cfm_sav::FE_HUD_Bonus_kEarnBonusConfirmAnimColour;
tARGB cfm_def::FE_HUD_Mail_kMailColourNormal(1.0f, 1.0f, 1.0f, 1.0f);
tARGB kMailColourNormal = cfm_sav::FE_HUD_Mail_kMailColourNormal;
tARGB cfm_def::FE_HUD_Mail_kMailColourHilite(1.0f, 1.0f, 1.0f, 0.0f);
tARGB kMailColourHilite = cfm_sav::FE_HUD_Mail_kMailColourHilite;
tARGB cfm_def::FE_HUD_Net_kMessageBkgdColour(0.7f, 0.0f, 0.0f, 0.0f);
tARGB kMessageBkgdColour = cfm_sav::FE_HUD_Net_kMessageBkgdColour;
tARGB cfm_def::FE_HUD_GeneralStatus_kRiderStatusValueMsgColour(1.0f, 1.0f, 1.0f, 1.0f);
tARGB kRiderStatusValueMsgColour = cfm_sav::FE_HUD_GeneralStatus_kRiderStatusValueMsgColour;
tARGB cfm_def::FE_HUD_Finish_kFinishResultsMsgColour(1.0f, 1.0f, 1.0f, 1.0f);
tARGB kFinishResultsMsgColour = cfm_sav::FE_HUD_Finish_kFinishResultsMsgColour;
tARGB cfm_def::FE_HUD_Mission_kMissionStatusCompleteColour(1.0f, 0.0f, 1.0f, 0.0f);
tARGB kMissionStatusCompleteColour = cfm_sav::FE_HUD_Mission_kMissionStatusCompleteColour;
tARGB cfm_def::FE_HUD_Mission_kMissionStatusIncompleteColour(1.0f, 1.0f, 0.0f, 0.0f);
tARGB kMissionStatusIncompleteColour = cfm_sav::FE_HUD_Mission_kMissionStatusIncompleteColour;
tARGB cfm_def::FE_HUD_Mission_kMissionIDColour(1.0f, 1.0f, 1.0f, 1.0f);
tARGB kMissionIDColour = cfm_sav::FE_HUD_Mission_kMissionIDColour;
tARGB cfm_def::FE_HUD_OppPointDiff_kOppPointDiffBehindColour(1.0f, 0.0f, 1.0f, 0.0f);
tARGB kOppPointDiffBehindColour = cfm_sav::FE_HUD_OppPointDiff_kOppPointDiffBehindColour;
tARGB cfm_def::FE_HUD_OppPointDiff_kOppPointDiffJustBehindColour(1.0f, 1.0f, 1.0f, 0.0f);
tARGB kOppPointDiffJustBehindColour = cfm_sav::FE_HUD_OppPointDiff_kOppPointDiffJustBehindColour;
tARGB cfm_def::FE_HUD_OppPointDiff_kOppPointDiffAheadColour(1.0f, 1.0f, 0.0f, 0.0f);
tARGB kOppPointDiffAheadColour = cfm_sav::FE_HUD_OppPointDiff_kOppPointDiffAheadColour;

unsigned int kHUDTextureNames[26] = {
    GetHashValue32("ubercharbkgd"),
    GetHashValue32("knkd"),
    GetHashValue32("timeup"),
    GetHashValue32("ptstar"),
    GetHashValue32("mail_icon"),
    GetHashValue32("collectibles_icon"),
    GetHashValue32("ckpt"),
    GetHashValue32("tmbo"),
    GetHashValue32("fini"),
    GetHashValue32("cc_bg"),
    GetHashValue32("cc_25"),
    GetHashValue32("cc_50"),
    GetHashValue32("cc_75"),
    GetHashValue32("cc_100"),
    GetHashValue32("bigc"),
    GetHashValue32("bigcCIRC"),
    GetHashValue32("Wipeout Bar Cap"),
    GetHashValue32("Wipeout Bar Mid"),
    GetHashValue32("square NML"),
    GetHashValue32("square NML"),
    GetHashValue32("chyronleft"),
    GetHashValue32("chyron"),
    GetHashValue32("chyronright"),
    GetHashValue32("stylebonus"),
    GetHashValue32("monster trick"),
    GetHashValue32("Off Limits"),
};
unsigned int kBoostGaugePieceNames[5][3] = {
    {GetHashValue32("Empty Coil Top"), GetHashValue32("Empty Coil Mid Stacker"), GetHashValue32("Empty Coil Bottom")},
    {GetHashValue32("Empty Stem BG Top"), GetHashValue32("Empty Stem BG Mid Stacker"), GetHashValue32("Empty Stem BG Bottom")},
    {GetHashValue32("White Coil Top"), GetHashValue32("White Coil Mid Stacker"), GetHashValue32("White Coil Bottom")},
    {GetHashValue32("White Stem BG Top"), GetHashValue32("White Stem BG Mid Stacker"), GetHashValue32("White Stem BG Bottom")},
    {GetHashValue32("White Stem Fill Top"), GetHashValue32("White Stem Fill Mid Stacker"), GetHashValue32("White Stem Fill Bottom")},
};

tHUDPictureDB gTextPictDB[10] = {
    {GetHashValue32("x"), GetHashValue32("x NML"), 0, t2Vector(21.0f, 20.0f), t2Vector(0.0f, 0.0f), t2Vector(0.0f, 0.0f)},
    {GetHashValue32("square"), GetHashValue32("square NML"), 0, t2Vector(21.0f, 20.0f), t2Vector(0.0f, 0.0f), t2Vector(0.0f, 0.0f)},
    {GetHashValue32("circle"), GetHashValue32("circle NML"), 0, t2Vector(20.0f, 20.0f), t2Vector(0.0f, 0.0f), t2Vector(0.0f, 0.0f)},
    {GetHashValue32("tri"), GetHashValue32("triangle NML"), 0, t2Vector(21.0f, 20.0f), t2Vector(0.0f, 0.0f), t2Vector(0.0f, 0.0f)},
    {GetHashValue32("l1"), GetHashValue32("bsl1"), 0, t2Vector(28.0f, 16.0f), t2Vector(0.0f, 0.0f), t2Vector(0.0f, 0.0f)},
    {GetHashValue32("l2"), GetHashValue32("bsl2"), 0, t2Vector(28.0f, 16.0f), t2Vector(0.0f, 0.0f), t2Vector(0.0f, 0.0f)},
    {GetHashValue32("r1"), GetHashValue32("bsr1"), 0, t2Vector(28.0f, 16.0f), t2Vector(0.0f, 0.0f), t2Vector(0.0f, 0.0f)},
    {GetHashValue32("r2"), GetHashValue32("bsr2"), 0, t2Vector(28.0f, 16.0f), t2Vector(0.0f, 0.0f), t2Vector(0.0f, 0.0f)},
    {GetHashValue32("skip"), GetHashValue32("x NML"), 0, t2Vector(21.0f, 20.0f), t2Vector(0.0f, 0.0f), t2Vector(0.0f, 0.0f)},
    {0, 0, 0, t2Vector(0.0f, 0.0f), t2Vector(0.0f, 0.0f), t2Vector(0.0f, 0.0f)},
};

t2Vector gHelpLineFontScale(0.7f, 0.7f); // font scale of the help lines
t2Vector gSkipMessageFontScale(0.7f, 0.7f); // font scale of the skip message
// PORT: const, as every user declares it; the PS2 mangling ignores the const, the native one doesn't, and
// a zero-filled stand-in used to satisfy the users instead (invisible menu text).
extern const tARGB kTEXTCOLOR_HIGHLIGHTED_LOCKED(1.0f, 0.65f, 0.65f, 0.65f);
// PORT: const, as every user declares it; the PS2 mangling ignores the const, the native one doesn't, and
// a zero-filled stand-in used to satisfy the users instead (invisible menu text).
extern const tARGB kTEXTCOLOR_HIGHLIGHTED(1.0f, 1.0f, 1.0f, 1.0f);
// PORT: const, as every user declares it; the PS2 mangling ignores the const, the native one doesn't, and
// a zero-filled stand-in used to satisfy the users instead (invisible menu text).
extern const tARGB kTEXTCOLOR_REGULAR_LOCKED(1.0f, 0.3f, 0.3f, 0.3f);
// PORT: const, as every user declares it; the PS2 mangling ignores the const, the native one doesn't, and
// a zero-filled stand-in used to satisfy the users instead (invisible menu text).
extern const tARGB kTEXTCOLOR_REGULAR(1.0f, 0.0f, 0.0f, 0.0f);
// PORT: const, as every user declares it; the PS2 mangling ignores the const, the native one doesn't, and
// a zero-filled stand-in used to satisfy the users instead (invisible menu text).
extern const tARGB kMAPCOLOR_HIGHLIGHTED_LOCKED(1.0f, 1.0f, 1.0f, 1.0f);
// PORT: const, as every user declares it; the PS2 mangling ignores the const, the native one doesn't, and
// a zero-filled stand-in used to satisfy the users instead (invisible menu text).
extern const tARGB kMAPCOLOR_HIGHLIGHTED(1.0f, 1.0f, 1.0f, 1.0f);
// PORT: const, as every user declares it; the PS2 mangling ignores the const, the native one doesn't, and
// a zero-filled stand-in used to satisfy the users instead (invisible menu text).
extern const tARGB kMAPCOLOR_REGULAR_LOCKED(1.0f, 0.0f, 0.0f, 0.0f);
// PORT: const, as every user declares it; the PS2 mangling ignores the const, the native one doesn't, and
// a zero-filled stand-in used to satisfy the users instead (invisible menu text).
extern const tARGB kMAPCOLOR_REGULAR(1.0f, 0.0f, 0.0f, 0.0f);
tARGB D_004C8B68(1.0f, 1.0f, 1.0f, 1.0f);
tARGB D_004C8B78 = cfm_sav::Unknown0;
tARGB D_004C8B88(1.0f, 0.8f, 1.0f, 0.8f);
tARGB D_004C8B98 = cfm_sav::Unknown1;
tARGB D_004C8BA8(1.0f, 1.0f, 0.0f, 0.0f);
tARGB D_004C8BB8 = cfm_sav::Unknown2;

tRadarRiderInfo gRadarRiderInfo[PORT_MAX_RIDERS];
tHUDIcon gRadarIcons[11] = {
    {GetHashValue32("radarline"), 8.0f, 8.0f, 0},
    {GetHashValue32("radar1P ply"), 43.0f, 23.0f, 0},
    {GetHashValue32("radar1P encpu"), 30.0f, 18.0f, 0},
    {GetHashValue32("radar1P enply"), 24.0f, 15.0f, 0},
    {GetHashValue32("offup"), 20.0f, 12.0f, 0},
    {GetHashValue32("chkstart"), 40.0f, 8.0f, 0},
    {GetHashValue32("chkpt"), 40.0f, 8.0f, 0},
    {GetHashValue32("chkstart"), 40.0f, 8.0f, 0},
    {GetHashValue32("radar2P ply"), 17.0f, 24.0f, 0},
    {GetHashValue32("radar2P encpu"), 14.0f, 19.0f, 0},
    {GetHashValue32("radar2P enply"), 14.0f, 19.0f, 0},
};
tARGB kChatSelectedColour(1.0f, 1.0f, 1.0f, 1.0f);

// .data/.sdata/.rodata at this point of the file in retail (the linked build takes it from the asm piece).
int kSimpleOverlayOptions[2] = {0, 0};
// The online pause menu's options while the user may not open the pause menu (PSP name; cOVState_PAUSE_ONLINE reads
// it through $gp).
extern const int gSystemInitiatedPauseMenu[2] = {1, 13}; // PORT: const, as ovstatepause declares it

} // namespace ssx::online::ssx3::game
