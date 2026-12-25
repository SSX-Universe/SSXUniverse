#include "ssx/launcher/launcher_screen.h"
#include "ssx/platform/filesystem.h"
#include "ssx/rhi/device.h"
#include "test_catalog.h"
#include "test_framework.h"

using namespace ssx;
using namespace ssx::launcher;

namespace {

struct Harness {
  std::unique_ptr<rhi::Device> device;
  std::unique_ptr<render::FontAtlas> fonts;
  std::unique_ptr<render::Canvas> canvas;
  ui::Context ctx;
  ui::Theme theme;
  std::unique_ptr<LauncherScreen> screen;

  Harness() {
    rhi::DeviceDesc desc;
    desc.backend = rhi::Backend::Null;
    desc.width = 1920;
    desc.height = 1080;
    device = rhi::CreateDevice(desc);
    fonts = std::make_unique<render::FontAtlas>(*device, 1024);
    auto load = [&](const char* file) {
      std::vector<u8> bytes;
      platform::ReadFile(std::string(SSX_ASSETS_DIR) + "/fonts/" + file, bytes);
      return fonts->AddFont(file, std::move(bytes));
    };
    theme.fontRegular = load("BarlowCondensed-Regular.ttf");
    theme.fontSemiBold = load("BarlowCondensed-SemiBold.ttf");
    theme.fontBold = load("BarlowCondensed-Bold.ttf");
    canvas = std::make_unique<render::Canvas>(*device, *fonts);
    canvas->Init();
    screen = std::make_unique<LauncherScreen>(test::MockCatalog(), theme);
  }

  LauncherResult Frame(const ui::InputFrame& in = {}) {
    canvas->Begin(1920, 1080);
    ctx.BeginFrame(in, {1920, 1080}, 1.0f, 1.0f / 60.0f);
    const LauncherResult r = screen->Update(ctx, *canvas);
    ctx.EndFrame();
    return r;
  }
};

ui::InputFrame Nav(bool up, bool down, bool left, bool right, bool accept) {
  ui::InputFrame in;
  in.navUp = up;
  in.navDown = down;
  in.navLeft = left;
  in.navRight = right;
  in.navAccept = accept;
  return in;
}

}  // namespace

SSX_TEST(LauncherDrawsSomethingEveryFrame) {
  Harness h;
  const LauncherResult r = h.Frame();
  CHECK(r.action == LauncherAction::None);
  CHECK(h.canvas->VertexCount() > 100);
  CHECK_EQ(h.screen->Selected(), 0);
}

SSX_TEST(UpAndDownMoveTheSelection) {
  Harness h;
  h.Frame();
  h.Frame(Nav(false, true, false, false, false));
  CHECK_EQ(h.screen->Selected(), 1);
  h.Frame(Nav(false, true, false, false, false));
  CHECK_EQ(h.screen->Selected(), 2);
  h.Frame(Nav(true, false, false, false, false));
  CHECK_EQ(h.screen->Selected(), 1);
}

SSX_TEST(SelectionStopsAtTheEndsOfTheList) {
  Harness h;
  h.Frame();
  h.Frame(Nav(true, false, false, false, false));
  CHECK_EQ(h.screen->Selected(), 0);
  for (int i = 0; i < 20; ++i) h.Frame(Nav(false, true, false, false, false));
  CHECK_EQ(h.screen->Selected(), static_cast<int>(h.screen->Entries().size()) - 1);
}

SSX_TEST(AcceptOnAnInstalledGamePlaysIt) {
  Harness h;
  h.screen->Select(2);  // SSX 3, mock state Installed
  h.Frame();
  h.Frame(Nav(false, false, false, true, false));  // list -> Discord icon
  h.Frame(Nav(false, false, false, true, false));  // -> memory cards
  h.Frame(Nav(false, false, false, true, false));  // -> settings icon
  h.Frame(Nav(false, true, false, false, false));   // settings icon -> Play button
  const LauncherResult r = h.Frame(Nav(false, false, false, false, true));
  CHECK(r.action == LauncherAction::Play);
  CHECK_EQ(r.entryIndex, 2);
}

