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
constexpr float kTolerance = 0.35f;  // m: how far from a track's points the snow may curve away
constexpr float kTurn = 0.999f;   // the cosine of a turn that needs a new point

enum Kind { kShape, kShadow, kTrack };

struct VertexUniforms {
  float clipRows[4][4] = {};
  float square[4] = {};
  float kind = 0.0f;
  float unused[3] = {};
};
struct FragmentUniforms {
  float eye[3] = {};
  float nearPlane = 0.0f;
  float forward[3] = {};
  float kind = 0.0f;
  float right[3] = {};
  float strength = 0.0f;
  float up[3] = {};
  float tolerance = 0.0f;
  float ground[4] = {};
  float cell[4] = {};
  float pixel[2] = {};
  float unused[2] = {};
};

void Put(float (&to)[3], Vec3 v) { to[0] = v.x, to[1] = v.y, to[2] = v.z; }

// 0 to 1, always the same for the same number.
float Own(u32 number) {
  u32 h = number * 2654435761u;
  h = (h ^ (h >> 15)) * 2246822519u;
  return static_cast<float>((h ^ (h >> 13)) & 0xFFFF) / 65535.0f;
}

struct Square {
  float x, y, half;
};
Square Around(const Marks::Shadow& s) {
  return {(s.low.x + s.high.x) * 0.5f, (s.low.y + s.high.y) * 0.5f, std::max(s.high.x - s.low.x, s.high.y - s.low.y) * 0.5f + kMargin};
}

}  // namespace

// --- Tracks ---

void Track::Follow(const Pressing& now, const CourseTracks& look) {
  if (look.texture < 0 || !now.on) {
    on_ = moving_ = false;
    return;
  }
  const auto middle = [](const Point& p) { return (p.left + p.right) * 0.5f; };
  Point p{now.left, now.right, now.up, now.aside};
  if (on_ && points_.size() >= 2 && Length(middle(p) - middle(points_[points_.size() - 2])) > 20.0f) on_ = moving_ = false;  // put somewhere else
  p.begins = !on_;
  if (moving_ && points_.size() >= 2) {
    const Point& last = points_[points_.size() - 2];
    p.begins = points_.back().begins;
    p.number = points_.back().number;
    p.crestLeft = points_.back().crestLeft;
    p.crestRight = points_.back().crestRight;
    points_.back() = p;
    // Far enough from the point before, or the way turned: the next frames' place is a new point.
    const Vec3 way = middle(p) - middle(last);
    const float far = Length(way);
    bool turned = false;
    if (points_.size() >= 3 && !last.begins && far > 0.2f) {
      turned = Dot(Normalised(way), Normalised(middle(last) - middle(points_[points_.size() - 3]))) < kTurn;
    }
    moving_ = far < look.spacing && !turned;
  } else {
    p.number = next_++;
    p.crestLeft = look.crest + look.crestVaries * Own(p.number * 2);
    p.crestRight = look.crest + look.crestVaries * Own(p.number * 2 + 1);
    points_.push_back(p);
    moving_ = on_;  // the first one stays where the track began
    if (points_.size() > look.points) points_.erase(points_.begin());
  }
  on_ = true;
}

