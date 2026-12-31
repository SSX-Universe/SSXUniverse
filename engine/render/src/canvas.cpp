#include "ssx/render/canvas.h"

#include "ssx/core/assert.h"
#include "ssx/core/image.h"
#include "ssx/core/log.h"
#include "ssx/core/packed_image.h"
#include "ssx/platform/filesystem.h"
#include "ssx/render/utf8.h"
#include "ssx/rhi/embedded_shader.h"

#include <algorithm>
#include <cmath>
#include <cstring>

SSX_DECLARE_SHADER(ui)

namespace ssx::render {
namespace {

constexpr float kEdgePad = 1.0f;  // extra pixels around each shape so the anti-aliased edge is not clipped

}  // namespace

Canvas::Canvas(rhi::Device& device, FontAtlas& fonts) : device_(device), fonts_(fonts) {}

Canvas::~Canvas() {
  for (auto& [path, image] : images_) {
    if (!image) continue;
    for (const CanvasImage::Level& level : image->levels) device_.DestroyTexture(level.texture);
  }
  if (white_.IsValid()) device_.DestroyTexture(white_);
  if (vertexBuffer_.IsValid()) device_.DestroyBuffer(vertexBuffer_);
  if (indexBuffer_.IsValid()) device_.DestroyBuffer(indexBuffer_);
  if (pipeline_.IsValid()) device_.DestroyPipeline(pipeline_);
  if (sampler_.IsValid()) device_.DestroySampler(sampler_);
  if (vertexShader_.IsValid()) device_.DestroyShader(vertexShader_);
  if (fragmentShader_.IsValid()) device_.DestroyShader(fragmentShader_);
}

bool Canvas::Init() {
  // ui.hlsl: the vertex stage reads one uniform block; the fragment stage samples the glyph
  // atlas (slot 0) and the current image (slot 1).
  if (!rhi::CreateEmbeddedShader(device_, SSX_SHADER_VERTEX(ui), 0, 1, vertexShader_)) return false;
  if (!rhi::CreateEmbeddedShader(device_, SSX_SHADER_FRAGMENT(ui), 2, 0, fragmentShader_)) return false;

  white_ = device_.CreateTexture({.width = 1, .height = 1, .format = rhi::Format::RGBA8_Unorm, .debugName = "ui white"});
  const u8 white[4] = {255, 255, 255, 255};
  device_.UpdateTexture(white_, {0, 0, 1, 1}, white, sizeof(white));

  sampler_ = device_.CreateSampler({.minFilter = rhi::Filter::Linear,
                                    .magFilter = rhi::Filter::Linear,
                                    .addressModeU = rhi::AddressMode::ClampToEdge,
                                    .addressModeV = rhi::AddressMode::ClampToEdge,
                                    .debugName = "ui sampler"});

  rhi::GraphicsPipelineDesc pipelineDesc;
  pipelineDesc.debugName = "ui pipeline";
  pipelineDesc.vertexShader = vertexShader_;
  pipelineDesc.fragmentShader = fragmentShader_;
  pipelineDesc.vertexStride = sizeof(CanvasVertex);
  pipelineDesc.vertexAttributes = {
      {.location = 0, .format = rhi::VertexFormat::Float2, .offset = offsetof(CanvasVertex, x)},
      {.location = 1, .format = rhi::VertexFormat::Float2, .offset = offsetof(CanvasVertex, u)},
      {.location = 2, .format = rhi::VertexFormat::Float2, .offset = offsetof(CanvasVertex, localX)},
      {.location = 3, .format = rhi::VertexFormat::Float2, .offset = offsetof(CanvasVertex, halfW)},
      {.location = 4, .format = rhi::VertexFormat::Float3, .offset = offsetof(CanvasVertex, radius)},
      {.location = 5, .format = rhi::VertexFormat::UByte4_Unorm, .offset = offsetof(CanvasVertex, color)},
  };
  pipelineDesc.blend = rhi::BlendMode::Alpha;
  pipelineDesc.colorFormat = device_.GetBackbufferFormat();
  pipeline_ = device_.CreateGraphicsPipeline(pipelineDesc);
  return pipeline_.IsValid();
}
void Canvas::Begin(float width, float height) {
  fonts_.BeginFrame();
  width_ = width;
  height_ = height;
  clip_ = Rect(0, 0, width, height);
  clipStack_.clear();
  vertices_.clear();
  indices_.clear();
  commands_.clear();
}

// --- Primitive emission ---------------------------------------------------
void Canvas::NoteIndices(u32 count, rhi::TextureHandle image) {
  // Shapes and glyphs ignore slot 1, so they join any command; images split only when a
  // different image is already bound.
  if (!commands_.empty() && commands_.back().clip == clip_ &&
      (!image.IsValid() || !commands_.back().image.IsValid() || commands_.back().image == image)) {
    DrawCommand& cmd = commands_.back();
    cmd.indexCount += count;
    if (image.IsValid()) cmd.image = image;
  } else {
    commands_.push_back({clip_, static_cast<u32>(indices_.size()) - count, count, image});
  }
}

void Canvas::AddShape(Vec2 center, Vec2 half, float angle, float radius, float border, const Color corners[4]) {
  const float ca = std::cos(angle);
  const float sa = std::sin(angle);
  static const Vec2 kCorner[4] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};  // TL, TR, BR, BL

