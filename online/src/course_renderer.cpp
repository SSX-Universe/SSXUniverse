#include "ssx/online/course_renderer.h"

#include "course_uniforms.h"
#include "figure_meshes.h"
#include "marks.h"
#include "picture.h"
#include "sprites.h"
#include "ssx/core/log.h"
#include "detail_texture.h"
#include "ssx/rhi/embedded_shader.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <tuple>

SSX_DECLARE_SHADER(course)
SSX_DECLARE_SHADER(course_shot)

namespace ssx::online {
namespace {

constexpr float kNear = 0.2f;          // m

struct VertexUniforms {
  float clipRows[4][4];
  float from[4];
};
struct PlaceUniforms {
  float worldRows[3][4];
  float uvOffset[2];
  float nearer = 0.0f;
  float unused = 0.0f;
};
struct FrameUniforms {
  float fogColour[3];
  float fogDensity;
  float fogInverseNear;
  float fogInverseRange;
  float fogAlways;
  float unused = 0.0f;
  float eye[3];
  float unused1 = 0.0f;
  float groundTurn[4];
};

// World to clip space for a view. Depth is reversed (1 near, 0 endlessly far): a float depth buffer then tells
// surfaces apart equally well from the board to the far side of the mountain. The sky goes to depth 0 and ignores
// where the camera is. That place is taken off a point before the rows (from): kilometres from the middle of the world, sums
// with it in them round so much that riders would shake.
VertexUniforms ClipRows(const CameraView& view, float aspect, bool sky) {
  const Vec3 forward = view.Forward();
  const Vec3 right = view.Right();
  const Vec3 up = Cross(right, forward);
  const float fy = 1.0f / std::tan(view.fieldOfView * 0.5f);
  const float fx = fy / aspect;
  VertexUniforms u{};
  const auto row = [&](int i, Vec3 axis, float scale) {
    u.clipRows[i][0] = axis.x * scale;
    u.clipRows[i][1] = axis.y * scale;
    u.clipRows[i][2] = axis.z * scale;
  };
  row(0, right, fx);
  row(1, up, fy);
  u.clipRows[2][3] = sky ? 0.0f : kNear;
  if (!sky) u.from[0] = view.position.x, u.from[1] = view.position.y, u.from[2] = view.position.z;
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
  if (shotPipeline_) device_.DestroyPipeline(shotPipeline_);
  if (shotSampler_) device_.DestroySampler(shotSampler_);
  if (shotDepthSampler_) device_.DestroySampler(shotDepthSampler_);
  if (shotVertexShader_) device_.DestroyShader(shotVertexShader_);
  if (shotFragmentShader_) device_.DestroyShader(shotFragmentShader_);
  if (vertexShader_) device_.DestroyShader(vertexShader_);
  if (fragmentShader_) device_.DestroyShader(fragmentShader_);
}

void CourseRenderer::Release() {
  for (const Texture& t : textures_) device_.DestroyTexture(t.handle);
  for (const rhi::TextureHandle t : lightMaps_) device_.DestroyTexture(t);
  textures_.clear();
  detailAhead_.reset();
  detailRoom_.reset();
  lightMaps_.clear();
  for (Mesh* mesh : {&world_, &sky_}) {
    if (mesh->vertices) device_.DestroyBuffer(mesh->vertices);
    if (mesh->indices) device_.DestroyBuffer(mesh->indices);
    *mesh = {};
  }
  if (figureMeshes_) figureMeshes_->Clear();
  if (clothShapes_.vertices) device_.DestroyBuffer(clothShapes_.vertices);
  if (clothShapes_.indices) device_.DestroyBuffer(clothShapes_.indices);
  clothShapes_ = {};
}

bool CourseRenderer::Init() {
  picture_ = std::make_unique<Picture>(device_);
  if (!picture_->Init()) return false;
  sprites_ = std::make_unique<Sprites>(device_);
  if (!sprites_->Init(Picture::kFormat)) return false;
  marks_ = std::make_unique<Marks>(device_);
  if (!marks_->Init(Picture::kFormat)) return false;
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
  desc.colorFormat = Picture::kFormat;
  desc.depthFormat = rhi::Format::D32_Float;
  std::array<rhi::GraphicsPipelineDesc, FigureMeshes::kBlends> figures;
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
    figures[static_cast<size_t>(i)] = desc;
    worldPipelines_[i] = device_.CreateGraphicsPipeline(desc);
    desc.depth = {};
    desc.debugName = "course sky";
    skyPipelines_[i] = device_.CreateGraphicsPipeline(desc);
    if (!worldPipelines_[i] || !skyPipelines_[i]) return false;
  }
  figureMeshes_ = std::make_unique<FigureMeshes>(device_);
  if (!figureMeshes_->Init(figures)) return false;

  // A course its own game draws: its picture and depth to start from (course_shot.hlsl).
  if (!rhi::CreateEmbeddedShader(device_, SSX_SHADER_VERTEX(course_shot), 0, 0, shotVertexShader_)) return false;
  if (!rhi::CreateEmbeddedShader(device_, SSX_SHADER_FRAGMENT(course_shot), 2, 1, shotFragmentShader_)) return false;
  rhi::GraphicsPipelineDesc shot;
  shot.vertexShader = shotVertexShader_;
  shot.fragmentShader = shotFragmentShader_;
  shot.colorFormat = Picture::kFormat;
  shot.depthFormat = rhi::Format::D32_Float;
  shot.depth = {.test = true, .write = true, .compare = rhi::CompareOp::Always};
  shot.debugName = "course shot";
  shotPipeline_ = device_.CreateGraphicsPipeline(shot);
  if (!shotPipeline_) return false;
  shotSampler_ = device_.CreateSampler({.debugName = "course shot sampler"});
  shotDepthSampler_ = device_.CreateSampler({.minFilter = rhi::Filter::Nearest, .magFilter = rhi::Filter::Nearest, .debugName = "course shot depth sampler"});

