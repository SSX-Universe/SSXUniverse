// Copied from SSX Tricky's port (games/tricky/port/game/graphics_model.cpp): a mesh's packet, read without a VU1.
// Changed only to run in SSX Online (// ONLINE:): the reading alone, for the engine to draw.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include <vector>

namespace ssx::online::tricky::game::port::gfx {

struct ModelVertex {
    int16_t pos[3];
    int16_t st[2];
    int16_t normal[3];
};
struct Batch {
    std::vector<ModelVertex> vertices;
    std::vector<int> strips; // vertex counts
};
struct Context {
    std::vector<Batch> batches;
};

// ONLINE: from the chain as the file has it, whose blocks the game puts into one when it loads the course
// (ResolveMeshContextDMA), and never past `size` bytes. False if it isn't laid out as expected.
bool decode(const char* data, size_t size, Context& out);

} // namespace ssx::online::tricky::game::port::gfx
