#include "ssx/online/board.h"

#include "ssx/online/course.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <utility>

namespace ssx::online {
namespace {

constexpr float kHalfTurn = 3.1415927f;

class BoardShown final : public Standing {
public:
  BoardShown(float length, float width, u8 white) : length_(length), apart_(width * 0.5f + length * 0.06f) {
    // As bright as the picture is, with a little of the light from the front, so that its shape can be seen as it turns.
    const float full = static_cast<float>(kLightOne) / static_cast<float>(std::max<u8>(white, 1));
    state_.light.terms.fill({});
    state_.light.terms[0] = Vec3{1, 1, 1} * (full * 0.72f);
    state_.light.beams[0] = {Normalised(Vec3{-0.35f, -1.0f, 0.45f}), Vec3{1, 1, 1} * (full * 0.36f)};
    state_.bones.resize(2);
    Step({}, 0.0f);
  }
  void Follow(const Standing&) override {}
  void Step(const Look& look, float) override {
    for (size_t side = 0; side < 2; ++side) {
      const float turn = look.turn + (side == 0 ? 0.0f : kHalfTurn), c = std::cos(turn), s = std::sin(turn);
      state_.bones[side] = {{0, 0, 1}, {c, s, 0}, {-s, c, 0}, {side == 0 ? -apart_ : apart_, 0, 0}};
    }
    // To the right of a menu, as games' riders stand there (their Standing).
    constexpr float kHalfView = 0.25f;  // of the picture's height, as an angle's tangent
    const float away = std::lerp(length_ * 0.6f, length_ * 0.24f, look.closer) / kHalfView;
    state_.camera = {.position = {-away * kHalfView * 0.62f, -away, look.up * length_ * 0.36f * look.closer}, .yaw = kHalfTurn * 0.5f, .pitch = 0.0f, .fieldOfView = 2.0f * std::atan(kHalfView)};
  }
  const State& Now() const override { return state_; }
  const std::vector<Image>& Pictures() const override { return none_; }

private:
  float length_, apart_;
  State state_;
  std::vector<Image> none_;
};

}  // namespace

Figure BoardOf(const Figure& rider) {
  Figure board;
  board.intoBones.resize(1);
  std::map<u32, u32> vertices;
  std::map<i32, i32> textures;
  const auto texture = [&](i32 of) {
    if (of < 0 || static_cast<size_t>(of) >= rider.textures.size()) return -1;
    const auto [found, added] = textures.try_emplace(of, static_cast<i32>(board.textures.size()));
    if (added) board.textures.push_back(rider.textures[static_cast<size_t>(of)]);
    return found->second;
  };
  Vec3 low, high;
  for (const FigurePart& from : rider.parts) {
    if (!from.underfoot) continue;
    FigurePart part = from;
    part.texture = texture(from.texture), part.shine = texture(from.shine);
    part.firstIndex = static_cast<u32>(board.indices.size());
    for (u32 i = 0; i < from.indexCount; ++i) {
      const u32 index = rider.indices[from.firstIndex + i];
      const auto [found, added] = vertices.try_emplace(index, static_cast<u32>(board.vertices.size()));
      if (added) {
        FigureVertex v = rider.vertices[index];
        v.bones = {}, v.shares = {1.0f, 0.0f, 0.0f};
        if (board.vertices.empty()) low = high = v.position;
        low = {std::min(low.x, v.position.x), std::min(low.y, v.position.y), std::min(low.z, v.position.z)};
        high = {std::max(high.x, v.position.x), std::max(high.y, v.position.y), std::max(high.z, v.position.z)};
        board.vertices.push_back(v);
      }
      board.indices.push_back(found->second);
    }
    board.parts.push_back(part);
  }
  for (FigureVertex& v : board.vertices) v.position = v.position - (low + high) * 0.5f;
  return board;
}

std::unique_ptr<Standing> StandBoard(Figure& board, u8 white) {
  float length = 0.0f, width = 0.0f;
  for (const FigureVertex& v : board.vertices) length = std::max(length, std::abs(v.position.x) * 2.0f), width = std::max(width, std::abs(v.position.y) * 2.0f);
  const u32 vertices = static_cast<u32>(board.vertices.size()), indices = static_cast<u32>(board.indices.size());
  const size_t parts = board.parts.size();
  board.intoBones.assign(2, {});
  board.shapes.clear();
  for (u32 i = 0; i < vertices; ++i) {
    FigureVertex v = board.vertices[i];
    v.bones = {1, 1, 1};
    board.vertices.push_back(v);
  }
  for (u32 i = 0; i < indices; ++i) board.indices.push_back(board.indices[i] + vertices);
  for (size_t i = 0; i < parts; ++i) {
    FigurePart part = board.parts[i];
    part.firstIndex += indices;
    board.parts.push_back(part);
  }
  return std::make_unique<BoardShown>(std::max(length, 0.5f), width, white);
}

}  // namespace ssx::online
