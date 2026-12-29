#pragma once

// SSX 3's equipment screen (the decomp's fe/festatecharequip.cpp) for SSX Online: the lists of what a rider can wear, and
// how they stand there meanwhile. Everything is theirs already, as SSX Online has no shop and no money.
#include "animations.h"
#include "outfit.h"
#include "../more_boards.h"
#include "ssx/online/outfit.h"

#include <memory>
#include <string>
#include <vector>

namespace ssx::online::ssx3 {

std::unique_ptr<online::Wardrobe> MakeWardrobe(Clothes clothes, int rider, const UberChoices& ubers, const std::string& filesDir, std::vector<Image> pictures, const std::vector<std::string>& pictureNames,
                                               online::OtherBoard board, online::MoreBoards more, std::vector<online::ModOutfit> mods, const std::vector<std::string>& looks);
// The clothes alone, to choose which to paint (Content::OpenClothes); `painted`: which that is already, or -1.
std::unique_ptr<online::Wardrobe> MakeClothesList(Clothes clothes, i32 painted, const std::string& filesDir, std::vector<Image> pictures, const std::vector<std::string>& pictureNames);

// What a rider does in the gondola in one of the game's scenes of riding up in it, over and over.
struct GondolaScene {
  std::vector<u8> clips;  // its unpacked animation file
  int clip = 0;           // the one in it
  online::Vec3 at;        // where the scene has them: from the middle of the cabin, on its floor (m)
  float turn = 0.0f;      // degrees
  // One that is seen through the windows from inside: where it goes on is moved by `by` from `from` seconds into it.
  struct Move {
    float from = 0.0f;
    online::Vec3 by;
  };
  std::vector<Move> outside;
  bool board = false;            // whether it does something with the board; it is out of sight otherwise
};

// `clips` is the front end's unpacked animation file; `size` how large they are while they wait; `light` the light there is on them;
// `pictures` ThrownPictures, for who wears something that burns; `boardLists` the wardrobe's lists within the one of boards.
inline constexpr i32 kBoards = 3;  // that one, in which the board comes into the picture (gEquipCameraFolder)
std::unique_ptr<online::Standing> MakeStanding(const RiderMoves& rider, std::vector<u8> clips, std::vector<GondolaScene> scenes, float size, std::span<const u8> program, const online::LightAround& light, std::vector<Image> pictures,
                                               std::shared_ptr<const online::Figure> finer, std::vector<i32> boardLists);

}  // namespace ssx::online::ssx3