  const auto mode = [](bool clamp) { return clamp ? rhi::AddressMode::ClampToEdge : rhi::AddressMode::Repeat; };
  for (int i = 0; i < 4; ++i) {
    samplers_[i] = device_.CreateSampler({.mipmapMode = rhi::MipmapMode::Linear, .addressModeU = mode((i & 1) != 0),
                                          .addressModeV = mode((i & 2) != 0), .sharpAtAnAngle = true, .debugName = "course sampler"});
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

CourseRenderer::Texture CourseRenderer::MakePicture(const Image& image, const char* name) {
  Texture t;
  if (image.detail) {
    const u32 own = std::max(image.width, image.height);
    if (!detailRoom_) detailRoom_ = std::make_unique<DetailRoom>(device_);
    if (image.detail->later) {
      if (!detailAhead_) detailAhead_ = std::make_unique<DetailAhead>();
      detailAhead_->Ask({textures_.size(), own, name, image.detail});
    } else if ((t.handle = detailRoom_->Make(*image.detail, own, false, name, t.needsMipmaps))) {
      return t;
    }
  }
  return {MakeTexture(image, true, name), MipLevels(image) > 1};
}

bool CourseRenderer::HasAllDetail() const { return !detailAhead_ || detailAhead_->Done(); }

// A few at a time, so that no picture has to wait for many.
void CourseRenderer::TakeDetail() {
  if (!detailAhead_) return;
  constexpr size_t kAtOnce = size_t{8} << 20;
  DetailAhead::Picture picture;
  for (size_t bytes = 0; bytes < kAtOnce && detailAhead_->Take(picture);) {
    if (!picture.detail || picture.texture >= textures_.size()) continue;
    bytes += picture.detail->bytes.size();
    Texture t;
    if (!(t.handle = detailRoom_->Make(*picture.detail, picture.own, false, picture.name, t.needsMipmaps))) continue;
    device_.DestroyTexture(textures_[picture.texture].handle);
    textures_[picture.texture] = t;
    if (picture.texture < textureHandles_.size()) textureHandles_[picture.texture] = t.handle;
  }
}

// Joins the solid parts by material and by squares of the course, so that each needs one draw and can be left out when
// far away. `keepOrder` leaves every part as it is, for a sky,
// whose layers cover each other without a depth test.
void CourseRenderer::BuildMesh(const CourseMesh& from, bool keepOrder, const char* name, Mesh& to) {
  if (from.vertices.empty() || from.indices.empty()) return;
  to.vertexData = from.vertices;
  to.indexData.reserve(from.indices.size());
  const auto add = [&](const CoursePart& part) {
    to.indexData.insert(to.indexData.end(), from.indices.begin() + part.firstIndex,
                        from.indices.begin() + part.firstIndex + part.indexCount);
  };
  // Where a part's corners are; what goes along a motion goes where it is taken, and is always drawn.
  struct Box {
    Vec3 low{1e30f, 1e30f, 1e30f}, high{-1e30f, -1e30f, -1e30f};
    void Take(Vec3 p) { low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)}, high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)}; }
    void Take(const Box& b) { Take(b.low), Take(b.high); }
    bool Empty() const { return low.x > high.x; }
  };
  const auto boxOf = [&](const CoursePart& part) {
    Box box;
    if (keepOrder || part.motion >= 0) return box;
    for (u32 i = part.firstIndex; i < part.firstIndex + part.indexCount; ++i) box.Take(from.vertices[from.indices[i]].position);
    return box;
  };
  const auto set = [](Draws& d, const Box& box) {
    if (box.Empty()) return;
    d.centre = (box.low + box.high) * 0.5f, d.reach = Length(box.high - box.low) * 0.5f;
  };
  constexpr float kSquare = 250.0f;  // m
  const auto square = [&](const Box& box) -> std::pair<i32, i32> {
    if (box.Empty()) return {INT32_MIN, INT32_MIN};
    const Vec3 middle = (box.low + box.high) * 0.5f;
    return {static_cast<i32>(std::floor(middle.x / kSquare)), static_cast<i32>(std::floor(middle.y / kSquare))};
  };
  struct Solid {
    const CoursePart* part;
    Box box;
    std::pair<i32, i32> square;
  };
  std::vector<Solid> solid;
  for (const CoursePart& part : from.parts) {
    if (part.indexCount == 0) continue;
    const CourseBlend blend = materials_[part.material].blend;
    const Box box = boxOf(part);
    if (!keepOrder && (blend == CourseBlend::Opaque || blend == CourseBlend::Cutout)) {
      solid.push_back({&part, box, square(box)});
      continue;
    }
    Draws& d = (keepOrder ? to.solid : to.seeThrough)
                   .emplace_back(Draws{part.material, static_cast<u32>(to.indexData.size()), part.indexCount, part.centre, part.motion, false, part.thing, part.piece, -1.0f, part.look});
    if (!box.Empty()) d.reach = Length(box.high - box.low) * 0.5f + Length(part.centre - (box.low + box.high) * 0.5f);
    add(part);
  }
  // Opaque before cut-out: a cut-out's soft edges need what is behind them drawn already.
  std::stable_sort(solid.begin(), solid.end(), [&](const Solid& sa, const Solid& sb) {
    const CoursePart *a = sa.part, *b = sb.part;
    const CourseBlend ba = materials_[a->material].blend, bb = materials_[b->material].blend;
    if (ba != bb) return ba < bb;
    if (a->material != b->material) return a->material < b->material;
    return std::tie(a->motion, a->thing, a->piece, a->look, sa.square) < std::tie(b->motion, b->thing, b->piece, b->look, sb.square);
  });
  Box box;
  const auto close = [&] {
    if (!to.solid.empty()) set(to.solid.back(), box);
    box = {};
  };
  std::pair<i32, i32> last;
  for (const Solid& s : solid) {
    const CoursePart* part = s.part;
    const auto same = [&](const Draws& d) { return d.material == part->material && d.motion == part->motion && d.thing == part->thing && d.piece == part->piece && d.look == part->look && last == s.square; };
    if (to.solid.empty() || !same(to.solid.back())) {
      close();
      to.solid.push_back({part->material, static_cast<u32>(to.indexData.size()), 0, {}, part->motion, false, part->thing, part->piece, -1.0f, part->look});
    }
    last = s.square;
    box.Take(s.box);
    to.solid.back().indexCount += part->indexCount;
    add(*part);
  }
  close();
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
  plain_ = static_cast<u32>(materials_.size());
  materials_.push_back({});
  flipbooks_ = course.flipbooks;
  paths_ = course.paths;
  motions_ = course.motions;
  standing_ = course.things;
  things_ = {};
  cables_ = course.cables;
  cloths_ = course.cloths;
  looks_.clear();
  lit_.clear();
  figures_.clear();
  riderLightAreas_ = course.riderLight;
  lamps_ = course.lamps, lampMap_ = course.lampMap;
  look_ = course.look;
  gusts_ = course.gusts;
  for (const Image& image : course.textures) {
    textures_.push_back(MakePicture(image, "course texture"));
  }
  for (const Image& image : course.lightMaps) lightMaps_.push_back(MakeTexture(image, false, "course light map"));
  BuildMesh(course.world, false, "course world", world_);
  BuildMesh(course.sky, true, "course sky", sky_);
  fogAreas_ = course.fog;
  glowAreas_ = course.glow;
  tintAreas_ = course.tint;
  sunAreas_ = course.sun;
  snowfallAreas_ = course.snowfall;
  glitterAreas_ = course.glitter;
  sprites_->SetCourse(course);
  firstSpray_ = sprayCount_ = 0;
  textureHandles_.clear();
  for (const Texture& t : textures_) textureHandles_.push_back(t.handle);
  views_.clear();
  log::Info("{} ready to draw: {} triangles, {} solid draws, {} see-through, {} textures", course.id,
            world_.indexData.size() / 3, world_.solid.size(), world_.seeThrough.size(), textures_.size());
  return true;
}

