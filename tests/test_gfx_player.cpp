// The game frame player (host/src/gfx_player.cpp) on the Null backend, which asserts on RHI misuse (uploads inside a
// pass, draws outside one, mipmaps without a render-target texture), so playing frames that use every kind of pass
// checks the player keeps the RHI's rules.
#include "ssx/host/gfx_player.h"
#include "ssx/rhi/device.h"
#include "test_framework.h"

#include <vector>

using namespace ssx;

namespace {

struct Fixture {
  std::unique_ptr<rhi::Device> device;
  std::unique_ptr<host::GfxPlayer> player;

  Fixture() {
    rhi::DeviceDesc desc;
    desc.backend = rhi::Backend::Null;
    desc.width = 640;
    desc.height = 480;
    device = rhi::CreateDevice(desc);
    player = std::make_unique<host::GfxPlayer>(*device);
  }
};

SsxGfxVertex Vertex(float x, float y) {
  SsxGfxVertex v{};
  v.x = x;
  v.y = y;
  v.w = 1.0f;
  v.r = v.g = v.b = v.a = 1.0f;
  return v;
}

SsxGfxDraw Draw(u32 firstIndex, u32 count, i32 texture) {
  SsxGfxDraw d{};
  d.first_index = firstIndex;
  d.index_count = count;
  d.texture0 = texture;
  d.texture1 = -1;
  d.colour_scale = 1.0f;
  d.alpha_scale = 1.0f;
  d.depth_test = SSX_GFX_COMPARE_LESS_EQUAL;
  d.depth_write = 1;
  return d;
}

// A frame with a texture, a render target, and every kind of pass.
struct TestFrame {
  std::vector<u8> pixels = std::vector<u8>(16 * 16 * 4, 255);
  std::vector<SsxGfxTextureCommand> textures;
  std::vector<SsxGfxVertex> vertices = {Vertex(-1, -1), Vertex(1, -1), Vertex(0, 1)};
  std::vector<u32> indices = {0, 1, 2};
  std::vector<SsxGfxDraw> draws;
  std::vector<SsxGfxPass> passes;
  SsxGfxFrame frame{};

  TestFrame() {
    textures.push_back({SSX_GFX_TEXTURE_CREATE, 1, 16, 16, 1, 0, nullptr});
    textures.push_back({SSX_GFX_TEXTURE_UPLOAD, 1, 16, 16, 0, 0, pixels.data()});
    textures.push_back({SSX_GFX_TEXTURE_CREATE, 2, 64, 64, 0, 1, nullptr});
    draws.push_back(Draw(0, 3, 1));  // into the render target
    SsxGfxDraw blended = Draw(0, 3, 2);  // into the frame, sampling the target
    blended.blend = 1;
    blended.blend_src = SSX_GFX_BLEND_SRC_ALPHA;
    blended.blend_dst = SSX_GFX_BLEND_ONE_MINUS_SRC_ALPHA;
    blended.alpha_src = SSX_GFX_BLEND_ONE;
    blended.alpha_dst = SSX_GFX_BLEND_ZERO;
    draws.push_back(blended);
    SsxGfxDraw constant = Draw(0, 3, -1);
    constant.blend = 1;
    constant.blend_src = SSX_GFX_BLEND_CONSTANT;
    constant.blend_dst = SSX_GFX_BLEND_ONE_MINUS_CONSTANT;
    constant.blend_constant = 0.5f;
    constant.lines = 1;
    constant.scissor[2] = 100;
    constant.scissor[3] = 100;
    draws.push_back(constant);
    SsxGfxDraw halo = blended;  // fades by the frame's depth, which takes it off the pass it is in
    halo.depth_test = SSX_GFX_COMPARE_ALWAYS;
    halo.depth_write = 0;
    halo.visible_rect[0] = -4.0f;
    halo.visible_rect[2] = halo.visible_rect[3] = 16.0f;
    halo.visible_depth = 0.5f;
    draws.push_back(halo);

    SsxGfxPass p{};
    p.kind = SSX_GFX_PASS_CLEAR;
    p.target = -1;
    passes.push_back(p);
    p.kind = SSX_GFX_PASS_GRAB;
    p.target = 2;
    p.colour[3] = 0.5f;
    passes.push_back(p);
    p = {};
    p.kind = SSX_GFX_PASS_DRAWS;
    p.target = 2;
    p.first = 0;
    p.count = 1;
    passes.push_back(p);
    p.target = -1;
    p.first = 1;
    p.count = 3;
    passes.push_back(p);
    p = {};
    p.kind = SSX_GFX_PASS_CLEAR;
    p.target = -1;
    p.rect[0] = 10;
    p.rect[1] = 10;
    p.rect[2] = 50;
    p.rect[3] = 50;
    passes.push_back(p);
    p = {};
    p.kind = SSX_GFX_PASS_FOG;
    p.target = -1;
    p.fog_index_scale = 256.0f;
    p.fog_far = 255.0f;
    p.fog_exponent = 1;
    p.fog_density = 1.0f;
    passes.push_back(p);
    p = {};
    p.kind = SSX_GFX_PASS_TINT;
    p.target = -1;
    p.colour[3] = 1.0f;
    p.tint_scale[0] = p.tint_scale[1] = p.tint_scale[2] = 1.0f;
    passes.push_back(p);

    frame.width = 640;
    frame.height = 448;
    frame.display_scale[0] = frame.display_scale[1] = frame.display_scale[2] = 1.0f;
    frame.textures = textures.data();
    frame.texture_count = static_cast<u32>(textures.size());
    frame.vertices = vertices.data();
    frame.vertex_count = static_cast<u32>(vertices.size());
    frame.indices = indices.data();
    frame.index_count = static_cast<u32>(indices.size());
    frame.draws = draws.data();
    frame.draw_count = static_cast<u32>(draws.size());
    frame.passes = passes.data();
    frame.pass_count = static_cast<u32>(passes.size());
  }
};

void PlayAndShow(Fixture& f, const SsxGfxFrame& frame) {
  rhi::CommandList* cl = f.device->BeginFrame();
  CHECK(cl != nullptr);
  if (!cl) return;
  f.player->Play(*cl, frame);
  cl->BeginRenderingBackbuffer({0, 0, 0, 1});
  f.player->DrawPicture(*cl, 0, 0, 640, 480);
  cl->EndRendering();
  f.device->EndFrame();
}

}  // namespace

