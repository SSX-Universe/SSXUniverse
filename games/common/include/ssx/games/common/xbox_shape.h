#pragma once

// Reader for the texture files of the SSX titles on the Xbox (.XSH, "SHPX"): the container of ea_shape.h with the Xbox's kinds of picture.
//
// Ported from SSX-Library by GlitcherOG (GPL-3.0, third_party/SSX-Library):
//   SSX-Library/EATextureLibrary/OldShapeHandler.cs (container, records)
//   SSX-Library/EATextureLibrary/EADecode.cs        (the kinds of picture)
#include "ssx/core/image.h"
#include "ssx/core/types.h"

#include <span>
#include <string>
#include <vector>

namespace ssx::games::common {

struct XboxShape {
  std::string name;  // four letters, or fewer
  Image image;       // empty if it can't be read; alpha up to 255
  bool blocks = false;  // kept as blocks of 4x4 pixels with four colours each (DXT), which smears edges
};

// Every picture, by its number. False only if the container itself can't be read.
bool ReadXboxShapeFile(std::span<const u8> data, std::vector<XboxShape>& out);

}  // namespace ssx::games::common
