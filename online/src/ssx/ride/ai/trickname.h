// Copied from SSX (2000)'s decomp (ai/trickname.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE1_AI_TRICKNAME_H
#define RIDE1_AI_TRICKNAME_H

#include "riding.h"

namespace ssx::online::ssx1::ride {
// Started from the SSX Tricky decomp (GlitcherOG/SSXTrickyDecomp, commit 14b0829). This game's matching functions check
// the members that they use; the others may still be Tricky's.

// The parts of a trick's name, by the texts of this game's tables (gStrTrickNameTakeoff and the others in
// ai/ridermetrix). The types and the names are SSX Tricky's.
enum eTrickNameTakeoff {
    kTakeoff_None = 0, kTakeoff_Switch, kTakeoff_RailTo, kTakeoff_RailToSwitch,
};
enum eTrickNameOrient {
    kOrient_None = 0, kOrient_FS, kOrient_BS,
};
enum eTrickNameFlip {
    kFlip_None = 0, kFlip_Front, kFlip_Back, kFlip_Rodeo, kFlip_Misty,
};
enum eTrickNameLand {
    kLand_None = 0, kLand_Air, kLand_ToFakie, kLand_ToRail,
};
enum { kSpecial_FullOn = 6, kSpecial_TrippedOut = 25, kSpecial_Montezuma = 31, kSpecial_Unnamed = 92 }; // "???": more spins or flips than the tables of specials have
// Each grab and, after it, its tweaked form; Combo stands for three or more. Not SSX Tricky's order.
enum eTrickNameGrab {
    kGrab_None = 0, kGrab_CanadianBacon, kGrab_CanadianBackBacon, kGrab_ChickenSalad, kGrab_RubberChickenSalad,
    kGrab_Crail, kGrab_HolyCrail, kGrab_Cross, kGrab_CrossTheRoad, kGrab_Experimental, kGrab_UnethicalExperimental,
    kGrab_FlyingSquirrel, kGrab_SkinnedFlyingSquirrel, kGrab_Iguana, kGrab_IguanaKabob, kGrab_Indy, kGrab_SinfulIndy,
    kGrab_Japan, kGrab_MadeInJapan, kGrab_Lein, kGrab_MeanLein, kGrab_Melancholy, kGrab_GleefulMelancholy,
    kGrab_Method, kGrab_MethodMadness, kGrab_Mute, kGrab_Mutation, kGrab_Nosegrab, kGrab_Nosebleed, kGrab_Nuclear,
    kGrab_NuclearReactor, kGrab_RoastBeef, kGrab_RoastBeefJerky, kGrab_Rocket, kGrab_RocketBooster, kGrab_Seatbelt,
    kGrab_BuckledSeatbelt, kGrab_Skunk, kGrab_FunkySkunk, kGrab_Slob, kGrab_TotalSlob, kGrab_Spaghetti,
    kGrab_MeatballedSpaghetti, kGrab_Stiffy, kGrab_IffyStiffy, kGrab_Stalefish, kGrab_FiletOStalefish,
    kGrab_Stalemaskey, kGrab_FreshStalemaskey, kGrab_SwissCheese, kGrab_RipeSwissCheese, kGrab_Tailgrab,
    kGrab_TailWag, kGrab_Combo,
};

// The parts of a trick's name, each an index into its own string table. Class and member names are SSX 3's; the
// layout and the table each member picks from are Tricky's (gGenTrickName). Size 0x8.
struct tTrickNameDef {
    unsigned int special : 8;
    unsigned int grab : 8;
    unsigned int lateGrab : 8;
    unsigned int spin : 4;
    unsigned int postSpin : 4;
    unsigned int monster : 4;
    unsigned int railSpin : 4;
    unsigned int flip : 4;
    unsigned int rail : 4;
    unsigned int takeoff : 4;
    unsigned int land : 4;
    unsigned int reps : 3;
    unsigned int orient : 3;
    unsigned int toLate : 2;
};

void gGenTrickName(char* destBuf, const tTrickNameDef* name);
} // namespace ssx::online::ssx1::ride

#endif /* RIDE1_AI_TRICKNAME_H */
