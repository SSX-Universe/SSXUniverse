#pragma once

// The console packets that the models of the PS2 titles' riders are kept in: DMA chains with VIF codes that unpack one
// batch of skinned triangle strips after another into the vertex unit. SSX Tricky and SSX 3 have the same, but for where
// the matrices start.
//
// From the decomps' render/ps2graphicsman.cpp and their ports, which read them the same way (games/ssx3 and games/tricky,
// port/game/graphics_char.cpp).
#include "ssx/core/types.h"

#include <span>
#include <vector>

namespace ssx::games::common {

struct SkinBatch {
  struct Vertex {
    float uv[2]{};
    u32 matrix = 0;  // of those its track brings
    float normal[3]{}, position[3]{};
  };
  std::vector<u32> strips;  // lengths, one after the other
  std::vector<Vertex> vertices;
};

// Reads the chain at `at`. `firstMatrix`: where the first of the track's matrices goes in the vertex unit's memory. A damaged
// chain gives fewer batches or wrong ones, whose strips may ask for more vertices than there are.
std::vector<SkinBatch> ReadSkinPackets(std::span<const u8> data, size_t at, u32 firstMatrix);

// Where what is at `address` in a PS2 game's memory is in its program file, which is an ELF; 0 if it isn't all in there.
size_t OffsetInProgram(std::span<const u8> program, u32 address, size_t size);

}  // namespace ssx::games::common
