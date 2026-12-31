#include "piece_icon.h"

#include "ssx/core/packed_image.h"
#include "ssx/online/board.h"
#include "ssx/online/course.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <span>
#include <utility>

namespace ssx::app {
namespace {

// Where in a texture that repeats a place is.
size_t TexelAt(const Image& image, float u, float v) {
  const auto at = [](float t, u32 size) { return std::min(static_cast<u32>((t - std::floor(t)) * static_cast<float>(size)), size - 1); };
  return (size_t{at(v, image.height)} * image.width + at(u, image.width)) * 4;
}

// Each pixel the middle of `by` times `by`, with the colours only of those that show.
Image Smaller(const Image& from, u32 by) {
  Image out{from.width / by, from.height / by, {}};
  out.rgba.resize(size_t{out.width} * out.height * 4);
  for (u32 y = 0; y < out.height; ++y) {
    for (u32 x = 0; x < out.width; ++x) {
      u32 sum[4] = {};
      for (u32 i = 0; i < by * by; ++i) {
        const u8* p = &from.rgba[(size_t{y * by + i / by} * from.width + x * by + i % by) * 4];
        for (size_t c = 0; c < 3; ++c) sum[c] += u32{p[c]} * p[3];
        sum[3] += p[3];
      }
      u8* to = &out.rgba[(size_t{y} * out.width + x) * 4];
      for (size_t c = 0; c < 3 && sum[3] > 0; ++c) to[c] = static_cast<u8>(sum[c] / sum[3]);
      to[3] = static_cast<u8>(sum[3] / (by * by));
    }
  }
  return out;
}

}  // namespace

online::Figure PaintedPart(const online::Figure& figure, const online::Figure& marked) {
  online::Figure out = figure;
  out.parts.clear(), out.indices.clear();
  for (const online::FigurePart& part : figure.parts) {
    const size_t t = static_cast<size_t>(part.texture);
    if (part.texture < 0 || t >= marked.textures.size() || t >= figure.textures.size()) continue;
    const Image &now = figure.textures[t], &then = marked.textures[t];
    if (now.Empty() || now.width != then.width || now.height != then.height || now.rgba == then.rgba) continue;
    online::FigurePart kept = part;
    kept.firstIndex = static_cast<u32>(out.indices.size());
    for (u32 i = 0; i + 2 < part.indexCount; i += 3) {
      const u32* corner = &figure.indices[part.firstIndex + i];
      const Vec2 a = figure.vertices[corner[0]].uv, b = figure.vertices[corner[1]].uv, c = figure.vertices[corner[2]].uv;
      // In its middle and towards each corner, as its edges can lie on another's.
      constexpr float kShares[4][3] = {{1 / 3.0f, 1 / 3.0f, 1 / 3.0f}, {0.6f, 0.2f, 0.2f}, {0.2f, 0.6f, 0.2f}, {0.2f, 0.2f, 0.6f}};
      int painted = 0;
      for (const auto& s : kShares) {
        const size_t at = TexelAt(now, a.x * s[0] + b.x * s[1] + c.x * s[2], a.y * s[0] + b.y * s[1] + c.y * s[2]);
        painted += !std::equal(&now.rgba[at], &now.rgba[at] + 3, &then.rgba[at]);
      }
      if (painted >= 2) out.indices.insert(out.indices.end(), corner, corner + 3);
    }
    kept.indexCount = static_cast<u32>(out.indices.size()) - kept.firstIndex;
    if (kept.indexCount > 0) out.parts.push_back(kept);
  }
  return out;
}

Image DrawBoardIcon(online::Figure board, u8 white) {
  if (board.indices.empty()) return {};
  const size_t indices = board.indices.size(), parts = board.parts.size();
  const auto standing = online::StandBoard(board, white);
  // It is there twice now, first with its base to the camera.
  board.indices.erase(board.indices.begin(), board.indices.begin() + static_cast<std::ptrdiff_t>(indices));
  board.parts.erase(board.parts.begin(), board.parts.begin() + static_cast<std::ptrdiff_t>(parts));
  for (online::FigurePart& part : board.parts) part.firstIndex -= static_cast<u32>(indices);
  online::Standing::State state = standing->Now();
  state.camera.roll += 0.5f;
  return DrawIcon(board, state);
}

Image DrawIcon(const online::Figure& figure, const online::Standing::State& state) {
  if (figure.indices.empty() || state.bones.empty()) return {};
  constexpr u32 kFiner = 4, kSize = kIconSize * kFiner;
  constexpr float kFilled = 0.94f;  // of the square
  std::vector<online::CourseVertex> posed(figure.vertices.size());
  online::PoseFigure(figure, state.bones, state.shapes, state.light, state.rim, state.camera.position, posed.data());

  // As it is seen from far away: across, down and away from the camera.
  const online::Vec3 forward = state.camera.Forward(), right = state.camera.Right(), down = online::Cross(forward, right);
  std::vector<std::array<float, 3>> seen(posed.size());
  for (size_t i = 0; i < posed.size(); ++i) seen[i] = {online::Dot(posed[i].position, right), online::Dot(posed[i].position, down), online::Dot(posed[i].position, forward)};
  float low[2] = {std::numeric_limits<float>::max(), std::numeric_limits<float>::max()}, high[2] = {std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest()};
  for (const u32 i : figure.indices) {
    for (size_t a = 0; a < 2; ++a) low[a] = std::min(low[a], seen[i][a]), high[a] = std::max(high[a], seen[i][a]);
  }
  const float extent = std::max(high[0] - low[0], high[1] - low[1]);
  if (!std::isfinite(extent) || extent < 1e-4f) return {};
  const float scale = kSize * kFilled / extent;
  for (auto& p : seen) {
    for (size_t a = 0; a < 2; ++a) p[a] = (p[a] - (low[a] + high[a]) * 0.5f) * scale + kSize * 0.5f;
  }

  Image out{kSize, kSize, std::vector<u8>(size_t{kSize} * kSize * 4)};
  std::vector<float> nearest(size_t{kSize} * kSize, std::numeric_limits<float>::max());
  bool any = false;
  for (const online::FigurePart& part : figure.parts) {
    if (part.texture < 0) continue;
    const Image& texture = figure.textures[static_cast<size_t>(part.texture)];
    for (u32 i = 0; i + 2 < part.indexCount; i += 3) {
      const u32* corner = &figure.indices[part.firstIndex + i];
      const auto &a = seen[corner[0]], &b = seen[corner[1]], &c = seen[corner[2]];
      const float area = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
      if (!(std::abs(area) > 1e-6f)) continue;
      const auto from = [](float v) { return static_cast<u32>(std::clamp(std::floor(v), 0.0f, static_cast<float>(kSize))); };
      const u32 left = from(std::min({a[0], b[0], c[0]})), rightmost = from(std::max({a[0], b[0], c[0]}) + 1.0f);
      const u32 top = from(std::min({a[1], b[1], c[1]})), bottom = from(std::max({a[1], b[1], c[1]}) + 1.0f);
      for (u32 y = top; y < bottom; ++y) {
        for (u32 x = left; x < rightmost; ++x) {
          const float px = static_cast<float>(x) + 0.5f, py = static_cast<float>(y) + 0.5f;
          const float ofB = ((px - a[0]) * (c[1] - a[1]) - (py - a[1]) * (c[0] - a[0])) / area;
          const float ofC = ((b[0] - a[0]) * (py - a[1]) - (b[1] - a[1]) * (px - a[0])) / area;
          const float ofA = 1.0f - ofB - ofC;
          if (ofA < 0.0f || ofB < 0.0f || ofC < 0.0f) continue;
          const float away = a[2] * ofA + b[2] * ofB + c[2] * ofC;
          float& before = nearest[size_t{y} * kSize + x];
          if (away >= before) continue;
          const auto mixed = [&](auto what) { return what(posed[corner[0]]) * ofA + what(posed[corner[1]]) * ofB + what(posed[corner[2]]) * ofC; };
          const size_t at = TexelAt(texture, mixed([](const online::CourseVertex& v) { return v.uv.x; }), mixed([](const online::CourseVertex& v) { return v.uv.y; }));
          if (part.seeThrough && texture.rgba[at + 3] < 128) continue;
          before = away, any = true;
          // As online/shaders/course.hlsl does it, but for what it mirrors.
          const float edge = mixed([](const online::CourseVertex& v) { return static_cast<float>(v.normal[3]); });
          u8* to = &out.rgba[(size_t{y} * kSize + x) * 4];
          for (size_t k = 0; k < 3; ++k) {
            const float light = mixed([k](const online::CourseVertex& v) { return static_cast<float>(v.colour[k]); }) / online::kLightOne;
            to[k] = static_cast<u8>(std::clamp(std::min(static_cast<float>(texture.rgba[at + k]) * light, 255.0f) + edge, 0.0f, 255.0f));
          }
          to[3] = 255;
        }
      }
    }
  }
  return any ? Smaller(out, kFiner) : Image{};
}

online::CameraView Framed(const online::Figure& figure, const online::Standing::State& state, const Framing& by) {
  online::CameraView camera = state.camera;
  camera.roll += by.roll;
  if (figure.parts.empty() || figure.indices.empty() || state.bones.empty()) return camera;
  std::vector<online::CourseVertex> posed(figure.vertices.size());
  online::PoseFigure(figure, state.bones, state.shapes, state.light, 0.0f, camera.position, posed.data());
  const online::Vec3 axes[3] = {camera.Right(), online::Cross(camera.Forward(), camera.Right()), camera.Forward()};
  constexpr float kFar = std::numeric_limits<float>::max();
  // A game may keep what isn't worn just now, such as goggles, somewhere far under them.
  constexpr float kWithin = 2.0f;  // m from the middle of the largest part
  const auto middle = [&](const online::FigurePart& part) {
    online::Vec3 sum;
    for (u32 i = part.firstIndex; i < part.firstIndex + part.indexCount; ++i) sum = sum + posed[figure.indices[i]].position;
    return sum * (1.0f / static_cast<float>(std::max(part.indexCount, 1u)));
  };
  const online::Vec3 body = middle(*std::max_element(figure.parts.begin(), figure.parts.end(), [](const auto& a, const auto& b) { return a.indexCount < b.indexCount; }));
  float low[3], high[3], end = kFar;
  // Up and down first, for what of the rest is in the picture.
  for (int pass = 0; pass < 2; ++pass) {
    std::fill(low, low + 3, kFar), std::fill(high, high + 3, -kFar);
    for (const online::FigurePart& part : figure.parts) {
      if (part.indexCount == 0 || online::Length(middle(part) - body) > kWithin) continue;
      for (u32 i = part.firstIndex; i < part.firstIndex + part.indexCount; ++i) {
        const online::Vec3 at = posed[figure.indices[i]].position;
        if (online::Dot(at, axes[1]) > end) continue;
        for (size_t a = 0; a < 3; ++a) low[a] = std::min(low[a], online::Dot(at, axes[a])), high[a] = std::max(high[a], online::Dot(at, axes[a]));
      }
    }
    end = low[1] + (high[1] - low[1]) * by.top;
  }
  const float half = std::max({(high[1] - low[1]) * 0.5f, (high[0] - low[0]) * 0.5f / by.ratio, by.least * 0.5f}) / by.fills;
  if (!std::isfinite(half) || half <= 0.0f || half > 100.0f) return camera;
  camera.fieldOfView = 0.45f;  // from some way off, so that what is near isn't larger than it should be
  camera.position = {};
  for (size_t a = 0; a < 3; ++a) camera.position = camera.position + axes[a] * (a == 2 ? low[a] : (low[a] + high[a]) * 0.5f);  // what is nearest looks largest
  camera.position = camera.position - camera.Forward() * (half / std::tan(camera.fieldOfView * 0.5f));
  return camera;
}

float TurnToFace(online::Standing& standing, const online::Character& who) {
  constexpr float kStep = 0.1f;
  constexpr int kSteps = 80, kFirst = 40;
  online::Vec3 facing;
  for (int i = 0; i < kSteps; ++i) {
    standing.Step({}, kStep);
    if (i < kFirst) continue;
    const online::Standing::State& now = standing.Now();
    for (size_t b = 0; b < who.anatomy.bones.size() && b < now.bones.size() && b < who.figure.intoBones.size(); ++b) {
      if (who.anatomy.bones[b].part != online::BodyPart::Head) continue;
      facing = facing + now.bones[b].Direction(who.figure.intoBones[b].Direction({0.0f, -1.0f, 0.0f}));  // online::BodyPart says which way they are modelled
    }
  }
  const online::Vec3 camera = standing.Now().camera.position;
  if (facing.x * facing.x + facing.y * facing.y < 1e-6f) return 0.0f;
  return std::remainder(std::atan2(camera.y, camera.x) - std::atan2(facing.y, facing.x), 6.2831853f);
}

online::Standing::State SeenAhead(online::Standing::State state) {
  const online::Vec3 to = state.head - state.camera.position;
  if (to.x * to.x + to.y * to.y > 1e-6f) state.camera.yaw = std::atan2(to.y, to.x);
  return state;
}

Image AsIcon(Image picture) {
  if (picture.Empty()) return picture;
  while (std::max(picture.width, picture.height) >= kIconSize * 2 && std::min(picture.width, picture.height) > 1) HalveImage(picture);
  if (const u32 longer = std::max(picture.width, picture.height); longer > kIconSize) {
    picture = Scaled(picture, std::max(picture.width * kIconSize / longer, 1u), std::max(picture.height * kIconSize / longer, 1u));
  }
  const u32 side = std::max(picture.width, picture.height);
  if (picture.width == picture.height) return picture;
  Image out{side, side, std::vector<u8>(size_t{side} * side * 4)};
  const u32 left = (side - picture.width) / 2, top = (side - picture.height) / 2;
  for (u32 y = 0; y < picture.height; ++y) {
    std::copy_n(picture.rgba.begin() + static_cast<std::ptrdiff_t>(size_t{y} * picture.width * 4), size_t{picture.width} * 4, out.rgba.begin() + static_cast<std::ptrdiff_t>((size_t{top + y} * side + left) * 4));
  }
  return out;
}

}  // namespace ssx::app
