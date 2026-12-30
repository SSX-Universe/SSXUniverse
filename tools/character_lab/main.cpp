// For working on the character creator (docs/plans/character-creator.md): how alike the games' skeletons are, and pictures of made
// characters, without a window or a GPU. It reads installs that are there already and writes only the picture asked for.
//   character_lab <library> skeletons
//   character_lab <library> islands <rider> [<outfit>]
//   character_lab <library> gaps [<every nth pair>]
//   character_lab <library> fair <game that is played> <course> [<nth of> <this many parts>]
//   character_lab <library> inside [<every nth mix>] [<nth of> <this many parts>]
//   character_lab <library> picture <out.png> [close=<part>] [crouch] [inside] <recipe> [<recipe>...]
#include "ssx/games/ssx/events.h"
#include "ssx/games/ssx3/events.h"
#include "ssx/games/tricky/events.h"
#include "ssx/online/made_character.h"
#include "ssx/online/ssx/content.h"
#include "ssx/online/ssx3/content.h"
#include "ssx/online/tricky/content.h"
#include "ssx/online/ground.h"
#include "ssx/online/ssx/style.h"
#include "ssx/online/ssx3/style.h"
#include "ssx/online/style.h"
#include "ssx/online/tricky/style.h"
#include "ssx/platform/filesystem.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace ssx;
using online::BodyPart;
using online::Vec3;

