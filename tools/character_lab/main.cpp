// For working on the character creator (docs/plans/character-creator.md): how alike the games' skeletons are, and pictures of made
// characters, without a window or a GPU. It reads installs that are there already and writes only the picture asked for.
//   character_lab <library> skeletons
//   character_lab <library> islands <rider> [<outfit>]
//   character_lab <library> picture <out.png> <recipe> [<recipe>...]
#include "ssx/games/ssx/events.h"
#include "ssx/games/ssx3/events.h"
#include "ssx/games/tricky/events.h"
#include "ssx/online/made_character.h"
#include "ssx/online/ssx/content.h"
#include "ssx/online/ssx3/content.h"
#include "ssx/online/tricky/content.h"
#include "ssx/platform/filesystem.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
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

constexpr int kWide = 300, kHigh = 560, kFiner = 3;

// As they are modelled, turned by `turn`, drawn at `left` of a picture that is `stride` wide.
void Draw(const online::Figure& figure, float turn, float size, std::vector<u8>& out, int stride, int left) {
  const int w = kWide * kFiner, h = kHigh * kFiner;
  std::vector<float> nearest(static_cast<size_t>(w) * h, 1e9f);
  std::vector<u8> fine(static_cast<size_t>(w) * h * 3, 70);
  float ground = 1e9f;
  for (const online::FigurePart& part : figure.parts) {
    for (u32 i = 0; i < part.indexCount && !part.underfoot; ++i) ground = std::min(ground, figure.vertices[figure.indices[part.firstIndex + i]].position.z);
  }
  const float scale = static_cast<float>(h) / 2.15f, s = std::sin(turn), c = std::cos(turn);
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
          l[k] = light(turned(from.normal)), u[k] = from.uv.x, v[k] = from.uv.y;
        }
        const float area = (x[1] - x[0]) * (y[2] - y[0]) - (y[1] - y[0]) * (x[2] - x[0]);
        if (!(std::abs(area) > 1e-6f)) continue;
        const int x0 = std::clamp(static_cast<int>(std::min({x[0], x[1], x[2]})), 0, w), x1 = std::clamp(static_cast<int>(std::max({x[0], x[1], x[2]})) + 1, 0, w);
        const int y0 = std::clamp(static_cast<int>(std::min({y[0], y[1], y[2]})), 0, h), y1 = std::clamp(static_cast<int>(std::max({y[0], y[1], y[2]})) + 1, 0, h);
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

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) return std::printf("character_lab <library> skeletons | picture <out.png> <recipe>...\n"), 2;
  const std::string library = argv[1], what = argv[2];
  const auto files = [&](const char* game) { return library + "/" + game + "/ps2-ntsc-u/files"; };
  std::vector<online::BoardGame> games{{"SSX (2000)", online::ssx1::MakeOnlineContent(files("ssx"))}, {"SSX Tricky", online::tricky::MakeOnlineContent(files("tricky"))},
                                       {"SSX 3", online::ssx3::MakeOnlineContent(files("ssx3"))}};
  if (what == "skeletons") {
    std::vector<std::string> ids = Ids("ssx", games::ssx::EventCharacters());
    for (const auto& more : {Ids("tricky", games::tricky::EventCharacters()), Ids("ssx3", games::ssx3::EventCharacters())}) ids.insert(ids.end(), more.begin(), more.end());
    Skeletons(games, ids);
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
  const int stride = kWide * 2 * (argc - 4);
  std::vector<u8> picture(static_cast<size_t>(stride) * kHigh * 3);
  int bad = 0;
  for (int i = 4; i < argc; ++i) {
    online::Recipe recipe;
    online::Character made;
    std::string error = "that isn't a recipe";
    if (!online::ReadRecipe(argv[i], recipe) || !online::LoadMade(recipe, games, made, &error)) {
      std::printf("%s: %s\n", argv[i], error.c_str());
      ++bad;
      continue;
    }
    std::printf("%s: %zu vertices, %zu parts, %zu textures, %zu simpler\n", argv[i], made.figure.vertices.size(), made.figure.parts.size(), made.figure.textures.size(), made.simpler.size());
    Draw(made.figure, 0.35f, made.anatomy.size, picture, stride, kWide * 2 * (i - 4));
    Draw(made.figure, 2.6f, made.anatomy.size, picture, stride, kWide * 2 * (i - 4) + kWide);
  }
  if (!stbi_write_png(argv[3], stride, kHigh, 3, picture.data(), stride * 3)) return std::printf("%s can't be written\n", argv[3]), 1;
  return bad;
}