void CourseRenderer::SetSprayPictures(std::span<const Image> pictures) {
  firstSpray_ = static_cast<u32>(textures_.size());
  sprayCount_ = static_cast<u32>(pictures.size());
  for (const Image& image : pictures) {
    // One that is missing is there but not to be seen.
    const Image none{.width = 1, .height = 1, .rgba = {0, 0, 0, 0}};
    const Image& one = image.Empty() ? none : image;
    textures_.push_back(MakePicture(one, "rider spray"));
    textureHandles_.push_back(textures_.back().handle);
  }
}

i32 CourseRenderer::AddFigure(const Figure& figure) {
  std::string error;
  if (!ValidFigure(figure, &error)) {
    log::Error("A rider can't be drawn: {}", error);
    return -1;
  }
  const i32 firstTexture = static_cast<i32>(textures_.size());
  for (const Image& image : figure.textures) {
    textures_.push_back(MakePicture(image, "rider texture"));
    textureHandles_.push_back(textures_.back().handle);
  }
  Looks looks{figureMeshes_->Add(figure), figure.parts, {}, {}};
  for (const FigurePart& part : figure.parts) {
    CourseMaterial material{.texture = part.texture >= 0 ? firstTexture + part.texture : -1};
    if (part.shine >= 0 && part.shineBy > 0.0f) {
      material.reflects = CourseReflection::Around;
      material.reflection = firstTexture + part.shine;
      material.reflectsByAlpha = part.shinesByAlpha;
      material.reflectsBy = std::min(part.shineBy, 1.0f);
    }
    CourseMaterial glowing = material;
    glowing.blend = CourseBlend::Add;
    looks.glowing.push_back(static_cast<u32>(materials_.size()));
    materials_.push_back(glowing);
    looks.materials.push_back(static_cast<u32>(materials_.size()));
    // See-through hair and the like: first what is nearly solid, which hides what is behind it, then the rest over that.
    if (part.seeThrough) {
      material.blend = CourseBlend::Cutout;
      material.alphaCutoff = 0.6f;
      materials_.push_back(material);
      material.blend = CourseBlend::Alpha;
      material.alphaCutoff = 0.02f;
    }
    materials_.push_back(material);
  }
  looks_.push_back(std::move(looks));
  return static_cast<i32>(looks_.size() - 1);
}

void CourseRenderer::Prepare(rhi::CommandList& cl, const CameraView& view, const Rect& area, double time, float dt, size_t number) {
  view_ = number;
  const float onceDt = number == 0 ? dt : 0.0f;  // for what goes on once, however many look at it
  for (Mesh* mesh : {&world_, &sky_}) {
    if (mesh->vertexData.empty()) continue;
    cl.UploadBuffer(mesh->vertices, 0, mesh->vertexData.data(), mesh->vertexData.size() * sizeof(CourseVertex));
    cl.UploadBuffer(mesh->indices, 0, mesh->indexData.data(), mesh->indexData.size() * sizeof(u32));
    mesh->vertexData = {};
    mesh->indexData = {};
  }
  if (number == 0) TakeDetail();
  for (Texture& t : textures_) {
    if (t.needsMipmaps) cl.GenerateMipmaps(t.handle);
    t.needsMipmaps = false;
  }

  time_ = time;
  EvaluateMotions(motions_, paths_, time, placements_);
  picture_->Resize(static_cast<u32>(std::max(area.w, 1.0f)), static_cast<u32>(std::max(area.h, 1.0f)));
  shot_ = coursePicture_ && area.w >= 1.0f && area.h >= 1.0f && coursePicture_->Draw(cl, view, area.w / area.h, between_, number);
  clothShapes_.vertexData.clear();
  clothShapes_.indexData.clear();
  freshDraws_.clear();
  if (!shot_) {  // or they are in the game's own picture
    MakeCloths();
    MakeCables(view);
  }
  MakeFigures(view, std::max(area.w, 1.0f) / std::max(area.h, 1.0f), onceDt);
  MakeSheets();
  figureMeshes_->Upload(cl);
  UploadChanging(cl, clothShapes_, "course cloths");

  const bool atOnce = number >= views_.size();
  if (!atOnce) around_ = views_[number];
  Approach(fogAreas_, view.position, atOnce, dt, around_.fog, [](CourseFog& now, const CourseFog& to, auto step) {
    step(now.colour, to.colour);
    step(now.nearDistance, to.nearDistance);
    step(now.farDistance, to.farDistance);
    step(now.density, to.density);
  });
  Approach(glowAreas_, view.position, atOnce, dt, around_.glow, [](CourseGlow& now, const CourseGlow& to, auto step) {
    step(now.threshold, to.threshold);
    step(now.gain, to.gain);
    step(now.blurGain, to.blurGain);
    step(now.picture, to.picture);
    step(now.wide, to.wide);
    step(now.widest, to.widest);
  });
  Approach(tintAreas_, view.position, atOnce, dt, around_.tint, [](CourseTint& now, const CourseTint& to, auto step) {
    step(now.scale, to.scale);
    step(now.add, to.add);
  });
  Approach(sunAreas_, view.position, atOnce, dt, around_.sun, [](CourseSun& now, const CourseSun& to, auto step) {
    now.texture = to.texture, now.uvFrom = to.uvFrom, now.uvTo = to.uvTo, now.zooms = to.zooms, now.rayTexture = to.rayTexture;
    step(now.rayColour, to.rayColour);
    step(now.rayStrength, to.rayStrength);
    step(now.direction, to.direction);
    step(now.colour, to.colour);
    step(now.strength, to.strength);
    step(now.size, to.size);
    step(now.flares, to.flares);
  });
  Approach(snowfallAreas_, view.position, atOnce, dt, around_.snowfall, [](CourseSnowfall& now, const CourseSnowfall& to, auto step) {
    for (float CourseSnowfall::* part :
         {&CourseSnowfall::flakes, &CourseSnowfall::flakeSize, &CourseSnowfall::flakeStrength, &CourseSnowfall::drifts,
          &CourseSnowfall::driftStrength, &CourseSnowfall::wind, &CourseSnowfall::driftWind, &CourseSnowfall::windDirection,
          &CourseSnowfall::gusts, &CourseSnowfall::fall, &CourseSnowfall::driftFall, &CourseSnowfall::driftSize}) {
      step(now.*part, to.*part);
    }
    now.reach = to.reach, now.glows = to.glows;
    step(now.flakeColour, to.flakeColour);
    step(now.driftColour, to.driftColour);
  });
  Approach(glitterAreas_, view.position, atOnce, dt, around_.glitter, [](CourseGlitter& now, const CourseGlitter& to, auto step) { step(now.part, to.part); });
  if (atOnce) views_.resize(number + 1);
  views_[number] = around_;
  CourseSnowfall snowfall = around_.snowfall;
  snowfall.flakes *= 1.0f - inside_, snowfall.drifts *= 1.0f - inside_;
  sprites_->Prepare(cl, {view, std::max(area.w, 1.0f) / std::max(area.h, 1.0f), time, onceDt, placements_, around_.sun, snowfall, around_.glitter.part, things_, figures_, firstSpray_, sprayCount_,
                       shot_ ? coursePicture_->Shot().drawn : CourseAirDrawn{}});
}

