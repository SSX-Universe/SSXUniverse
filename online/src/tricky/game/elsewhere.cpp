// What the copied files take from files that aren't here.
#include "ssx/core/same_math.h"
#include "common.h"
#include "bx/math3d.h"
#include "math/matrix.h"
#include "math/matrix3.h"

namespace ssx::online::tricky::game {

const t3Matrix t3Matrix::Identity(1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f);
const t4Matrix t4Matrix::Identity(1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1);

// bx/math3d.cpp, as the port has them
void fSinCos(float angle, float* sine, float* cosine)
{
    *sine = ssx::same::Sin(angle);
    *cosine = ssx::same::Cos(angle);
}

} // namespace ssx::online::tricky::game
