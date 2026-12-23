#pragma once

// Loads an SSX 3 rider from the player's install: what they wear, put on one skeleton, and the animations they move by.
#include "ssx/online/figure.h"
#include "ssx/online/outfit.h"

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace ssx::online::ssx3 {

// By the rider's key, such as "zoe" (EventCharacter::artKey). False (with `error`) if there is none, or a file can't be read.
// `outfit` is a Clothes::Text; one that can't be worn gives the usual clothes.
bool LoadRider(const std::string& filesDir, std::string_view key, std::string_view outfit, online::Character& out, std::string* error);

// What they have to choose from, with `outfit` on. Null (with `error`) for who has nothing else to wear.
std::unique_ptr<online::Wardrobe> OpenWardrobe(const std::string& filesDir, std::string_view key, std::string_view outfit, std::string* error);

// Has a rider that this read stand as in the game's equipment screen. `light` is the light there is on them.
std::unique_ptr<online::Standing> StandRider(const std::string& filesDir, const online::Character& rider, const online::LightAround& light, std::string* error);
// The pictures of what riders throw up and what burns on them, by the game's numbers for its effect textures (its table in
// visualfx/boardtrailfx.cpp): only those that are used, the rest are empty.
std::vector<Image> ThrownPictures(const std::string& filesDir);
// The name of that light in the game's table, by the rider's number there (cFERider::render).
std::string_view FrontEndLight(const online::Character& rider);

}  // namespace ssx::online::ssx3