// Every cloth as a grid of triangles.
void CourseRenderer::MakeCloths() {
  const float wind = WindAt(time_, gusts_);
  for (const CourseCloth& cloth : cloths_) {
    const u32 first = static_cast<u32>(clothShapes_.vertexData.size());
    const ClothPoints points = ClothAt(cloth, time_, wind);
    for (size_t i = 0; i < points.size(); ++i) {
      const float across = static_cast<float>(i % kClothColumns) / (kClothColumns - 1);
      const float down = static_cast<float>(i / kClothColumns) / (kClothRows - 1);
      const float part[4] = {(1.0f - across) * (1.0f - down), across * (1.0f - down), (1.0f - across) * down, across * down};
      CourseVertex v;
      v.position = points[i];
      for (size_t k = 0; k < 4; ++k) v.uv = v.uv + cloth.uv[k] * part[k];
      for (size_t c = 0; c < 4; ++c) {
        float sum = 0.5f;
        for (size_t k = 0; k < 4; ++k) sum += static_cast<float>(cloth.colours[k][c]) * part[k];
        v.colour[c] = static_cast<u8>(sum);
      }
      v.uv = v.uv + Vec2{std::fmod(cloth.scroll.x * static_cast<float>(std::fmod(time_, 1024.0)), 1.0f),
                         std::fmod(cloth.scroll.y * static_cast<float>(std::fmod(time_, 1024.0)), 1.0f)};
      clothShapes_.vertexData.push_back(v);
    }
    constexpr u32 kRow = kClothColumns;
    for (u32 j = 0; j + 1 < kClothRows; ++j) {
      for (u32 i = 0; i + 1 < kClothColumns; ++i) {
        const u32 a = first + j * kRow + i;
        for (const u32 corner : {a, a + 1, a + kRow, a + kRow, a + 1, a + kRow + 1}) clothShapes_.indexData.push_back(corner);
      }
    }
  }
}

// What is bent out of shape right now, after everything else that is made afresh.
void CourseRenderer::MakeSheets() {
  for (const CourseSheet& sheet : things_.sheets) {
    const u32 columns = static_cast<u32>(sheet.points.size() / CourseSheet::kRows);
    if (sheet.material >= plain_ || columns < 2 || sheet.points.size() != columns * CourseSheet::kRows) continue;
    const u32 first = static_cast<u32>(clothShapes_.vertexData.size()), firstIndex = static_cast<u32>(clothShapes_.indexData.size());
    Vec3 middle;
    for (size_t i = 0; i < sheet.points.size(); ++i) {
      const float across = static_cast<float>(i % columns) / static_cast<float>(columns - 1);
      const size_t row = i / columns * 2;
      CourseVertex v;
      v.position = sheet.points[i];
      v.uv = sheet.uv[row] * (1.0f - across) + sheet.uv[row + 1] * across;
      for (size_t c = 0; c < 4; ++c) v.colour[c] = static_cast<u8>(static_cast<float>(sheet.colours[row][c]) * (1.0f - across) + static_cast<float>(sheet.colours[row + 1][c]) * across + 0.5f);
      middle = middle + v.position * (1.0f / static_cast<float>(sheet.points.size()));
      clothShapes_.vertexData.push_back(v);
    }
    for (u32 i = 0; i + 1 < columns; ++i) {
      for (const u32 corner : {i, i + 1, i + columns, i + columns, i + 1, i + columns + 1}) clothShapes_.indexData.push_back(first + corner);
    }
    const Draws draw{sheet.material, firstIndex, static_cast<u32>(clothShapes_.indexData.size()) - firstIndex, middle, -1, true};
    const CourseBlend blend = materials_[sheet.material].blend;
    (blend == CourseBlend::Opaque || blend == CourseBlend::Cutout ? freshDraws_ : freshSeeThrough_).push_back(draw);
  }
}

// Every cable as a ribbon turned to the eye, after the cloths.
void CourseRenderer::MakeCables(const CameraView& view) {
  constexpr u32 kSteps = 10;  // a piece
  const float line = std::tan(view.fieldOfView * 0.5f) / 448.0f;
  const Vec3 forward = view.Forward();
  for (const CourseCable& cable : cables_) {
    const u32 firstIndex = static_cast<u32>(clothShapes_.indexData.size());
    for (const CoursePath::Piece& piece : paths_[static_cast<size_t>(cable.path)].pieces) {
      const u32 first = static_cast<u32>(clothShapes_.vertexData.size());
      for (u32 i = 0; i <= kSteps; ++i) {
        const float u = static_cast<float>(i) / kSteps;
        const Vec3 place = ((piece.c[0] * u + piece.c[1]) * u + piece.c[2]) * u + piece.c[3];
        const Vec3 along = (piece.c[0] * (3.0f * u) + piece.c[1] * 2.0f) * u + piece.c[2];
        const Vec3 side = Normalised(Cross(along, place - view.position));
        const float half = std::max(cable.radius, line * std::max(Dot(place - view.position, forward), 0.0f));
        CourseVertex v;
        std::copy(cable.colour.begin(), cable.colour.end(), v.colour);
        for (const float to : {-half, half}) {
          v.position = place + side * to;
          clothShapes_.vertexData.push_back(v);
        }
        if (i == kSteps) continue;
        const u32 a = first + i * 2;
        for (const u32 corner : {a, a + 1, a + 2, a + 2, a + 1, a + 3}) clothShapes_.indexData.push_back(corner);
      }
    }
    const u32 count = static_cast<u32>(clothShapes_.indexData.size()) - firstIndex;
    if (count > 0) freshDraws_.push_back({cable.material, firstIndex, count, {}, -1, true});
  }
}

