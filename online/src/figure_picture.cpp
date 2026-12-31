#include "ssx/online/figure_picture.h"

#include "detail_texture.h"

#include "course_uniforms.h"
#include "ssx/core/log.h"
#include "ssx/rhi/embedded_shader.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>

SSX_DECLARE_SHADER(course)

namespace ssx::online {
namespace {

constexpr u32 kSmoothing = 2;  // drawn this many times as large each way
constexpr u32 kLargest = 8192;

// As the course shader has them (online/shaders/course.hlsl).
struct PlaceUniforms {
  float worldRows[3][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}};
  float uvOffset[2] = {};
  float unused[2] = {};
};
struct FrameUniforms {
  float fog[8] = {0, 0, 0, 0, 1, 1, 0, 0};  // none of it
  float eye[4] = {};
  float groundTurn[4] = {};
};

}  // namespace

FigurePicture::~FigurePicture() {
  Release();
  for (const rhi::TextureHandle t : {white_, colour_, depth_}) {
    if (t) device_.DestroyTexture(t);
  }
  if (sprayVertices_) device_.DestroyBuffer(sprayVertices_);
  for (const rhi::SamplerHandle s : {sampler_, edges_}) {
    if (s) device_.DestroySampler(s);
  }
  for (const rhi::PipelineHandle p : {solid_, over_, light_}) {
    if (p) device_.DestroyPipeline(p);
  }
  if (vertexShader_) device_.DestroyShader(vertexShader_);
  if (fragmentShader_) device_.DestroyShader(fragmentShader_);
}

void FigurePicture::Release() {
  for (const Texture& t : textures_) device_.DestroyTexture(t.handle);
  textures_.clear();
  for (std::vector<Texture>* set : {&pictures_, &lights_, &shines_}) {
    for (const Texture& t : *set) {
      if (t.handle) device_.DestroyTexture(t.handle);
    }
    set->clear();
  }
  if (vertices_) device_.DestroyBuffer(vertices_);
  if (indices_) device_.DestroyBuffer(indices_);
  vertices_ = {}, indices_ = {};
  figure_ = {};
}

bool FigurePicture::Init() {
  if (!rhi::CreateEmbeddedShader(device_, SSX_SHADER_VERTEX(course), 0, 2, vertexShader_)) return false;
  if (!rhi::CreateEmbeddedShader(device_, SSX_SHADER_FRAGMENT(course), 3, 2, fragmentShader_)) return false;
  rhi::GraphicsPipelineDesc desc;
  desc.vertexShader = vertexShader_;
  desc.fragmentShader = fragmentShader_;
  desc.vertexStride = sizeof(CourseVertex);
  desc.vertexAttributes = {
      {.location = 0, .format = rhi::VertexFormat::Float3, .offset = offsetof(CourseVertex, position)},
      {.location = 1, .format = rhi::VertexFormat::Float2, .offset = offsetof(CourseVertex, uv)},
      {.location = 2, .format = rhi::VertexFormat::Float2, .offset = offsetof(CourseVertex, lightUv)},
      {.location = 3, .format = rhi::VertexFormat::UByte4_Unorm, .offset = offsetof(CourseVertex, colour)},
      {.location = 4, .format = rhi::VertexFormat::UByte4_Unorm, .offset = offsetof(CourseVertex, normal)},
  };
  desc.colorFormat = rhi::Format::RGBA8_Unorm;
  desc.depthFormat = rhi::Format::D32_Float;
  desc.blend = rhi::BlendMode::Alpha;  // over nothing, which leaves the colours multiplied by their opacity
  desc.depth = {.test = true, .write = true, .compare = rhi::CompareOp::GreaterOrEqual};
  desc.debugName = "figure picture";
  solid_ = device_.CreateGraphicsPipeline(desc);
  desc.depth.write = false;
  over_ = device_.CreateGraphicsPipeline(desc);
  // Light adds to what is there. The picture is as opaque as it is strong, or a menu would show nothing of it beside them.
  desc.blend = rhi::BlendMode::Custom;
  desc.blendState = {.srcColor = rhi::BlendFactor::SrcAlpha, .dstColor = rhi::BlendFactor::One, .srcAlpha = rhi::BlendFactor::One, .dstAlpha = rhi::BlendFactor::OneMinusSrcAlpha};
  light_ = device_.CreateGraphicsPipeline(desc);
  sampler_ = device_.CreateSampler({.mipmapMode = rhi::MipmapMode::Linear, .addressModeU = rhi::AddressMode::Repeat,
                                    .addressModeV = rhi::AddressMode::Repeat, .debugName = "figure picture sampler"});
  edges_ = device_.CreateSampler({.mipmapMode = rhi::MipmapMode::Linear, .addressModeU = rhi::AddressMode::ClampToEdge,
                                  .addressModeV = rhi::AddressMode::ClampToEdge, .debugName = "figure picture edges"});
  white_ = device_.CreateTexture({.width = 1, .height = 1, .debugName = "figure picture white"});
  const u8 pixel[4] = {255, 255, 255, 255};
  if (white_) device_.UpdateTexture(white_, {0, 0, 1, 1}, pixel, sizeof(pixel));
  return solid_.IsValid() && over_.IsValid() && light_.IsValid() && sampler_.IsValid() && edges_.IsValid() && white_.IsValid();
}

