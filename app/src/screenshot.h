#pragma once

#include "ssx/rhi/types.h"

#include <string>

namespace ssx::app {

// Writes a captured frame as a PNG. Returns false on failure.
bool WritePng(const std::string& path, const rhi::ImageData& image);

}  // namespace ssx::app