void CourseRenderer::MakeFigures(const CameraView& view, float aspect, float dt) {
  constexpr size_t kMostLamps = 8;  // on a figure: the strongest there
  const Vec3 eye = view.position;
  freshSeeThrough_.clear();
  figureDraws_.clear();
  figureMeshes_->Begin();
  std::vector<Marks::Shadow> shadows;
  const size_t known = std::min(lit_.size(), figures_.size());
  lit_.resize(figures_.size());
  for (size_t i = 0; i < figures_.size(); ++i) {
    const CourseFigure& figure = figures_[i];
    if (!figure.shown || figure.seen <= 0.0f) continue;
    if (figure.figure < 0 || static_cast<size_t>(figure.figure) >= looks_.size() || figure.bones.empty()) {
      MakePlainFigure(figure);
      continue;
    }
    const Looks& looks = looks_[static_cast<size_t>(figure.figure)];
    const Vec3 middle = figure.bones[0].offset;
    Lit& lit = lit_[i];
    Approach(riderLightAreas_, middle, i >= known, dt, lit.light, [](CourseRiderLight& now, const CourseRiderLight& to, auto step) {
      for (size_t t = 0; t < now.sun.terms.size(); ++t) step(now.sun.terms[t], to.sun.terms[t]), step(now.shade.terms[t], to.shade.terms[t]), step(now.inside.terms[t], to.inside.terms[t]);
      step(now.rim, to.rim);
      step(now.strength, to.strength);
      step(now.steady, to.steady);
      now.beams = to.beams, now.strongestOnly = to.strongestOnly;
    });
    LightAround light;
    const float sun = figure.sun * lit.light.strength;
    for (size_t t = 0; t < light.terms.size(); ++t) light.terms[t] = (lit.light.shade.terms[t] * (1.0f - sun) + lit.light.sun.terms[t] * sun) * (1.0f - figure.inside) + lit.light.inside.terms[t] * figure.inside;
    struct Shine {
      Vec3 from, colour;
      float strength = 0.0f;
    };
    // Lamps that only colour the light of the others (SSX Tricky's getLightsAt).
    lampsNear_.clear();
    if (lampMap_.size > 0.0f) {
      for (const u32 lamp : lampMap_.At(middle)) lampsNear_.push_back(&lamps_[lamp]);
    } else {
      for (const CourseLamp& lamp : lamps_) lampsNear_.push_back(&lamp);
    }
    Vec3 tint{1, 1, 1};
    for (const CourseLamp* of : lampsNear_) {
      const CourseLamp& lamp = *of;
      Vec3 from;
      if (const float power = lamp.tints ? LampAt(lamp, middle, from) : 0.0f; power > 0.0f) tint = tint + lamp.colour * power;
    }
    tint = {std::clamp(tint.x, 0.0f, 1.0f), std::clamp(tint.y, 0.0f, 1.0f), std::clamp(tint.z, 0.0f, 1.0f)};
    const auto tinted = [&](Vec3 c) { return Vec3{c.x * tint.x, c.y * tint.y, c.z * tint.z}; };
    for (Vec3& term : light.terms) term = tinted(term);
    light.terms[0] = light.terms[0] + lit.light.steady;
    std::array<Shine, kMostLamps> strongest;
    for (const CourseLamp* of : lampsNear_) {
      const CourseLamp& lamp = *of;
      if (lamp.tints) continue;
      Shine shine{.colour = lamp.colour};
      const float power = LampAt(lamp, middle, shine.from);
      if (!(power > 0.0f)) continue;
      const Vec3 colour = lamp.tinted ? tinted(lamp.colour) : lamp.colour;
      shine.colour = colour * std::min(power, 5.0f);
      shine.strength = power * Length(colour);
      for (Shine& s : strongest) {
        if (shine.strength > s.strength) std::swap(shine, s);
      }
    }
    if (lit.light.strongestOnly) {
      const auto bright = [](Vec3 colour) { return std::abs(colour.x + colour.y + colour.z); };
      light.beams = lit.light.beams;
      for (LightAround::Beam& b : light.beams) b.colour = tinted(b.colour);
      for (const Shine& s : strongest) {
        LightAround::Beam next{s.from, s.colour};
        if (!(s.strength > 0.0f)) continue;
        for (LightAround::Beam& b : light.beams) {
          if (bright(next.colour) > bright(b.colour)) std::swap(next, b);
        }
      }
    } else {
      for (const Shine& s : strongest) {
        if (s.strength > 0.0f) light.Add(s.from, s.colour);
      }
    }
    if (figure.light) light = *figure.light;
    if (Length(figure.glow.light) > 0.0f) light.Add(figure.glow.from, figure.glow.light);

    const FigureMeshes::Placed placed = figureMeshes_->Place(looks.mesh, figure.bones, figure.shapes, light, figure.light ? 0.0f : lit.light.rim, eye);
    Marks::Shadow shadow{.low = placed.low, .high = placed.high, .figure = placed.number};
    const float reach = Length(middle - (placed.low + placed.high) * 0.5f) + Length(placed.high - placed.low) * 0.5f;
    const float away = Dot(middle - eye, view.Forward());
    // Only as much as the ground needs, or they would be seen through whatever is thinner, such as the sides of a gate.
    float hides = look_.ridersNearer;
    if (figure.covered) {
      constexpr float kOver = 0.02f, kFlattest = 0.05f;  // m, and the sine of the angle between the ground and the view
      hides = std::min(hides, (std::max(*figure.covered, 0.0f) + kOver) / std::max(-Normalised(middle - eye).z, kFlattest));
    }
    const float nearer = away - hides > kNear ? kNear / (away - hides) - kNear / away : 0.0f;
    for (size_t p = 0; p < looks.parts.size(); ++p) {
      const FigurePart& part = looks.parts[p];
      // What they stand on first: they themselves are over it.
      const Marks::Shape shape{part.firstIndex, part.indexCount, part.underfoot ? std::clamp(figure.boardShadow, 0.0f, 1.0f) : 1.0f};
      if (shape.strength > 0.0f) shadow.triangles.insert(part.underfoot ? shadow.triangles.begin() : shadow.triangles.end(), shape);
      if (figure.seen < 1.0f) {  // sorted in with the rest that is seen through, solid parts first
        freshSeeThrough_.push_back({.material = looks.materials[p], .firstIndex = part.firstIndex, .indexCount = part.indexCount, .centre = middle, .reach = reach, .nearer = nearer, .figure = static_cast<i32>(placed.number), .seen = figure.seen});
        continue;
      }
      if (figure.glow.whole || (figure.glow.underfoot && part.underfoot)) {
        // Light on top of what is behind it, so once the solid ones are there.
        freshSeeThrough_.push_back({.material = looks.glowing[p], .firstIndex = part.firstIndex, .indexCount = part.indexCount, .centre = middle, .reach = reach, .nearer = nearer, .figure = static_cast<i32>(placed.number)});
        continue;
      }
      const Draws draw{.material = looks.materials[p], .firstIndex = part.firstIndex, .indexCount = part.indexCount, .centre = middle, .reach = reach, .nearer = nearer, .figure = static_cast<i32>(placed.number)};
      figureDraws_.push_back(draw);
      if (part.seeThrough) {
        freshSeeThrough_.push_back(draw);
        ++freshSeeThrough_.back().material;
      }
    }
    if (look_.shadow > 0.0f && figure.shadow) shadows.push_back(std::move(shadow));
  }

  // Last, so that their triangles are in one piece.
  const VertexUniforms clip = ClipRows(view, aspect, false);
  marks_->Begin(std::move(shadows), {view, aspect, clip.clipRows, kNear}, clothShapes_.vertexData, clothShapes_.indexData);
}

