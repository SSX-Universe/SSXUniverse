// Copied from SSX 3 (the decomp's src/render/visualeffect.h).
#ifndef RENDER_VISUALEFFECT_H
#define RENDER_VISUALEFFECT_H

// Inline methods have out-of-line copies in src/inline units (#pragma implementation).

#include "common.h"

namespace ssx::online::ssx3::game {

class cVisualEffect {
public:
    // Retail vtable at 0x00488680; the PSP build's base of the visual effects.
    virtual ~cVisualEffect() {}
    virtual void update();
    virtual void render();
    virtual void deferredRender();
};

// Inline bodies (their out-of-line copies are in inline/visualeffect_2F7BF0).
inline void cVisualEffect::update() {}

inline void cVisualEffect::render() {}

inline void cVisualEffect::deferredRender() {}

} // namespace ssx::online::ssx3::game

#endif /* RENDER_VISUALEFFECT_H */