  const u32 base = static_cast<u32>(vertices_.size());
  for (int k = 0; k < 4; ++k) {
    const float lx = kCorner[k].x * (half.x + kEdgePad);
    const float ly = kCorner[k].y * (half.y + kEdgePad);
    CanvasVertex v{};
    v.x = center.x + lx * ca - ly * sa;
    v.y = center.y + lx * sa + ly * ca;
    v.localX = lx;
    v.localY = ly;
    v.halfW = half.x;
    v.halfH = half.y;
    v.radius = radius;
    v.border = border;
    v.kind = 0.0f;
    v.color = corners[k].Pack();
    vertices_.push_back(v);
  }
  for (u32 idx : {0u, 1u, 2u, 0u, 2u, 3u}) indices_.push_back(base + idx);
  NoteIndices(6);
}

void Canvas::AddGlyphQuad(float x0, float y0, float x1, float y1, const GlyphInfo& g, Color c) {
  const u32 base = static_cast<u32>(vertices_.size());
  const float xs[4] = {x0, x1, x1, x0};
  const float ys[4] = {y0, y0, y1, y1};
  const float us[4] = {g.u0, g.u1, g.u1, g.u0};
  const float vs[4] = {g.v0, g.v0, g.v1, g.v1};
  for (int k = 0; k < 4; ++k) {
    CanvasVertex v{};
    v.x = xs[k];
    v.y = ys[k];
    v.u = us[k];
    v.v = vs[k];
    v.kind = 1.0f;
    v.color = c.Pack();
    vertices_.push_back(v);
  }
  for (u32 idx : {0u, 1u, 2u, 0u, 2u, 3u}) indices_.push_back(base + idx);
  NoteIndices(6);
}

// --- Shapes ---------------------------------------------------------------
void Canvas::FillRect(const Rect& r, Color c, float radius) {
  if (r.Empty() || c.a <= 0.0f) return;
  const Color corners[4] = {c, c, c, c};
  AddShape(r.Center(), {r.w * 0.5f, r.h * 0.5f}, 0.0f, radius, 0.0f, corners);
}

void Canvas::StrokeRect(const Rect& r, Color c, float thickness, float radius) {
  if (r.Empty() || c.a <= 0.0f || thickness <= 0.0f) return;
  const Color corners[4] = {c, c, c, c};
  AddShape(r.Center(), {r.w * 0.5f, r.h * 0.5f}, 0.0f, radius, thickness, corners);
}