// A stand-in rider: a board with boxes for a body, sideways on it as snowboarders stand.
void CourseRenderer::MakePlainFigure(const CourseFigure& figure) {
  const u32 firstIndex = static_cast<u32>(clothShapes_.indexData.size());
  const auto box = [&](Vec3 middle, Vec3 half, std::array<u8, 3> colour) {
    const Vec3 axes[3] = {{half.x, 0, 0}, {0, half.y, 0}, {0, 0, half.z}};
    for (size_t axis = 0; axis < 3; ++axis) {
      for (const float way : {-1.0f, 1.0f}) {
        const Vec3 out = axes[axis] * way, side = axes[(axis + 1) % 3], up = axes[(axis + 2) % 3] * way;
        // Lit from above, as there is no real light on it yet.
        const float light = axis == 2 ? (way > 0.0f ? 1.0f : 0.45f) : axis == 1 ? 0.65f : 0.8f;
        CourseVertex v;
        for (size_t c = 0; c < 3; ++c) v.colour[c] = static_cast<u8>(static_cast<float>(colour[c]) * light);
        const u32 first = static_cast<u32>(clothShapes_.vertexData.size());
        for (const Vec3 corner : {out - side - up, out + side - up, out - side + up, out + side + up}) {
          v.position = figure.board.Point(middle + corner);
          clothShapes_.vertexData.push_back(v);
        }
        for (const u32 corner : {0u, 1u, 2u, 2u, 1u, 3u}) clothShapes_.indexData.push_back(first + corner);
      }
    }
  };
  constexpr float down = 0.85f;  // how tall they stand
  const std::array<u8, 3> board{128, 70, 10}, trousers{24, 28, 40}, jacket{20, 70, 128}, skin{118, 92, 74};
  box({0, 0, 0.03f}, {0.14f, 0.78f, 0.015f}, board);
  for (const float foot : {-0.24f, 0.24f}) box({0, foot, 0.05f + 0.38f * down}, {0.08f, 0.08f, 0.38f * down}, trousers);
  box({0, 0, (0.8f + 0.3f) * down}, {0.12f, 0.2f, 0.32f * down}, jacket);
  for (const float arm : {-0.34f, 0.34f}) box({0.05f, arm, 1.2f * down}, {0.06f, 0.16f, 0.06f}, jacket);
  box({0, 0, 1.42f * down + 0.13f}, {0.1f, 0.1f, 0.12f}, skin);
  figureDraws_.push_back({plain_, firstIndex, static_cast<u32>(clothShapes_.indexData.size()) - firstIndex, {}, -1, true});
}

void CourseRenderer::UploadChanging(rhi::CommandList& cl, Changing& shapes, const char* name) {
  const auto put = [&](rhi::BufferHandle& buffer, size_t& space, const void* data, size_t bytes, rhi::BufferUsage usage) {
    if (bytes == 0) return;
    if (bytes > space || bytes * 8 < space) {
      if (buffer) device_.DestroyBuffer(buffer);
      space = bytes + bytes / 2;
      buffer = device_.CreateBuffer({space, usage, name});
    }
    cl.UploadBuffer(buffer, 0, data, bytes);
  };
  put(shapes.vertices, shapes.vertexSpace, shapes.vertexData.data(), shapes.vertexData.size() * sizeof(CourseVertex), rhi::BufferUsage::Vertex);
  put(shapes.indices, shapes.indexSpace, shapes.indexData.data(), shapes.indexData.size() * sizeof(u32), rhi::BufferUsage::Index);
}

const Placement* CourseRenderer::PlaceOf(const Draws& d) const {
  static constexpr Placement kStill{};
  if (d.thing >= 0) {
    const size_t i = static_cast<size_t>(d.thing);
    const size_t own = standing_[i].pieces.size(), at = d.copy * own + d.piece;
    const bool told = i < things_.things.size() && at < things_.things[i].pieces.size();
    if (!(told ? things_.things[i].shown : standing_[i].shown) || d.look != (told ? things_.things[i].look : 0)) return nullptr;
    if (d.motion < 0) return &(told ? things_.things[i].pieces : standing_[i].pieces)[told ? at : d.piece];
  }
  return d.motion >= 0 ? &placements_[static_cast<size_t>(d.motion)] : &kStill;
}

u32 CourseRenderer::CopiesOf(const Draws& d) const {
  if (d.thing < 0 || static_cast<size_t>(d.thing) >= things_.things.size()) return 1;
  const size_t own = standing_[static_cast<size_t>(d.thing)].pieces.size();
  return own > 0 ? static_cast<u32>(std::max<size_t>(things_.things[static_cast<size_t>(d.thing)].pieces.size() / own, 1)) : 1;
}

float CourseRenderer::StrengthOf(const Draws& d) const {
  if (d.figure >= 0) return d.seen;
  return d.thing >= 0 && static_cast<size_t>(d.thing) < things_.things.size() ? things_.things[static_cast<size_t>(d.thing)].strength : 1.0f;
}

i32 CourseRenderer::PictureOf(const Draws& d) const {
  if (d.thing < 0 || static_cast<size_t>(d.thing) >= things_.things.size()) return -1;
  const ThingNow& now = things_.things[static_cast<size_t>(d.thing)];
  const size_t at = d.copy * standing_[static_cast<size_t>(d.thing)].pieces.size() + d.piece;
  return at < now.pictures.size() ? static_cast<i32>(now.pictures[at]) : now.picture;
}