void Track::Shape(const CourseTracks& look, std::vector<CourseVertex>& vertices, std::vector<u32>& indices) const {
  constexpr u32 kAcross = 6;
  const float across[kAcross] = {0.0f, look.inner, look.base, 1.0f - look.base, 1.0f - look.inner, 1.0f};
  for (size_t i = 0; i < points_.size(); ++i) {
    const Point& p = points_[i];
    const Vec3 side = Normalised(p.right - p.left);
    const Vec3 places[kAcross] = {p.left - side * p.aside, p.left - side * p.crestLeft, p.left, p.right, p.right + side * p.crestRight, p.right + side * p.aside};
    // Thin where a stretch begins and ends, and the oldest points fade.
    const bool ends = p.begins || i == 0 || (i + 1 < points_.size() ? points_[i + 1].begins : !on_);
    const float age = static_cast<float>(points_.size() - 1 - i), life = static_cast<float>(look.points), fading = static_cast<float>(std::max(look.fading, 1u));
    const float alpha = ends ? 0.0f : std::clamp((life - 1.0f - age) / fading, 0.0f, 1.0f);
    const u32 first = static_cast<u32>(vertices.size());
    for (u32 k = 0; k < kAcross; ++k) {
      CourseVertex v;
      v.position = places[k];
      v.uv = {across[k], static_cast<float>(p.number & 1)};
      std::fill_n(v.colour, 3, u8{255});
      v.colour[3] = static_cast<u8>(alpha * 255.0f + 0.5f);
      SetNormal(v, p.up);
      vertices.push_back(v);
    }
    if (i == 0 || p.begins) continue;
    for (u32 k = 0; k + 1 < kAcross; ++k) {
      const u32 a = first - kAcross + k;
      for (const u32 corner : {a, a + 1, a + kAcross, a + kAcross, a + 1, a + kAcross + 1}) indices.push_back(corner);
    }
  }
}

// --- Drawing ---

Marks::~Marks() {
  if (shapes_) device_.DestroyTexture(shapes_);
  for (const rhi::SamplerHandle s : {depthSampler_, shadowSampler_, trackSampler_}) {
    if (s) device_.DestroySampler(s);
  }
  for (const rhi::PipelineHandle p : {shapePipeline_, shadowPipeline_, trackPipeline_}) {
    if (p) device_.DestroyPipeline(p);
  }
  if (vertexShader_) device_.DestroyShader(vertexShader_);
  if (fragmentShader_) device_.DestroyShader(fragmentShader_);
}

bool Marks::Init(rhi::Format colourFormat) {
  if (!rhi::CreateEmbeddedShader(device_, SSX_SHADER_VERTEX(course_mark), 0, 1, vertexShader_)) return false;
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
  desc.colorFormat = rhi::Format::RGBA8_Unorm;
  desc.debugName = "rider shape from above";
  shapePipeline_ = device_.CreateGraphicsPipeline(desc);
  desc.colorFormat = colourFormat;
  desc.blend = rhi::BlendMode::Custom;
  desc.blendState = {.colorOp = rhi::BlendOp::ReverseSubtract, .srcColor = rhi::BlendFactor::One, .dstColor = rhi::BlendFactor::One,
                     .srcAlpha = rhi::BlendFactor::Zero, .dstAlpha = rhi::BlendFactor::One};
  desc.debugName = "rider shadow";
  shadowPipeline_ = device_.CreateGraphicsPipeline(desc);
  desc.blendState = {.srcColor = rhi::BlendFactor::DstColor, .dstColor = rhi::BlendFactor::SrcColor,
                     .srcAlpha = rhi::BlendFactor::Zero, .dstAlpha = rhi::BlendFactor::One};
  desc.debugName = "rider track";
  trackPipeline_ = device_.CreateGraphicsPipeline(desc);
  depthSampler_ = device_.CreateSampler({.minFilter = rhi::Filter::Nearest, .magFilter = rhi::Filter::Nearest, .debugName = "course depth sampler"});
  shadowSampler_ = device_.CreateSampler({.debugName = "rider shadow sampler"});
  trackSampler_ = device_.CreateSampler({.mipmapMode = rhi::MipmapMode::Linear, .debugName = "rider track sampler"});
  return shapePipeline_.IsValid() && shadowPipeline_.IsValid() && trackPipeline_.IsValid() && depthSampler_.IsValid() && shadowSampler_.IsValid() &&
         trackSampler_.IsValid();
}

Vec3 Marks::Cell(size_t index) const {
  const float side = 1.0f / static_cast<float>(cells_);
  return {static_cast<float>(index % cells_) * side, static_cast<float>(index / cells_) * side, side};
}

