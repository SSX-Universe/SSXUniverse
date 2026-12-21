// Copied from SSX 3 (the decomp's src/inline/nash_328360.cpp).
#include "common.h"
#include "intersect/nash.h"

namespace ssx::online::ssx3::game {

// The cell's bounds are widened by 0.2 cells on each side. The last tests compare the box's minimum with the
// cell's upper bounds, as retail does.
int nash::CellKey::iscrossingbox(const tBoundBox& box) const
{
    float size = ipow2f(level);
    if (box.MaxPoint.x < (x - 0.2f) * size) {
        return 1;
    }
    if (box.MaxPoint.y < (y - 0.2f) * size) {
        return 1;
    }
    if (box.MaxPoint.z < (z - 0.2f) * size) {
        return 1;
    }
    float hiX = ((x + 1) + 0.2f) * size;
    if (hiX < box.MinPoint.x) {
        return 1;
    }
    float hiY = ((y + 1) + 0.2f) * size;
    if (hiY < box.MinPoint.y) {
        return 1;
    }
    float hiZ = ((z + 1) + 0.2f) * size;
    if (hiZ < box.MinPoint.z) {
        return 1;
    }
    if (hiX < box.MaxPoint.x) {
        return 2;
    }
    if (hiY < box.MaxPoint.y) {
        return 2;
    }
    if (hiZ < box.MaxPoint.z) {
        return 2;
    }
    if (box.MinPoint.x < hiX) {
        return 2;
    }
    if (box.MinPoint.y < hiY) {
        return 2;
    }
    // Retail tests y a second time here (probably meant to be z).
    if (box.MinPoint.y < hiY) {
        return 2;
    }
    return 0;
}

} // namespace ssx::online::ssx3::game
