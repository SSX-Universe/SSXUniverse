#include "ssx/platform/filesystem.h"
#include "ssx/render/canvas.h"
#include "ssx/render/font_atlas.h"
#include "ssx/render/utf8.h"
#include "ssx/rhi/device.h"
#include "test_framework.h"

#include <cmath>
#include <string>

using namespace ssx;
using namespace ssx::render;

namespace {

struct Fixture {
  std::unique_ptr<rhi::Device> device;
  std::unique_ptr<FontAtlas> fonts;
  std::unique_ptr<Canvas> canvas;
  FontId font = kInvalidFont;

  Fixture() {
    rhi::DeviceDesc desc;
    desc.backend = rhi::Backend::Null;
    desc.width = 1280;
    desc.height = 720;
    device = rhi::CreateDevice(desc);
    fonts = std::make_unique<FontAtlas>(*device, 512);
    std::vector<u8> bytes;
    if (platform::ReadFile(std::string(SSX_ASSETS_DIR) + "/fonts/BarlowCondensed-SemiBold.ttf", bytes)) {
      font = fonts->AddFont("test", std::move(bytes));
    }
    canvas = std::make_unique<Canvas>(*device, *fonts);
    canvas->Init();
    canvas->Begin(1280, 720);
  }
};

}  // namespace

SSX_TEST(CanvasMeasureMatchesDrawnWidth) {
  Fixture f;
  CHECK(f.font != kInvalidFont);
  const float measured = f.canvas->MeasureText(f.font, 38.0f, "SSX Tricky");
  const float drawn = f.canvas->DrawTextBaseline(f.font, 38.0f, Vec2(0, 50), Color(1, 1, 1, 1), "SSX Tricky");
  CHECK(measured > 0.0f);
  CHECK(std::abs(measured - drawn) < 0.01f);
}

SSX_TEST(CanvasRenderOnTheNullBackendDoesNotCrash) {
  Fixture f;
  f.canvas->FillRect(Rect(0, 0, 100, 100), Color(1, 1, 1, 1), 10);
  f.canvas->DrawTextBaseline(f.font, 30.0f, Vec2(5, 40), Color(1, 1, 1, 1), "Play");
  rhi::CommandList* cl = f.device->BeginFrame();
  CHECK(cl != nullptr);
  if (cl) {
    f.canvas->Upload(*cl);
    cl->BeginRenderingBackbuffer({});
    f.canvas->Draw(*cl);
    cl->EndRendering();
    f.device->EndFrame();
  }
}

SSX_TEST(Utf8DecodingHandlesMultibyteAndBadInput) {
  size_t i = 0;
  const std::string_view s = "A\xC2\xB7\xFF";  // 'A', middle dot, invalid byte
  CHECK_EQ(DecodeUtf8(s, i), U'A');
  CHECK_EQ(DecodeUtf8(s, i), char32_t(0xB7));
  CHECK_EQ(DecodeUtf8(s, i), char32_t(0xFFFD));
  CHECK_EQ(i, s.size());
}
