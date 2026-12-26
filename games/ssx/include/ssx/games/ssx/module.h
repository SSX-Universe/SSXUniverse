#pragma once

// How the launcher runs SSX (2000): its game module (games/ssx/module, built from the decomp by clang), until modules
// describe themselves through the host API.
namespace ssx::games::ssx {

// The module's library name, without the platform's prefix or extension (ssxgame.dll on Windows).
inline constexpr const char* kModuleName = "ssxgame";

}  // namespace ssx::games::ssx
