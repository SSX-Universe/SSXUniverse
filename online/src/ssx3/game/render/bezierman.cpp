// Copied from SSX 3 (the decomp's src/render/bezierman.cpp).
#include "common.h"
#include "render/bezierman.h"
#include "render/ps2bezierman.h"

namespace ssx::online::ssx3::game {

cBezierMan::cBezierMan()
{
    TheBezierMan = this;
}

cBezierMan::~cBezierMan()
{
    TheBezierMan = 0;
}

} // namespace ssx::online::ssx3::game
