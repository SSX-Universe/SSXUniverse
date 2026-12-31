#pragma once

#include "ssx/core/types.h"

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ssx::games::tricky {

// For courses that mods bring in a folder of their own (games/common/mod_overlay.h, LevelRules). The game's own code trusts both
// of these files, so what comes from a mod goes through here first.

// Whether a camera file (.cml) is one that the game can use: what is wrong with it, or nothing. Its scripts can name cameras that
// aren't there, as some of the game's own do: the port has another for those (cOfflineObject::find).
std::string CheckCameraFile(std::span<const u8> file);

// The game's list of sound banks (DATA/CONFIG/BANKS.INF) with what `own`, a section as in it, says for the course of that code.
// What it leaves out stays: each of the banks there is one of, and the list of the others (SWAP) as a whole.
std::string MergeBankList(std::string_view game, std::string_view own, const std::string& code, std::vector<std::string>& notes);

}  // namespace ssx::games::tricky
