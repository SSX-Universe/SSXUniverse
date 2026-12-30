// Characters that players make from pieces of the games' own.
#include "ssx/online/made_character.h"
#include "test_framework.h"

#include <algorithm>
#include <cmath>

using namespace ssx;
using namespace ssx::online;

namespace {

// Somebody with a small triangle around each joint, whose u says whose it is.
Character Somebody(float u) {
  constexpr struct { BodyPart part, on; Vec3 at; } kBones[] = {
      {BodyPart::Hips, BodyPart::Other, {0, 0, 1.0f}}, {BodyPart::LowerBack, BodyPart::Hips, {0, 0, 1.1f}}, {BodyPart::Chest, BodyPart::LowerBack, {0, 0, 1.3f}},
      {BodyPart::Neck, BodyPart::Chest, {0, 0, 1.5f}}, {BodyPart::Head, BodyPart::Neck, {0, 0, 1.6f}},
      {BodyPart::LeftCollar, BodyPart::Chest, {0.05f, 0, 1.45f}}, {BodyPart::LeftUpperArm, BodyPart::LeftCollar, {0.2f, 0, 1.45f}}, {BodyPart::LeftForearm, BodyPart::LeftUpperArm, {0.5f, 0, 1.45f}}, {BodyPart::LeftHand, BodyPart::LeftForearm, {0.75f, 0, 1.45f}},
      {BodyPart::RightCollar, BodyPart::Chest, {-0.05f, 0, 1.45f}}, {BodyPart::RightUpperArm, BodyPart::RightCollar, {-0.2f, 0, 1.45f}}, {BodyPart::RightForearm, BodyPart::RightUpperArm, {-0.5f, 0, 1.45f}}, {BodyPart::RightHand, BodyPart::RightForearm, {-0.75f, 0, 1.45f}},
      {BodyPart::LeftThigh, BodyPart::Hips, {0.1f, 0, 0.95f}}, {BodyPart::LeftCalf, BodyPart::LeftThigh, {0.1f, 0, 0.55f}}, {BodyPart::LeftFoot, BodyPart::LeftCalf, {0.1f, 0, 0.1f}},
      {BodyPart::RightThigh, BodyPart::Hips, {-0.1f, 0, 0.95f}}, {BodyPart::RightCalf, BodyPart::RightThigh, {-0.1f, 0, 0.55f}}, {BodyPart::RightFoot, BodyPart::RightCalf, {-0.1f, 0, 0.1f}},
      {BodyPart::Board, BodyPart::Other, {}}};
  Character c;
  for (const auto& b : kBones) {
    const auto on = std::find_if(std::begin(kBones), std::end(kBones), [&](const auto& o) { return o.part == b.on; });
    const u8 bone = static_cast<u8>(c.anatomy.bones.size());
    c.anatomy.bones.push_back({b.part, on == std::end(kBones) ? -1 : static_cast<i32>(on - std::begin(kBones))});
    c.figure.intoBones.push_back({.offset = b.at * -1.0f});
    c.figure.parts.push_back({.underfoot = b.part == BodyPart::Board, .firstIndex = static_cast<u32>(c.figure.indices.size()), .indexCount = 3});
    for (const Vec3 by : {Vec3{0, 0, 0}, Vec3{0.02f, 0, 0}, Vec3{0, 0, 0.02f}}) {
      c.figure.indices.push_back(static_cast<u32>(c.figure.vertices.size()));
      c.figure.vertices.push_back({.position = b.at + by, .normal = {0, -1, 0}, .uv = {u, 0}, .bones = {bone, 0, 0}});
    }
  }
  return c;
}

// A game with one look for everybody.
struct OneLook final : Content {
  OneLook(const char* game, float u) : game(game), u(u) {}
  const char* GameId() const override { return game; }
  bool LoadCourse(std::string_view, Course&, std::string*) const override { return false; }
  bool LoadCharacter(std::string_view, std::string_view, Character& out, std::string*) const override { return out = Somebody(u), true; }
  std::unique_ptr<Wardrobe> OpenWardrobe(std::string_view, std::string_view, std::string*) const override { return nullptr; }
  std::unique_ptr<Standing> Stand(const Character&, std::string*) const override { return nullptr; }
  const char* game;
  float u;
};

}  // namespace

