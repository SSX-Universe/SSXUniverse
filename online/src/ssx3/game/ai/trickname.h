// Copied from SSX 3 (the decomp's src/ai/trickname.h).
#ifndef AI_TRICKNAME_H
#define AI_TRICKNAME_H

namespace ssx::online::ssx3::game {

// A trick's name, packed into one bit field per part (narrower than the PSP build's 12 bytes). Size 0x8.
struct tTrickNameDef {
    unsigned int rail : 3;
    unsigned int railSpin : 4;
    unsigned int takeoff : 3;
    unsigned int orient : 2;
    unsigned int spin : 4;
    unsigned int reps : 3;
    unsigned int flip : 3;
    unsigned int special : 6;
    unsigned int postSpin : 4;
    unsigned int uberGrind : 3;
    unsigned int grab : 7;
    unsigned int toLate : 1;
    unsigned int lateGrab : 7;
    unsigned int handplant : 2;
    unsigned int press : 4;
    unsigned int land : 3;
    unsigned int monster : 5;
};

// A named "monster" trick: the parts a trick needs to count as it, and its points. Size 0x10.
struct tMonsterTrick {
    /* 0x0 */ int monster;
    /* 0x4 */ int points;
    /* 0x8 */ unsigned char orient;
    /* 0x9 */ unsigned char spin;
    /* 0xA */ unsigned char reps;
    /* 0xB */ unsigned char flip;
    /* 0xC */ unsigned char postSpin;
    /* 0xD */ unsigned char grab;
    /* 0xE */ unsigned char lateGrab;
};

// The display string of each value of each part of a trick name (PSP names), in address order.
extern const char* gStrTrickNameTakeoff[];
extern const char* gStrTrickNameOrient[];
extern const char* gStrTrickNameSpin[];
extern const char* gStrTrickNameReps[];
extern const char* gStrTrickNameFlip[];
extern const char* gStrTrickNameSpecial[];
extern const char* gStrTrickNamePostspin[];
extern const char* gStrTrickNameLand[];
extern const char* gStrTrickNameRail[];
extern const char* gStrTrickNameRailspin[];
extern const char* gStrTrickNameGrab[];
// A grab's trick name (unnamed).
const char* getGrabTrickName(int grab);
extern const char* gStrTrickNameUberGrind[];
extern const char* gStrTrickNameHandplant[];
extern const char* gStrTrickNamePress[];
extern const char* gStrTrickNameMonster[];
extern const char* gStrTrickNameTolate[2];

// Writes a trick name into a buffer of the given size.
void gGenTrickName(char* name, const tTrickNameDef* trick, int size);
// Writes the name of the trick that a monster trick requires; an empty string for an unknown id.
void gGenMonsterTrickReqName(char* name, int id, int size);

} // namespace ssx::online::ssx3::game

#endif /* AI_TRICKNAME_H */
