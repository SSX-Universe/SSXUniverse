#include "sprites.h"

#include "ssx/rhi/embedded_shader.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>

SSX_DECLARE_SHADER(course_sprite)

namespace ssx::online {
namespace {

constexpr float kTwoPi = 6.2831853f;
constexpr float kFurthestEmitter = 300.0f;  // m: beyond it their particles are specks

struct SpriteUniforms {
  float clipRows[4][4];
  float from[4];
  float depthSize[2];
  float nearPlane;
  float aspect;
};

// A number between -0.5 and 0.5 that belongs to one particle of one emitter.
float OwnHalf(u32 emitter, u64 particle, u32 which) {
  u32 h = static_cast<u32>(particle) * 2654435761u ^ static_cast<u32>(particle >> 32) ^ emitter * 3266489917u ^ which * 668265263u;
  h = (h ^ (h >> 15)) * 2246822519u;
  h = (h ^ (h >> 13)) * 3266489917u;
  return static_cast<float>((h ^ (h >> 16)) & 0xFFFFFF) / 16777215.0f - 0.5f;
}

}  // namespace

Sprites::~Sprites() {
  if (vertexBuffer_) device_.DestroyBuffer(vertexBuffer_);
  if (indexBuffer_) device_.DestroyBuffer(indexBuffer_);
  for (const rhi::SamplerHandle s : {pictureSampler_, repeatSampler_, depthSampler_}) {
    if (s) device_.DestroySampler(s);
  }
  for (const rhi::PipelineHandle p : pipelines_) {
    if (p) device_.DestroyPipeline(p);
  }
  if (vertexShader_) device_.DestroyShader(vertexShader_);
  if (fragmentShader_) device_.DestroyShader(fragmentShader_);
}

bool Sprites::Init(rhi::Format colourFormat) {
  if (!rhi::CreateEmbeddedShader(device_, SSX_SHADER_VERTEX(course_sprite), 1, 1, vertexShader_)) return false;
  if (!rhi::CreateEmbeddedShader(device_, SSX_SHADER_FRAGMENT(course_sprite), 2, 0, fragmentShader_)) return false;
  rhi::GraphicsPipelineDesc desc;
  desc.vertexShader = vertexShader_;
  desc.fragmentShader = fragmentShader_;
  desc.vertexStride = sizeof(Vertex);
  desc.vertexAttributes = {
      {.location = 0, .format = rhi::VertexFormat::Float3, .offset = offsetof(Vertex, position)},
      {.location = 1, .format = rhi::VertexFormat::Float2, .offset = offsetof(Vertex, uv)},
      {.location = 2, .format = rhi::VertexFormat::Float4, .offset = offsetof(Vertex, colour)},
      {.location = 3, .format = rhi::VertexFormat::Float4, .offset = offsetof(Vertex, seen)},
      {.location = 4, .format = rhi::VertexFormat::Float2, .offset = offsetof(Vertex, edge)},
  };
  desc.colorFormat = colourFormat;
  desc.blend = rhi::BlendMode::Custom;
  desc.debugName = "course sprites";
  for (size_t i = 0; i < 4; ++i) {
    const auto blend = static_cast<SpriteBlend>(i);
    desc.blendState = {.colorOp = blend == SpriteBlend::Subtract ? rhi::BlendOp::ReverseSubtract : rhi::BlendOp::Add,
                       .srcColor = blend == SpriteBlend::Brighten ? rhi::BlendFactor::DstColor : rhi::BlendFactor::One,
                       .dstColor = blend == SpriteBlend::Alpha ? rhi::BlendFactor::OneMinusSrcAlpha : rhi::BlendFactor::One,
                       .srcAlpha = rhi::BlendFactor::Zero,
                       .dstAlpha = rhi::BlendFactor::One};
    pipelines_[i] = device_.CreateGraphicsPipeline(desc);
    if (!pipelines_[i]) return false;
  }
  pictureSampler_ = device_.CreateSampler({.mipmapMode = rhi::MipmapMode::Linear, .debugName = "course sprite sampler"});
  repeatSampler_ = device_.CreateSampler({.mipmapMode = rhi::MipmapMode::Linear, .addressModeU = rhi::AddressMode::Repeat,
                                          .addressModeV = rhi::AddressMode::Repeat, .debugName = "course ribbon sampler"});
  depthSampler_ = device_.CreateSampler({.minFilter = rhi::Filter::Nearest, .magFilter = rhi::Filter::Nearest, .debugName = "course depth sampler"});
  return pictureSampler_.IsValid() && repeatSampler_.IsValid() && depthSampler_.IsValid();
}

void Sprites::SetCourse(const Course& course) {
  halos_ = course.halos;
  look_ = course.look;
  flares_ = course.flares;
  sunRays_ = course.sunRays;
  puffs_ = course.puffs;
  emitters_ = course.emitters;
  flake_ = course.flake;
  flashes_ = course.flashes;
  glints_ = course.glints;
  glintGroups_ = course.glintGroups;
  glint_ = course.glint;
  // Three sizes of box, so that near flakes are many and far ones aren't missing, and two for the drifts.
  snow_.clear();
  evenSnow_ = {};
  for (const float side : {15.0f, 15.0f, 20.0f, 30.0f}) snow_.push_back({.side = side, .drifts = false});
  for (int i = 0; i < 2; ++i) snow_.push_back({.side = 20.0f, .drifts = true});
}

void Sprites::Add(const Sprite& s) {
  if (s.texture < 0 || !(s.colour[3] > 0.0f)) return;
  if (batches_.empty() || batches_.back().texture != s.texture || batches_.back().blend != s.blend || batches_.back().onGround) {
    batches_.push_back({s.texture, s.blend, static_cast<u32>(vertices_.size() / 4 * 6), 0});
  }
  batches_.back().indexCount += 6;
  const float sine = std::sin(s.angle), cosine = std::cos(s.angle);
  for (const Vec2 corner : {Vec2{-1, 1}, Vec2{1, 1}, Vec2{-1, -1}, Vec2{1, -1}}) {
    Vertex v;
    const float x = (corner.x * cosine - corner.y * sine) * s.halfWidth, y = (corner.x * sine + corner.y * cosine) * s.halfHeight;
    v.position = s.place + right_ * x + up_ * y;
    v.uv = {corner.x < 0 ? s.uvFrom.x : s.uvTo.x, corner.y > 0 ? s.uvFrom.y : s.uvTo.y};
    std::copy(s.colour.begin(), s.colour.end(), v.colour);
    v.seen[0] = s.seen.x;
    v.seen[1] = s.seen.y;
    v.seen[2] = s.seen.z;
    v.seen[3] = s.seenAround;
    v.edge[0] = s.softness;
    v.edge[1] = s.blend == SpriteBlend::Brighten ? 2.0f : s.endless ? 1.0f : 0.0f;
    vertices_.push_back(v);
  }
}

void Sprites::AddPuffs() {
  order_.clear();
  for (u32 i = 0; i < puffs_.size(); ++i) {
    const float distance = Dot(puffs_[i].place - eye_, forward_);
    if (distance > look_.puffNearest && distance < look_.puffFurthest) order_.push_back({-distance, i});
  }
  std::sort(order_.begin(), order_.end());
  for (const auto& [behind, i] : order_) {
    const CoursePuff& p = puffs_[i];
    const float distance = -behind;
    const float there = std::min((distance - look_.puffNearest) / std::max(look_.puffNear - look_.puffNearest, 0.1f), (look_.puffFurthest - distance) / std::max(look_.puffFurthest - look_.puffFar, 0.1f));
    Add({.texture = p.texture, .place = p.place, .halfWidth = p.radius, .halfHeight = p.radius,
         .colour = {p.colour.x, p.colour.y, p.colour.z, p.strength * std::min(there, 1.0f)}, .softness = p.radius * 0.25f});
  }
}

// Every particle is worked out from its number and the time, so an emitter needs no memory. Ported from the maths SSX 3's
// emitters do on the console's vector unit (its tParticleEmitter): the air slows a particle to a stop within seconds,
// after which only `force` moves it.
void Sprites::AddEmitter(const CourseEmitter& e, u32 number, const CourseBurst* burst) {
  const float longest = (e.life + e.lifeRange * 0.5f) * e.pace;
  if (!(longest > 0.0f) || e.count == 0 || e.textures.empty()) return;
  const bool once = burst && burst->lasts >= 0.0f;  // each of its particles comes once
  const double now = (burst ? static_cast<double>(burst->age) : time_) * e.pace, step = (once ? burst->lasts * e.pace : longest) / static_cast<double>(e.count);
  const double newest = once ? static_cast<double>(e.count) - 1.0 : std::floor(now / step);
  const size_t frame = static_cast<size_t>(std::fmod(time_ * e.texturesPerSecond, static_cast<double>(e.textures.size())));
  const i32 texture = e.textures[std::min(frame, e.textures.size() - 1)];
  const Vec3 force = e.force * (1.0f / (e.pace * e.pace));
  for (u32 k = 0; k < e.count; ++k) {
    const double index = newest - k + e.count;  // so that the first of them have numbers too
    const u64 particle = static_cast<u64>(index);
    const float age = static_cast<float>(now - (newest - k) * step);
    if (burst && newest - k < 0.0) break;
    const auto own = [&](u32 which) { return OwnHalf(number, particle, which); };
    const float life = (e.life + e.lifeRange * own(0)) * e.pace;
    if (age < 0.0f || age >= life || (burst && age < burst->stopped * e.pace)) continue;
    const bool moves = burst && !burst->past.empty() && burst->every > 0.0f;
    const CourseBurst::Then from = moves ? burst->past[burst->past.size() - 1 - std::min(static_cast<size_t>(age / e.pace / burst->every), burst->past.size() - 1)]
                                         : CourseBurst::Then{e.place, e.velocity};
    const Vec3 start = from.place + e.spread[0] * own(1) + e.spread[1] * own(2);
    const Vec3 velocity =
        (from.velocity + e.velocitySpread[0] * own(3) + e.velocitySpread[1] * own(4) + e.velocitySpread[2] * own(5)) * (1.0f / e.pace);
    const float size = e.size + e.sizeRange * own(6) + (e.endSize - e.size) * (age / life);
    std::array<float, 4> colour;
    for (size_t c = 0; c < 4; ++c) {
      const float at = e.colour[c] + (e.endColour[c] - e.colour[c]) * (age / longest) + e.colourSpread[0][c] * own(7) + e.colourSpread[1][c] * own(8);
      colour[c] = std::clamp(at, 0.0f, 2.0f);
    }
    for (u32 b = 0; b < std::max(e.trail, 1u); ++b) {
      const float t = age - e.trailStep * e.pace * static_cast<float>(b);
      if (t < 0.0f) break;
      const float slowed = std::min(t, 2.7f), drag = slowed * (slowed * 0.113f - 0.73f);
      const Vec3 place = start + force * t + (force - velocity) * drag;
      const float distance = Dot(place - eye_, forward_);
      if (distance <= 0.2f) continue;
      const float half = std::min(std::abs(size), look_.largestParticle * halfHeight_ * distance);
      std::array<float, 4> c = colour;
      c[3] *= 1.0f - static_cast<float>(b) / static_cast<float>(std::max(e.trail, 1u));
      Add({.texture = texture, .blend = e.blend, .place = place, .halfWidth = half, .halfHeight = half, .colour = c, .softness = half * 0.5f});
    }
  }
}

// Puffs and ribbons where they were `back` of a step ago.
void Sprites::AddSpray(const RiderSpray& spray, float back, i32 viewer, u32 firstPicture, u32 pictures) {
  const auto texture = [&](i32 picture) { return picture >= 0 && static_cast<u32>(picture) < pictures ? static_cast<i32>(firstPicture) + picture : -1; };
  for (const RiderSpray::Ribbon& r : spray.ribbons) {
    const i32 at = texture(r.picture);
    if ((r.viewer >= 0 && r.viewer != viewer) || (at < 0 && r.picture >= 0) || r.first > spray.edges.size() || r.count > spray.edges.size() - r.first) continue;
    // Past which sides of the picture a pair of edges is: what is past the same one with all its corners isn't seen, which is most
    // of what many riders throw up.
    const auto past = [&](u32 i) {
      u32 sides = 31;
      for (u32 corner = i; corner < i + 2; ++corner) {
        const Vec3 to = spray.edges[corner].place - spray.edges[corner].moved * back - eye_;
        const float ahead = Dot(to, forward_), high = ahead * halfHeight_ * 1.01f, wide = high * aspect_, x = Dot(to, right_), y = Dot(to, up_);
        sides &= (x > wide ? 1u : 0u) | (x < -wide ? 2u : 0u) | (y > high ? 4u : 0u) | (y < -high ? 8u : 0u) | (ahead <= 0.0f ? 16u : 0u);
      }
      return sides;
    };
    u32 next = r.count >= 2 ? past(r.first) : 0;
    for (u32 i = r.first; i + 3 < r.first + r.count; i += 2) {
      const u32 now = next;
      next = past(i + 2);
      if (now & next) continue;
      const RiderSpray::Edge* e = &spray.edges[i];
      if (e[0].colour[3] + e[1].colour[3] + e[2].colour[3] + e[3].colour[3] <= 0.0f) continue;
      // A ribbon hangs where its rider was, and the camera comes after them: what it goes through would fill the picture. Not
      // what marks somebody for one player: that can reach up past the eye.
      constexpr float kGone = 0.5f, kWhole = 1.5f;  // m ahead of the eye
      float ahead = kWhole;
      for (int corner = 0; corner < 4 && !r.onGround && r.viewer < 0; ++corner) ahead = std::min(ahead, Dot(e[corner].place - e[corner].moved * back - eye_, forward_));
      if (ahead <= kGone) continue;
      const float seen = (ahead - kGone) / (kWhole - kGone);
      if (batches_.empty() || batches_.back().texture != at || batches_.back().blend != r.blend || batches_.back().repeats != r.repeats || batches_.back().onGround != r.onGround) {
        batches_.push_back({at, r.blend, static_cast<u32>(vertices_.size() / 4 * 6), 0, r.repeats, r.onGround});
      }
      batches_.back().indexCount += 6;
      const float whole = r.repeats ? 0.0f : std::floor(std::min(e[0].uv.x, e[2].uv.x));  // the picture repeats, which the sampler doesn't
      for (int corner = 0; corner < 4; ++corner) {
        Vertex v{};
        v.position = e[corner].place - e[corner].moved * back - forward_ * r.nearer;
        v.uv = {e[corner].uv.x - whole, e[corner].uv.y};
        std::copy(e[corner].colour.begin(), e[corner].colour.end(), v.colour);
        v.colour[3] *= seen;
        v.edge[1] = r.blend == SpriteBlend::Brighten ? 2.0f : 0.0f;
        vertices_.push_back(v);
      }
    }
  }
  for (const RiderSpray::Puff& p : spray.puffs) {
    if (p.viewer >= 0 && p.viewer != viewer) continue;
    const Vec3 place = p.place - p.moved * back;
    const float distance = Dot(place - eye_, forward_);
    if (distance <= 0.2f) continue;
    const float half = std::min(p.radius, look_.largestParticle * halfHeight_ * distance);
    const float around = half * (1.0f + p.tall) * 1.5f, high = distance * halfHeight_;  // so far that it shows none of it past a side
    if (std::abs(Dot(place - eye_, right_)) > high * aspect_ * 1.01f + around || std::abs(Dot(place - eye_, up_)) > high * 1.01f + around) continue;
    Add({.texture = texture(p.picture), .blend = p.blend, .place = place, .halfWidth = half, .halfHeight = half * p.tall, .uvFrom = p.uvFrom, .uvTo = p.uvTo, .colour = p.colour, .softness = half * 0.2f});
  }
}

// SSX Tricky's cSnowFallMan: a cube of snow that goes with the eye and is the same again past its sides.
void Sprites::AddEvenSnow(const CourseSnowfall& s, float dt) {
  SnowBox& box = evenSnow_;
  box.side = s.reach * 2.0f;
  const size_t count = static_cast<size_t>(std::clamp(s.flakes, 0.0f, 50000.0f));
  while (box.flakes.size() < count) box.flakes.push_back({Random(), Random(), Random()});
  box.flakes.resize(count);
  const auto wrap = [&](float v) { return v - std::floor(v / box.side) * box.side; };
  box.moved = box.moved + (Vec3{std::cos(s.windDirection), std::sin(s.windDirection), 0.0f} * s.wind - Vec3{0, 0, s.fall}) * dt;
  box.moved = {wrap(box.moved.x), wrap(box.moved.y), wrap(box.moved.z)};
  const Vec3 corner = eye_ - Vec3{0.5f, 0.5f, 0.5f} * box.side;
  const float fades = s.reach / 7.0f;  // the last of its cells
  for (const Vec3 flake : box.flakes) {
    const Vec3 at = flake * box.side + box.moved - corner;
    const Vec3 to = Vec3{wrap(at.x), wrap(at.y), wrap(at.z)} - (eye_ - corner);
    const float ahead = Dot(to, forward_), high = ahead * halfHeight_;
    if (ahead <= 0.2f || std::abs(Dot(to, right_)) > high * aspect_ || std::abs(Dot(to, up_)) > high) continue;
    const float seen = std::min((s.reach - Length(to)) / fades, 1.0f) * s.flakeStrength;
    if (!(seen > 0.0f)) continue;
    Add({.texture = flake_, .blend = s.glows ? SpriteBlend::Add : SpriteBlend::Alpha, .place = eye_ + to, .halfWidth = s.flakeSize, .halfHeight = s.flakeSize,
         .colour = {s.flakeColour.x, s.flakeColour.y, s.flakeColour.z, seen}});
  }
}

void Sprites::AddSnow(const CourseSnowfall& s, float dt) {
  if (s.reach > 0.0f) return AddEvenSnow(s, dt);
  for (SnowBox& box : snow_) {
    const float wind = box.drifts ? s.driftWind : s.wind;
    box.windLeft -= dt;
    if (box.windLeft <= 0.0f) {
      const bool first = box.windTime == 0.0f;
      const Vec3 steady = Vec3{std::cos(s.windDirection), std::sin(s.windDirection), 0.0f} * (wind * (1.0f - s.gusts));
      const auto any = [&] { return (Random() * 2.0f - 1.0f) * wind * s.gusts; };
      box.windBefore = box.windAfter;
      box.windAfter = steady + Vec3{any(), any(), any()};
      if (first) box.windBefore = box.windAfter;
      box.windLeft = box.windTime = 1.0f + 4.0f * Random();
    }
    const float part = box.windLeft / box.windTime;
    box.moved = box.moved + (box.windAfter * (1.0f - part) + box.windBefore * part + Vec3{0, 0, box.drifts ? -s.driftFall : -s.fall}) * dt;
    const auto wrap = [&](float v) { return v - std::floor(v / box.side) * box.side; };
    box.moved = {wrap(box.moved.x), wrap(box.moved.y), wrap(box.moved.z)};

    const size_t count = static_cast<size_t>(std::clamp(box.drifts ? s.drifts : s.flakes, 0.0f, 20000.0f));
    while (box.flakes.size() < count) box.flakes.push_back({Random(), Random(), Random()});
    box.flakes.resize(count);
    // The box reaches further ahead of the eye than behind it.
    const Vec3 corner = eye_ + (forward_ * 0.6f - Vec3{0.5f, 0.5f, 0.5f}) * box.side;
    const Vec3 colour = box.drifts ? s.driftColour : s.flakeColour;
    const float half = box.drifts ? s.driftSize : s.flakeSize, strength = box.drifts ? s.driftStrength : s.flakeStrength;
    for (const Vec3 flake : box.flakes) {
      const Vec3 at = flake * box.side + box.moved - corner;
      const Vec3 place = corner + Vec3{wrap(at.x), wrap(at.y), wrap(at.z)};
      const float distance = Dot(place - eye_, forward_);
      if (distance <= 0.2f) continue;
      float seen = strength;
      if (box.drifts) {
        const float depth = distance / box.side;
        seen *= std::clamp(std::min(depth * 3.33f, 1.0f - (depth - 0.8f) * 3.33f), 0.0f, 1.0f);
      }
      Add({.texture = flake_, .place = place, .halfWidth = half, .halfHeight = half, .colour = {colour.x, colour.y, colour.z, seen},
           .softness = box.drifts ? 2.0f : 0.0f});
    }
  }
}

void Sprites::AddHalos(const std::vector<CourseHalo>& halos, const std::vector<Placement>& motions) {
  // A game that only shows the nearest few relies on it: a street of lamps would all shine on top of each other.
  u32 most = 0;
  std::vector<float> nearest;
  for (const CourseHalo& h : halos) {
    if (!h.glare || h.most == 0) continue;
    const Vec3 to = (h.motion >= 0 ? motions[static_cast<size_t>(h.motion)].Point(h.place) : h.place) - eye_;
    const float distance = Dot(to, forward_);
    if (distance <= 0.2f || (h.furthest > 0.0f && distance >= h.furthest)) continue;
    if (std::abs(Dot(to, right_)) > distance * halfHeight_ * aspect_ || std::abs(Dot(to, up_)) > distance * halfHeight_) continue;
    most = std::max(most, h.most);
    nearest.push_back(distance);
  }
  float last = std::numeric_limits<float>::max();
  if (most > 0 && nearest.size() > most) {
    std::nth_element(nearest.begin(), nearest.begin() + (most - 1), nearest.end());
    last = nearest[most - 1];
  }
  for (const CourseHalo& h : halos) {
    const Vec3 place = h.motion >= 0 ? motions[static_cast<size_t>(h.motion)].Point(h.place) : h.place;
    const Vec3 to = place - eye_;
    const float distance = Dot(to, forward_);
    if (distance <= 0.2f || Length(to) < h.radius * 0.5f) continue;
    Sprite s{.texture = h.texture, .blend = SpriteBlend::Add, .place = place, .halfWidth = h.radius, .halfHeight = h.radius,
             .uvFrom = h.uvFrom, .uvTo = h.uvTo, .colour = {h.colour.x, h.colour.y, h.colour.z, h.strength}};
    float strength = h.strength;
    if (h.glare) {
      if (h.most > 0 && distance > last) continue;
      const float across = Dot(to, right_) / (distance * halfHeight_ * aspect_), down = Dot(to, up_) / (distance * halfHeight_);
      if (std::abs(across) > 1.0f || std::abs(down) > 1.0f) continue;  // the lamp itself isn't in the picture
      if (!h.upright) s.angle = -across * kTwoPi * 0.25f;
      if (h.grows > 0.0f) {
        const float middle = std::max((std::sqrt(2.0f) - std::sqrt(across * across + down * down)) * std::sqrt(0.5f), 0.0f);
        s.halfWidth = s.halfHeight = h.radius + h.grows * middle * middle * middle * middle;
      }
      if (h.furthest > 0.0f) strength *= std::clamp(2.0f - 2.0f * distance / h.furthest, 0.0f, 1.0f);
      s.softness = -1.0f;
      s.seen = place - Normalised(to) * std::min(h.before > 0.0f ? h.before : h.radius, distance * 0.5f);
      s.seenAround = std::min(0.035f, 0.1f / distance);
    } else {
      s.angle = static_cast<float>(std::fmod(h.spin * time_, static_cast<double>(kTwoPi)));
    }
    for (float left = strength; left > 0.0f; left -= 1.0f) {  // brighter than one picture can be: again on top
      s.colour[3] = std::min(left, 1.0f);
      Add(s);
      if (h.twin) {
        Sprite other = s;
        other.angle = -s.angle;
        Add(other);
      }
    }
  }
}

void Sprites::AddFlashes() {
  constexpr float kLasts = 0.05f;
  for (u32 i = 0; i < flashes_.size(); ++i) {
    const CourseFlashes& f = flashes_[i];
    const double turn = time_ / f.pause + i * 0.37;
    const u64 number = static_cast<u64>(turn);
    const float since = static_cast<float>(turn - static_cast<double>(number)) * f.pause - (OwnHalf(i, number, 1) + 0.5f) * (f.pause - kLasts);
    if (since < 0.0f || since > kLasts) continue;
    const Vec3 place = f.middle + f.across * (OwnHalf(i, number, 2) * 2.0f) + f.up * (OwnHalf(i, number, 3) * 2.0f);
    if (Dot(place - eye_, forward_) <= 0.2f) continue;
    Add({.texture = f.texture, .blend = SpriteBlend::Add, .place = place, .halfWidth = f.radius, .halfHeight = f.radius});
  }
}

// Ported from SSX 3's snow sparkles: each grain faces its own way, and the light turns as the eye moves.
void Sprites::AddGlints(float part) {
  if (!(look_.glintReach > 0.0f) || !(part > 0.0f) || glint_ < 0) return;
  const Placement turned =
      FromAngles({}, {std::fmod(eye_.y * look_.glintTurns, kTwoPi), std::fmod(eye_.x * look_.glintTurns, kTwoPi), std::fmod(eye_.z * look_.glintTurns, kTwoPi)});
  const Vec3 light = turned.Direction(forward_);
  for (const CourseGlints& g : glintGroups_) {
    if (Length(g.middle - eye_) > g.radius + look_.glintReach) continue;
    const u32 count = static_cast<u32>(static_cast<float>(g.count) * std::min(part, 1.0f));
    for (u32 i = g.first; i < g.first + count; ++i) {
      const float shine = Dot(glints_[i].facing, light);
      if (shine <= 0.02f) continue;
      const float distance = Dot(glints_[i].place - eye_, forward_);
      if (distance <= 0.2f || distance > look_.glintReach) continue;
      const float half = std::min(look_.glintSize, look_.glintLargest * halfHeight_ * distance);
      const float near = std::min(1.0f, (look_.glintReach - distance) * 0.2f);
      Add({.texture = glint_, .blend = SpriteBlend::Brighten, .place = glints_[i].place, .halfWidth = half, .halfHeight = half,
           .colour = {1, 1, 1, std::min(shine, 1.0f) * near}});
    }
  }
}

// SSX Tricky's cLensFXObjNode::placeSun: a fan from the sun to the picture's edges, with a ray more to each of its corners.
// Here the picture is from -1 to 1, down it as well, and the sun at `x`, `y`.
void Sprites::AddRays(const CourseSun& sun, float x, float y, Vec3 seen, float seenAround) {
  struct Point {
    float x, y, centre, edge;
  };
  if (sunRays_.empty()) return;
  std::array<float, 4> corners;
  constexpr float kCorners[4][2] = {{1, 1}, {-1, 1}, {-1, -1}, {1, -1}};
  for (size_t i = 0; i < 4; ++i) {
    const float angle = std::atan2(kCorners[i][1] - y, kCorners[i][0] - x);
    corners[i] = angle < 0.0f ? angle + kTwoPi : angle;
  }
  std::vector<Point> points;
  const auto add = [&](float angle, float strength) {
    const float cosine = std::cos(angle), sine = std::sin(angle);
    const float toSide = cosine > 1e-6f ? (1.0f - x) / cosine : cosine < -1e-6f ? (-1.0f - x) / cosine : 10.0f;
    const float toEnd = sine > 1e-6f ? (1.0f - y) / sine : sine < -1e-6f ? (-1.0f - y) / sine : 10.0f;
    const float reach = std::min(toSide, toEnd);
    points.push_back({x + cosine * reach, y + sine * reach, strength, 1.0f - std::min(reach * reach, 3.0f) / 3.0f});
  };
  size_t corner = 0;
  float strength = sunRays_[0].strength;
  for (const CourseSunRay& ray : sunRays_) {
    for (; corner < 4 && corners[corner] < ray.angle; ++corner) add(corners[corner], strength);
    add(ray.angle, strength = ray.strength);
  }
  for (; corner < 4; ++corner) add(corners[corner], strength);
  points.push_back(points[0]);
  const auto place = [&](float px, float py) { return eye_ + forward_ + right_ * (px * aspect_ * halfHeight_) - up_ * (py * halfHeight_); };
  for (size_t i = 0; i + 1 < points.size(); ++i) {
    // Each has one strength, that of where it begins, and is a triangle: two of a sprite's corners are in the sun.
    const float centre = sun.rayStrength * points[i].centre;
    Add({.texture = sun.rayTexture, .blend = SpriteBlend::Add, .colour = {sun.rayColour.x, sun.rayColour.y, sun.rayColour.z, centre}, .seen = seen, .seenAround = seenAround, .softness = -1.0f, .endless = true});
    if (!(centre > 0.0f)) continue;
    Vertex* v = &vertices_[vertices_.size() - 4];
    v[0].position = v[2].position = place(x, y);
    v[1].position = place(points[i].x, points[i].y), v[1].colour[3] = centre * points[i].edge;
    v[3].position = place(points[i + 1].x, points[i + 1].y), v[3].colour[3] = centre * points[i + 1].edge;
  }
}

void Sprites::AddSun(const CourseSun& sun) {
  const Vec3 to = Normalised(sun.direction);
  const float ahead = Dot(to, forward_);
  if (sun.texture < 0 || ahead <= 0.05f) return;
  const float across = Dot(to, right_) / (ahead * halfHeight_), up = Dot(to, up_) / (ahead * halfHeight_);
  if (std::abs(across) > aspect_ || std::abs(up) > 1.0f) return;
  // On a plane a metre ahead, where a size is the same wherever it is in the picture.
  const auto at = [&](float part) { return eye_ + forward_ + right_ * (across * part * halfHeight_) + up_ * (up * part * halfHeight_); };
  const float half = sun.zooms ? sun.size : sun.size * halfHeight_;
  Sprite s{.texture = sun.texture, .blend = SpriteBlend::Add, .place = at(1.0f), .halfWidth = half,
           .halfHeight = half, .uvFrom = sun.uvFrom, .uvTo = sun.uvTo, .colour = {sun.colour.x, sun.colour.y, sun.colour.z, sun.strength},
           .seen = eye_ + to * 1000.0f, .seenAround = 0.035f, .softness = -1.0f, .endless = true};
  Add(s);
  if (sun.rayTexture >= 0 && sun.rayStrength > 0.0f) AddRays(sun, across / aspect_, -up, s.seen, s.seenAround);
  for (const CourseFlare& f : flares_) {
    s.texture = f.texture;
    s.place = at(f.along);
    s.halfWidth = s.halfHeight = f.size * halfHeight_;
    s.uvFrom = f.uvFrom;
    s.uvTo = f.uvTo;
    s.colour = {f.colour.x, f.colour.y, f.colour.z, f.strength * sun.flares};
    Add(s);
  }
}

void Sprites::Prepare(rhi::CommandList& cl, const Now& now) {
  eye_ = now.view.position;
  forward_ = now.view.Forward();
  right_ = now.view.Right();
  up_ = Cross(right_, forward_);
  halfHeight_ = std::tan(now.view.fieldOfView * 0.5f);
  aspect_ = now.aspect;
  time_ = now.time;
  vertices_.clear();
  batches_.clear();

  AddGlints(now.glitter);
  if (!now.drawn.flashes) AddFlashes();
  if (!now.drawn.fog) AddPuffs();
  order_.clear();
  for (u32 i = 0; i < emitters_.size() && !now.drawn.emitters; ++i) {
    const float distance = Length(emitters_[i].place - eye_);
    if (distance < kFurthestEmitter) order_.push_back({-distance, i});
  }
  std::sort(order_.begin(), order_.end());
  for (const auto& [behind, i] : order_) AddEmitter(emitters_[i], i);
  for (const CourseBurst& burst : now.things.bursts) {
    if (Length(burst.emitter.place - eye_) < kFurthestEmitter) AddEmitter(burst.emitter, burst.number + static_cast<u32>(emitters_.size()), &burst);
  }
  for (const CourseFigure& f : now.figures) {
    if (f.shown && f.spray) AddSpray(*f.spray, f.sprayBack, f.viewer, now.firstSpray, now.sprayCount);
  }
  if (!now.drawn.halos) AddHalos(halos_, now.motions);
  AddHalos(now.things.halos, now.motions);
  if (!now.drawn.snowfall) AddSnow(now.snowfall, now.dt);
  if (!now.drawn.sun) AddSun(now.sun);

  const size_t sprites = vertices_.size() / 4;
  if (sprites == 0) return;
  // Room grows with what there is to draw, and shrinks when most of it goes unused.
  if (sprites > vertexSpace_ || sprites * 8 + 1024 < vertexSpace_) {
    if (vertexBuffer_) device_.DestroyBuffer(vertexBuffer_);
    vertexSpace_ = sprites + sprites / 2 + 64;
    vertexBuffer_ = device_.CreateBuffer({vertexSpace_ * 4 * sizeof(Vertex), rhi::BufferUsage::Vertex, "course sprites"});
  }
  if (vertexSpace_ != indexSpace_) {
    if (indexBuffer_) device_.DestroyBuffer(indexBuffer_);
    indexSpace_ = vertexSpace_;
    std::vector<u32> indices;
    indices.reserve(indexSpace_ * 6);
    for (u32 i = 0; i < indexSpace_; ++i) {
      for (const u32 corner : {0u, 1u, 2u, 2u, 1u, 3u}) indices.push_back(i * 4 + corner);
    }
    indexBuffer_ = device_.CreateBuffer({indices.size() * sizeof(u32), rhi::BufferUsage::Index, "course sprite corners"});
    cl.UploadBuffer(indexBuffer_, 0, indices.data(), indices.size() * sizeof(u32));
  }
  cl.UploadBuffer(vertexBuffer_, 0, vertices_.data(), vertices_.size() * sizeof(Vertex));
}

bool Sprites::AnyOnGround() const {
  return std::any_of(batches_.begin(), batches_.end(), [](const Batch& b) { return b.onGround; });
}

void Sprites::Draw(rhi::CommandList& cl, bool onGround, const float (&clipRows)[4][4], Vec3 eye, float nearPlane, rhi::TextureHandle depth, u32 width, u32 height,
                   std::span<const rhi::TextureHandle> textures, rhi::TextureHandle plain) const {
  if (batches_.empty()) return;
  SpriteUniforms u{};
  for (int r = 0; r < 4; ++r) std::copy_n(clipRows[r], 4, u.clipRows[r]);
  u.from[0] = eye.x, u.from[1] = eye.y, u.from[2] = eye.z;
  u.depthSize[0] = static_cast<float>(width);
  u.depthSize[1] = static_cast<float>(height);
  u.nearPlane = nearPlane;
  u.aspect = aspect_;
  cl.SetVertexBuffer(vertexBuffer_, 0);
  cl.SetIndexBuffer(indexBuffer_, 0, rhi::IndexType::U32);
  const rhi::TextureSamplerBinding behind{depth, depthSampler_};
  i32 blend = -1;
  for (const Batch& b : batches_) {
    if (b.onGround != onGround) continue;
    if (blend != static_cast<i32>(b.blend)) {
      blend = static_cast<i32>(b.blend);
      cl.SetPipeline(pipelines_[blend]);
      cl.SetVertexSamplers(0, &behind, 1);
      cl.PushVertexUniforms(0, &u, sizeof(u));
    }
    const rhi::TextureSamplerBinding pictures[2] = {{b.texture >= 0 ? textures[static_cast<size_t>(b.texture)] : plain, b.repeats ? repeatSampler_ : pictureSampler_}, behind};
    cl.SetFragmentSamplers(0, pictures, 2);
    cl.DrawIndexed(b.indexCount, b.firstIndex, 0);
  }
}

}  // namespace ssx::online