SSX_TEST(RecipesAreReadAsTheyWereWritten) {
  Recipe recipe{.base = {"ssx3/rider/mac", "+564-458"}, .regions = {}, .build = {.heft = 110, .head = 90}};
  recipe.regions[static_cast<size_t>(Region::Head)] = {"tricky/rider/eddie", "3-7@bx:a;b,c%d/x"};
  const std::string text = WriteRecipe(recipe);
  Recipe back;
  CHECK(ValidOutfit(text) && ReadRecipe(text, back) && back == recipe);
  CHECK(VoiceOf("made/rider/1", text) == "ssx3/rider/mac" && VoiceOf("made/rider/1", "x") == "made/rider/1" && VoiceOf("ssx3/rider/zoe", text) == "ssx3/rider/zoe");
  recipe.base.outfit.assign(kLongestOutfit, 'x');
  CHECK(WriteRecipe(recipe).empty());

  // They come from others as well.
  CHECK(ReadRecipe("base=a/rider/b;heft=9999;height=115", back) && back.build.heft == kBuildLimits[0].most);
  for (const char* bad : {"", ";", "base", "base=", "head=a/rider/b", "base=a/rider/b;heft=", "base=a/rider/b;heft=1x", "base=a/rider/%2", "base=a/rider/%20", "base=made/rider/1", "base=a/rider/b;head=made/rider/1"}) CHECK(!ReadRecipe(bad, back));
}

SSX_TEST(MadeCharactersArePutTogether) {
  const Character base = Somebody(0.25f);
  Character other = Somebody(0.75f), made;
  std::string error;
  // Whatever they wear, they ride as the base does: on the same skeleton, as large, and standing as high on the board.
  Character boots = other;
  for (FigureVertex& v : boots.figure.vertices) v.position.z -= boots.anatomy.bones[v.bones[0]].part == BodyPart::LeftFoot ? 0.05f : 0.0f;
  CHECK(StanceOf(boots).sole < StanceOf(base).sole - 0.04f);
  CHECK(MakeCharacter({.build = {.heft = 130, .head = 140}}, base, {nullptr, nullptr, nullptr, nullptr, &boots}, made, &error));
  CHECK(made.anatomy.size == base.anatomy.size && StanceOf(made).sole == StanceOf(base).sole && StanceOf(made).deck == StanceOf(base).deck);
  for (size_t i = 0; i < made.anatomy.bones.size(); ++i) {
    for (size_t b = 0; b < base.anatomy.bones.size(); ++b) CHECK(made.anatomy.bones[i].part != base.anatomy.bones[b].part || made.figure.intoBones[i].offset == base.figure.intoBones[b].offset);
  }
  CHECK(MakeCharacter({}, base, {&other, nullptr, nullptr, nullptr, nullptr}, made, &error));
  float lowest = 9.0f, highest = 0.0f;
  size_t heads = 0;
  for (const FigureVertex& v : made.figure.vertices) {
    const BodyPart part = made.anatomy.bones[v.bones[0]].part;
    const bool head = part == BodyPart::Head || part == BodyPart::Neck;
    CHECK((v.uv.x > 0.5f) == head);
    heads += head;
    if (part != BodyPart::Board) lowest = std::min(lowest, v.position.z);
    highest = std::max(highest, v.position.z);
  }
  CHECK(heads == 6 && made.figure.vertices.size() == base.figure.vertices.size());
  CHECK(std::abs(lowest - 0.1f) < 1e-3f && highest > 1.6f);

  // A glove goes whole to the hands, with its cuff on the forearm, and what hangs together with the sleeve stays on that.
  const auto withGlove = [](Character c, float u) {
    const u8 hand = 0, arm = 1;
    std::array<u8, 2> bones{};
    for (size_t i = 0; i < c.anatomy.bones.size(); ++i) {
      if (c.anatomy.bones[i].part == BodyPart::LeftHand) bones[hand] = static_cast<u8>(i);
      if (c.anatomy.bones[i].part == BodyPart::LeftForearm) bones[arm] = static_cast<u8>(i);
    }
    const Vec3 wrist = c.figure.intoBones[bones[hand]].offset * -1.0f;
    c.figure.parts.push_back({.firstIndex = static_cast<u32>(c.figure.indices.size()), .indexCount = 6});
    const u32 first = static_cast<u32>(c.figure.vertices.size());
    for (const u32 i : {0u, 1u, 2u, 2u, 1u, 3u}) c.figure.indices.push_back(first + i);
    for (const auto& [by, on] : {std::pair{Vec3{0, 0, -0.05f}, bones[hand]}, {Vec3{0.05f, 0, 0}, bones[hand]}, {Vec3{-0.05f, 0, 0}, bones[hand]}, {Vec3{0, 0, 0.05f}, bones[arm]}})
      c.figure.vertices.push_back({.position = wrist + by, .normal = {0, -1, 0}, .uv = {u, 0.5f}, .bones = {on, 0, 0}});
    return c;
  };
  CHECK(MakeCharacter({}, withGlove(base, 0.25f), {}, made, &error));
  const size_t whole = made.figure.vertices.size();
  const Character gloved = withGlove(other, 0.75f);
  CHECK(MakeCharacter({}, withGlove(base, 0.25f), {nullptr, nullptr, &gloved, nullptr, nullptr}, made, &error));
  CHECK_EQ(made.figure.vertices.size(), whole);
  for (const FigureVertex& v : made.figure.vertices) CHECK(v.uv.y < 0.25f || v.uv.x > 0.5f);

  Character broken = other;
  broken.figure.indices[0] = 5000;
  CHECK(!MakeCharacter({}, base, {&broken, nullptr, nullptr, nullptr, nullptr}, made, &error));
  broken = other, broken.anatomy.bones.clear();
  CHECK(!MakeCharacter({}, base, {&broken, nullptr, nullptr, nullptr, nullptr}, made, &error));
}

