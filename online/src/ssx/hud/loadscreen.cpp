// The loading screen before a race, copied from SSX (2000)'s decomp (main/loadmodules.cpp): the screen of a course over the one
// that all of them share, in one class. Changed only to run in SSX Online (// ONLINE:); what reads the pictures and the tips,
// at the end, is ours.
#include "loadscreen.h"

#include "hudworld.h"
#include "textblock.h"

#include "ssx/core/image.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/online/content_id.h"
#include "ssx/online/course_build.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <random>

namespace ssx::online::ssx1::hud {

class cTrackLoad {
public:
    void show();
    void draw();
    void drawBackground();
    void drawTurningPicture(float angle);

    cFont* Font = 0;
    cFont* TitleFont = 0; // ONLINE: for the name of another game's course, which the game's own pictures have painted in
    int Texture = -1, Background = -1;
    float Seconds = 0.0f, Fade = 1.0f;
    cTextBlock Text;
    unsigned short Course[kTextSize] = {}; // ONLINE: empty for a picture that says it
    unsigned short Status[kTextSize] = {}; // ONLINE: what there is to wait for
};

void cTrackLoad::show()
{
    Seconds = 0.0f;
    Fade = 1.0f;
}

void cTrackLoad::draw()
{
    Seconds += 1.0f / 60.0f;
    Fade -= 2.0f / 60.0f;
    if (Fade < 0.0f) {
        Fade = 0.0f;
    }
    gGraphicsMan.SetDrawLayer(4);
    drawBackground();
    gGraphicsMan.SetDrawLayer(6);
    gShapeRenderer.setColour(1.0f, 1.0f, 1.0f, 1.0f);
    if (Status[0]) {
        Font->textShadowed(1.0f, 505.0f - Font->textExtent(Status, 0, 1.0f), 440.0f, Status); // ONLINE
    } else {
        static const unsigned short kLoading[] = { 'L', 'o', 'a', 'd', 'i', 'n', 'g', '.', '.', '.', 0 };
        Font->textShadowed(1.0f, 560.0f, 440.0f, kLoading);
    }
    drawTurningPicture(Seconds * (3.14159265f / 2.0f));
    if (Fade > 0.0f) {
        gGraphicsMan.SetDrawLayer(0x13);
        gShapeRenderer.setColour(Fade, 0.0f, 0.0f, 0.0f);
        gShapeRenderer.drawRect(0.0f, 0.0f, 640.0f, 480.0f);
    }
}

// Draws the picture that turns, as wide as the angle's cosine, over its shadow.
void cTrackLoad::drawTurningPicture(float angle)
{
    float top = 113.0f / 255.0f;
    float bottom = 204.0f / 255.0f;
    float left = 94.0f / 255.0f;
    float right = 174.0f / 255.0f;
    gGraphicsMan.Texture = Texture;
    float w = std::cos(angle) * 40.5f;
    float x = 540.0f - w * 0.5f;
    float h = 45.0f;
    gGraphicsMan.SetDrawLayer(6);
    gShapeRenderer.setColour(1.0f, 0.0f, 0.0f, 0.0f);
    gShapeRenderer.drawTexturedRect(x + 2.0f, 429.5f, w, h, top, left, right, bottom);
    gGraphicsMan.SetDrawLayer(7);
    gShapeRenderer.setColour(1.0f, 1.0f, 1.0f, 1.0f);
    gShapeRenderer.drawTexturedRect(x, 427.5f, w, h, top, left, right, bottom);
}

void cTrackLoad::drawBackground()
{
    gGraphicsMan.Texture = Background;
    // PORT: it fills a wide picture (portDrawRect).
    gShapeRenderer.setColour(1.0f, 0.5f, 0.5f, 0.5f);
    const float margin = port_ui_margin();
    gShapeRenderer.drawTexturedRect(-margin, 0.0f, 640.0f + 2.0f * margin, 480.0f, 0.0f, 0.0f, 1.0f, 1.0f);
    if (Course[0]) {
        float scale = 2.0f, wide = TitleFont->textExtent(Course, 0, 1.0f);
        if (wide * scale > 330.0f) {
            scale = 330.0f / wide;
        }
        gShapeRenderer.setColour(1.0f, 1.0f, 1.0f, 1.0f);
        TitleFont->textShadowed(scale, 80.0f, 50.0f, Course);
    }
    Text.draw();
}

} // namespace ssx::online::ssx1::hud

