#pragma once

// The shapes riders bump into or ride on, which are simpler than what is drawn. Ported from the SSX 3 decomp:
//   world/chunkresolve.cpp and .h (the records), intersect/bxtree.cpp, tree.cpp and runpacki.cpp (trees of balls)
#include "bytes.h"
#include "ssx/online/ground.h"

#include <vector>

namespace ssx::online::ssx3 {

// One shape for each of the model's meshes that has one, in its space and in metres. Their boxes are left to be set.
// Damaged data gives fewer shapes. `starts` is where in the record each of them is.
std::vector<online::SolidShape> ReadSolidShapes(const Bytes& record, std::vector<size_t>* starts = nullptr);

}  // namespace ssx::online::ssx3