void Canvas::FillRectGradientV(const Rect& r, Color top, Color bottom) {
  if (r.Empty()) return;
  const Color corners[4] = {top, top, bottom, bottom};
  AddShape(r.Center(), {r.w * 0.5f, r.h * 0.5f}, 0.0f, 0.0f, 0.0f, corners);
}

void Canvas::FillRectGradientH(const Rect& r, Color left, Color right) {
  if (r.Empty()) return;
  const Color corners[4] = {left, right, right, left};
  AddShape(r.Center(), {r.w * 0.5f, r.h * 0.5f}, 0.0f, 0.0f, 0.0f, corners);
}

void Canvas::FillCircle(Vec2 center, float radius, Color c) {
  FillRect(Rect(center.x - radius, center.y - radius, radius * 2, radius * 2), c, radius);
}

void Canvas::StrokeCircle(Vec2 center, float radius, Color c, float thickness) {
  StrokeRect(Rect(center.x - radius, center.y - radius, radius * 2, radius * 2), c, thickness, radius);
}

void Canvas::FillTriangle(const Vec2 (&corners)[3], const Color (&colours)[3]) {
  const u32 base = static_cast<u32>(vertices_.size());
  for (int k = 0; k < 3; ++k) {
    CanvasVertex v{};
    v.x = corners[k].x, v.y = corners[k].y;
    v.halfW = v.halfH = 16.0f;  // the middle of a shape, all over
    v.color = colours[k].Pack();
    vertices_.push_back(v);
    indices_.push_back(base + static_cast<u32>(k));
  }
  NoteIndices(3);
}

void Canvas::DrawLine(Vec2 a, Vec2 b, float thickness, Color c) {
  const Vec2 d = b - a;
  const float len = std::sqrt(d.x * d.x + d.y * d.y);
  const float half = thickness * 0.5f;
  const Color corners[4] = {c, c, c, c};
  AddShape((a + b) * 0.5f, {len * 0.5f + half, half}, std::atan2(d.y, d.x), half, 0.0f, corners);
}

void Canvas::FillRotatedRect(Vec2 center, Vec2 size, float angle, Color c, float radius) {
  const Color corners[4] = {c, c, c, c};
  AddShape(center, {size.x * 0.5f, size.y * 0.5f}, angle, radius, 0.0f, corners);
}

// --- Text -----------------------------------------------------------------
float Canvas::DrawTextBaseline(FontId font, float pixelSize, Vec2 baseline, Color c, std::string_view utf8) {
  float penX = baseline.x;
  size_t i = 0;
  while (i < utf8.size()) {
    const char32_t cp = DecodeUtf8(utf8, i);
    const GlyphInfo* g = fonts_.GetGlyph(font, pixelSize, cp);
    if (!g) break;
    if (g->width > 0.0f && c.a > 0.0f) {
      // Snap to whole pixels so glyphs stay crisp at 1:1 sampling.
      const float x0 = std::round(penX + g->xOffset);
      const float y0 = std::round(baseline.y + g->yOffset);
      AddGlyphQuad(x0, y0, x0 + g->width, y0 + g->height, *g, c);
    }
    penX += g->advance;
  }
  return penX - baseline.x;
}

float Canvas::MeasureText(FontId font, float pixelSize, std::string_view utf8) const {
  return fonts_.MeasureWidth(font, pixelSize, utf8);
}

