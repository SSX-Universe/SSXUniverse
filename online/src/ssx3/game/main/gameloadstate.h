// Copied from SSX 3 (the decomp's src/main/gameloadstate.h): the loading screen of a quick-play event. Changed by hand: what is
// loaded comes from HUDWorld->Load, and the screen for two players and what only their career has is left out.
#ifndef MAIN_GAMELOADSTATE_H
#define MAIN_GAMELOADSTATE_H

#include "fe/hudworld.h"

namespace ssx::online::ssx3::game {

struct tHUDLoad {
    enum { kLongest = 100 };
    int Mode = kGAMEMODE_RACE;
    int Difficulty = -1; // 0 to 2, below that for unknown
    int Percent = 0;
    int Picture = -1; // of the course
    unsigned short Location[kLongest] = {}, Drop[kLongest] = {}, Length[kLongest] = {}, Rider[kLongest] = {};
};

class cGameLoadState : public cUIState {
public:
    cGameLoadState(cUIEngine* engine) : cUIState(engine) {}
    virtual void onCreateScreen();
    void showLoading(bool shown); // ONLINE: that it loads, which gives way to what else there is to wait for
    void showPercent(); // the original's onGainTransition, which it shows it in once
    virtual void onWidgetCreate(cUIThing* widget) { widgetCreateQP(widget); }
    void widgetCreateQP(cUIThing* widget);
};

} // namespace ssx::online::ssx3::game

#endif /* MAIN_GAMELOADSTATE_H */
