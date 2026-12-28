#pragma once

#include "ssx/core/image.h"
#include "ssx/core/math.h"
#include "ssx/render/font_atlas.h"
#include "ssx/rhi/device.h"

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace ssx::render {

// Layout of one vertex as the UI shader reads it. Exposed for tests.
struct CanvasVertex {
  float x, y;            // position, pixels
  float u, v;            // glyph atlas coordinates
  float localX, localY;  // position relative to the shape centre
  float halfW, halfH;    // shape half extents
  float radius;          // corner radius
  float border;          // stroke width; <= 0 fills the shape
  float kind;            // 0 = shape, 1 = glyph, 2 = image
  u32 color;             // RGBA8
};
static_assert(sizeof(CanvasVertex) == 48, "CanvasVertex must match the vertex layout in ui.hlsl");

// An image ready to draw: a premultiplied mip chain (each level half the size of the last),
// so a large image drawn small stays smooth instead of shimmering.
struct CanvasImage {
  u32 width = 0;
  u32 height = 0;
  struct Level {
    rhi::TextureHandle texture;
    u32 width = 0;
    u32 height = 0;
  };
  std::vector<Level> levels;
};

// Makes one from a picture whose alpha is not multiplied in yet. Whoever makes it destroys it, before the device.
CanvasImage MakeCanvasImage(rhi::Device& device, Image image);
void DestroyCanvasImage(rhi::Device& device, CanvasImage& image);

// Immediate-mode 2D drawing. All coordinates are in pixels with the origin at the
// top left. Typical frame: Begin, any number of Fill*/Stroke*/Draw* calls, then Upload before
// the render pass and Draw inside it.
class Canvas {
public:
  Canvas(rhi::Device& device, FontAtlas& fonts);
  ~Canvas();
  Canvas(const Canvas&) = delete;
  Canvas& operator=(const Canvas&) = delete;

  // Creates the pipeline and GPU resources.
  bool Init();

  void Begin(float width, float height);

  // --- Shapes (anti-aliased) ---
  void FillRect(const Rect& r, Color c, float radius = 0.0f);
  void StrokeRect(const Rect& r, Color c, float thickness, float radius = 0.0f);
  void FillRectGradientV(const Rect& r, Color top, Color bottom);
  void FillRectGradientH(const Rect& r, Color left, Color right);
  void FillCircle(Vec2 center, float radius, Color c);
  void StrokeCircle(Vec2 center, float radius, Color c, float thickness);
  // With a colour at each corner. Its edges are not smoothed, so that several of them make a shape without seams.
  void FillTriangle(const Vec2 (&corners)[3], const Color (&colours)[3]);
  // Capsule with round caps.
  void DrawLine(Vec2 a, Vec2 b, float thickness, Color c);
  // `angle` in radians; the rect's width runs along the rotated x axis.
  void FillRotatedRect(Vec2 center, Vec2 size, float angle, Color c, float radius = 0.0f);

  // --- Text ---
  // `baseline` is the left end of the text baseline. Returns the width drawn.
  float DrawTextBaseline(FontId font, float pixelSize, Vec2 baseline, Color c, std::string_view utf8);
  float MeasureText(FontId font, float pixelSize, std::string_view utf8) const;

  // --- Images ---
  // Loads an uncompressed TGA (see ssx/core/image.h) once and caches it by path. Returns null
  // if the file is missing or unreadable (also cached, so a missing file costs nothing per frame).
  const CanvasImage* LoadImageFile(const std::string& path);
  // Lets go of the files kept from this folder, so that they are read again. Before anything of them is drawn this frame.
  void ForgetImageFiles(const std::string& folder);
  // The same for a picture made in memory, cached by `key` (which must change when the picture does).
  const CanvasImage* ImageFromPixels(const std::string& key, const Image& image);
  // The same, with `make` asked for the pixels only when there is none under `key` yet. ForgetImageFiles lets go of these too.
  const CanvasImage* ImageFrom(const std::string& key, const std::function<Image()>& make);
  // A picture that changes from frame to frame (one drawn on the CPU): made the first time, its pixels replaced on
  // each call after. A new size makes it again.
  const CanvasImage* LiveImage(const std::string& key, const Image& image);
  // Draws image stretched to dst, multiplied by 	int.
  void DrawImage(const CanvasImage& image, const Rect& dst, Color tint = Color(1, 1, 1, 1));
  // Only `part` of it (0 to 1 both ways), as it is in the picture itself: sheets of small pictures don't mix when shrunk.
  // `angle` turns it about the middle of dst, in radians from +x towards +y.
  void DrawImagePart(const CanvasImage& image, const Rect& part, const Rect& dst, Color tint = Color(1, 1, 1, 1), float angle = 0.0f);
  // A triangle of a picture, which has `uv` (0 to 1 both ways, held at the picture's edges) at its corners. Its edges are not
  // smoothed, so that several of them make a shape without seams.
  void DrawImageTriangle(const CanvasImage& image, const Vec2 (&corners)[3], const Vec2 (&uv)[3], Color tint = Color(1, 1, 1, 1));
  FontAtlas& Fonts() { return fonts_; }

  // --- Clipping ---
  void PushClip(const Rect& r);
  void PopClip();

  // Uploads pending glyphs and this frame's geometry. Call before the render pass starts.
  void Upload(rhi::CommandList& cl);
  // Issues the draw calls. Call inside the render pass, after Upload. `origin` places the
  // canvas inside the backbuffer (for letterboxing); everything drawn stays within
  // origin + the size given to Begin.
  void Draw(rhi::CommandList& cl, Vec2 origin = {});

  // Inspection, used by tests.
  size_t VertexCount() const { return vertices_.size(); }
  size_t IndexCount() const { return indices_.size(); }
  size_t DrawCommandCount() const { return commands_.size(); }

private:
  struct DrawCommand {
    Rect clip;
    u32 firstIndex;
    u32 indexCount;
    rhi::TextureHandle image;  // bound to sampler slot 1; invalid = nothing drawn here needs one
  };

  void AddShape(Vec2 center, Vec2 half, float angle, float radius, float border, const Color corners[4]);
  void AddGlyphQuad(float x0, float y0, float x1, float y1, const GlyphInfo& g, Color c);
  void AddImageQuad(rhi::TextureHandle texture, const Rect& part, const Rect& dst, Color tint, float angle = 0.0f);
  void NoteIndices(u32 count, rhi::TextureHandle image = {});
  void EnsureBuffer(rhi::BufferHandle& buffer, u64& capacity, u64 needed, rhi::BufferUsage usage, const char* name);

  rhi::Device& device_;
  FontAtlas& fonts_;

  rhi::SamplerHandle sampler_;
  rhi::TextureHandle white_;  // slot 1 placeholder when a draw uses no image
  std::unordered_map<std::string, std::unique_ptr<CanvasImage>> images_;
  rhi::ShaderHandle vertexShader_;
  rhi::ShaderHandle fragmentShader_;
  rhi::PipelineHandle pipeline_;
  rhi::BufferHandle vertexBuffer_;
  rhi::BufferHandle indexBuffer_;
  u64 vertexCapacity_ = 0;
  u64 indexCapacity_ = 0;

  std::vector<CanvasVertex> vertices_;
  std::vector<u32> indices_;
  std::vector<DrawCommand> commands_;
  std::vector<Rect> clipStack_;
  Rect clip_;
  float width_ = 0.0f;
  float height_ = 0.0f;
};

}  // namespace ssx::render