void Marks::Begin(std::vector<Shadow> shadows, const View& view, std::vector<CourseVertex>& vertices, std::vector<u32>& indices) {
  shadows_ = std::move(shadows);
  trackIndices_ = 0;
  firstCorner_ = static_cast<u32>(indices.size());
  for (const Shadow& s : shadows_) {
    // The part of the picture it can be in: all from the rider down to far below them.
    constexpr float kDown = 60.0f;
    const Square q = Around(s);
    float left = 1.0f, right = -1.0f, bottom = 1.0f, top = -1.0f;
    for (u32 c = 0; c < 8; ++c) {
      const Vec3 p{q.x + (c & 1 ? q.half : -q.half), q.y + (c & 2 ? q.half : -q.half), c & 4 ? s.high.z : s.low.z - kDown};
      const auto row = [&](int i) { return view.clipRows[i][0] * p.x + view.clipRows[i][1] * p.y + view.clipRows[i][2] * p.z + view.clipRows[i][3]; };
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
    const bool seen = right > left && top > bottom;
    for (const u32 corner : {0u, 1u, 2u, 2u, 1u, 3u}) indices.push_back(first + (seen ? corner : 0u));
  }
}

void Marks::DrawShapes(rhi::CommandList& cl, rhi::BufferHandle vertices, rhi::BufferHandle indices, rhi::TextureHandle any) {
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
  cl.SetPipeline(shapePipeline_);
  const rhi::TextureSamplerBinding nothing[2] = {{any, depthSampler_}, {any, shadowSampler_}};
  cl.SetFragmentSamplers(0, nothing, 2);
  cl.SetVertexBuffer(vertices, 0);
  cl.SetIndexBuffer(indices, 0, rhi::IndexType::U32);
  FragmentUniforms fragment;
  for (size_t i = 0; i < shadows_.size(); ++i) {
    const Vec3 cell = Cell(i) * static_cast<float>(size);
    cl.SetViewport(cell.x, cell.y, cell.z, cell.z);
    cl.SetScissor(static_cast<i32>(cell.x), static_cast<i32>(cell.y), static_cast<u32>(cell.z), static_cast<u32>(cell.z));
    const Square q = Around(shadows_[i]);
    VertexUniforms u;
    u.square[0] = q.x, u.square[1] = q.y, u.square[2] = 1.0f / q.half;
    cl.PushVertexUniforms(0, &u, sizeof(u));
    for (const Shape& shape : shadows_[i].triangles) {
      fragment.strength = shape.strength;
      cl.PushFragmentUniforms(0, &fragment, sizeof(fragment));
      cl.DrawIndexed(shape.count, shape.firstIndex, 0);
    }
  }
  cl.EndRendering();
}

void Marks::Draw(rhi::CommandList& cl, const View& view, rhi::BufferHandle vertices, rhi::BufferHandle indices, rhi::TextureHandle depth, u32 width,
                 u32 height, rhi::TextureHandle trackTexture, float trackBrightness, float shade) {
  VertexUniforms vertex;
  std::copy(&view.clipRows[0][0], &view.clipRows[0][0] + 16, &vertex.clipRows[0][0]);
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
  cl.SetVertexBuffer(vertices, 0);
  cl.SetIndexBuffer(indices, 0, rhi::IndexType::U32);
  const auto use = [&](rhi::PipelineHandle pipeline, Kind kind, rhi::TextureHandle texture, rhi::SamplerHandle sampler) {
    cl.SetPipeline(pipeline);
    const rhi::TextureSamplerBinding bindings[2] = {{depth, depthSampler_}, {texture, sampler}};
    cl.SetFragmentSamplers(0, bindings, 2);
    vertex.kind = fragment.kind = static_cast<float>(kind);
    cl.PushVertexUniforms(0, &vertex, sizeof(vertex));
  };
  if (trackIndices_ > 0) {
    use(trackPipeline_, kTrack, trackTexture, trackSampler_);
    fragment.strength = trackBrightness;
    fragment.tolerance = kTolerance;
    cl.PushFragmentUniforms(0, &fragment, sizeof(fragment));
    cl.DrawIndexed(trackIndices_, firstTrack_, 0);
  }
  if (!shadows_.empty()) {
    use(shadowPipeline_, kShadow, shapes_, shadowSampler_);
    fragment.strength = shade;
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
}

}  // namespace ssx::online