namespace ssx::online::ssx1 {
namespace {

// The game's tips (D_002BDB38), without those about what isn't here: the World Circuit, unlocking, replays and its menus.
constexpr u16 kTips[] = {491, 507, 514, 502, 511, 518, 519, 520, 521, 522, 523, 524, 525, 527, 528, 531, 532, 533, 534, 509, 506, 535, 543, 501, 536, 538,
                         539, 540, 544, 505, 510, 513, 516, 545, 546, 547, 548, 549, 550, 551, 552, 553, 554, 556, 557, 558, 559, 492, 493, 494, 495, 496, 497, 537, 499};

// The game's own pictures are a photo behind a round frame, with the course's name on it. This makes one for a course that has none.
Image Framed(const std::vector<Image>& own, const Image& whole) {
  Image out = own.front();
  const u32 w = out.width, h = out.height;
  for (const Image& other : own) {  // the darkest of all is the frame, with next to nothing of the photos and names
    if (other.width != w || other.height != h) continue;
    for (size_t i = 0; i < out.rgba.size(); ++i) out.rgba[i] = std::min(out.rgba[i], other.rgba[i]);
  }
  // Without the name that SSX 3's have at the top; and of SSX Tricky's, which are wide, the emblem at the left.
  const Image photo = whole.width == whole.height       ? Crop(whole, 0, whole.height / 5, whole.width, whole.height)
                      : whole.width > whole.height * 2 ? Crop(whole, whole.width / 32, whole.height / 16, whole.height * 27 / 32, whole.height * 27 / 32)
                                                       : whole;
  const u32 side = std::min(photo.width, photo.height);
  const Image fitted = Scaled(Crop(photo, (photo.width - side) / 2, (photo.height - side) / 2, side, side), w, h);
  if (fitted.width != w || fitted.height != h) return out;
  const Image frame = out;
  const auto at = [&](u32 x, u32 y) { return (size_t{y} * w + x) * 4; };
  for (u32 y = 0; y < h; ++y) {
    const float down = static_cast<float>(y) / static_cast<float>(h);
    // Where the photo comes out of the dark on the left, and the bright rim that ends it on the right.
    const float from = 0.27f + 0.05f * down + 0.42f * down * down;
    u32 rim = w;
    for (u32 x = w * 3 / 4; x < w && down < 0.32f && rim == w; ++x) {
      if (frame.rgba[at(x, y)] > 90 && frame.rgba[at(x, y) + 1] > 90) rim = x;
    }
    const size_t plain = at(w / 10, std::clamp(y + h / 6, h / 4, h * 2 / 3));  // of the dark, away from the names
    for (u32 x = 0; x < rim; ++x) {
      const float in = std::clamp((static_cast<float>(x) / static_cast<float>(w) - from) / 0.14f, 0.0f, 1.0f);
      const float shown = in * in * (3.0f - 2.0f * in) * (y / 4 % 2 == 0 ? 0.85f : 0.6f);
      const bool named = down > 0.08f && down < 0.26f && x > w / 10;
      for (size_t c = 0; c < 3; ++c) {
        const float dark = named || in > 0.0f ? frame.rgba[plain + c] : frame.rgba[at(x, y) + c];
        out.rgba[at(x, y) + c] = static_cast<u8>(std::clamp(dark * (1.0f - shown) + static_cast<float>(fitted.rgba[at(x, y) + c]) * shown, 0.0f, 255.0f));
      }
    }
  }
  return out;
}

class Loading final : public LoadingScreen {
public:
  explicit Loading(const std::string& filesDir)
      : title_(platform::JoinPath(filesDir, "DATA/FONTS/HEMI.SFN"), 1.0f, 1.0f, pictures_), menu_(platform::JoinPath(filesDir, "DATA/FONTS/LOCALE.SFN"), 1.25f, 1.0f, pictures_) {}

