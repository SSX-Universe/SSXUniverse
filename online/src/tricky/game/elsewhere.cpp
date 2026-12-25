// What the copied files take from files that aren't here.
#include "common.h"
#include "bx/math3d.h"
#include "math/matrix.h"

namespace ssx::online::tricky::game {

const t4Matrix t4Matrix::Identity(1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1);

// bx/math3d.cpp, as the port has them
void fSinCos(float angle, float* sine, float* cosine)
{
    *sine = sinf(angle);
    *cosine = cosf(angle);
}

} // namespace ssx::online::tricky::game
