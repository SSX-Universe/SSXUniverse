// Copied from SSX 3 (the decomp's src/ui/uistatestack.h).
#ifndef UI_UISTATESTACK_H
#define UI_UISTATESTACK_H

#include "fe/hudgraphics.h"
#include "ui/uimenu.h"

namespace ssx::online::ssx3::game {

class cUIState;

// The stack of active UI states. Size 0x38. Only the methods used by decompiled code are declared.
class cUIStateStack {
public:
    bool updateLoop(); // PSP name; true when it should run again
    void update();
    void render2D();
    void render3D(); // PSP name; empty
    ~cUIStateStack();
    cUIState* pop(int count);
    cUIState* popToStateInclusive();
    cUIState* popToFloor(); // PSP name
    void suspendState(cUIState* state); // unnamed
    cUIState* getCurrentState();
    // True when a non-explicit state on the stack is in the mode.
    bool checkForState(char mode);
    // Re-shows and restarts the first non-explicit state in the mode.
    bool enableState(char mode);
    void destroyStates();
    void purgeNormalStates();
    cUIState* findState(unsigned int hashName);
    void setVisibleToChain(cUIState* state, bool visible, bool includeLast);
    void push(cUIState* state);
    void pushSpecial(cUIState* state, bool enabled, bool pendingDelete);
    void pushCheck(cUIState* state);
    void pushExplicit(cUIState* state);
    void pushPopup(cUIState* state);
    // Unnamed (see docs/unnamed_symbols.md): walks back from the top of the stack.
    cUIState* popToState();
    cUIState* getTopState(); // unnamed

    /* 0x00 */ cList mStack;
    /* 0x1C */ cList mExplicitStack;
};

} // namespace ssx::online::ssx3::game

#endif /* UI_UISTATESTACK_H */