  bool Load(const std::string& filesDir, const LoadingEvent& event, std::string* error) {
    const auto fail = [&](const char* what) {
      if (error) *error = std::format("{} can't be read", what);
      return false;
    };
    if (!title_.Good()) return fail("DATA/FONTS/HEMI.SFN");
    if (!menu_.Good()) return fail("DATA/FONTS/LOCALE.SFN");
    const auto sheet = [&](const std::string& path, const char* name) -> Image {
      std::vector<u8> bytes;
      std::vector<games::common::ShapeImage> shapes;
      if (!platform::ReadFile(platform::JoinPath(filesDir, path), bytes) || !games::common::ReadShapeFile(bytes, shapes) || shapes.empty()) return {};
      const games::common::ShapeImage* const shape = name ? games::common::FindShape(shapes, name) : &shapes.front();
      if (!shape || shape->image.Empty()) return {};
      Image image = shape->image;
      if (shape->storedAlpha) WidenAlpha(image);
      return image;
    };
    Image turning = sheet("DATA/TEXTURES/HUD.SSH", "blay");
    if (turning.Empty()) return fail("DATA/TEXTURES/HUD.SSH");

    // SSX Tricky has most of this game's places too, under nearly the same codes.
    struct Place {
      const char *code, *picture;
    };
    constexpr Place kPlaces[] = {{"snow", "SNOW"}, {"elysium", "ELYS"}, {"megaple", "MEGA"}, {"mesa", "MESA"}, {"aloha", "ICEJ"}, {"merquer", "MERQ"}, {"pipe", "PIPE"}, {"untrack", "UNTR"}};
    const std::string_view game = ContentGame(event.courseId), code = std::string_view(event.courseId).substr(event.courseId.rfind('/') + 1);
    const auto path = [](std::string_view picture) { return std::format("DATA/TEXTURES/{}.SSH", picture); };
    Image background;
    for (const Place& p : kPlaces) {
      if ((game == "ssx" || game == "tricky") && code.starts_with(p.code)) background = sheet(path(p.picture), nullptr);
    }
    const bool own = !background.Empty();
    if (!own && !event.coursePicture.Empty()) {
      std::vector<Image> all;
      for (const char* name : {"SNOW", "ELYS", "PIPE", "ICEJ", "CIRC"}) {
        if (Image image = sheet(path(name), nullptr); !image.Empty()) all.push_back(std::move(image));
      }
      if (all.size() > 2) background = Framed(all, event.coursePicture);
    }
    if (background.Empty()) background = sheet(path("LOAD"), nullptr);
    if (background.Empty()) return fail("DATA/TEXTURES/LOAD.SSH");
    for (size_t i = 3; i < background.rgba.size(); i += 4) background.rgba[i] = 255;

    app_ = std::make_unique<hud::cHUDAppMan>(title_, menu_);
    app_->enter();
    screen_ = std::make_unique<hud::cTrackLoad>();
    screen_->Font = &app_->Menu, screen_->TitleFont = &app_->Title;
    screen_->Texture = Add(std::move(turning)), screen_->Background = Add(std::move(background));
    if (!own) Write(screen_->Course, ea::Wide(event.course));
    if (!platform::ReadFile(platform::JoinPath(filesDir, "DATA/LANG/AMERICAN.LOC"), language_)) return fail("DATA/LANG/AMERICAN.LOC");
    if (event.kind != EventKind::Race) tips_.push_back(515);
    tips_.insert(tips_.end(), std::begin(kTips), std::end(kTips));
    return true;
  }

  const std::vector<Image>& Pictures() const override { return pictures_; }
  void SetLook(std::span<const std::string> on) override {
    fonts_ = ea::ChosenFonts(on);
    bright_ = std::ranges::find(on, "bright_hud") != on.end();
  }
  void Begin() override {
    app_->enter();
    screen_->show();
    unsigned short tip[ea::kLongestText + 1];
    Write(tip, ea::LanguageText(language_, tips_[std::random_device{}() % tips_.size()]));
    screen_->Text.init();
    screen_->Text.setFont(screen_->Font);
    screen_->Text.setRect(200.0f, 192.0f, 340.0f, 248.0f);
    screen_->Text.setStyle(0, 0, 1);
    screen_->Text.setScale(1.25f, 1.25f);
    screen_->Text.addText(tip);
    quads_.clear();
  }
  void Step(const View& v) override {
    app_->enter();
    app_->Margin = std::max(v.width - 640.0f, 0.0f) * 0.5f;
    app_->Graphics.Quads.clear();
    Write(screen_->Status, ea::Wide(v.says));
    screen_->draw();
    quads_ = std::exchange(app_->Graphics.Quads, {});
    std::stable_sort(quads_.begin(), quads_.end(), [](const HudQuad& a, const HudQuad& b) { return a.layer < b.layer; });
  }
  void Draw(const View&, std::vector<HudQuad>& out) const override {
    for (const HudQuad& quad : quads_) {
      HudQuad& q = out.emplace_back(quad);
      for (const ea::Letters* l : {&title_, &menu_}) {
        if (quad.picture == l->Picture()) q.picture = l->Picture(fonts_);
      }
      if (bright_) q.colour = Color(std::min(q.colour.r * 2.0f, 1.0f), std::min(q.colour.g * 2.0f, 1.0f), std::min(q.colour.b * 2.0f, 1.0f), q.colour.a);
    }
  }

private:
  int Add(Image image) {
    pictures_.push_back(std::move(image));
    return static_cast<int>(pictures_.size() - 1);
  }
  template <size_t kSize>
  static void Write(unsigned short (&to)[kSize], std::u16string_view text) {
    const size_t n = std::min(text.size(), kSize - 1);
    std::copy_n(text.begin(), n, to);
    to[n] = 0;
  }

  std::vector<Image> pictures_;  // first of all, as the letters add to it
  ea::Letters title_, menu_;
  std::vector<u8> language_;
  std::vector<u32> tips_;
  std::unique_ptr<hud::cHUDAppMan> app_;
  std::unique_ptr<hud::cTrackLoad> screen_;
  std::vector<HudQuad> quads_;
  ea::Fonts fonts_ = ea::Fonts::Vectorized;
  bool bright_ = false;
};

}  // namespace

std::unique_ptr<LoadingScreen> MakeLoadingScreen(const std::string& filesDir, const LoadingEvent& event, std::string* error) {
  auto screen = std::make_unique<Loading>(filesDir);
  if (!screen->Load(filesDir, event, error)) return nullptr;
  return screen;
}

}  // namespace ssx::online::ssx1