// Whether a part of the course that lies there (it doesn't go along a motion) is wholly outside the picture: behind the eye, off to a side, past
// the haze's far end, or further than the course is drawn.
bool CourseRenderer::Unseen(const Draws& d, const Placement& placed) const {
  if (d.reach < 0.0f || d.cloth || d.motion >= 0) return false;
  const Vec3 to = placed.Point(d.centre) - eye_;
  const float ahead = Dot(to, forward_);
  if (ahead < -d.reach || (d.figure < 0 && farthest_ > 0.0f && ahead - d.reach > farthest_)) return true;
  if (d.figure < 0 && look_.drawDistance > 0.0f && Length(to) - d.reach > look_.drawDistance * farSight_) return true;
  const auto outside = [&](Vec3 axis, float tangent) {
    return std::abs(Dot(to, axis)) - tangent * ahead > d.reach * std::sqrt(1.0f + tangent * tangent);
  };
  return outside(right_, wide_) || outside(up_, high_);
}

void CourseRenderer::DrawList(rhi::CommandList& cl, const std::vector<Draws>& draws, const Mesh& mesh,
                              const rhi::PipelineHandle (&pipelines)[4]) {
  rhi::PipelineHandle bound;
  constexpr i32 kNothing = -3, kCloth = -2, kMesh = -1;  // or a figure's number: whose buffers are bound
  i32 from = kNothing;
  rhi::TextureSamplerBinding pictures[3];  // that are bound
  const auto draw = [&](const Draws& d) {
    const Placement* const placed = PlaceOf(d);
    if (!placed || Unseen(d, *placed)) return;
    const CourseMaterial& m = materials_[d.material];
    const float strength = StrengthOf(d);
    if (strength <= 0.0f || (strength < 1.0f && &draws == &mesh.solid)) return;  // that is drawn with what is seen through
    const bool covers = (strength < 1.0f && m.blend == CourseBlend::Opaque) || (m.hides && m.blend == CourseBlend::Alpha);
    const CourseBlend blend = covers ? CourseBlend::Cutout : m.blend;
    const rhi::PipelineHandle pipeline = d.figure >= 0 ? figureMeshes_->Pipeline(blend) : pipelines[static_cast<size_t>(blend)];
    if (!(pipeline == bound)) {
      cl.SetPipeline(pipeline);
      bound = pipeline;
    }
    if (const i32 wanted = d.figure >= 0 ? d.figure : d.cloth ? kCloth : kMesh; wanted != from) {
      from = wanted;
      if (d.figure >= 0) {
        figureMeshes_->Bind(cl, static_cast<u32>(d.figure));
      } else {
        cl.SetVertexBuffer(d.cloth ? clothShapes_.vertices : mesh.vertices, 0);
        cl.SetIndexBuffer(d.cloth ? clothShapes_.indices : mesh.indices, 0, rhi::IndexType::U32);
      }
    }
    const Placement place = *placed;
    const bool slides = d.thing >= 0 && static_cast<size_t>(d.thing) < things_.things.size() && things_.things[static_cast<size_t>(d.thing)].scroll;
    const Vec2 uv = slides ? *things_.things[static_cast<size_t>(d.thing)].scroll : m.scroll.At(time_);
    const PlaceUniforms where{{{place.x.x, place.y.x, place.z.x, place.offset.x},
                               {place.x.y, place.y.y, place.z.y, place.offset.y},
                               {place.x.z, place.y.z, place.z.z, place.offset.z}},
                              {uv.x, uv.y}, d.nearer};
    if (d.figure >= 0) figureMeshes_->Tell(cl, static_cast<u32>(d.figure), d.nearer);
    else cl.PushVertexUniforms(1, &where, sizeof(where));
    i32 texture = m.texture;
    if (m.flipbook >= 0) {
      const CourseFlipbook& book = flipbooks_[static_cast<size_t>(m.flipbook)];
      const i32 picture = PictureOf(d);
      texture = book.textures[picture >= 0 ? static_cast<size_t>(picture) % book.textures.size() : static_cast<size_t>(std::fmod(time_ * book.perSecond, static_cast<double>(book.textures.size())))];
    }
    const bool reflects = m.reflects != CourseReflection::None && m.reflection >= 0;
    const rhi::TextureSamplerBinding bindings[3] = {
        {texture >= 0 ? textures_[static_cast<size_t>(texture)].handle : white_, samplers_[(m.clampU ? 1 : 0) | (m.clampV ? 2 : 0)]},
        {m.lightMap >= 0 ? lightMaps_[static_cast<size_t>(m.lightMap)] : noLight_, lightSampler_},
        {reflects ? textures_[static_cast<size_t>(m.reflection)].handle : white_, samplers_[3]},
    };
    if (!std::equal(bindings, bindings + 3, pictures, [](const auto& a, const auto& b) { return a.texture == b.texture && a.sampler == b.sampler; })) {
      std::copy_n(bindings, 3, pictures);
      cl.SetFragmentSamplers(0, bindings, 3);
    }
    const MaterialUniforms u{m.alphaCutoff, m.lightMap >= 0 ? 1.0f : 0.0f, m.blend == CourseBlend::Add ? 1.0f : 0.0f,
                             reflects ? static_cast<float>(m.reflects) : 0.0f, m.reflectsByAlpha ? 1.0f : 0.0f, strength, m.blend == CourseBlend::Opaque ? 1.0f : 0.0f, m.reflectsBy};
    cl.PushFragmentUniforms(1, &u, sizeof(u));
    cl.DrawIndexed(d.indexCount, d.firstIndex, 0);
  };
  for (const Draws& d : draws) {
    const u32 copies = &draws == &sorted_ ? 1 : CopiesOf(d);
    if (copies == 1) {
      draw(d);
      continue;
    }
    Draws one = d;
    for (one.copy = 0; one.copy < copies; ++one.copy) draw(one);
  }
}

