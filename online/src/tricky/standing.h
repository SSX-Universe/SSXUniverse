#pragma once

// SSX Tricky's riders as they stand in its menus (fe/fe3dcharacter.cpp): the front end's animations of them, played by the
// game's own code (game/ai/boarderanim, game/animation/skelsequence), to be dressed and to wait for a race.
#include "riders.h"
#include "ssx/core/types.h"
#include "ssx/online/figure.h"
#include "ssx/online/outfit.h"

#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ssx::online::tricky {

// `clips`: the front end's bank of animations (feanim.afl), unpacked. Null (with `error`) if they are damaged or the character
// isn't one of this game's as it loaded them.
std::unique_ptr<online::Standing> MakeStanding(const online::Character& character, std::vector<u8> clips, std::string* error);

// The light on somebody in the game's menus, bright on who is looked at. It hangs on the camera, which looks `ahead`, as
// pictures of the game show (its code gives the directions as the camera sees them).
LightAround MenuLight(bool bright, Vec3 right, Vec3 up, Vec3 ahead);

// Whether the game's code can play the animations called `names` for a rider with these joints: it trusts what it reads.
bool CheckClips(std::span<const u8> clips, const std::vector<RiderJoints::Part>& parts, std::span<const std::string> names, std::string* error);
// The same for all animations of a bank.
bool CheckBank(std::span<const u8> bank, const std::vector<RiderJoints::Part>& parts, std::string* error);

}  // namespace ssx::online::tricky
