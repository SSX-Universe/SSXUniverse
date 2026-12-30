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
    if (!from.underfoot || from.binding) continue;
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

void TurnBoard(Figure& board) {
  for (FigureVertex& v : board.vertices) v.position = {-v.position.x, -v.position.y, v.position.z}, v.normal = {-v.normal.x, -v.normal.y, v.normal.z};
}

void StandOnBoard(Figure& rider, size_t bone, const Figure& board) {
  const auto isBoard = [](const FigurePart& p) { return p.underfoot && !p.binding; };
  const auto own = std::find_if(rider.parts.begin(), rider.parts.end(), isBoard);
  if (own == rider.parts.end() || board.vertices.empty() || bone >= rider.intoBones.size() || bone > 0xFF) return;
  // Its middle, and how low it is there: the ends are bent up, by more or less.
  struct Lies {
    Vec3 low, high;
    float base = 0.0f;
    Vec3 Middle() const { return {(low.x + high.x) * 0.5f, (low.y + high.y) * 0.5f, base}; }
  };
  const auto liesOf = [&](const Figure& of) {
    Lies l;
    std::vector<Vec3> at;
    for (const FigurePart& p : of.parts) {
      for (u32 i = 0; isBoard(p) && i < p.indexCount; ++i) at.push_back(of.vertices[of.indices[p.firstIndex + i]].position);
    }
    if (at.empty()) return l;
    l.low = l.high = at.front();
    for (const Vec3 v : at) {
      l.low = {std::min(l.low.x, v.x), std::min(l.low.y, v.y), std::min(l.low.z, v.z)};
      l.high = {std::max(l.high.x, v.x), std::max(l.high.y, v.y), std::max(l.high.z, v.z)};
    }
    l.base = l.high.z;
    for (const Vec3 v : at) {
      if (std::abs(v.x - (l.low.x + l.high.x) * 0.5f) < (l.high.x - l.low.x) * 0.3f) l.base = std::min(l.base, v.z);
    }
    if (l.base == l.high.z) l.base = l.low.z;
    return l;
  };
  const Vec3 by = liesOf(rider).Middle() - liesOf(board).Middle();
  // A game may have more than one bone for a board (SSX 3 tilts it under their feet with its second): theirs shows which it goes by.
  std::map<u8, size_t> pulls;
  for (const FigurePart& p : rider.parts) {
    for (u32 i = 0; isBoard(p) && i < p.indexCount; ++i) ++pulls[rider.vertices[rider.indices[p.firstIndex + i]].bones[0]];
  }
  const auto most = std::max_element(pulls.begin(), pulls.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
  if (most != pulls.end()) bone = most->first;

  const size_t where = static_cast<size_t>(std::count_if(rider.parts.begin(), own, [](const FigurePart& p) { return !p.underfoot; }));
  // Bindings are made for the board that is gone: another game's has its own painted on, or needs none.
  std::erase_if(rider.parts, [](const FigurePart& p) { return p.underfoot; });
  const u32 firstVertex = static_cast<u32>(rider.vertices.size()), firstIndex = static_cast<u32>(rider.indices.size());
  const i32 firstTexture = static_cast<i32>(rider.textures.size());
  for (FigureVertex v : board.vertices) {
    v.position = v.position + by;
    v.bones.fill(static_cast<u8>(bone)), v.shares = {1.0f, 0.0f, 0.0f};
    rider.vertices.push_back(v);
  }
  for (const u32 i : board.indices) rider.indices.push_back(firstVertex + i);
  rider.textures.insert(rider.textures.end(), board.textures.begin(), board.textures.end());
  std::vector<FigurePart> parts = board.parts;
  for (FigurePart& p : parts) {
    p.firstIndex += firstIndex;
    if (p.texture >= 0) p.texture += firstTexture;
    if (p.shine >= 0) p.shine += firstTexture;
  }
  rider.parts.insert(rider.parts.begin() + static_cast<std::ptrdiff_t>(where), parts.begin(), parts.end());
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
  constexpr float kNarrow = 0.38f;  // of its length: a wider one, such as a coffin, is looked at from farther away, for both sides to be seen
  return std::make_unique<BoardShown>(std::max({length, width / kNarrow, 0.5f}), width, white);
}

}  // namespace ssx::online