SSX_TEST(AcceptOnAMissingGameAsksToInstall) {
  Harness h;  // entry 0 (SSX 2000) is NotInstalled in the mock catalog
  h.Frame();
  h.Frame(Nav(false, false, false, true, false));  // list -> Discord icon
  h.Frame(Nav(false, false, false, true, false));  // -> memory cards
  h.Frame(Nav(false, false, false, true, false));  // -> settings icon
  h.Frame(Nav(false, true, false, false, false));   // settings icon -> Install button
  const LauncherResult r = h.Frame(Nav(false, false, false, false, true));
  CHECK(r.action == LauncherAction::Install);
  CHECK_EQ(r.entryIndex, 0);
}

SSX_TEST(ButtonWhileCopyingReportsInstallSoTheAppCanOfferToStop) {
  Harness h;
  h.screen->Select(4);  // SSX Blur, mock state Copying
  h.Frame();
  h.Frame(Nav(false, false, false, true, false));  // list -> Discord icon
  h.Frame(Nav(false, false, false, true, false));  // -> memory cards
  h.Frame(Nav(false, false, false, true, false));  // -> settings icon
  h.Frame(Nav(false, true, false, false, false));   // -> the progress button
  const LauncherResult r = h.Frame(Nav(false, false, false, false, true));
  CHECK(r.action == LauncherAction::Install);
  CHECK_EQ(r.entryIndex, 4);
}

SSX_TEST(SettingsAndCloseAreReachableWithoutAMouse) {
  Harness h;
  h.Frame();
  h.Frame(Nav(false, false, false, true, false));  // list -> Discord icon
  h.Frame(Nav(false, false, false, true, false));  // -> memory cards
  h.Frame(Nav(false, false, false, true, false));  // -> settings icon
  const LauncherResult settings = h.Frame(Nav(false, false, false, false, true));
  CHECK(settings.action == LauncherAction::OpenSettings);

  h.Frame(Nav(false, false, false, true, false));  // settings -> close
  const LauncherResult close = h.Frame(Nav(false, false, false, false, true));
  CHECK(close.action == LauncherAction::Quit);
}

SSX_TEST(DiscordIsReachableWithoutAMouse) {
  Harness h;
  h.Frame();
  h.Frame(Nav(false, false, false, true, false));  // list -> Discord icon
  CHECK(h.Frame(Nav(false, false, false, false, true)).action == LauncherAction::OpenDiscord);
}

SSX_TEST(MemoryCardsAreReachableWithoutAMouse) {
  Harness h;
  h.Frame();
  h.Frame(Nav(false, false, false, true, false));  // list -> Discord icon
  h.Frame(Nav(false, false, false, true, false));  // -> memory cards
  CHECK(h.Frame(Nav(false, false, false, false, true)).action == LauncherAction::OpenMemoryCards);
}

SSX_TEST(UnavailableEntriesCannotBePlayed) {
  Harness h;
  h.screen->MutableEntries().back().available = false;
  h.screen->Select(static_cast<int>(h.screen->Entries().size()) - 1);
  h.Frame();
  h.Frame(Nav(false, false, false, true, false));  // list -> Discord icon
  h.Frame(Nav(false, false, false, true, false));  // -> memory cards
  h.Frame(Nav(false, false, false, true, false));  // -> settings icon
  h.Frame(Nav(false, true, false, false, false));  // the disabled Play button cannot take focus
  const LauncherResult r = h.Frame(Nav(false, false, false, false, true));
  CHECK(r.action != LauncherAction::Play);
}

SSX_TEST(SsxOnlineIsPlayable) {
  Harness h;
  h.screen->Select(static_cast<int>(h.screen->Entries().size()) - 1);
  h.Frame();
  h.Frame(Nav(false, false, false, true, false));  // list -> Discord icon
  h.Frame(Nav(false, false, false, true, false));  // -> memory cards
  h.Frame(Nav(false, false, false, true, false));  // -> settings icon
  h.Frame(Nav(false, true, false, false, false));  // -> Play
  const LauncherResult r = h.Frame(Nav(false, false, false, false, true));
  CHECK(r.action == LauncherAction::Play);
}
