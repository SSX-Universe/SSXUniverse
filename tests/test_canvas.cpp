#include "../app/src/hud_quads.h"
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

SSX_TEST(CanvasFillRectEmitsOneQuad) {
  Fixture f;
  f.canvas->FillRect(Rect(10, 10, 100, 50), Color(1, 0, 0, 1), 8);
  CHECK_EQ(f.canvas->VertexCount(), 4u);
  CHECK_EQ(f.canvas->IndexCount(), 6u);
  CHECK_EQ(f.canvas->DrawCommandCount(), 1u);
}

SSX_TEST(CanvasFillsTriangles) {
  Fixture f;
  f.canvas->FillTriangle({{0, 0}, {10, 0}, {0, 10}}, {Color(1, 0, 0, 1), Color(0, 1, 0, 1), Color(0, 0, 1, 1)});
  CHECK_EQ(f.canvas->VertexCount(), 3u);
  CHECK_EQ(f.canvas->IndexCount(), 3u);
}

SSX_TEST(CanvasSkipsInvisibleShapes) {
  Fixture f;
  f.canvas->FillRect(Rect(0, 0, 0, 10), Color(1, 1, 1, 1));
  f.canvas->FillRect(Rect(0, 0, 10, 10), Color(1, 1, 1, 0));
  CHECK_EQ(f.canvas->VertexCount(), 0u);
}

SSX_TEST(CanvasBatchesShapesWithTheSameClip) {
  Fixture f;
  f.canvas->FillRect(Rect(0, 0, 10, 10), Color(1, 1, 1, 1));
  f.canvas->FillRect(Rect(20, 0, 10, 10), Color(1, 1, 1, 1));
  CHECK_EQ(f.canvas->DrawCommandCount(), 1u);
}

SSX_TEST(CanvasClipChangeStartsANewCommand) {
  Fixture f;
  f.canvas->FillRect(Rect(0, 0, 10, 10), Color(1, 1, 1, 1));
  f.canvas->PushClip(Rect(0, 0, 50, 50));
  f.canvas->FillRect(Rect(0, 0, 10, 10), Color(1, 1, 1, 1));
  f.canvas->PopClip();
  f.canvas->FillRect(Rect(0, 0, 10, 10), Color(1, 1, 1, 1));
  CHECK_EQ(f.canvas->DrawCommandCount(), 3u);
}

SSX_TEST(CanvasTextEmitsAQuadPerVisibleGlyph) {
  Fixture f;
  CHECK(f.font != kInvalidFont);
  const float width = f.canvas->DrawTextBaseline(f.font, 40.0f, Vec2(10, 100), Color(1, 1, 1, 1), "AB A");
  CHECK(width > 0.0f);
  CHECK_EQ(f.canvas->VertexCount(), 3u * 4u);  // the space has no quad
  CHECK_EQ(f.canvas->IndexCount(), 3u * 6u);
}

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

// The boost bar's orb in SSX Tricky shows its back half of the time, which the game draws with a width below 0.
SSX_TEST(HudPicturesHaveABack) {
  Rect at(110, 20, -100, 50), part(0.25f, 0.5f, 0.5f, 0.25f);
  app::Mirror(at, part);
  CHECK(at.x == 10 && at.y == 20 && at.w == 100 && at.h == 50);
  CHECK(part.x == 0.75f && part.w == -0.5f && part.y == 0.5f && part.h == 0.25f);

  Fixture f;
  Image pixel;
  pixel.width = pixel.height = 1, pixel.rgba = {255, 255, 255, 255};
  CanvasImage image = MakeCanvasImage(*f.device, pixel);
  online::HudQuad quad;
  quad.picture = 0, quad.at = Vec2(110, 20), quad.size = Vec2(-100, 50), quad.colour = Color(1, 1, 1, 1);
  app::DrawHudQuads(*f.canvas, app::HudFit(Vec2(1280, 720)), {&quad, 1}, {&image, 1}, nullptr);
  CHECK_EQ(f.canvas->VertexCount(), 4u);
  DestroyCanvasImage(*f.device, image);
}