void CourseRenderer::Draw(rhi::CommandList& cl, const CameraView& view, const Rect& area) {
  const bool marks = marks_->Any() && world_.vertices && clothShapes_.vertices && area.w >= 1.0f && area.h >= 1.0f;
  if (marks) marks_->DrawShapes(cl, *figureMeshes_);
  rhi::RenderPassDesc pass;
  pass.color = picture_->Colour();
  pass.colorLoad = rhi::LoadOp::Clear;
  // Behind the sky's edges, should any show.
  pass.clear = {around_.fog.colour.x, around_.fog.colour.y, around_.fog.colour.z, 1.0f};
  pass.depth = picture_->Depth();
  pass.depthLoad = rhi::LoadOp::Clear;
  pass.clearDepth = 0.0f;  // reversed: 0 is far
  cl.BeginRendering(pass);
  if (shot_) {
    const CourseShot shot = coursePicture_->Shot();
    const float uniforms[4] = {shot.depthNear, shot.depthFar, kNear, 0.0f};
    cl.SetPipeline(shotPipeline_);
    const rhi::TextureSamplerBinding bindings[2] = {{shot.colour, shotSampler_}, {shot.depth, shotDepthSampler_}};
    cl.SetFragmentSamplers(0, bindings, 2);
    cl.PushFragmentUniforms(0, uniforms, sizeof(uniforms));
    cl.Draw(3, 0);
  }
  if (area.w >= 1.0f && area.h >= 1.0f) {
    eye_ = view.position;
    const float aspect = area.w / area.h;
    forward_ = view.Forward(), right_ = view.Right(), up_ = Cross(right_, forward_);
    high_ = std::tan(view.fieldOfView * 0.5f), wide_ = high_ * aspect, farthest_ = around_.fog.farDistance;
    const float inverseNear = 1.0f / around_.fog.nearDistance;
    FrameUniforms frame{{around_.fog.colour.x, around_.fog.colour.y, around_.fog.colour.z}, around_.fog.density, inverseNear,
                        1.0f / (inverseNear - 1.0f / around_.fog.farDistance), 1.0f, 0.0f,
                        {view.position.x, view.position.y, view.position.z}, 0.0f,
                        {std::sin(view.position.y * look_.mirrorTurns), std::cos(view.position.y * look_.mirrorTurns),
                         std::sin(view.position.x * look_.mirrorTurns), std::cos(view.position.x * look_.mirrorTurns)}};
    const auto drawMesh = [&](const Mesh& mesh, bool sky) {
      const VertexUniforms clip = ClipRows(view, aspect, sky);
      frame.fogAlways = sky ? 1.0f : 0.0f;
      cl.PushVertexUniforms(0, &clip, sizeof(clip));
      cl.PushFragmentUniforms(0, &frame, sizeof(frame));
      DrawList(cl, mesh.solid, mesh, sky ? skyPipelines_ : worldPipelines_);
    };
    if (sky_.vertices && !shot_) drawMesh(sky_, true);
    if (world_.vertices) {
      if (shot_) {
        // The course is the game's picture: the riders' fog and light are still this renderer's.
        const VertexUniforms clip = ClipRows(view, aspect, false);
        frame.fogAlways = 0.0f;
        cl.PushVertexUniforms(0, &clip, sizeof(clip));
        cl.PushFragmentUniforms(0, &frame, sizeof(frame));
      } else {
        drawMesh(world_, false);
        if (!freshDraws_.empty()) DrawList(cl, freshDraws_, world_, worldPipelines_);
      }
      if (marks || sprites_->AnyOnGround()) {
        // On the ground, before the riders themselves are in the picture. The depth is read for it, so it can't be a target.
        cl.EndRendering();
        cl.BeginRendering({.color = picture_->Colour(), .colorLoad = rhi::LoadOp::Load});
        const VertexUniforms clip = ClipRows(view, aspect, false);
        if (marks) {
          marks_->Draw(cl, {view, aspect, clip.clipRows, kNear}, clothShapes_.vertices, clothShapes_.indices, picture_->Depth(), picture_->Width(),
                       picture_->Height(), look_.shadow);
        }
        sprites_->Draw(cl, true, clip.clipRows, view.position, kNear, picture_->Depth(), picture_->Width(), picture_->Height(), textureHandles_, white_);
        cl.EndRendering();
        cl.BeginRendering({.color = picture_->Colour(), .colorLoad = rhi::LoadOp::Load, .depth = picture_->Depth(), .depthLoad = rhi::LoadOp::Load});
        cl.PushVertexUniforms(0, &clip, sizeof(clip));
        cl.PushFragmentUniforms(0, &frame, sizeof(frame));
      }
      if (!figureDraws_.empty()) DrawList(cl, figureDraws_, world_, worldPipelines_);
      sorted_.clear();
      if (!shot_) {
        sorted_ = world_.seeThrough;
        for (const Draws& d : world_.solid) {
          if (StrengthOf(d) < 1.0f) sorted_.push_back(d);
        }
        for (size_t i = 0, all = sorted_.size(); i < all; ++i) {  // each copy lies at its own distance
          Draws one = sorted_[i];
          for (const u32 copies = CopiesOf(one); ++one.copy < copies;) sorted_.push_back(one);
        }
      }
      std::erase_if(sorted_, [&](const Draws& d) {
        const Placement* place = PlaceOf(d);
        return !place || Unseen(d, *place);
      });
      for (Draws& d : sorted_) d.centre = PlaceOf(d)->Point(d.centre), d.reach = -1.0f;  // on the course from here on, to be sorted by
      constexpr u32 kClothIndices = (kClothColumns - 1) * (kClothRows - 1) * 6;
      for (size_t i = 0; i < (shot_ ? 0 : cloths_.size()); ++i) {
        const Vec3 middle = clothShapes_.vertexData[i * kClothColumns * kClothRows + kClothColumns * kClothRows / 2].position;
        sorted_.push_back({cloths_[i].material, static_cast<u32>(i) * kClothIndices, kClothIndices, middle, -1, true});
      }
      sorted_.insert(sorted_.end(), freshSeeThrough_.begin(), freshSeeThrough_.end());
      const Vec3 forward = view.Forward();
      std::stable_sort(sorted_.begin(), sorted_.end(),
                       [&](const Draws& a, const Draws& b) { return Dot(a.centre, forward) > Dot(b.centre, forward); });
      DrawList(cl, sorted_, world_, worldPipelines_);
    }
  }
  cl.EndRendering();
  if (area.w >= 1.0f && area.h >= 1.0f) {
    cl.BeginRendering({.color = picture_->Colour(), .colorLoad = rhi::LoadOp::Load});
    sprites_->Draw(cl, false, ClipRows(view, area.w / area.h, false).clipRows, view.position, kNear, picture_->Depth(), picture_->Width(), picture_->Height(),
                   textureHandles_, white_);
    cl.EndRendering();
  }
  // Over everything, the riders too. A game that draws the course says how.
  picture_->Show(cl, shot_ ? coursePicture_->Shot().glow : around_.glow, shot_ ? coursePicture_->Shot().tint : around_.tint, area, mirrored_, view_ > 0);
}

void CourseRenderer::SetDisplay(float brightness, float sharpness) {
  if (picture_) picture_->SetDisplay(brightness, sharpness);
}

void CourseRenderer::SetLastPicture(float share) {
  if (picture_) picture_->SetLast(share);
}

}  // namespace ssx::online
