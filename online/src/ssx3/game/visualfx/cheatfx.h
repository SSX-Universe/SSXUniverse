// Copied from SSX 3 (the decomp's src/visualfx/cheatfx.h). ONLINE: without the button code that turned it on.
#ifndef VISUALFX_CHEATFX_H
#define VISUALFX_CHEATFX_H

#include "common.h"
#include "ai/rider.h"

namespace ssx::online::ssx3::game {

// The cheat effects (PSP name): the hidden Ultra Uber. One of cRiderHandler's bases.
class cCheatFX : virtual public cRider {
public:
    void reset() {}
    void update();
    void render() {}
    void setCheatInput(int) {}
};

} // namespace ssx::online::ssx3::game

#endif /* VISUALFX_CHEATFX_H */