// --- Images ---------------------------------------------------------------
namespace {

// Halves an image with a 2x2 box filter (premultiplied input, so edges stay clean).
Image Halve(const Image& src) {
  Image out;
  out.width = std::max(1u, src.width / 2);
  out.height = std::max(1u, src.height / 2);
  out.rgba.resize(static_cast<size_t>(out.width) * out.height * 4);
  for (u32 y = 0; y < out.height; ++y) {
    for (u32 x = 0; x < out.width; ++x) {
      const u32 sx = std::min(x * 2, src.width - 1), sx1 = std::min(sx + 1, src.width - 1);
      const u32 sy = std::min(y * 2, src.height - 1), sy1 = std::min(sy + 1, src.height - 1);
      for (int c = 0; c < 4; ++c) {
        auto at = [&](u32 px, u32 py) { return src.rgba[(static_cast<size_t>(py) * src.width + px) * 4 + c]; };
        out.rgba[(static_cast<size_t>(y) * out.width + x) * 4 + c] =
            static_cast<u8>((at(sx, sy) + at(sx1, sy) + at(sx, sy1) + at(sx1, sy1) + 2) / 4);
      }
    }
  }
  return out;
}

}  // namespace

CanvasImage MakeCanvasImage(rhi::Device& device, Image level) {
  CanvasImage result;
  const u32 width = level.width, height = level.height;  // what it is laid out by
  if (const auto detail = ReadDetail(level)) level = DetailPixels(*detail);
  for (size_t i = 0; i < level.rgba.size(); i += 4) {  // premultiply
    const u32 a = level.rgba[i + 3];
    for (int c = 0; c < 3; ++c) level.rgba[i + c] = static_cast<u8>((level.rgba[i + c] * a + 127) / 255);
  }
  result.width = width;
  result.height = height;
  if (level.Empty()) return result;
  for (;;) {
    CanvasImage::Level l;
    l.width = level.width;
    l.height = level.height;
    l.texture = device.CreateTexture({.width = level.width, .height = level.height, .format = rhi::Format::RGBA8_Unorm, .debugName = "ui image"});
    device.UpdateTexture(l.texture, {0, 0, level.width, level.height}, level.rgba.data(), level.rgba.size());
    result.levels.push_back(l);
    if (level.width <= 8 || level.height <= 8) break;
    level = Halve(level);
  }
  return result;
}

void DestroyCanvasImage(rhi::Device& device, CanvasImage& image) {
  for (const CanvasImage::Level& level : image.levels) device.DestroyTexture(level.texture);
  image.levels.clear();
}

const CanvasImage* Canvas::LoadImageFile(const std::string& path) {
  if (auto it = images_.find(path); it != images_.end()) return it->second.get();

  std::unique_ptr<CanvasImage> result;
  std::vector<u8> bytes;
  Image level;
  if (platform::ReadFile(path, bytes) && DecodeTga(bytes, level)) {
    result = std::make_unique<CanvasImage>(MakeCanvasImage(device_, std::move(level)));
  } else if (platform::ReadFile(path, bytes)) {
    log::Warn("Image '{}' is not a readable TGA", path);
  }
  const CanvasImage* raw = result.get();
  images_.emplace(path, std::move(result));
  return raw;
}

void Canvas::ForgetImageFiles(const std::string& folder) {
  std::erase_if(images_, [&](const auto& entry) {
    const std::string& path = entry.first;
    if (path.size() <= folder.size() || !path.starts_with(folder) || (path[folder.size()] != '/' && path[folder.size()] != '\\')) return false;
    if (entry.second) DestroyCanvasImage(device_, *entry.second);
    return true;
  });
}

const CanvasImage* Canvas::ImageFromPixels(const std::string& key, const Image& image) {
  if (auto it = images_.find(key); it != images_.end()) return it->second.get();
  std::unique_ptr<CanvasImage> result;
  if (!image.Empty() && image.rgba.size() == static_cast<size_t>(image.width) * image.height * 4)
    result = std::make_unique<CanvasImage>(MakeCanvasImage(device_, image));
  const CanvasImage* raw = result.get();
  images_.emplace(key, std::move(result));
  return raw;
}

const CanvasImage* Canvas::ImageFrom(const std::string& key, const std::function<Image()>& make) {
  if (auto it = images_.find(key); it != images_.end()) return it->second.get();
  return ImageFromPixels(key, make());
}

