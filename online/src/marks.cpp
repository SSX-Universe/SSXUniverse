#include "marks.h"

#include "ssx/rhi/embedded_shader.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

SSX_DECLARE_SHADER(course_mark)

namespace ssx::online {
namespace {

constexpr u32 kCellSize = 256;    // pixels of the texture for a shadow
constexpr u32 kMostCells = 8;     // a side at that size; with more riders than that the cells get smaller
constexpr float kMargin = 0.2f;   // m of nothing around a shape, so that its edge is never the texture's

struct FragmentUniforms {
  float eye[3] = {};
  float nearPlane = 0.0f;
  float forward[3] = {};
  float unusedForward = 0.0f;
  float right[3] = {};
  float strength = 0.0f;
  float up[3] = {};
  float unusedUp = 0.0f;
  float ground[4] = {};
  float cell[4] = {};
  float pixel[2] = {};
  float unused[2] = {};
};

void Put(float (&to)[3], Vec3 v) { to[0] = v.x, to[1] = v.y, to[2] = v.z; }

struct Square {
  float x, y, half;
};
Square Around(const Marks::Shadow& s) {
  return {(s.low.x + s.high.x) * 0.5f, (s.low.y + s.high.y) * 0.5f, std::max(s.high.x - s.low.x, s.high.y - s.low.y) * 0.5f + kMargin};
}

}  // namespace

// --- Drawing ---

Marks::~Marks() {
  if (shapes_) device_.DestroyTexture(shapes_);
  for (const rhi::SamplerHandle s : {depthSampler_, shadowSampler_}) {
    if (s) device_.DestroySampler(s);
  }
  if (shadowPipeline_) device_.DestroyPipeline(shadowPipeline_);
  if (vertexShader_) device_.DestroyShader(vertexShader_);
  if (fragmentShader_) device_.DestroyShader(fragmentShader_);
}

bool Marks::Init(rhi::Format colourFormat) {
  if (!rhi::CreateEmbeddedShader(device_, SSX_SHADER_VERTEX(course_mark), 0, 0, vertexShader_)) return false;
  if (!rhi::CreateEmbeddedShader(device_, SSX_SHADER_FRAGMENT(course_mark), 2, 1, fragmentShader_)) return false;
  rhi::GraphicsPipelineDesc desc;
  desc.vertexShader = vertexShader_;
  desc.fragmentShader = fragmentShader_;
  desc.vertexStride = sizeof(CourseVertex);
  desc.vertexAttributes = {
      {.location = 0, .format = rhi::VertexFormat::Float3, .offset = offsetof(CourseVertex, position)},
      {.location = 1, .format = rhi::VertexFormat::Float2, .offset = offsetof(CourseVertex, uv)},
      {.location = 2, .format = rhi::VertexFormat::UByte4_Unorm, .offset = offsetof(CourseVertex, colour)},
      {.location = 3, .format = rhi::VertexFormat::UByte4_Unorm, .offset = offsetof(CourseVertex, normal)},
  };
  desc.colorFormat = colourFormat;
  desc.blend = rhi::BlendMode::Custom;
  desc.blendState = {.colorOp = rhi::BlendOp::ReverseSubtract, .srcColor = rhi::BlendFactor::One, .dstColor = rhi::BlendFactor::One,
                     .srcAlpha = rhi::BlendFactor::Zero, .dstAlpha = rhi::BlendFactor::One};
  desc.debugName = "rider shadow";
  shadowPipeline_ = device_.CreateGraphicsPipeline(desc);
  depthSampler_ = device_.CreateSampler({.minFilter = rhi::Filter::Nearest, .magFilter = rhi::Filter::Nearest, .debugName = "course depth sampler"});
  shadowSampler_ = device_.CreateSampler({.debugName = "rider shadow sampler"});
  return shadowPipeline_.IsValid() && depthSampler_.IsValid() && shadowSampler_.IsValid();
}

Vec3 Marks::Cell(size_t index) const {
  const float side = 1.0f / static_cast<float>(cells_);
  return {static_cast<float>(index % cells_) * side, static_cast<float>(index / cells_) * side, side};
}

void Marks::Begin(std::vector<Shadow> shadows, const View& view, std::vector<CourseVertex>& vertices, std::vector<u32>& indices) {
  shadows_ = std::move(shadows);
  firstCorner_ = static_cast<u32>(indices.size());
  for (Shadow& s : shadows_) {
    // The part of the picture it can be in: all from the rider down to far below them.
    constexpr float kDown = 60.0f;
    const Square q = Around(s);
    float left = 1.0f, right = -1.0f, bottom = 1.0f, top = -1.0f;
    for (u32 c = 0; c < 8; ++c) {
      const Vec3 p{q.x + (c & 1 ? q.half : -q.half), q.y + (c & 2 ? q.half : -q.half), c & 4 ? s.high.z : s.low.z - kDown};
      const Vec3 off = p - view.camera.position;
      const auto row = [&](int i) { return view.clipRows[i][0] * off.x + view.clipRows[i][1] * off.y + view.clipRows[i][2] * off.z + view.clipRows[i][3]; };
      const float w = row(3);
      if (w < view.nearPlane) {  // around the eye: anywhere
        left = bottom = -1.0f;
        right = top = 1.0f;
        break;
      }
      left = std::min(left, row(0) / w), right = std::max(right, row(0) / w);
      bottom = std::min(bottom, row(1) / w), top = std::max(top, row(1) / w);
    }
    left = std::max(left, -1.0f), right = std::min(right, 1.0f), bottom = std::max(bottom, -1.0f), top = std::min(top, 1.0f);
    const u32 first = static_cast<u32>(vertices.size());
    for (const Vec2 corner : {Vec2{left, bottom}, Vec2{right, bottom}, Vec2{left, top}, Vec2{right, top}}) {
      CourseVertex v;
      v.position = {corner.x, corner.y, 0.0f};
      vertices.push_back(v);
    }
    s.seen = right > left && top > bottom;
    for (const u32 corner : {0u, 1u, 2u, 2u, 1u, 3u}) indices.push_back(first + (s.seen ? corner : 0u));
  }
}

void Marks::DrawShapes(rhi::CommandList& cl, const FigureMeshes& figures) {
  if (shadows_.empty()) return;
  const u32 cells = static_cast<u32>(std::ceil(std::sqrt(static_cast<float>(shadows_.size()))));
  if (cells != cells_) {
    if (shapes_) device_.DestroyTexture(shapes_);
    cells_ = cells;
    const u32 size = std::min(cells, kMostCells) * kCellSize;
    shapes_ = device_.CreateTexture({.width = size, .height = size, .format = rhi::Format::RGBA8_Unorm,
                                     .usage = rhi::TextureUsage::Sampled | rhi::TextureUsage::ColorTarget, .debugName = "rider shapes from above"});
  }
  const u32 size = std::min(cells_, kMostCells) * kCellSize;
  cl.BeginRendering({.color = shapes_, .colorLoad = rhi::LoadOp::Clear, .clear = {0.0f, 0.0f, 0.0f, 0.0f}});
  cl.SetPipeline(figures.ShapePipeline());
  const float still[20] = {};
  cl.PushVertexUniforms(0, still, sizeof(still));  // the eye's place doesn't count from above
  for (size_t i = 0; i < shadows_.size(); ++i) {
    if (!shadows_[i].seen) continue;
    const Vec3 cell = Cell(i) * static_cast<float>(size);
    cl.SetViewport(cell.x, cell.y, cell.z, cell.z);
    cl.SetScissor(static_cast<i32>(cell.x), static_cast<i32>(cell.y), static_cast<u32>(cell.z), static_cast<u32>(cell.z));
    const Square q = Around(shadows_[i]);
    const float square[3] = {q.x, q.y, 1.0f / q.half};
    figures.Bind(cl, shadows_[i].figure);
    figures.Tell(cl, shadows_[i].figure, 0.0f, &square);
    for (const Shape& shape : shadows_[i].triangles) {
      const float strength[4] = {shape.strength};
      cl.PushFragmentUniforms(0, strength, sizeof(strength));
      cl.DrawIndexed(shape.count, shape.firstIndex, 0);
    }
  }
  cl.EndRendering();
}

void Marks::Draw(rhi::CommandList& cl, const View& view, rhi::BufferHandle vertices, rhi::BufferHandle indices, rhi::TextureHandle depth, u32 width,
                 u32 height, float shade) {
  if (shadows_.empty()) return;
  FragmentUniforms fragment;
  const float tall = std::tan(view.camera.fieldOfView * 0.5f);
  const Vec3 forward = view.camera.Forward(), right = view.camera.Right();
  Put(fragment.eye, view.camera.position);
  Put(fragment.forward, forward);
  Put(fragment.right, right * (tall * view.aspect));
  Put(fragment.up, Cross(right, forward) * tall);
  fragment.nearPlane = view.nearPlane;
  fragment.pixel[0] = 1.0f / static_cast<float>(width);
  fragment.pixel[1] = 1.0f / static_cast<float>(height);
  fragment.strength = shade;
  cl.SetVertexBuffer(vertices, 0);
  cl.SetIndexBuffer(indices, 0, rhi::IndexType::U32);
  cl.SetPipeline(shadowPipeline_);
  const rhi::TextureSamplerBinding bindings[2] = {{depth, depthSampler_}, {shapes_, shadowSampler_}};
  cl.SetFragmentSamplers(0, bindings, 2);
  for (size_t i = 0; i < shadows_.size(); ++i) {
    const Square q = Around(shadows_[i]);
    const Vec3 cell = Cell(i);
    const float ground[4] = {q.x, q.y, 1.0f / q.half, shadows_[i].high.z}, where[4] = {cell.x, cell.y, cell.z, cell.z};
    std::copy_n(ground, 4, fragment.ground);
    std::copy_n(where, 4, fragment.cell);
    cl.PushFragmentUniforms(0, &fragment, sizeof(fragment));
    cl.DrawIndexed(6, firstCorner_ + static_cast<u32>(i) * 6, 0);
  }
}

}  // namespace ssx::online
