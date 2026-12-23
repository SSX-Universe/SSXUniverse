#pragma once

// SSX 3's equipment screen (the decomp's fe/festatecharequip.cpp) for SSX Online: the lists of what a rider can wear, and
// how they stand there meanwhile. Everything is theirs already, as SSX Online has no shop and no money.
#include "animations.h"
#include "outfit.h"
#include "ssx/online/outfit.h"

#include <memory>
#include <string>
#include <vector>

namespace ssx::online::ssx3 {

std::unique_ptr<online::Wardrobe> MakeWardrobe(Clothes clothes, int rider, const UberChoices& ubers, const std::string& filesDir, std::vector<Image> pictures, const std::vector<std::string>& pictureNames);

// `clips` is the front end's unpacked animation file; `light` the light there is on them;
// `pictures` ThrownPictures, for who wears something that burns.
std::unique_ptr<online::Standing> MakeStanding(const RiderMoves& rider, std::vector<u8> clips, std::span<const u8> program, const online::LightAround& light, std::vector<Image> pictures);

}  // namespace ssx::online::ssx3
