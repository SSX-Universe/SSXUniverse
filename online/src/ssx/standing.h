#pragma once

// SSX (2000)'s riders as they stand in its menus (fe: the character's screens): each one's own animations there, played by the
// game's own code (game/animation, game/ai/boarderanim), to be dressed and to wait for a race.
#include "rider_model.h"
#include "ssx/online/outfit.h"

#include <memory>
#include <span>
#include <string>
#include <vector>

namespace ssx::online::ssx1 {

// Which bank has a rider's animations for the menus (game::kAnimationFiles); -1 if they aren't one of this game's.
int MenuBank(const online::Character& character);

// `clips`: that bank, unpacked. Null (with `error`) if it is damaged.
std::unique_ptr<online::Standing> MakeStanding(const online::Character& character, std::vector<u8> clips, std::string* error);

// Whether the game's code can play all of a bank for a rider with these parts: it trusts what it reads. `hair`: a bank that
// moves only hair, and nobody's body.
bool CheckBank(std::span<const u8> bank, const std::vector<RiderParts::Part>& parts, std::string* error, bool hair = false);

}  // namespace ssx::online::ssx1
