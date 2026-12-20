#include "ssx/online/course_renderer.h"

#include "picture.h"
#include "ssx/core/log.h"
#include "ssx/rhi/embedded_shader.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>

SSX_DECLARE_SHADER(course)

namespace ssx::online {
namespace {

constexpr float kNear = 0.2f;        // m

struct VertexUniforms {
  float clipRows[4][4];
};
struct FrameUniforms {
  float fogColour[3];
  float fogDensity;
  float fogInverseNear;
  float fogInverseRange;
  float fogAlways;
  float unused = 0.0f;
};
struct MaterialUniforms {
  float alphaCutoff;
  float lit;
  float addsLight;
  float unused = 0.0f;
};

// World to clip space for a view. Depth is reversed (1 near, 0 endlessly far): a float depth buffer then tells
// surfaces apart equally well from the board to the far side of the mountain. The sky goes to depth 0 and ignores
// where the camera is.
VertexUniforms ClipRows(const CameraView& view, float aspect, bool sky) {
  const Vec3 forward = view.Forward();
  const Vec3 right = view.Right();
  const Vec3 up = Cross(right, forward);
  const Vec3 eye = sky ? Vec3{} : view.position;
  const float fy = 1.0f / std::tan(view.fieldOfView * 0.5f);
  const float fx = fy / aspect;
  VertexUniforms u{};
  const auto row = [&](int i, Vec3 axis, float scale) {
    u.clipRows[i][0] = axis.x * scale;
    u.clipRows[i][1] = axis.y * scale;
    u.clipRows[i][2] = axis.z * scale;
    u.clipRows[i][3] = -Dot(axis, eye) * scale;
  };
  row(0, right, fx);
  row(1, up, fy);
  u.clipRows[2][3] = sky ? 0.0f : kNear;
  row(3, forward, 1.0f);
  return u;
}

u32 MipLevels(const Image& image) { return static_cast<u32>(std::bit_width(std::max(image.width, image.height))); }

// Takes what is true here a step further towards what its area asks for.
template <class T, class Mix>
void Approach(const CourseAreas<T>& areas, Vec3 position, bool atOnce, float dt, T& now, Mix mix) {
  const T* target = areas.At(position);
  if (!target) {
    now = {};
    return;
  }
  const float t = atOnce ? 1.0f : 1.0f - std::exp(-target->blendRate * dt);
  mix(now, *target, [t](auto& value, auto to) { value = value + (to - value) * t; });
}

}  // namespace

CourseRenderer::CourseRenderer(rhi::Device& device) : device_(device) {}

CourseRenderer::~CourseRenderer() {
  Release();
  if (white_) device_.DestroyTexture(white_);
  if (noLight_) device_.DestroyTexture(noLight_);
  if (lightSampler_) device_.DestroySampler(lightSampler_);
  for (const rhi::SamplerHandle s : samplers_) {
    if (s) device_.DestroySampler(s);
  }
  for (int i = 0; i < 4; ++i) {
    if (worldPipelines_[i]) device_.DestroyPipeline(worldPipelines_[i]);
    if (skyPipelines_[i]) device_.DestroyPipeline(skyPipelines_[i]);
  }
  if (vertexShader_) device_.DestroyShader(vertexShader_);
  if (fragmentShader_) device_.DestroyShader(fragmentShader_);
}

void CourseRenderer::Release() {
  for (const Texture& t : textures_) device_.DestroyTexture(t.handle);
  for (const rhi::TextureHandle t : lightMaps_) device_.DestroyTexture(t);
  textures_.clear();
  lightMaps_.clear();
  for (Mesh* mesh : {&world_, &sky_}) {
    if (mesh->vertices) device_.DestroyBuffer(mesh->vertices);
    if (mesh->indices) device_.DestroyBuffer(mesh->indices);
    *mesh = {};
  }
}

bool CourseRenderer::Init() {
  picture_ = std::make_unique<Picture>(device_);
  if (!picture_->Init()) return false;
  if (!rhi::CreateEmbeddedShader(device_, SSX_SHADER_VERTEX(course), 0, 1, vertexShader_)) return false;
  if (!rhi::CreateEmbeddedShader(device_, SSX_SHADER_FRAGMENT(course), 2, 2, fragmentShader_)) return false;

  rhi::GraphicsPipelineDesc desc;
  desc.vertexShader = vertexShader_;
  desc.fragmentShader = fragmentShader_;
  desc.vertexStride = sizeof(CourseVertex);
  desc.vertexAttributes = {
      {.location = 0, .format = rhi::VertexFormat::Float3, .offset = offsetof(CourseVertex, position)},
      {.location = 1, .format = rhi::VertexFormat::Float2, .offset = offsetof(CourseVertex, uv)},
      {.location = 2, .format = rhi::VertexFormat::Float2, .offset = offsetof(CourseVertex, lightUv)},
      {.location = 3, .format = rhi::VertexFormat::UByte4_Unorm, .offset = offsetof(CourseVertex, colour)},
  };
  desc.colorFormat = Picture::kFormat;
  desc.depthFormat = rhi::Format::D32_Float;
  for (int i = 0; i < 4; ++i) {
    const auto blend = static_cast<CourseBlend>(i);
    desc.blend = rhi::BlendMode::Alpha;
    // Solid surfaces and added light leave the picture's alpha as it is: what a solid texture keeps there isn't opacity.
    if (blend == CourseBlend::Opaque || blend == CourseBlend::Add) {
      const bool add = blend == CourseBlend::Add;
      desc.blend = rhi::BlendMode::Custom;
      desc.blendState = {.srcColor = add ? rhi::BlendFactor::SrcAlpha : rhi::BlendFactor::One,
                         .dstColor = add ? rhi::BlendFactor::One : rhi::BlendFactor::Zero,
                         .srcAlpha = rhi::BlendFactor::Zero, .dstAlpha = rhi::BlendFactor::One};
    }
    desc.depth = {.test = true, .write = blend == CourseBlend::Opaque || blend == CourseBlend::Cutout,
                  .compare = rhi::CompareOp::GreaterOrEqual};
    desc.debugName = "course world";
    worldPipelines_[i] = device_.CreateGraphicsPipeline(desc);
    desc.depth = {};
    desc.debugName = "course sky";
    skyPipelines_[i] = device_.CreateGraphicsPipeline(desc);
    if (!worldPipelines_[i] || !skyPipelines_[i]) return false;
  }

  const auto mode = [](bool clamp) { return clamp ? rhi::AddressMode::ClampToEdge : rhi::AddressMode::Repeat; };
  for (int i = 0; i < 4; ++i) {
    samplers_[i] = device_.CreateSampler({.mipmapMode = rhi::MipmapMode::Linear, .addressModeU = mode((i & 1) != 0),
                                          .addressModeV = mode((i & 2) != 0), .debugName = "course sampler"});
  }
  lightSampler_ = device_.CreateSampler({.debugName = "course light map sampler"});
  Image pixel{1, 1, {255, 255, 255, 255}};
  white_ = MakeTexture(pixel, false, "course white");
  pixel.rgba = {0, 0, 0, kLightOne};
  noLight_ = MakeTexture(pixel, false, "course no light map");
  return white_.IsValid() && noLight_.IsValid();
}

rhi::TextureHandle CourseRenderer::MakeTexture(const Image& image, bool mipmaps, const char* name) {
  rhi::TextureDesc desc;
  desc.width = image.width;
  desc.height = image.height;
  desc.debugName = name;
  if (mipmaps) {
    desc.mipLevels = MipLevels(image);
    desc.usage = rhi::TextureUsage::Sampled | rhi::TextureUsage::ColorTarget;
  }
  const rhi::TextureHandle texture = device_.CreateTexture(desc);
  if (texture) device_.UpdateTexture(texture, {0, 0, image.width, image.height}, image.rgba.data(), image.rgba.size());
  return texture;
}

// Joins the solid parts by material, so that each needs one draw. `keepOrder` leaves every part as it is, for a sky,
// whose layers cover each other without a depth test.
void CourseRenderer::BuildMesh(const CourseMesh& from, bool keepOrder, const char* name, Mesh& to) {
  if (from.vertices.empty() || from.indices.empty()) return;
  to.vertexData = from.vertices;
  to.indexData.reserve(from.indices.size());
  const auto add = [&](const CoursePart& part) {
    to.indexData.insert(to.indexData.end(), from.indices.begin() + part.firstIndex,
                        from.indices.begin() + part.firstIndex + part.indexCount);
  };
  std::vector<const CoursePart*> solid;
  for (const CoursePart& part : from.parts) {
    if (part.indexCount == 0) continue;
    const CourseBlend blend = materials_[part.material].blend;
    if (!keepOrder && (blend == CourseBlend::Opaque || blend == CourseBlend::Cutout)) {
      solid.push_back(&part);
      continue;
    }
    (keepOrder ? to.solid : to.seeThrough).push_back({part.material, static_cast<u32>(to.indexData.size()), part.indexCount, part.centre});
    add(part);
  }
  // Opaque before cut-out: a cut-out's soft edges need what is behind them drawn already.
  std::stable_sort(solid.begin(), solid.end(), [&](const CoursePart* a, const CoursePart* b) {
    const CourseBlend ba = materials_[a->material].blend, bb = materials_[b->material].blend;
    return ba != bb ? ba < bb : a->material < b->material;
  });
  for (const CoursePart* part : solid) {
    if (to.solid.empty() || to.solid.back().material != part->material) {
      to.solid.push_back({part->material, static_cast<u32>(to.indexData.size()), 0, {}});
    }
    to.solid.back().indexCount += part->indexCount;
    add(*part);
  }
  to.vertices = device_.CreateBuffer({to.vertexData.size() * sizeof(CourseVertex), rhi::BufferUsage::Vertex, name});
  to.indices = device_.CreateBuffer({to.indexData.size() * sizeof(u32), rhi::BufferUsage::Index, name});
}

bool CourseRenderer::SetCourse(const Course& course) {
  std::string error;
  if (!ValidCourse(course, &error)) {
    log::Error("{} can't be drawn: {}", course.id, error);
    return false;
  }
  Release();
  materials_ = course.materials;
  for (const Image& image : course.textures) {
    textures_.push_back({MakeTexture(image, true, "course texture"), MipLevels(image) > 1});
  }
  for (const Image& image : course.lightMaps) lightMaps_.push_back(MakeTexture(image, false, "course light map"));
  BuildMesh(course.world, false, "course world", world_);
  BuildMesh(course.sky, true, "course sky", sky_);
  fogAreas_ = course.fog;
  glowAreas_ = course.glow;
  tintAreas_ = course.tint;
  areasSet_ = false;
  log::Info("{} ready to draw: {} triangles, {} solid draws, {} see-through, {} textures", course.id,
            world_.indexData.size() / 3, world_.solid.size(), world_.seeThrough.size(), textures_.size());
  return true;
}

void CourseRenderer::Prepare(rhi::CommandList& cl, const CameraView& view, const Rect& area, float dt) {
  for (Mesh* mesh : {&world_, &sky_}) {
    if (mesh->vertexData.empty()) continue;
    cl.UploadBuffer(mesh->vertices, 0, mesh->vertexData.data(), mesh->vertexData.size() * sizeof(CourseVertex));
    cl.UploadBuffer(mesh->indices, 0, mesh->indexData.data(), mesh->indexData.size() * sizeof(u32));
    mesh->vertexData = {};
    mesh->indexData = {};
  }
  for (Texture& t : textures_) {
    if (t.needsMipmaps) cl.GenerateMipmaps(t.handle);
    t.needsMipmaps = false;
  }

  picture_->Resize(static_cast<u32>(std::max(area.w, 1.0f)), static_cast<u32>(std::max(area.h, 1.0f)));

  const bool atOnce = !areasSet_;
  areasSet_ = true;
  Approach(fogAreas_, view.position, atOnce, dt, fog_, [](CourseFog& now, const CourseFog& to, auto step) {
    step(now.colour, to.colour);
    step(now.nearDistance, to.nearDistance);
    step(now.farDistance, to.farDistance);
    step(now.density, to.density);
  });
  Approach(glowAreas_, view.position, atOnce, dt, glow_, [](CourseGlow& now, const CourseGlow& to, auto step) {
    step(now.threshold, to.threshold);
    step(now.gain, to.gain);
    step(now.blurGain, to.blurGain);
    step(now.picture, to.picture);
    step(now.wide, to.wide);
    step(now.widest, to.widest);
  });
  Approach(tintAreas_, view.position, atOnce, dt, tint_, [](CourseTint& now, const CourseTint& to, auto step) {
    step(now.scale, to.scale);
    step(now.add, to.add);
  });
}

void CourseRenderer::DrawList(rhi::CommandList& cl, const std::vector<Draws>& draws, const rhi::PipelineHandle (&pipelines)[4]) {
  rhi::PipelineHandle bound;
  for (const Draws& d : draws) {
    const CourseMaterial& m = materials_[d.material];
    const rhi::PipelineHandle pipeline = pipelines[static_cast<size_t>(m.blend)];
    if (!(pipeline == bound)) {
      cl.SetPipeline(pipeline);
      bound = pipeline;
    }
    const rhi::TextureSamplerBinding bindings[2] = {
        {m.texture >= 0 ? textures_[static_cast<size_t>(m.texture)].handle : white_, samplers_[(m.clampU ? 1 : 0) | (m.clampV ? 2 : 0)]},
        {m.lightMap >= 0 ? lightMaps_[static_cast<size_t>(m.lightMap)] : noLight_, lightSampler_},
    };
    cl.SetFragmentSamplers(0, bindings, 2);
    const MaterialUniforms u{m.alphaCutoff, m.lightMap >= 0 ? 1.0f : 0.0f, m.blend == CourseBlend::Add ? 1.0f : 0.0f};
    cl.PushFragmentUniforms(1, &u, sizeof(u));
    cl.DrawIndexed(d.indexCount, d.firstIndex, 0);
  }
}

void CourseRenderer::Draw(rhi::CommandList& cl, const CameraView& view, const Rect& area) {
  rhi::RenderPassDesc pass;
  pass.color = picture_->Colour();
  pass.colorLoad = rhi::LoadOp::Clear;
  // Behind the sky's edges, should any show.
  pass.clear = {fog_.colour.x, fog_.colour.y, fog_.colour.z, 1.0f};
  pass.depth = picture_->Depth();
  pass.depthLoad = rhi::LoadOp::Clear;
  pass.clearDepth = 0.0f;  // reversed: 0 is far
  cl.BeginRendering(pass);
  if (area.w >= 1.0f && area.h >= 1.0f) {
    const float aspect = area.w / area.h;
    const float inverseNear = 1.0f / fog_.nearDistance;
    FrameUniforms frame{{fog_.colour.x, fog_.colour.y, fog_.colour.z}, fog_.density, inverseNear,
                        1.0f / (inverseNear - 1.0f / fog_.farDistance), 1.0f};
    const auto drawMesh = [&](const Mesh& mesh, bool sky) {
      const VertexUniforms clip = ClipRows(view, aspect, sky);
      frame.fogAlways = sky ? 1.0f : 0.0f;
      cl.SetVertexBuffer(mesh.vertices, 0);
      cl.SetIndexBuffer(mesh.indices, 0, rhi::IndexType::U32);
      cl.PushVertexUniforms(0, &clip, sizeof(clip));
      cl.PushFragmentUniforms(0, &frame, sizeof(frame));
      DrawList(cl, mesh.solid, sky ? skyPipelines_ : worldPipelines_);
    };
    if (sky_.vertices) drawMesh(sky_, true);
    if (world_.vertices) {
      drawMesh(world_, false);
      sorted_ = world_.seeThrough;
      const Vec3 forward = view.Forward();
      std::stable_sort(sorted_.begin(), sorted_.end(),
                       [&](const Draws& a, const Draws& b) { return Dot(a.centre, forward) > Dot(b.centre, forward); });
      DrawList(cl, sorted_, worldPipelines_);
    }
  }
  cl.EndRendering();
  picture_->Show(cl, glow_, tint_, area);
}

}  // namespace ssx::online