// The same light, with its brightness in the alpha: a menu shows the picture by its alpha, so black has to be clear.
static Image AsLight(Image image) {
  const auto change = [](std::span<u8> rgba) {
    for (size_t i = 0; i + 3 < rgba.size(); i += 4) {
      const int bright = std::max({rgba[i], rgba[i + 1], rgba[i + 2]});
      for (size_t c = 0; c < 3; ++c) rgba[i + c] = bright ? static_cast<u8>(rgba[i + c] * 255 / bright) : u8{0};
      rgba[i + 3] = static_cast<u8>(rgba[i + 3] * bright / 255);
    }
  };
  change(image.rgba);
  ChangeDetail(image, change);
  return image;
}

FigurePicture::Texture FigurePicture::MakeTexture(const Image& image, const char* name, bool solid) {
  const u32 levels = static_cast<u32>(std::bit_width(std::max(image.width, image.height)));
  Texture t;
  if (const auto detail = ReadDetail(image); detail && (t.handle = DetailRoom(device_).Make(*detail, std::max(image.width, image.height), solid, name, t.needsMipmaps))) return t;
  t.handle = device_.CreateTexture({.width = image.width, .height = image.height, .usage = rhi::TextureUsage::Sampled | rhi::TextureUsage::ColorTarget,
                                    .mipLevels = levels, .debugName = name});
  if (!t.handle) return t;
  device_.UpdateTexture(t.handle, {0, 0, image.width, image.height}, image.rgba.data(), image.rgba.size());
  t.needsMipmaps = levels > 1;
  return t;
}

bool FigurePicture::SetFigure(const Figure& figure, std::span<const Image> pictures) {
  Release();
  std::string error;
  if (!ValidFigure(figure, &error) || figure.vertices.empty() || figure.indices.empty()) {
    log::Error("A character can't be drawn: {}", error.empty() ? "there is nothing of them" : error);
    return false;
  }
  for (const FigurePart& part : figure.parts) {
    Texture& to = textures_.emplace_back();
    const bool shines = part.shine >= 0 && part.shineBy > 0.0f;
    shines_.push_back(shines ? MakeTexture(figure.textures[static_cast<size_t>(part.shine)], "figure picture shine") : Texture{});
    if (part.texture < 0) continue;
    Image image = figure.textures[static_cast<size_t>(part.texture)];
    // What a solid part's texture keeps there isn't opacity, but may be how much it shines.
    const bool solid = !part.seeThrough && !(shines && part.shinesByAlpha);
    for (size_t i = 3; solid && i < image.rgba.size(); i += 4) image.rgba[i] = 255;
    to = MakeTexture(image, "figure picture texture", solid);
  }
  for (const Image& image : pictures) {
    pictures_.push_back(image.Empty() ? Texture{} : MakeTexture(image, "figure picture spray"));
    lights_.push_back(image.Empty() ? Texture{} : MakeTexture(AsLight(image), "figure picture light"));
  }
  figure_ = figure;
  figure_.textures.clear();
  posed_.assign(figure_.vertices.size(), {});
  vertices_ = device_.CreateBuffer({posed_.size() * sizeof(CourseVertex), rhi::BufferUsage::Vertex, "figure picture vertices"});
  indices_ = device_.CreateBuffer({figure_.indices.size() * sizeof(u32), rhi::BufferUsage::Index, "figure picture indices"});
  indicesSent_ = false;
  if (vertices_ && indices_) return true;
  Release();
  return false;
}