// A neck of five corners ends well over a collar of seven: what is sewn in between closes it all around.
SSX_TEST(PiecesAreSewnTogetherWhateverTheirCorners) {
  const auto withTube = [](Character c, BodyPart on, int corners, float wide, float from, float to) {
    const auto bone = static_cast<u8>(std::find_if(c.anatomy.bones.begin(), c.anatomy.bones.end(), [&](const auto& b) { return b.part == on; }) - c.anatomy.bones.begin());
    c.figure.parts.push_back({.firstIndex = static_cast<u32>(c.figure.indices.size()), .indexCount = static_cast<u32>(corners * 6)});
    const u32 first = static_cast<u32>(c.figure.vertices.size()), n = static_cast<u32>(corners);
    for (u32 i = 0; i < n; ++i) {
      const float turn = 6.2831853f * static_cast<float>(i) / static_cast<float>(n);
      const Vec3 off{std::cos(turn), std::sin(turn), 0};
      for (const float z : {from, to}) c.figure.vertices.push_back({.position = off * wide + Vec3{0, 0, z}, .normal = off, .uv = {0.5f, z}, .bones = {bone, 0, 0}});
      for (const u32 v : {i * 2, i * 2 + 1, (i + 1) % n * 2, (i + 1) % n * 2, i * 2 + 1, (i + 1) % n * 2 + 1}) c.figure.indices.push_back(first + v);
    }
    return c;
  };
  const Character collar = withTube(Somebody(0.25f), BodyPart::Chest, 7, 0.1f, 1.35f, 1.45f), neck = withTube(Somebody(0.75f), BodyPart::Head, 5, 0.06f, 1.55f, 1.65f);
  Character made;
  std::string error;
  CHECK(MakeCharacter({}, collar, {&neck, nullptr, nullptr, nullptr, nullptr}, made, &error));
  Character bones = neck, open;  // nothing is sewn to somebody whose game says so
  bones.notes = {{.at = BodyPart::Neck, .sewn = false}};
  CHECK(MakeCharacter({}, collar, {&bones, nullptr, nullptr, nullptr, nullptr}, open, &error));
  CHECK(open.figure.indices.size() < made.figure.indices.size());
  const Figure& f = made.figure;
  for (const float z : {1.46f, 1.5f, 1.54f}) {
    for (int side = 0; side < 60; ++side) {
      const float turn = 6.2831853f * (static_cast<float>(side) + 0.37f) / 60.0f;
      const Vec3 at{0, 0, z}, way{std::cos(turn), std::sin(turn), 0};
      bool closed = false;
      for (size_t i = 0; i + 2 < f.indices.size() && !closed; i += 3) {
        const Vec3 a = f.vertices[f.indices[i]].position - at, b = f.vertices[f.indices[i + 1]].position - at, c = f.vertices[f.indices[i + 2]].position - at;
        const float p = Dot(way, Cross(a, b)), q = Dot(way, Cross(b, c)), r = Dot(way, Cross(c, a));
        const bool through = (p >= -1e-7f && q >= -1e-7f && r >= -1e-7f) || (p <= 1e-7f && q <= 1e-7f && r <= 1e-7f);
        closed = through && std::abs(p + q + r) > 1e-9f && Dot(a + b + c, way) > 0.0f;
      }
      CHECK(closed);
    }
  }
}

SSX_TEST(SomebodyIsSeenWhereAGameIsMissing) {
  const std::vector<BoardGame> here{{"B", std::make_shared<OneLook>("b", 0.75f)}};
  std::string error;
  for (const char* recipe : {"base=a/rider/x;top=b/rider/y", "base=a/rider/x;head=a/rider/z"}) {
    Recipe r;
    Character made;
    CHECK(ReadRecipe(recipe, r) && LoadMade(r, here, made, &error));
    CHECK(!made.figure.vertices.empty() && made.figure.vertices[0].uv.x == 0.75f);
    CHECK(made.id.empty() && made.Key() == "x");  // they ride like whom they were made of, whoever lends the body
  }
  Character none;
  CHECK(!LoadMade({.base = {"a/rider/x", {}}}, {}, none, &error));
}
