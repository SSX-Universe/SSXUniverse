#pragma once

// How the launcher runs SSX Tricky: its game module (games/tricky/module, built from the decomp by clang), until
// modules describe themselves through the host API.
namespace ssx::games::tricky {

// The module's library name, without the platform's prefix or extension (trickygame.dll on Windows).
inline constexpr const char* kModuleName = "trickygame";

}  // namespace ssx::games::tricky
