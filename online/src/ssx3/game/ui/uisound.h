// Copied from SSX 3 (the decomp's src/ui/uisound.h).
#ifndef UI_UISOUND_H
#define UI_UISOUND_H

#include "fe/hudgraphics.h"

namespace ssx::online::ssx3::game {

// How the UI plays its sounds. Virtual order from the PSP build; no data.
class cUISoundInterface {
public:
    cUISoundInterface() {}
    virtual ~cUISoundInterface() {}
    virtual void playSound(int sound) {}
    virtual void soundInitialize() {}
    virtual void soundShutdown() {}
};

extern cUISoundInterface gUISoundNull; // the silent default sound interface

} // namespace ssx::online::ssx3::game

#endif /* UI_UISOUND_H */
