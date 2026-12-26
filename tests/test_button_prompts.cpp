// The pictures of controllers' buttons (engine/render), and what stands on the keyboard's (app).
#include "test_framework.h"

#include "../app/src/button_prompts.h"
#include "ssx/render/button_pictures.h"

#include <fstream>
#include <iterator>
#include <set>
#include <vector>

using namespace ssx;
using render::ButtonSet;
using render::PromptButton;

namespace {

std::vector<u8> Font() {
  std::ifstream file(std::string(SSX_ASSETS_DIR) + "/fonts/BarlowCondensed-Bold.ttf", std::ios::binary);
  return std::vector<u8>((std::istreambuf_iterator<char>(file)), {});
}

}  // namespace

SSX_TEST(EveryButtonHasAPictureInEverySet) {
  const std::vector<u8> font = Font();
  CHECK(!font.empty());
  for (int set = 1; set < static_cast<int>(ButtonSet::Count); ++set) {
    for (size_t b = 0; b < render::kPromptButtonCount; ++b) {
      for (const u32 width : {128u, 224u}) {
        const Image image = render::DrawButtonPicture(static_cast<ButtonSet>(set), static_cast<PromptButton>(b), width, 128, font, "Space");
        if (static_cast<ButtonSet>(set) == ButtonSet::GameCube && static_cast<PromptButton>(b) == PromptButton::Back) {
          CHECK(image.rgba.empty());
          continue;
        }
        CHECK_EQ(image.width, width);
        CHECK_EQ(image.height, 128u);
        size_t solid = 0;
        bool edgeClear = true;  // games stretch the outermost pixels over what a picture doesn't fill
        for (u32 y = 0; y < image.height; ++y) {
          for (u32 x = 0; x < image.width; ++x) {
            const u8 a = image.rgba[(static_cast<size_t>(y) * image.width + x) * 4 + 3];
            if (a == 255) ++solid;
            if ((x == 0 || y == 0 || x + 1 == image.width || y + 1 == image.height) && a != 0) edgeClear = false;
          }
        }
        CHECK(solid > 1500);
        CHECK(edgeClear);
      }
    }
  }
}

SSX_TEST(ButtonPicturesNeedASetAndASize) {
  const std::vector<u8> font = Font();
  CHECK(render::DrawButtonPicture(ButtonSet::Original, PromptButton::South, 64, 64, font).rgba.empty());
  CHECK(render::DrawButtonPicture(ButtonSet::Xbox, PromptButton::Count, 64, 64, font).rgba.empty());
  CHECK(render::DrawButtonPicture(ButtonSet::Xbox, PromptButton::South, 0, 64, font).rgba.empty());
  // Tiny, or without a font: a picture all the same, only without its letter.
  CHECK_EQ(render::DrawButtonPicture(ButtonSet::Xbox, PromptButton::South, 1, 1, {}).rgba.size(), static_cast<size_t>(4));
}

SSX_TEST(KeysAreLabelledAsBound) {
  using platform::Key;
  const render::KeyLabels labels = app::LabelKeys({{Key::Space, "south"}, {Key::Backspace, "north"}, {Key::Up, "up"}, {Key::Down, "down"},
                                                   {Key::Left, "left"}, {Key::Right, "right"}, {Key::W, "left_stick_up"}, {Key::A, "left_stick_left"},
                                                   {Key::S, "left_stick_down"}, {Key::D, "left_stick_right"}});
  const auto of = [&](PromptButton b) { return labels[static_cast<size_t>(b)]; };
  CHECK(of(PromptButton::South) == "Space");
  CHECK(of(PromptButton::North) == "Backspace");
  CHECK(of(PromptButton::DPad) == "Up Arrow\tLeft Arrow\tDown Arrow\tRight Arrow");
  CHECK(of(PromptButton::LeftStick) == "W\tA\tS\tD");
  CHECK(of(PromptButton::RightStick) == "\t\t\t");
  CHECK(of(PromptButton::East).empty());
}

// Keys can be bound to anything, so each needs a picture that isn't another's. The mouse's have theirs too.
SSX_TEST(EveryKeyHasAPictureOfItsOwn) {
  const std::vector<u8> font = Font();
  std::vector<std::string> names = {"Left Mouse", "Right Mouse", "Middle Mouse", "Mouse 4", "Mouse 5", "Wheel Up", "Wheel Down", "Mouse"};
  for (int k = 1; k < static_cast<int>(platform::Key::Count); ++k) names.push_back(platform::KeyLabel(static_cast<platform::Key>(k)));
  std::set<std::vector<u8>> seen;
  for (const std::string& name : names) {
    const Image image = render::DrawButtonPicture(ButtonSet::Keyboard, PromptButton::South, 64, 64, font, name);
    CHECK(seen.insert(image.rgba).second);
  }
  CHECK_EQ(seen.size(), names.size());
}