const CanvasImage* Canvas::LiveImage(const std::string& key, const Image& image) {
  if (image.Empty() || image.rgba.size() != static_cast<size_t>(image.width) * image.height * 4) return nullptr;
  std::unique_ptr<CanvasImage>& slot = images_[key];
  Image premultiplied = image;
  for (size_t i = 0; i < premultiplied.rgba.size(); i += 4) {
    const u32 a = premultiplied.rgba[i + 3];
    for (int k = 0; k < 3; ++k) premultiplied.rgba[i + k] = static_cast<u8>((premultiplied.rgba[i + k] * a + 127) / 255);
  }
  if (!slot || slot->width != image.width || slot->height != image.height) {
    if (slot) DestroyCanvasImage(device_, *slot);
    slot = std::make_unique<CanvasImage>();
    slot->width = image.width;
    slot->height = image.height;
    CanvasImage::Level l;
    l.width = image.width;
    l.height = image.height;
    l.texture = device_.CreateTexture({.width = image.width, .height = image.height, .format = rhi::Format::RGBA8_Unorm, .debugName = "live ui image"});
    slot->levels.push_back(l);
  }
  device_.UpdateTexture(slot->levels.front().texture, {0, 0, image.width, image.height}, premultiplied.rgba.data(), premultiplied.rgba.size());
  return slot.get();
}

void Canvas::DrawImage(const CanvasImage& image, const Rect& dst, Color tint) {
  if (image.levels.empty() || dst.Empty() || tint.a <= 0.0f) return;
  // The smallest level still at least as tall as the destination, so bilinear filtering
  // never shrinks by more than 2x.
  const CanvasImage::Level* level = &image.levels.front();
  for (const CanvasImage::Level& l : image.levels) {
    if (static_cast<float>(l.height) >= dst.h) level = &l;
  }
  AddImageQuad(level->texture, Rect(0, 0, 1, 1), dst, tint);
}

void Canvas::DrawImagePart(const CanvasImage& image, const Rect& part, const Rect& dst, Color tint, float angle) {
  if (image.levels.empty() || dst.Empty() || tint.a <= 0.0f) return;
  AddImageQuad(image.levels.front().texture, part, dst, tint, angle);
}

void Canvas::DrawImageTriangle(const CanvasImage& image, const Vec2 (&corners)[3], const Vec2 (&uv)[3], Color tint) {
  if (image.levels.empty() || tint.a <= 0.0f) return;
  const u32 base = static_cast<u32>(vertices_.size());
  for (u32 k = 0; k < 3; ++k) {
    CanvasVertex v{};
    v.x = corners[k].x, v.y = corners[k].y;
    v.u = uv[k].x, v.v = uv[k].y;
    v.kind = 2.0f;
    v.color = tint.Pack();
    vertices_.push_back(v);
    indices_.push_back(base + k);
  }
  NoteIndices(3, image.levels.front().texture);
}

void Canvas::AddImageQuad(rhi::TextureHandle texture, const Rect& part, const Rect& dst, Color tint, float angle) {
  const u32 base = static_cast<u32>(vertices_.size());
  float xs[4] = {dst.x, dst.Right(), dst.Right(), dst.x};
  float ys[4] = {dst.y, dst.y, dst.Bottom(), dst.Bottom()};
  if (angle != 0.0f) {
    const float c = std::cos(angle), s = std::sin(angle), mx = dst.x + dst.w * 0.5f, my = dst.y + dst.h * 0.5f;
    for (int k = 0; k < 4; ++k) {
      const float x = xs[k] - mx, y = ys[k] - my;
      xs[k] = mx + x * c - y * s, ys[k] = my + x * s + y * c;
    }
  }
  const float us[4] = {part.x, part.Right(), part.Right(), part.x};
  const float vs[4] = {part.y, part.y, part.Bottom(), part.Bottom()};
  for (int k = 0; k < 4; ++k) {
    CanvasVertex v{};
    v.x = xs[k];
    v.y = ys[k];
    v.u = us[k];
    v.v = vs[k];
    v.kind = 2.0f;
    v.color = tint.Pack();
    vertices_.push_back(v);
  }
  for (u32 idx : {0u, 1u, 2u, 0u, 2u, 3u}) indices_.push_back(base + idx);
  NoteIndices(6, texture);
}

