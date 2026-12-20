// Copied from SSX 3 (the decomp's src/ai/motion/staticmotion.cpp).
#include "common.h"
#include "ai/motion/staticmotion.h"

namespace ssx::online::ssx3::game {

void cStaticMotion::step()
{
    updateOrientationImplicit();
}

void cStaticMotion::resolve()
{
}

} // namespace ssx::online::ssx3::game