namespace {

constexpr size_t kParts = static_cast<size_t>(BodyPart::Count);
constexpr const char* kPartNames[kParts] = {"other", "hips", "lowerback", "chest", "neck", "head", "l.collar", "l.upperarm", "l.forearm", "l.hand", "r.collar",
                                            "r.upperarm", "r.forearm", "r.hand", "l.thigh", "l.calf", "l.foot", "r.thigh", "r.calf", "r.foot", "board"};

online::Placement Inverse(const online::Placement& p) {
  online::Placement out{{p.x.x, p.y.x, p.z.x}, {p.x.y, p.y.y, p.z.y}, {p.x.z, p.y.z, p.z.z}, {}};
  out.offset = out.Direction(p.offset) * -1.0f;
  return out;
}

template <class List>
std::vector<std::string> Ids(const char* game, const List& list) {
  std::vector<std::string> out;
  for (const auto& c : list) out.push_back(std::string(game) + "/rider/" + std::string(c.artKey));
  return out;
}

void Skeletons(const std::vector<online::BoardGame>& games, const std::vector<std::string>& ids) {
  std::printf("%-26s %5s %5s", "", "size", "bones");
  for (size_t p = 1; p < 6; ++p) std::printf(" %9s", kPartNames[p]);
  std::printf(" %9s %9s %9s %9s %9s %9s %9s\n", "shoulders", "upperarm", "forearm", "hips", "thigh", "calf", "ankle");
  for (const std::string& id : ids) {
    for (const online::BoardGame& g : games) {
      if (!id.starts_with(std::string(g.content->GameId()) + "/")) continue;
      online::Character c;
      std::string error;
      if (!g.content->LoadCharacter(id, "", c, &error)) {
        std::printf("%-26s %s\n", id.c_str(), error.c_str());
        continue;
      }
      std::array<Vec3, kParts> at{};
      for (size_t i = 0; i < c.anatomy.bones.size(); ++i) at[static_cast<size_t>(c.anatomy.bones[i].part)] = Inverse(c.figure.intoBones[i]).offset;
      const auto apart = [&](BodyPart a, BodyPart b) { return online::Length(at[static_cast<size_t>(a)] - at[static_cast<size_t>(b)]) * 100.0f; };
      std::printf("%-26s %5.2f %5zu", id.c_str(), c.anatomy.size, c.anatomy.bones.size());
      for (size_t p = 1; p < 6; ++p) std::printf(" %9.1f", at[p].z * 100.0f);
      std::printf(" %9.1f %9.1f %9.1f %9.1f %9.1f %9.1f %9.1f\n", apart(BodyPart::LeftUpperArm, BodyPart::RightUpperArm), apart(BodyPart::LeftUpperArm, BodyPart::LeftForearm),
                  apart(BodyPart::LeftForearm, BodyPart::LeftHand), apart(BodyPart::LeftThigh, BodyPart::RightThigh), apart(BodyPart::LeftThigh, BodyPart::LeftCalf),
                  apart(BodyPart::LeftCalf, BodyPart::LeftFoot), at[static_cast<size_t>(BodyPart::LeftFoot)].z * 100.0f);
    }
  }
}

// Bent as they are in a race, which opens what only just meets as they are modelled.
void Crouch(online::Character& c) {
  const struct { BodyPart part; Vec3 turn; } bends[] = {{BodyPart::Hips, {25, 0, 20}}, {BodyPart::LowerBack, {20, 0, -15}}, {BodyPart::Chest, {15, 0, -25}}, {BodyPart::Neck, {-20, 0, 15}}, {BodyPart::Head, {-20, 0, 15}},
                                                        {BodyPart::LeftThigh, {-85, 15, 0}}, {BodyPart::RightThigh, {-85, -15, 0}}, {BodyPart::LeftCalf, {85, 0, 0}}, {BodyPart::RightCalf, {85, 0, 0}},
                                                        {BodyPart::LeftFoot, {-25, 0, 0}}, {BodyPart::RightFoot, {-25, 0, 0}}, {BodyPart::LeftForearm, {-25, 0, 35}}, {BodyPart::RightForearm, {-25, 0, -35}},
                                                        {BodyPart::LeftHand, {20, 20, 0}}, {BodyPart::RightHand, {-20, 20, 0}}};
  const auto turned = [](Vec3 v, Vec3 by) {
    by = by * (3.14159265f / 180.0f);
    v = {v.x, v.y * std::cos(by.x) - v.z * std::sin(by.x), v.y * std::sin(by.x) + v.z * std::cos(by.x)};
    v = {v.x * std::cos(by.y) + v.z * std::sin(by.y), v.y, v.z * std::cos(by.y) - v.x * std::sin(by.y)};
    return Vec3{v.x * std::cos(by.z) - v.y * std::sin(by.z), v.x * std::sin(by.z) + v.y * std::cos(by.z), v.z};
  };
  // Each bone's way from where it was modelled to where it goes. Parents come first in who is made.
  std::vector<online::Placement> moved;
  for (size_t i = 0; i < c.anatomy.bones.size(); ++i) {
    const online::Anatomy::Bone& b = c.anatomy.bones[i];
    online::Placement own;
    const Vec3 at = Inverse(c.figure.intoBones[i]).offset;
    for (const auto& bend : bends) {
      if (bend.part == b.part) own.x = turned({1, 0, 0}, bend.turn), own.y = turned({0, 1, 0}, bend.turn), own.z = turned({0, 0, 1}, bend.turn);
    }
    own.offset = at - own.Direction(at);
    moved.push_back(b.parent >= 0 && static_cast<size_t>(b.parent) < i ? online::Combine(own, moved[static_cast<size_t>(b.parent)]) : own);
  }
  for (online::FigureVertex& v : c.figure.vertices) {
    Vec3 to, normal;
    for (size_t b = 0; b < 3; ++b) to = to + moved[v.bones[b]].Point(v.position) * v.shares[b], normal = normal + moved[v.bones[b]].Direction(v.normal) * v.shares[b];
    v.position = to, v.normal = normal;
  }
  for (size_t i = 0; i < moved.size(); ++i) c.figure.intoBones[i] = Inverse(online::Combine(Inverse(c.figure.intoBones[i]), moved[i]));
}

constexpr int kWide = 300, kHigh = 560, kFiner = 3;

// Whether a triangle is seen from its inner side, looking along y.
template <class Turned>
bool Away(const online::Figure& figure, const u32* corner, const Turned& turned) {
  const online::FigureVertex &a = figure.vertices[corner[0]], &b = figure.vertices[corner[1]], &c = figure.vertices[corner[2]];
  Vec3 face = online::Cross(b.position - a.position, c.position - a.position);
  if (online::Dot(face, a.normal + b.normal + c.normal) < 0.0f) face = face * -1.0f;
  return turned(face).y > 0.12f * online::Length(face);
}

// As they are modelled, turned by `turn`, drawn at `left` of a picture that is `stride` wide.
// `close`: the place in the middle, from near.
// `inside`: what is seen from its inner side, as into a gap, is painted in a loud colour.
void Draw(const online::Figure& figure, float turn, float size, std::vector<u8>& out, int stride, int left, const Vec3* close, bool inside) {
  const int w = kWide * kFiner, h = kHigh * kFiner;
  std::vector<float> nearest(static_cast<size_t>(w) * h, 1e9f);
  std::vector<u8> fine(static_cast<size_t>(w) * h * 3, 70);
  float ground = 1e9f;
  for (const online::FigurePart& part : figure.parts) {
    for (u32 i = 0; i < part.indexCount && !part.underfoot; ++i) ground = std::min(ground, figure.vertices[figure.indices[part.firstIndex + i]].position.z);
  }
  const float scale = static_cast<float>(h) / (close ? 0.6f : 2.15f), s = std::sin(turn), c = std::cos(turn);
  const auto turned = [&](Vec3 v) { return Vec3{v.x * c - v.y * s, v.x * s + v.y * c, v.z}; };
  // As it looks as the games light it: more from above and in front.
  const auto light = [&](Vec3 n) { return 0.75f + 0.55f * std::max(0.0f, -n.y * 0.7f + n.z * 0.4f + n.x * -0.3f); };
  for (int pass = 0; pass < 2; ++pass) {
    for (const online::FigurePart& part : figure.parts) {
      if (part.seeThrough != (pass == 1) || part.underfoot) continue;  // boards are kept anywhere
      const Image* texture = part.texture >= 0 ? &figure.textures[static_cast<size_t>(part.texture)] : nullptr;
      for (u32 i = 0; i + 2 < part.indexCount; i += 3) {
        float x[3], y[3], z[3], l[3], u[3], v[3];
        for (size_t k = 0; k < 3; ++k) {
          const online::FigureVertex& from = figure.vertices[figure.indices[part.firstIndex + i + k]];
          const Vec3 p = turned(from.position) * size;
          x[k] = static_cast<float>(w) * 0.5f + p.x * scale, y[k] = static_cast<float>(h) - (p.z - ground * size + 0.05f) * scale, z[k] = p.y;
          if (close) x[k] -= turned(*close).x * size * scale, y[k] = static_cast<float>(h) * 0.5f - (from.position.z - close->z) * size * scale;
          l[k] = light(turned(from.normal)), u[k] = from.uv.x, v[k] = from.uv.y;
        }
        const float area = (x[1] - x[0]) * (y[2] - y[0]) - (y[1] - y[0]) * (x[2] - x[0]);
        if (!(std::abs(area) > 1e-6f)) continue;
        const int x0 = std::clamp(static_cast<int>(std::min({x[0], x[1], x[2]})), 0, w), x1 = std::clamp(static_cast<int>(std::max({x[0], x[1], x[2]})) + 1, 0, w);
        const int y0 = std::clamp(static_cast<int>(std::min({y[0], y[1], y[2]})), 0, h), y1 = std::clamp(static_cast<int>(std::max({y[0], y[1], y[2]})) + 1, 0, h);
        const bool within = inside && Away(figure, &figure.indices[part.firstIndex + i], turned);
        for (int py = y0; py < y1; ++py) {
          for (int px = x0; px < x1; ++px) {
            const float fx = static_cast<float>(px) + 0.5f, fy = static_cast<float>(py) + 0.5f;
            const float b = ((fx - x[0]) * (y[2] - y[0]) - (fy - y[0]) * (x[2] - x[0])) / area, d = ((x[1] - x[0]) * (fy - y[0]) - (y[1] - y[0]) * (fx - x[0])) / area, a = 1.0f - b - d;
            if (a < 0.0f || b < 0.0f || d < 0.0f) continue;
            const size_t at = static_cast<size_t>(py) * w + px;
            const float away = z[0] * a + z[1] * b + z[2] * d;
            if (away >= nearest[at]) continue;
            float colour[3] = {128, 128, 128}, alpha = 1.0f;
            if (texture) {
              const auto wrap = [](float t, u32 n) { return std::min(static_cast<u32>((t - std::floor(t)) * static_cast<float>(n)), n - 1); };
              const u8* t = &texture->rgba[(size_t{wrap(v[0] * a + v[1] * b + v[2] * d, texture->height)} * texture->width + wrap(u[0] * a + u[1] * b + u[2] * d, texture->width)) * 4];
              for (size_t k = 0; k < 3; ++k) colour[k] = t[k];
              if (part.seeThrough) alpha = static_cast<float>(t[3]) / 255.0f;
            }
            if (within) colour[0] = 255, colour[1] = 0, colour[2] = 255;
            if (alpha < 0.05f) continue;
            if (alpha > 0.5f) nearest[at] = away;
            const float bright = (l[0] * a + l[1] * b + l[2] * d) * 1.05f;
            for (size_t k = 0; k < 3; ++k) fine[at * 3 + k] = static_cast<u8>(std::clamp(colour[k] * bright, 0.0f, 255.0f) * alpha + static_cast<float>(fine[at * 3 + k]) * (1.0f - alpha));
          }
        }
      }
    }
  }
  for (int y = 0; y < kHigh; ++y) {
    for (int x = 0; x < kWide; ++x) {
      for (int k = 0; k < 3; ++k) {
        int sum = 0;
        for (int i = 0; i < kFiner * kFiner; ++i) sum += fine[(static_cast<size_t>(y * kFiner + i / kFiner) * w + x * kFiner + i % kFiner) * 3 + k];
        out[(static_cast<size_t>(y) * stride + left + x) * 3 + k] = static_cast<u8>(sum / (kFiner * kFiner));
      }
    }
  }
}

// Where there is nothing of somebody to see from a side, along the trunk and each limb: the longest such stretch in cm, over all sides.
enum Line { Waist, Neck, LeftWrist, RightWrist, LeftAnkle, RightAnkle, Lines };
constexpr const char* kLineNames[Lines] = {"waist", "neck", "l.wrist", "r.wrist", "l.ankle", "r.ankle"};
std::array<float, Lines> Gaps(const online::Character& c) {
  std::array<Vec3, kParts> at{};
  for (size_t i = 0; i < c.anatomy.bones.size(); ++i) at[static_cast<size_t>(c.anatomy.bones[i].part)] = Inverse(c.figure.intoBones[i]).offset;
  const auto of = [&](BodyPart p) { return at[static_cast<size_t>(p)]; };
  const auto between = [](Vec3 a, Vec3 b, float t) { return a + (b - a) * t; };
  const Vec3 thigh = (of(BodyPart::LeftThigh) + of(BodyPart::RightThigh)) * 0.5f;
  const struct { Vec3 from, to; std::array<BodyPart, 6> on; } lines[Lines] = {
      {thigh + Vec3{0, 0, 0.02f}, of(BodyPart::Chest), {BodyPart::Hips, BodyPart::LowerBack, BodyPart::Chest, BodyPart::LeftThigh, BodyPart::RightThigh, BodyPart::Hips}},
      {between(of(BodyPart::Chest), of(BodyPart::Neck), 0.8f), between(of(BodyPart::Neck), of(BodyPart::Head), 0.9f), {BodyPart::Neck, BodyPart::Head, BodyPart::Chest, BodyPart::LeftCollar, BodyPart::RightCollar, BodyPart::Neck}},
      {between(of(BodyPart::LeftUpperArm), of(BodyPart::LeftForearm), 0.6f), of(BodyPart::LeftHand), {BodyPart::LeftUpperArm, BodyPart::LeftForearm, BodyPart::LeftHand, BodyPart::LeftHand, BodyPart::LeftHand, BodyPart::LeftHand}},
      {between(of(BodyPart::RightUpperArm), of(BodyPart::RightForearm), 0.6f), of(BodyPart::RightHand), {BodyPart::RightUpperArm, BodyPart::RightForearm, BodyPart::RightHand, BodyPart::RightHand, BodyPart::RightHand, BodyPart::RightHand}},
      {between(of(BodyPart::LeftThigh), of(BodyPart::LeftCalf), 0.4f), of(BodyPart::LeftFoot), {BodyPart::LeftThigh, BodyPart::LeftCalf, BodyPart::LeftFoot, BodyPart::LeftFoot, BodyPart::LeftFoot, BodyPart::LeftFoot}},
      {between(of(BodyPart::RightThigh), of(BodyPart::RightCalf), 0.4f), of(BodyPart::RightFoot), {BodyPart::RightThigh, BodyPart::RightCalf, BodyPart::RightFoot, BodyPart::RightFoot, BodyPart::RightFoot, BodyPart::RightFoot}}};
  constexpr int kSides = 8;
  constexpr float kStep = 0.01f;
  std::array<float, Lines> out{};
  for (size_t l = 0; l < Lines; ++l) {
    const float length = online::Length(lines[l].to - lines[l].from);
    const Vec3 along = (lines[l].to - lines[l].from) * (1.0f / length);
    const Vec3 x = [&] { const Vec3 v = online::Cross(along, std::abs(along.y) < 0.7f ? Vec3{0, 1, 0} : Vec3{1, 0, 0}); return v * (1.0f / online::Length(v)); }(), y = online::Cross(along, x);
    const int steps = static_cast<int>(length / kStep);
    std::vector<u8> seen(static_cast<size_t>(steps) * kSides);
    for (const online::FigurePart& part : c.figure.parts) {
      for (u32 i = 0; i + 2 < part.indexCount && !part.underfoot; i += 3) {
        const online::FigureVertex* v[3];
        bool on = true;
        for (size_t k = 0; k < 3; ++k) {
          v[k] = &c.figure.vertices[c.figure.indices[part.firstIndex + i + k]];
          size_t most = 0;
          for (size_t b = 1; b < 3; ++b) most = v[k]->shares[b] > v[k]->shares[most] ? b : most;
          on = on && std::find(lines[l].on.begin(), lines[l].on.end(), c.anatomy.bones[v[k]->bones[most]].part) != lines[l].on.end();
        }
        if (!on) continue;
        const float longest = std::max({online::Length(v[1]->position - v[0]->position), online::Length(v[2]->position - v[0]->position), online::Length(v[2]->position - v[1]->position)});
        const int n = std::clamp(static_cast<int>(longest / 0.006f) + 1, 1, 60);
        for (int a = 0; a <= n; ++a) {
          for (int b = 0; a + b <= n; ++b) {
            const float p = static_cast<float>(a) / static_cast<float>(n), q = static_cast<float>(b) / static_cast<float>(n);
            const Vec3 r = v[0]->position * (1.0f - p - q) + v[1]->position * p + v[2]->position * q - lines[l].from;
            const int step = static_cast<int>(std::floor(online::Dot(r, along) / kStep));
            if (step < 0 || step >= steps) continue;
            const int side = std::min(static_cast<int>((std::atan2(online::Dot(r, y), online::Dot(r, x)) / 6.2831853f + 0.5f) * kSides), kSides - 1);
            seen[static_cast<size_t>(step) * kSides + static_cast<size_t>(side)] = 1;
          }
        }
      }
    }
    for (int side = 0; side < kSides; ++side) {
      int run = 0;
      for (int step = 0; step < steps; ++step) {
        run = seen[static_cast<size_t>(step) * kSides + static_cast<size_t>(side)] ? 0 : run + 1;
        out[l] = std::max(out[l], static_cast<float>(run) * kStep * 100.0f);
      }
    }
  }
  return out;
}

// How much of the inner side of anything can be seen at each seam: cm2 from the worst side, from level and from above, standing and crouched.
std::array<float, Lines> Insides(const online::Character& stands) {
  std::array<float, Lines> out{};
  online::Character bent = stands;
  Crouch(bent);
  constexpr int kSize = 220;
  constexpr float kPixel = 0.0075f;  // m
  for (const online::Character* c : {&stands, &std::as_const(bent)}) {
    std::array<Vec3, kParts> at{};
    for (size_t i = 0; i < c->anatomy.bones.size(); ++i) at[static_cast<size_t>(c->anatomy.bones[i].part)] = Inverse(c->figure.intoBones[i]).offset;
    const struct { BodyPart at; float far; } seams[Lines] = {{BodyPart::Hips, 0.32f}, {BodyPart::Neck, 0.2f}, {BodyPart::LeftHand, 0.13f}, {BodyPart::RightHand, 0.13f}, {BodyPart::LeftFoot, 0.16f}, {BodyPart::RightFoot, 0.16f}};
    const Vec3 middle = at[static_cast<size_t>(BodyPart::Hips)];
    for (int view = 0; view < 16; ++view) {
      const float turn = static_cast<float>(view % 8) * 0.785398f + 0.2f, up = view < 8 ? 0.0f : 0.5f, s = std::sin(turn), co = std::cos(turn), us = std::sin(up), uc = std::cos(up);
      const auto turned = [&](Vec3 v) { const float y = v.x * s + v.y * co; return Vec3{v.x * co - v.y * s, y * uc - v.z * us, y * us + v.z * uc}; };
      std::vector<float> nearest(kSize * kSize, 1e9f);
      std::vector<u8> seen(kSize * kSize, Lines);
      for (const online::FigurePart& part : c->figure.parts) {
        if (part.underfoot || part.seeThrough) continue;
        for (u32 i = 0; i + 2 < part.indexCount; i += 3) {
          const u32* corner = &c->figure.indices[part.firstIndex + i];
          Vec3 p[3];
          for (size_t k = 0; k < 3; ++k) p[k] = turned(c->figure.vertices[corner[k]].position - middle) * (1.0f / kPixel) + Vec3{kSize * 0.5f, 0, kSize * 0.5f};
          const float area = (p[1].x - p[0].x) * (p[2].z - p[0].z) - (p[1].z - p[0].z) * (p[2].x - p[0].x);
          if (!(std::abs(area) > 1e-5f)) continue;
          size_t is = Lines;
          if (Away(c->figure, corner, turned)) {
            const Vec3 centre = (c->figure.vertices[corner[0]].position + c->figure.vertices[corner[1]].position + c->figure.vertices[corner[2]].position) * (1.0f / 3.0f);
            for (size_t l = 0; l < Lines && is == Lines; ++l) is = online::Length(centre - at[static_cast<size_t>(seams[l].at)]) < seams[l].far ? l : is;
          }
          const auto low = [&](float a, float b, float d) { return std::clamp(static_cast<int>(std::min({a, b, d})), 0, kSize); };
          const auto high = [&](float a, float b, float d) { return std::clamp(static_cast<int>(std::max({a, b, d})) + 1, 0, kSize); };
          for (int y = low(p[0].z, p[1].z, p[2].z); y < high(p[0].z, p[1].z, p[2].z); ++y) {
            for (int x = low(p[0].x, p[1].x, p[2].x); x < high(p[0].x, p[1].x, p[2].x); ++x) {
              const float fx = static_cast<float>(x) + 0.5f - p[0].x, fy = static_cast<float>(y) + 0.5f - p[0].z;
              const float b = (fx * (p[2].z - p[0].z) - fy * (p[2].x - p[0].x)) / area, d = ((p[1].x - p[0].x) * fy - (p[1].z - p[0].z) * fx) / area;
              if (b < 0.0f || d < 0.0f || b + d > 1.0f) continue;
              const float away = p[0].y * (1.0f - b - d) + p[1].y * b + p[2].y * d;
              const size_t pixel = static_cast<size_t>(y) * kSize + static_cast<size_t>(x);
              if (away < nearest[pixel]) nearest[pixel] = away, seen[pixel] = static_cast<u8>(is);
            }
          }
        }
      }
      for (size_t l = 0; l < Lines; ++l) out[l] = std::max(out[l], static_cast<float>(std::count(seen.begin(), seen.end(), static_cast<u8>(l))) * kPixel * kPixel * 10000.0f);
    }
  }
  return out;
}

// How far apart pieces are over many mixes, beyond what their own riders have there anyway, and which are the worst.
// With `insides` what can be seen into, in cm2, and else how long gaps are, in cm.
void MeasureGaps(const std::vector<online::BoardGame>& games, const std::vector<std::string>& ids, size_t every, bool insides, size_t part = 0, size_t parts = 1) {
  std::vector<std::pair<std::string, online::Character>> all;
  for (const std::string& id : ids) {
    for (const online::BoardGame& g : games) {
      online::Character c;
      if (id.starts_with(std::string(g.content->GameId()) + "/") && g.content->LoadCharacter(id, "", c, nullptr)) c.simpler.clear(), all.emplace_back(id, std::move(c));
    }
  }
  const auto make = [&](size_t base, size_t region, size_t of) {
    std::array<const online::Character*, online::kRegions> from{};
    if (region < online::kRegions) from[region] = &all[of].second;
    online::Character made;
    std::string error;
    if (!online::MakeCharacter({}, all[base].second, from, made, &error)) std::printf("%s: %s\n", all[base].first.c_str(), error.c_str());
    return insides ? Insides(made) : Gaps(made);
  };
  std::vector<std::array<float, Lines>> own;
  for (size_t i = 0; i < all.size(); ++i) own.push_back(make(i, online::kRegions, 0));
  struct Found { float gap; size_t base, of; };
  for (size_t region = 0; region < online::kRegions; ++region) {
    std::array<std::vector<Found>, Lines> found;
    size_t pairs = 0;
    for (size_t n = region + part * every; n < all.size() * all.size(); n += every * parts) {
      const size_t base = n / all.size(), of = n % all.size();
      if (base == of) continue;
      const std::array<float, Lines> gaps = make(base, region, of);
      ++pairs;
      for (size_t l = 0; l < Lines; ++l) found[l].push_back({gaps[l] - std::max(own[base][l], own[of][l]), base, of});
    }
    for (size_t l = 0; l < Lines; ++l) {
      std::sort(found[l].begin(), found[l].end(), [](const Found& a, const Found& b) { return a.gap > b.gap; });
      const auto over = [&](float cm) { return 100.0 * static_cast<double>(std::count_if(found[l].begin(), found[l].end(), [&](const Found& f) { return f.gap >= cm; })) / static_cast<double>(pairs); };
      if (insides) {
        for (size_t i = 0; i < found[l].size() && found[l][i].gap >= 5.0f; ++i) std::printf("%4.0f %-7s base=%s;%s=%s\n", found[l][i].gap, kLineNames[l], all[found[l][i].base].first.c_str(), online::kRegionKeys[region], all[found[l][i].of].first.c_str());
        std::printf("#%s %s %zu %.0f %.0f\n", online::kRegionKeys[region], kLineNames[l], pairs, over(5.0f) * static_cast<double>(pairs) / 100.0, over(20.0f) * static_cast<double>(pairs) / 100.0);
        continue;
      }
      if (over(2.0f) == 0.0) continue;
      std::printf("%-5s %-7s %5.1f%% over 2 cm %5.1f%% over 5 cm %5.1f%% over 10 cm:", online::kRegionKeys[region], kLineNames[l], over(1.9f), over(4.9f), over(9.9f));
      for (size_t i = 0; i < std::min<size_t>(3, found[l].size()); ++i) std::printf(" %.0f %s<%s", found[l][i].gap, all[found[l][i].base].first.c_str(), all[found[l][i].of].first.c_str());
      std::printf("\n");
    }
  }
}

// Something out of every list that a rider's game has for them, by chance.
std::string Dressed(const online::Content& content, const std::string& id, u32 seed) {
  const auto wardrobe = content.OpenWardrobe(id, {}, nullptr);
  const auto pick = [&](size_t of) { return seed = seed * 1664525u + 1013904223u, static_cast<size_t>(seed >> 16) % of; };
  for (int i = 0; wardrobe && i < 60; ++i) {
    for (i32 list = online::Wardrobe::kTop, deep = 0; deep < 4; ++deep) {
      const std::vector<online::Wardrobe::Entry> entries = wardrobe->List(list);
      if (entries.empty()) break;
      const online::Wardrobe::Entry& e = entries[pick(entries.size())];
      if (!e.opens) {
        if (e.allowed && !e.worn) (void)wardrobe->Press(e.id);
        break;
      }
      list = e.id;
    }
  }
  return wardrobe ? wardrobe->Outfit() : std::string();
}

// Rides a course as every rider on every board they have, and as somebody made of them with everything of other riders on, holding
// the same: any step that isn't the same to the last bit is said.
void Fair(const std::vector<online::BoardGame>& games, const std::vector<std::string>& ids, const online::Style& style, const std::string& courseId, size_t part, size_t parts) {
  const auto content = [&](std::string_view id) {
    for (const online::BoardGame& g : games) {
      if (online::ContentGame(id) == g.content->GameId()) return g.content.get();
    }
    return static_cast<const online::Content*>(nullptr);
  };
  online::Course course;
  std::string error;
  if (!content(courseId) || !content(courseId)->LoadCourse(courseId, course, &error)) return (void)std::printf("%s: %s\n", courseId.c_str(), error.c_str());
  if (online::ContentGame(courseId) != style.GameId()) style.AdaptCourse(course);
  online::Ground ground(course.ground, course.solidShapes, course.solids, course.motions, course.paths, course.rails);
  ground.SetWind(course.wind), ground.SetDetails(course.details);
  struct Run {
    std::vector<Vec3> way;
    u32 points = 0;
    size_t air = 0, rail = 0, falls = 0;
  };
  // A computer rider who sets off beside them, to bump into.
  online::Character beside;
  for (const std::string& id : ids) {
    if (!beside.moves && online::ContentGame(id) == style.GameId()) (void)content(id)->LoadCharacter(id, {}, beside, &error);
  }
  const Vec3 aside = online::Normalised(online::Cross(course.startDirection, {0, 0, 1})) * 1.2f;
  const auto ride = [&](std::shared_ptr<const online::Moves> moves) {
    Run run;
    const online::RiderSetup who{std::move(moves), course.start, course.startDirection, online::MovedBy::Player};
    online::EventRules rules;
    rules.kind = online::EventKind::Freeride, rules.seed = 5;
    const online::RiderSetup both[] = {who, {beside.moves, course.start + aside, course.startDirection, online::MovedBy::Computer}};
    const auto riders = style.NewRiders(ground, course.route, courseId, both, rules);
    online::RouteFollower line(course.route.lines);
    line.Start(who.start, who.direction);
    const size_t steps = static_cast<size_t>(60.0 / style.StepSeconds());
    // Along the course, jumping with a grab and a spin now and then.
    constexpr online::PadButton kGrabs[] = {online::PadButton::LeftShoulder, online::PadButton::RightShoulder};
    for (size_t i = 0; i < steps; ++i) {
      const online::RiderState& me = riders->State(0);
      online::RideInput in;
      const size_t t = i * 60 / static_cast<size_t>(1.0 / style.StepSeconds() + 0.5), beat = t % 240, nth = t / 240;
      const Vec3 way = line.Ahead(8.0f + online::Length(me.velocity) * 0.5f) - me.board.offset, going = online::Length(me.velocity) > 2.0f ? me.velocity : me.board.y;
      in.left = {std::clamp(std::remainder(std::atan2(going.y, going.x) - std::atan2(way.y, way.x), 6.2831853f) * 2.5f, -1.0f, 1.0f), 1.0f};
      if (beat >= 100 && beat < 150) in.Press(online::PadButton::South);
      if (beat >= 125 && beat < 190) in.Press(nth % 2 ? online::PadButton::Left : online::PadButton::Right);
      if (nth % 3 == 2 && beat >= 125 && beat < 190) in.Press(online::PadButton::Down);
      if (beat >= 160 && beat < 200) {
        in.Press(kGrabs[nth % 2]);
        if (nth % 2) in.rightTrigger = 1.0f;
        if (nth % 4 == 3) in.Press(online::PadButton::West);  // an uber, where there is enough for one
      }
      if (beat < 60) in.Press(online::PadButton::West);
      ground.MoveTo(static_cast<double>(i) * style.StepSeconds(), style.StepSeconds());
      const online::RideInput all[] = {in, {}};
      riders->Step(all);
      line.Step(me.board.offset, me.velocity, i % 60 == 0);
      run.way.push_back(me.board.offset), run.way.push_back(riders->State(1).board.offset);
      run.points = me.points, run.air += me.inAir, run.rail += me.onRail, run.falls += me.fallen;
    }
    return run;
  };
  const auto fit = [&](online::Character& c, const std::string& id) {
    c.id = id;
    return id.starts_with(std::string(style.GameId()) + "/") || style.AdaptCharacter(c, &error);
  };
  size_t n = 0, rides = 0, other = 0;
  for (size_t i = 0; i < ids.size(); ++i) {
    const bool boards = !ids[i].starts_with("ssx3/");
    std::vector<std::string> outfits{""};
    if (boards) {
      outfits.clear();
      for (int b = 1; b <= 12; ++b) outfits.push_back("2-" + std::to_string(b));
    }
    for (u32 k = 1; k <= 6; ++k) outfits.push_back(Dressed(*content(ids[i]), ids[i], static_cast<u32>(i) * 97 + k));
    for (const std::string& outfit : outfits) {
      if (n++ % parts != part) continue;
      online::Recipe recipe{.base = {ids[i], outfit}, .regions = {}, .build = {.heft = 130, .head = 140}};
      for (size_t r = 0; r < online::kRegions; ++r) recipe.regions[r] = {ids[(i * 7 + n * 5 + r * 11 + 3) % ids.size()], {}};
      online::Character real, made;
      if (!content(ids[i])->LoadCharacter(ids[i], outfit, real, &error) || !online::LoadMade(recipe, games, made, &error) || !fit(real, ids[i]) || !fit(made, "made/rider/1")) {
        std::printf("%s: %s\n", ids[i].c_str(), error.c_str());
        continue;
      }
      const Run a = ride(real.moves), b = ride(made.moves);
      ++rides;
      size_t at = 0;
      while (at < a.way.size() && a.way[at] == b.way[at]) ++at;
      const bool same = at == a.way.size() && a.points == b.points;
      other += !same;
      if (!same || rides % 40 == 1) {
        std::printf("%s %-22s %-26s %s", style.GameId(), ids[i].c_str(), outfit.c_str(), same ? "the same" : "NOT THE SAME");
        if (!same) std::printf(" from %.2f s, %.1f m apart at last,", static_cast<double>(at / 2) * style.StepSeconds(), static_cast<double>(online::Length(a.way[a.way.size() - 2] - b.way[b.way.size() - 2])));
        std::printf(" %u and %u points; %zu steps in the air, %zu on rails, %zu fallen\n", a.points, b.points, a.air, a.rail, a.falls);
      }
    }
  }
  std::printf("%s on %s: %zu ridden, %zu not the same\n", style.GameId(), courseId.c_str(), rides, other);
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) return std::printf("character_lab <library> skeletons | picture <out.png> <recipe>...\n"), 2;
  const std::string library = argv[1], what = argv[2];
  const auto files = [&](const char* game) { return library + "/" + game + "/ps2-ntsc-u/files"; };
  std::vector<online::BoardGame> games{{"SSX (2000)", online::ssx1::MakeOnlineContent(files("ssx"))}, {"SSX Tricky", online::tricky::MakeOnlineContent(files("tricky"))},
                                       {"SSX 3", online::ssx3::MakeOnlineContent(files("ssx3"))}};
  if (what == "skeletons" || what == "gaps" || what == "inside" || what == "fair") {
    std::vector<std::string> ids = Ids("ssx", games::ssx::EventCharacters());
    for (const auto& more : {Ids("tricky", games::tricky::EventCharacters()), Ids("ssx3", games::ssx3::EventCharacters())}) ids.insert(ids.end(), more.begin(), more.end());
    if (what == "fair") {
      if (argc < 5) return 2;
      const std::string played = argv[3];
      const auto style = played == "ssx" ? online::ssx1::MakeOnlineStyle(files("ssx")) : played == "tricky" ? online::tricky::MakeOnlineStyle(files("tricky")) : online::ssx3::MakeOnlineStyle(files("ssx3"));
      const size_t parts = argc > 6 ? static_cast<size_t>(std::max(std::atoi(argv[6]), 1)) : 1;
      Fair(games, ids, *style, argv[4], argc > 6 ? static_cast<size_t>(std::max(std::atoi(argv[5]), 0)) % parts : 0, parts);
      return 0;
    }
    if (what == "skeletons") Skeletons(games, ids);
    else {
      const size_t parts = argc > 5 ? static_cast<size_t>(std::max(std::atoi(argv[5]), 1)) : 1;
      MeasureGaps(games, ids, static_cast<size_t>(argc > 3 ? std::max(std::atoi(argv[3]), 1) : 7), what == "inside", argc > 5 ? static_cast<size_t>(std::max(std::atoi(argv[4]), 0)) % parts : 0, parts);
    }
    return 0;
  }
  if (what == "parts" && argc > 3) {
    online::Recipe recipe;
    online::Character made;
    std::string error;
    if (!online::ReadRecipe(argv[3], recipe) || !online::LoadMade(recipe, games, made, &error)) return 1;
    for (const online::FigurePart& p : made.figure.parts) {
      std::array<float, kParts> on{};
      float low = 9.0f, high = -9.0f;
      for (u32 i = 0; i < p.indexCount; ++i) {
        const online::FigureVertex& v = made.figure.vertices[made.figure.indices[p.firstIndex + i]];
        low = std::min(low, v.position.z), high = std::max(high, v.position.z);
        for (size_t b = 0; b < 3; ++b) on[b < 3 ? static_cast<size_t>(made.anatomy.bones[v.bones[b]].part) : 0] += v.shares[b] * 100.0f / static_cast<float>(p.indexCount);
      }
      std::printf("texture %2d %5u triangles %6.2f to %6.2f m:", p.texture, p.indexCount / 3, low, high);
      for (size_t k = 0; k < kParts; ++k) if (on[k] >= 1.0f) std::printf(" %s %.0f", kPartNames[k], on[k]);
      std::printf("%s%s\n", p.seeThrough ? " see-through" : "", p.underfoot ? " board" : "");
    }
    return 0;
  }
  if (what == "islands" && argc > 3) {
    // What hangs together of a rider as their game has them, with no step in its texture.
    online::Character c;
    std::string error;
    for (const online::BoardGame& g : games) {
      if (std::string_view(argv[3]).starts_with(std::string(g.content->GameId()) + "/") && !g.content->LoadCharacter(argv[3], argc > 4 ? argv[4] : "", c, &error)) return std::printf("%s\n", error.c_str()), 1;
    }
    const online::Figure& f = c.figure;
    std::vector<u32> with(f.vertices.size());
    for (u32 i = 0; i < with.size(); ++i) with[i] = i;
    const auto of = [&](u32 i) { while (with[i] != i) i = with[i] = with[with[i]]; return i; };
    std::map<std::array<long long, 6>, u32> same;
    for (const online::FigurePart& p : f.parts) {
      for (u32 i = 0; i < p.indexCount; ++i) {
        const u32 v = f.indices[p.firstIndex + i];
        const online::FigureVertex& at = f.vertices[v];
        with[of(v)] = of(f.indices[p.firstIndex + i / 3 * 3]);
        with[of(v)] = of(same.try_emplace({std::llround(at.position.x * 2000), std::llround(at.position.y * 2000), std::llround(at.position.z * 2000), std::llround(at.uv.x * 1000), std::llround(at.uv.y * 1000), p.texture}, v).first->second);
      }
    }
    struct Island { i32 texture = 0; u32 triangles = 0; float area = 0, low = 9, high = -9; std::array<float, kParts> on{}; };
    std::map<u32, Island> islands;
    for (const online::FigurePart& p : f.parts) {
      for (u32 i = 0; i + 2 < p.indexCount && !p.underfoot; i += 3) {
        const u32* k = &f.indices[p.firstIndex + i];
        Island& n = islands[of(k[0])];
        const float area = online::Length(online::Cross(f.vertices[k[1]].position - f.vertices[k[0]].position, f.vertices[k[2]].position - f.vertices[k[0]].position)) * 5000.0f;
        n.texture = p.texture, ++n.triangles, n.area += area;
        for (size_t a = 0; a < 3; ++a) {
          const online::FigureVertex& v = f.vertices[k[a]];
          n.low = std::min(n.low, v.position.z), n.high = std::max(n.high, v.position.z);
          for (size_t b = 0; b < 3; ++b) n.on[static_cast<size_t>(c.anatomy.bones[v.bones[b]].part)] += v.shares[b] * area / 3.0f;
        }
      }
    }
    for (const auto& [first, n] : islands) {
      std::printf("texture %2d %4u triangles %6.0f cm2 %5.2f to %5.2f m:", n.texture, n.triangles, n.area, n.low, n.high);
      for (size_t k = 0; k < kParts; ++k) if (n.on[k] >= n.area * 0.01f) std::printf(" %s %.0f", kPartNames[k], n.on[k] / n.area * 100.0f);
      std::printf("\n");
    }
    return 0;
  }
  if (what != "picture" || argc < 5) return 2;
  const std::string_view first = argv[4];
  std::optional<size_t> close;
  if (first.starts_with("close=")) close = static_cast<size_t>(std::find(std::begin(kPartNames), std::end(kPartNames), first.substr(6)) - std::begin(kPartNames));
  int recipes = close ? 5 : 4;
  const auto wants = [&](std::string_view word) { return recipes < argc && argv[recipes] == word ? ++recipes, true : false; };
  const bool crouch = wants("crouch"), inside = wants("inside");
  if (argc <= recipes || (close && *close >= kParts)) return 2;
  const int stride = kWide * 2 * (argc - recipes);
  std::vector<u8> picture(static_cast<size_t>(stride) * kHigh * 3);
  int bad = 0;
  for (int i = recipes; i < argc; ++i) {
    online::Recipe recipe;
    online::Character made;
    std::string error = "that isn't a recipe";
    if (!online::ReadRecipe(argv[i], recipe) || !online::LoadMade(recipe, games, made, &error)) {
      std::printf("%s: %s\n", argv[i], error.c_str());
      ++bad;
      continue;
    }
    std::printf("%s: %zu vertices, %zu parts, %zu textures, %zu simpler\n", argv[i], made.figure.vertices.size(), made.figure.parts.size(), made.figure.textures.size(), made.simpler.size());
    if (crouch) Crouch(made);
    std::optional<Vec3> middle;
    for (size_t b = 0; close && b < made.anatomy.bones.size(); ++b) {
      if (static_cast<size_t>(made.anatomy.bones[b].part) == *close) middle = Inverse(made.figure.intoBones[b]).offset;
    }
    Draw(made.figure, 0.35f, made.anatomy.size, picture, stride, kWide * 2 * (i - recipes), middle ? &*middle : nullptr, inside);
    Draw(made.figure, 2.6f, made.anatomy.size, picture, stride, kWide * 2 * (i - recipes) + kWide, middle ? &*middle : nullptr, inside);
  }
  if (!stbi_write_png(argv[3], stride, kHigh, 3, picture.data(), stride * 3)) return std::printf("%s can't be written\n", argv[3]), 1;
  return bad;
}