// --- Clipping -------------------------------------------------------------
void Canvas::PushClip(const Rect& r) {
  clipStack_.push_back(clip_);
  clip_ = clip_.Intersected(r);
}

void Canvas::PopClip() {
  SSX_ASSERT(!clipStack_.empty());
  clip_ = clipStack_.back();
  clipStack_.pop_back();
}

// --- Rendering ------------------------------------------------------------
void Canvas::EnsureBuffer(rhi::BufferHandle& buffer, u64& capacity, u64 needed, rhi::BufferUsage usage, const char* name) {
  if (buffer.IsValid() && capacity >= needed) return;
  if (buffer.IsValid()) device_.DestroyBuffer(buffer);
  u64 newCapacity = std::max<u64>(64 * 1024, capacity * 2);
  while (newCapacity < needed) newCapacity *= 2;
  buffer = device_.CreateBuffer({.size = newCapacity, .usage = usage, .debugName = name});
  capacity = newCapacity;
}

void Canvas::Upload(rhi::CommandList& cl) {
  fonts_.Flush();
  if (indices_.empty() || !pipeline_.IsValid()) return;
  const u64 vertexBytes = vertices_.size() * sizeof(CanvasVertex);
  const u64 indexBytes = indices_.size() * sizeof(u32);
  EnsureBuffer(vertexBuffer_, vertexCapacity_, vertexBytes, rhi::BufferUsage::Vertex, "ui vertices");
  EnsureBuffer(indexBuffer_, indexCapacity_, indexBytes, rhi::BufferUsage::Index, "ui indices");
  cl.UploadBuffer(vertexBuffer_, 0, vertices_.data(), vertexBytes);
  cl.UploadBuffer(indexBuffer_, 0, indices_.data(), indexBytes);
}

void Canvas::Draw(rhi::CommandList& cl, Vec2 origin) {
  if (indices_.empty() || !pipeline_.IsValid()) return;

  cl.SetViewport(origin.x, origin.y, width_, height_);
  cl.SetPipeline(pipeline_);

  const float uniforms[4] = {width_, height_, 0.0f, 0.0f};  // ui.hlsl VertexUniforms
  cl.PushVertexUniforms(0, uniforms, sizeof(uniforms));
  cl.SetVertexBuffer(vertexBuffer_, 0);
  cl.SetIndexBuffer(indexBuffer_, 0, rhi::IndexType::U32);

  for (const DrawCommand& cmd : commands_) {
    const float x0 = std::clamp(std::floor(cmd.clip.x), 0.0f, width_);
    const float y0 = std::clamp(std::floor(cmd.clip.y), 0.0f, height_);
    const float x1 = std::clamp(std::ceil(cmd.clip.Right()), 0.0f, width_);
    const float y1 = std::clamp(std::ceil(cmd.clip.Bottom()), 0.0f, height_);
    if (x1 <= x0 || y1 <= y0) continue;
    const rhi::TextureSamplerBinding samplers[2] = {{fonts_.Texture(), sampler_},
                                                    {cmd.image.IsValid() ? cmd.image : white_, sampler_}};
    cl.SetFragmentSamplers(0, samplers, 2);
    cl.SetScissor(static_cast<i32>(origin.x + x0), static_cast<i32>(origin.y + y0), static_cast<u32>(x1 - x0),
                  static_cast<u32>(y1 - y0));
    cl.DrawIndexed(cmd.indexCount, cmd.firstIndex, 0);
  }
}
}  // namespace ssx::render