void FigurePicture::Resize(Vec2 screen, const Rect& part) {
  screen_ = {std::max(screen.x, 1.0f), std::max(screen.y, 1.0f)};
  part_ = {part.x, part.y, std::max(part.w, 1.0f), std::max(part.h, 1.0f)};
  const auto pixels = [](float v) { return std::clamp(static_cast<u32>(v) * kSmoothing, 1u, kLargest); };
  const u32 width = pixels(part_.w), height = pixels(part_.h);
  if (colour_ && width == width_ && height == height_) return;
  if (colour_) device_.DestroyTexture(colour_);
  if (depth_) device_.DestroyTexture(depth_);
  colour_ = device_.CreateTexture({.width = width, .height = height, .format = rhi::Format::RGBA8_Unorm,
                                   .usage = rhi::TextureUsage::Sampled | rhi::TextureUsage::ColorTarget, .debugName = "figure picture"});
  depth_ = device_.CreateTexture({.width = width, .height = height, .format = rhi::Format::D32_Float, .usage = rhi::TextureUsage::DepthTarget,
                                  .debugName = "figure picture depth"});
  width_ = width, height_ = height;
}

// Squares that face the eye, each of two triangles.
void FigurePicture::PlaceSpray(const Standing::State& state) {
  spray_.clear(), puffs_.clear();
  if (!state.spray) return;
  const Vec3 forward = state.camera.Forward(), right = state.camera.Right(), up = Cross(right, forward);
  for (const RiderSpray::Puff& p : state.spray->puffs) {
    if (p.picture < 0 || static_cast<size_t>(p.picture) >= pictures_.size() || !pictures_[static_cast<size_t>(p.picture)].handle) continue;
    const u32 picture = static_cast<u32>(p.picture);
    const bool adds = p.blend != SpriteBlend::Alpha;
    if (puffs_.empty() || puffs_.back().picture != picture || puffs_.back().adds != adds) puffs_.push_back({picture, adds, static_cast<u32>(spray_.size()), 0});
    puffs_.back().count += 6;
    for (const Vec2 corner : {Vec2{-1, 1}, Vec2{1, 1}, Vec2{-1, -1}, Vec2{-1, -1}, Vec2{1, 1}, Vec2{1, -1}}) {
      CourseVertex v;
      v.position = p.place + right * (corner.x * p.radius) + up * (corner.y * p.radius);
      v.uv = {0.5f + 0.5f * corner.x, 0.5f - 0.5f * corner.y};
      for (size_t i = 0; i < 4; ++i) v.colour[i] = static_cast<u8>(std::clamp(p.colour[i], 0.0f, 1.0f) * kLightOne + 0.5f);
      spray_.push_back(v);
    }
  }
}

