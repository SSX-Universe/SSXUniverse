#pragma once

#include <string>

namespace ssx::games::common {

// Mods made for SSX Mod Manager (github.com/GlitcherOG/SSXModManager; its ModSystem/ModInfo.cs and ModZipFolder.cs say what is in
// them): a zip or a folder with ModInfo.json, whose files lie over the unpacked game or go where ModInstructions.txt says.
enum class ManagerMod { NotOne, Converted, Refused };

// Writes such a mod to `zip` as one of ours (docs/plans/mod-format.md). What is for the PCSX2 emulator is left out. Refused says
// why in `error`, for the player, and may leave a part of a zip behind.
ManagerMod ConvertManagerMod(const std::string& path, const std::string& zip, std::string& error);

}  // namespace ssx::games::common
