// Copied from SSX 3 (the decomp's src/fe/ovstateeventresults.h and src/fe/ovstates.h). Changed by hand, see the .cpp.
#ifndef FE_OVSTATEEVENTRESULTS_H
#define FE_OVSTATEEVENTRESULTS_H

#include "fe/hudworld.h"

namespace ssx::online::ssx3::game {

// What can be picked after a race: the numbers of kOverlayOptionLabelNames that mean something here.
enum {
    kOVOPTION_LOBBY = 3, // ONLINE: in place of the next event
    kOVOPTION_RESTART = 5,
    kOVOPTION_QUIT = 8,
};

// An overlay (in-game menu) state (fe/ovstates.h).
class cOVState : public cUIState {
public:
    virtual ~cOVState() {}
    cOVState(cUIEngine* engine) : cUIState(engine) {}
    void triggerTextFade(const char* pTextName, const char* pAnimName);
};

// The standings after the race.
class cOVState_FINAL_STANDINGS : public cOVState {
public:
    cOVState_FINAL_STANDINGS(cUIEngine* engine) : cOVState(engine) {}
    virtual void onUpdate();
    virtual void onGainFocus(cUIState* previous);
    virtual void onCreateScreen();
    virtual void onWidgetCreate(cUIThing* thing);
    virtual int onWidgetMenu(cUIMenu* menu, unsigned int event, unsigned int index);
    virtual void onWidgetEvent(cUIThing* thing, unsigned int event);
    virtual bool onGainTransition(bool);

    void fillIn(); // ONLINE: again whenever something has changed, as others may still be riding

    int Unknown9C; // 1 once the screen is up; onGainTransition clears it
    tHUDResults Shown;
    int MyRow = 0; // which pulses, from 1; 0 for none yet
    tARGB RowColour;
};

// The time and the place, right after the finish.
class cOVState_RACE_FINISHOV : public cOVState {
public:
    cOVState_RACE_FINISHOV(cUIEngine* engine) : cOVState(engine) {}
    virtual void onCreateScreen();
    virtual void onUpdate();
    virtual void onWidgetEvent(cUIThing* thing, unsigned int event);
    virtual int onWidgetMenu(cUIMenu* menu, unsigned int event, unsigned int index);

    float Unknown9C; // seconds since the screen opened
    bool Done = false; // ONLINE: that the standings are next
};

} // namespace ssx::online::ssx3::game

#endif /* FE_OVSTATEEVENTRESULTS_H */
