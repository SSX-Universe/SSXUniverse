#pragma once

// How the launcher runs SSX 3: its game module (games/ssx3/module, built from the decomp by clang), until modules
// describe themselves through the host API.
namespace ssx::games::ssx3 {

// The module's library name, without the platform's prefix or extension (ssx3game.dll on Windows).
inline constexpr const char* kModuleName = "ssx3game";
// The decomp keeps pointers in 32 bits: the module is linked at SSX_LOW_MODULE_BASE and needs the low window
// (host_api.h).
inline constexpr bool kModuleNeedsLowMemory = true;

}  // namespace ssx::games::ssx3