void FigurePicture::Draw(rhi::CommandList& cl, const Standing::State& state) {
  if (!colour_ || !depth_) return;
  const bool shows = HasFigure() && !state.bones.empty();
  if (shows) {
    for (Texture& t : textures_) {
      if (t.needsMipmaps) cl.GenerateMipmaps(t.handle);
      t.needsMipmaps = false;
    }
    for (std::vector<Texture>* set : {&pictures_, &lights_, &shines_}) {
      for (Texture& t : *set) {
        if (t.needsMipmaps) cl.GenerateMipmaps(t.handle);
        t.needsMipmaps = false;
      }
    }
    PlaceSpray(state);
    if (spray_.size() > sprayRoom_) {
      if (sprayVertices_) device_.DestroyBuffer(sprayVertices_);
      sprayRoom_ = std::max<size_t>(spray_.size() * 2, 600);
      sprayVertices_ = device_.CreateBuffer({sprayRoom_ * sizeof(CourseVertex), rhi::BufferUsage::Vertex, "figure picture spray"});
      if (!sprayVertices_) sprayRoom_ = 0;
    }
    if (!sprayVertices_) puffs_.clear();
    else if (!spray_.empty()) cl.UploadBuffer(sprayVertices_, 0, spray_.data(), spray_.size() * sizeof(CourseVertex));
    PoseFigure(figure_, state.bones, state.shapes, state.light, state.rim, state.camera.position, posed_.data());
    cl.UploadBuffer(vertices_, 0, posed_.data(), posed_.size() * sizeof(CourseVertex));
    if (!indicesSent_) cl.UploadBuffer(indices_, 0, figure_.indices.data(), figure_.indices.size() * sizeof(u32));
    indicesSent_ = true;
  }
  rhi::RenderPassDesc pass;
  pass.color = colour_;
  pass.colorLoad = rhi::LoadOp::Clear;
  pass.clear = {0.0f, 0.0f, 0.0f, 0.0f};
  pass.depth = depth_;
  pass.depthLoad = rhi::LoadOp::Clear;
  pass.clearDepth = 0.0f;  // reversed: 0 is far
  cl.BeginRendering(pass);
  if (shows) {
    // The screen's view, of which the picture is only a part.
    const Vec3 forward = state.camera.Forward(), right = state.camera.Right(), up = Cross(right, forward), eye = state.camera.position;
    const float fy = 1.0f / std::tan(state.camera.fieldOfView * 0.5f), fx = fy * screen_.y / screen_.x;
    const float wide = screen_.x / part_.w, high = screen_.y / part_.h;
    const float aside = (screen_.x - 2.0f * part_.x - part_.w) / part_.w, above = (2.0f * part_.y + part_.h - screen_.y) / part_.h;
    constexpr float kNear = 0.05f;  // m
    float rows[5][4] = {};  // the last: the eye's place, which is in the others here, as all of this is near 0
    const auto row = [&](int i, Vec3 axis) {
      rows[i][0] = axis.x, rows[i][1] = axis.y, rows[i][2] = axis.z;
      rows[i][3] = -Dot(axis, eye);
    };
    row(0, right * (fx * wide) + forward * aside);
    row(1, up * (fy * high) + forward * above);
    rows[2][3] = kNear;
    row(3, forward);
    cl.PushVertexUniforms(0, rows, sizeof(rows));
    const PlaceUniforms place;
    cl.PushVertexUniforms(1, &place, sizeof(place));
    FrameUniforms frame;
    frame.eye[0] = eye.x, frame.eye[1] = eye.y, frame.eye[2] = eye.z;
    cl.PushFragmentUniforms(0, &frame, sizeof(frame));
    cl.SetVertexBuffer(vertices_, 0);
    cl.SetIndexBuffer(indices_, 0, rhi::IndexType::U32);
    const auto draw = [&](size_t i, rhi::PipelineHandle pipeline, float cutoff) {
      const FigurePart& part = figure_.parts[i];
      if (part.indexCount == 0) return;
      const rhi::TextureHandle texture = textures_[i].handle ? textures_[i].handle : white_;
      const bool shines = shines_[i].handle.IsValid();
      const rhi::TextureSamplerBinding bindings[3] = {{texture, sampler_}, {white_, sampler_}, {shines ? shines_[i].handle : white_, edges_}};
      MaterialUniforms material{.alphaCutoff = cutoff};
      if (shines) {
        material.reflects = static_cast<float>(CourseReflection::Around);
        material.reflectsByAlpha = part.shinesByAlpha ? 1.0f : 0.0f;
        material.reflectsBy = std::min(part.shineBy, 1.0f);
        // As good as solid: at exactly 1 the texture's alpha would be the picture's opacity.
        if (part.shinesByAlpha && !part.seeThrough) material.hides = 1.0f, material.strength = 0.999f;
      }
      cl.SetPipeline(pipeline);
      cl.SetFragmentSamplers(0, bindings, 3);
      cl.PushFragmentUniforms(1, &material, sizeof(material));
      cl.DrawIndexed(part.indexCount, part.firstIndex, 0);
    };
    // See-through hair and the like: first what is nearly solid, which hides what is behind it, then the rest over that.
    for (size_t i = 0; i < figure_.parts.size(); ++i) draw(i, solid_, figure_.parts[i].seeThrough ? 0.6f : 0.0f);
    for (size_t i = 0; i < figure_.parts.size(); ++i) {
      if (figure_.parts[i].seeThrough) draw(i, over_, 0.02f);
    }
    if (!puffs_.empty()) cl.SetVertexBuffer(sprayVertices_, 0);
    for (const Puffs& p : puffs_) {
      const rhi::TextureSamplerBinding bindings[3] = {{(p.adds ? lights_ : pictures_)[p.picture].handle, sampler_}, {white_, sampler_}, {white_, sampler_}};
      const MaterialUniforms material{};
      cl.SetPipeline(p.adds ? light_ : over_);
      cl.SetFragmentSamplers(0, bindings, 3);
      cl.PushFragmentUniforms(1, &material, sizeof(material));
      cl.Draw(p.count, p.first);
    }
  }
  cl.EndRendering();
}

}  // namespace ssx::online