SSX_TEST(GfxPlayerPlaysEveryPassKind) {
  Fixture f;
  CHECK(f.player->Init());
  CHECK(!f.player->HasPicture());
  TestFrame t;
  PlayAndShow(f, t.frame);
  CHECK(f.player->HasPicture());
}

SSX_TEST(GfxPlayerKeepsThePictureOnSkippedFrames) {
  Fixture f;
  CHECK(f.player->Init());
  TestFrame t;
  PlayAndShow(f, t.frame);
  SsxGfxFrame skip{};
  skip.width = 640;
  skip.height = 448;
  skip.skip = 1;
  PlayAndShow(f, skip);
  CHECK(f.player->HasPicture());
}

SSX_TEST(GfxPlayerIgnoresBadReferences) {
  Fixture f;
  CHECK(f.player->Init());
  TestFrame t;
  // Out-of-range texture ids, a draw past the indices, a pass at a texture that is not a render target, and a draw
  // that samples the target it draws into: all left out, none fatal.
  t.textures.push_back({SSX_GFX_TEXTURE_UPLOAD, 99999, 4, 4, 0, 0, t.pixels.data()});
  t.textures.push_back({SSX_GFX_TEXTURE_DESTROY, -5, 0, 0, 0, 0, nullptr});
  t.draws.push_back(Draw(2, 30, 1));
  t.draws.push_back(Draw(0, 3, 2));
  SsxGfxPass p{};
  p.kind = SSX_GFX_PASS_DRAWS;
  p.target = 1;  // a plain texture
  p.first = 0;
  p.count = 1;
  t.passes.push_back(p);
  p.target = 2;
  p.first = 4;
  p.count = 2;
  t.passes.push_back(p);
  t.frame.textures = t.textures.data();
  t.frame.texture_count = static_cast<u32>(t.textures.size());
  t.frame.draws = t.draws.data();
  t.frame.draw_count = static_cast<u32>(t.draws.size());
  t.frame.passes = t.passes.data();
  t.frame.pass_count = static_cast<u32>(t.passes.size());
  PlayAndShow(f, t.frame);
  CHECK(f.player->HasPicture());
}

SSX_TEST(GfxPlayerResizesWithTheFrame) {
  Fixture f;
  CHECK(f.player->Init());
  f.player->SetRenderScale(2);
  TestFrame t;
  PlayAndShow(f, t.frame);
  t.frame.width = 512;
  t.frame.height = 512;
  PlayAndShow(f, t.frame);
  CHECK(f.player->HasPicture());
}
