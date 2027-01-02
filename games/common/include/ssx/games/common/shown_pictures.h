#pragma once

// What SSX Online shows in place of the games' textures: the pictures of texture packs that are on in its own list of mods. The
// one thing here that everybody shares: textures are read in dozens of places, each for a purpose of its own, and all of them
// go by it without having to be told. It knows a texture by its pixels alone, so it can't change anything else, and whatever
// works something out from a texture still has the game's (Image::detail).
#include "ssx/core/image.h"
#include "ssx/core/types.h"

#include <future>
#include <memory>
#include <string>
#include <unordered_map>

namespace ssx::games::common {

// By PictureKey: the file, or its part of one (platform::PartReader). A PNG, or BC7 as packs for PCSX2 have it, whose alpha is
// the PS2's.
struct ShownPicture {
  std::string place;  // empty: none
  int white = 255;    // what its white is to be, as the game has it; for a PNG alone
};
using ShownPictures = std::unordered_map<u64, ShownPicture>;

// Takes the place of what there was, for what is read from now on. It may still be on its way.
void SetShownPictures(std::shared_future<std::shared_ptr<const ShownPictures>> pictures);
// Until it is there, but no longer than so many seconds, for who is on a thread of its own: a race should have them from the start.
void WaitForShownPictures(double seconds);

bool HasShownPictures();  // any at all, by now
// The file for a texture with these pixels, if there is one. Never waits.
ShownPicture ShownPlace(const Image& image, bool storedAlpha);
// Reads that into `image.detail`.
void ShowDetail(Image& image, bool storedAlpha);
// While there is one, what this thread has ShowDetail do is only looked up, and read when it is wanted (DetailedPicture::later);
// looked up only then as well if there is no telling yet.
class DetailLater {
public:
  DetailLater();
  ~DetailLater();
  DetailLater(const DetailLater&) = delete;
  DetailLater& operator=(const DetailLater&) = delete;

private:
  const bool before_;
};

}  // namespace ssx::games::common
