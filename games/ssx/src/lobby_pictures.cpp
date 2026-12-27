#include "lobby_pictures.h"

#include "ssx/core/image.h"
#include "ssx/core/log.h"
#include "ssx/games/common/art.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/games/ssx/events.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <format>
#include <string>
#include <string_view>
#include <vector>

namespace ssx::games::ssx {
namespace {

// The loading screens and the riders' pages, DATA/TEXTURES/<name>.SSH: one picture of 512 by 512 each, which the game
// stretches over its whole 4:3 screen, so it is a third wider than it is kept.
constexpr u32 kScreen = 512;

struct Cut {
  const char* key;   // EventCourse::code or EventCharacter::artKey
  const char* file;
  Rect part;
};
// A photo of the course is on the right, fading out to the left, with its name above and a ring over the corner.
constexpr float kPhotoX = 176, kPhotoY = 124, kPhotoWidth = 300, kPhotoHeight = 256;
const Rect kPhoto(kPhotoX, kPhotoY, kPhotoWidth, kPhotoHeight);
const Cut kCourses[] = {
    {"snow", "SNOW", kPhoto}, {"elysium", "ELYS", kPhoto}, {"mesa", "MESA", kPhoto}, {"merquery", "MERQ", kPhoto},
    {"megaplex", "MEGA", kPhoto}, {"aloha", "ICEJ", kPhoto}, {"pipe", "PIPE", kPhoto}, {"untrack", "UNTR", kPhoto},
};
// The riders stand on the left, each at another place: their upper half, beside their name and what is told of them.
constexpr float kWidth = 150, kHeight = 200;  // square on the screen
const Cut kRiders[] = {
    {"hiro", "HIRO", Rect(38, 118, kWidth, kHeight)},   {"kaori", "KAORI", Rect(64, 104, kWidth, kHeight)},
    {"jurgen", "JURGEN", Rect(66, 84, kWidth, kHeight)}, {"mac", "MAC", Rect(76, 132, kWidth, kHeight)},
    {"moby", "MOBY", Rect(14, 116, kWidth, kHeight)},   {"zoe", "ZOE", Rect(50, 116, kWidth, kHeight)},
    {"jp", "JP", Rect(50, 92, kWidth, kHeight)},         {"elise", "ELISE", Rect(44, 78, kWidth, kHeight)},
};

Image ReadCut(install::ImportContext& ctx, const Cut& cut) {
  const vfs::IsoEntry* entry = ctx.image.Find(std::format("DATA/TEXTURES/{}.SSH", cut.file));
  std::vector<u8> bytes;
  std::vector<common::ShapeImage> shapes;
  if (!entry || entry->size > (4u << 20) || !ctx.image.ReadFile(*entry, bytes) || !common::ReadShapeFile(bytes, shapes) || shapes.empty()) return {};
  Image& screen = shapes.front().image;
  if (screen.width != kScreen || screen.height != kScreen) return {};
  common::MakeOpaque(screen);
  const Image part = common::CropVisible(screen, cut.part, 0.0f);
  return common::StretchAcross(part, part.width * 4 / 3);
}

}  // namespace

void MakeLobbyPictures(install::ImportContext& ctx) {
  size_t written = 0;
  const auto make = [&](const char* folder, const auto& cuts) {
    const std::string dir = platform::JoinPath(ctx.artDir, folder);
    if (!platform::CreateDirectories(dir)) {
      log::Warn("SSX: could not create the folder {}", folder);
      return;
    }
    for (const Cut& cut : cuts) {
      const Image picture = ReadCut(ctx, cut);
      const std::vector<u8> tga = picture.Empty() ? std::vector<u8>{} : EncodeTga(picture);
      if (!tga.empty() && platform::WriteFile(platform::JoinPath(dir, std::string(cut.key) + ".tga"), std::string_view(reinterpret_cast<const char*>(tga.data()), tga.size()))) ++written;
      else log::Warn("SSX: no picture of {}", cut.key);
    }
  };
  make(install::kArtCoursesDir, kCourses);
  make(install::kArtCharactersDir, kRiders);
  log::Info("SSX: made {} pictures of riders and courses", written);
}

}  // namespace ssx::games::ssx
