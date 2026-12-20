#include "ssx/online/figure_picture.h"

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
struct MaterialUniforms {
  float alphaCutoff = 0.0f;
  float unused[7] = {};
};

}  // namespace

FigurePicture::~FigurePicture() {
  Release();
  for (const rhi::TextureHandle t : {white_, colour_, depth_}) {
    if (t) device_.DestroyTexture(t);
  }
  if (sampler_) device_.DestroySampler(sampler_);
  for (const rhi::PipelineHandle p : {solid_, over_}) {
    if (p) device_.DestroyPipeline(p);
  }
  if (vertexShader_) device_.DestroyShader(vertexShader_);
  if (fragmentShader_) device_.DestroyShader(fragmentShader_);
}

void FigurePicture::Release() {
  for (const Texture& t : textures_) device_.DestroyTexture(t.handle);
  textures_.clear();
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
  sampler_ = device_.CreateSampler({.mipmapMode = rhi::MipmapMode::Linear, .addressModeU = rhi::AddressMode::Repeat,
                                    .addressModeV = rhi::AddressMode::Repeat, .debugName = "figure picture sampler"});
  white_ = device_.CreateTexture({.width = 1, .height = 1, .debugName = "figure picture white"});
  const u8 pixel[4] = {255, 255, 255, 255};
  if (white_) device_.UpdateTexture(white_, {0, 0, 1, 1}, pixel, sizeof(pixel));
  return solid_.IsValid() && over_.IsValid() && sampler_.IsValid() && white_.IsValid();
}

bool FigurePicture::SetFigure(const Figure& figure) {
  Release();
  std::string error;
  if (!ValidFigure(figure, &error) || figure.vertices.empty() || figure.indices.empty()) {
    log::Error("A character can't be drawn: {}", error.empty() ? "there is nothing of them" : error);
    return false;
  }
  for (const FigurePart& part : figure.parts) {
    Texture& to = textures_.emplace_back();
    if (part.texture < 0) continue;
    Image image = figure.textures[static_cast<size_t>(part.texture)];
    // What a solid part's texture keeps there isn't opacity.
    for (size_t i = 3; !part.seeThrough && i < image.rgba.size(); i += 4) image.rgba[i] = 255;
    const u32 levels = static_cast<u32>(std::bit_width(std::max(image.width, image.height)));
    to.handle = device_.CreateTexture({.width = image.width, .height = image.height, .usage = rhi::TextureUsage::Sampled | rhi::TextureUsage::ColorTarget,
                                       .mipLevels = levels, .debugName = "figure picture texture"});
    if (!to.handle) continue;
    device_.UpdateTexture(to.handle, {0, 0, image.width, image.height}, image.rgba.data(), image.rgba.size());
    to.needsMipmaps = levels > 1;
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

void FigurePicture::Draw(rhi::CommandList& cl, const Standing::State& state) {
  if (!colour_ || !depth_) return;
  const bool shows = HasFigure() && !state.bones.empty();
  if (shows) {
    for (Texture& t : textures_) {
      if (t.needsMipmaps) cl.GenerateMipmaps(t.handle);
      t.needsMipmaps = false;
    }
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
    float rows[4][4] = {};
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
      const rhi::TextureSamplerBinding bindings[3] = {{texture, sampler_}, {white_, sampler_}, {white_, sampler_}};
      const MaterialUniforms material{.alphaCutoff = cutoff};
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
  }
  cl.EndRendering();
}

}  // namespace ssx::online
