#include "ssx/online/made_character.h"

#include "ssx/online/content_id.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <map>
#include <optional>
#include <utility>

namespace ssx::online {
namespace {

constexpr size_t kParts = static_cast<size_t>(BodyPart::Count);
constexpr size_t At(BodyPart part) { return static_cast<size_t>(part); }

// The body as every made character has it: each part, what it hangs on, and where the skin on it goes. Parents come first.
struct Joint {
  BodyPart part, parent;
  std::optional<Region> region;  // none for the board, which is the base's
  BodyPart next = BodyPart::Other;  // what comes after it along the body
  bool limb = false;                // turned the way it goes, where the trunk stays upright
};
constexpr Joint kJoints[] = {
    {BodyPart::Hips, BodyPart::Other, Region::Legs, BodyPart::LowerBack},
    {BodyPart::LowerBack, BodyPart::Hips, Region::Top, BodyPart::Chest},
    {BodyPart::Chest, BodyPart::LowerBack, Region::Top, BodyPart::Neck},
    {BodyPart::Neck, BodyPart::Chest, Region::Head, BodyPart::Head},
    {BodyPart::Head, BodyPart::Neck, Region::Head},
    {BodyPart::LeftCollar, BodyPart::Chest, Region::Top, BodyPart::LeftUpperArm, true},
    {BodyPart::LeftUpperArm, BodyPart::LeftCollar, Region::Top, BodyPart::LeftForearm, true},
    {BodyPart::LeftForearm, BodyPart::LeftUpperArm, Region::Top, BodyPart::LeftHand, true},
    {BodyPart::LeftHand, BodyPart::LeftForearm, Region::Hands},
    {BodyPart::RightCollar, BodyPart::Chest, Region::Top, BodyPart::RightUpperArm, true},
    {BodyPart::RightUpperArm, BodyPart::RightCollar, Region::Top, BodyPart::RightForearm, true},
    {BodyPart::RightForearm, BodyPart::RightUpperArm, Region::Top, BodyPart::RightHand, true},
    {BodyPart::RightHand, BodyPart::RightForearm, Region::Hands},
    {BodyPart::LeftThigh, BodyPart::Hips, Region::Legs, BodyPart::LeftCalf, true},
    {BodyPart::LeftCalf, BodyPart::LeftThigh, Region::Legs, BodyPart::LeftFoot, true},
    {BodyPart::LeftFoot, BodyPart::LeftCalf, Region::Feet},
    {BodyPart::RightThigh, BodyPart::Hips, Region::Legs, BodyPart::RightCalf, true},
    {BodyPart::RightCalf, BodyPart::RightThigh, Region::Legs, BodyPart::RightFoot, true},
    {BodyPart::RightFoot, BodyPart::RightCalf, Region::Feet},
    {BodyPart::Board, BodyPart::Other, {}},
};
static_assert(std::size(kJoints) == kParts - 1);

using Places = std::array<Placement, kParts>;

Placement Inverse(const Placement& p) {
  Placement out{{p.x.x, p.y.x, p.z.x}, {p.x.y, p.y.y, p.z.y}, {p.x.z, p.y.z, p.z.z}, {}};
  out.offset = out.Direction(p.offset) * -1.0f;
  return out;
}

Places PlacesOf(const Character& c) {
  Places out;
  for (size_t i = 0; i < c.anatomy.bones.size(); ++i) out[At(c.anatomy.bones[i].part)] = Inverse(c.figure.intoBones[i]);
  return out;
}

Vec3 Unit(Vec3 v) {
  const float length = Length(v);
  return length > 1e-6f ? v * (1.0f / length) : Vec3{};
}

// Turns the short way from one direction to another, both of unit length.
struct Swing {
  Vec3 axis;
  float cosine = 1.0f;
  Swing() = default;
  Swing(Vec3 from, Vec3 to) : axis(Cross(from, to)), cosine(Dot(from, to)) {
    if (cosine < -0.99f || Length(from) < 0.5f || Length(to) < 0.5f) axis = {}, cosine = 1.0f;
  }
  Vec3 operator()(Vec3 v) const { return v * cosine + Cross(axis, v) + axis * (Dot(axis, v) / (1.0f + cosine)); }
};

// How what is around one joint of somebody goes to the same joint of the one who is made.
struct Fit {
  Vec3 from, to;            // where the joint was, and where it is
  Vec3 along;               // the way it goes on from there, or 0 for a part that ends
  float longer = 1.0f;      // that way
  Vec3 wider{1, 1, 1};      // and across it
  Swing swing;
  Vec3 Point(Vec3 p, float in = 1.0f) const {  // `in`: that much closer to the bone
    const Vec3 r = p - from, on = along * Dot(r, along), off = (r - on) * in;
    return to + swing(on * longer + Vec3{off.x * wider.x, off.y * wider.y, off.z * wider.z});
  }
};
using Fits = std::array<Fit, kParts>;

float Ratio(float wanted, float has) { return has > 0.01f && wanted > 0.01f ? std::clamp(wanted / has, 0.5f, 2.0f) : 1.0f; }

// Riders are modelled on much the same skeleton, in all games, and only made larger or smaller as a whole when they ride
// (Anatomy::size). So a piece fits anybody as it is, and gets the size of whoever is made.
Fits FitTo(const Places& theirs, const Places& made, const Recipe::Build& build) {
  Fits out;
  const float heft = static_cast<float>(build.heft) / 100.0f;
  const auto apart = [](const Places& p, BodyPart left, BodyPart right) { return std::abs(p[At(left)].offset.x - p[At(right)].offset.x); };
  const float shoulders = Ratio(apart(made, BodyPart::LeftUpperArm, BodyPart::RightUpperArm), apart(theirs, BodyPart::LeftUpperArm, BodyPart::RightUpperArm));
  const float hips = Ratio(apart(made, BodyPart::LeftThigh, BodyPart::RightThigh), apart(theirs, BodyPart::LeftThigh, BodyPart::RightThigh));
  for (const Joint& j : kJoints) {
    Fit& fit = out[At(j.part)];
    fit.from = theirs[At(j.part)].offset, fit.to = made[At(j.part)].offset;
    if (j.next != BodyPart::Other) {
      const Vec3 had = theirs[At(j.next)].offset - fit.from, has = made[At(j.next)].offset - fit.to;
      fit.longer = Ratio(Length(has), Length(had));
      fit.along = j.limb ? Unit(had) : Vec3{0, 0, 1};
      if (j.limb) fit.swing = Swing(Unit(had), Unit(has));
      else fit.longer = Ratio(std::abs(has.z), std::abs(had.z));
    }
    float across = heft;
    switch (j.part) {
      case BodyPart::Head: across = static_cast<float>(build.head) / 100.0f; break;
      case BodyPart::Neck: across = std::sqrt(heft); break;
      case BodyPart::LeftHand: case BodyPart::RightHand: case BodyPart::LeftFoot: case BodyPart::RightFoot: across = std::sqrt(heft); break;
      default: break;
    }
    fit.wider = {across, across, across};
    if (j.part == BodyPart::Chest) fit.wider.x = shoulders * std::sqrt(heft);
    if (j.part == BodyPart::Hips) fit.wider.x = hips * heft;
  }
  // Hands go on as the arm goes.
  out[At(BodyPart::LeftHand)].swing = out[At(BodyPart::LeftForearm)].swing;
  out[At(BodyPart::RightHand)].swing = out[At(BodyPart::RightForearm)].swing;
  return out;
}

// The base's skeleton, built as asked, with its feet where they were.
Places BuildUp(const Places& base, const Recipe::Build& build) {
  Places out = base;
  const auto part = [](int percent) { return static_cast<float>(percent) / 100.0f; };
  for (const Joint& j : kJoints) {
    if (j.parent == BodyPart::Other) continue;
    Vec3 way = base[At(j.part)].offset - base[At(j.parent)].offset;
    switch (j.part) {
      case BodyPart::LeftForearm: case BodyPart::RightForearm: case BodyPart::LeftHand: case BodyPart::RightHand: way = way * part(build.arms); break;
      case BodyPart::LeftCalf: case BodyPart::RightCalf: case BodyPart::LeftFoot: case BodyPart::RightFoot: way = way * part(build.legs); break;
      case BodyPart::LeftCollar: case BodyPart::RightCollar: case BodyPart::LeftUpperArm: case BodyPart::RightUpperArm: way.x *= part(build.shoulders); break;
      default: break;
    }
    out[At(j.part)].offset = out[At(j.parent)].offset + way;
  }
  const float up = (base[At(BodyPart::LeftFoot)].offset.z + base[At(BodyPart::RightFoot)].offset.z - out[At(BodyPart::LeftFoot)].offset.z - out[At(BodyPart::RightFoot)].offset.z) * 0.5f;
  for (const Joint& j : kJoints) {
    if (j.part != BodyPart::Board) out[At(j.part)].offset.z += up;
  }
  return out;
}

// Which part each bone goes along with: what hangs on somebody goes with what it hangs on.
std::vector<BodyPart> PartsOf(const Anatomy& anatomy) {
  std::vector<BodyPart> out;
  for (size_t i = 0; i < anatomy.bones.size(); ++i) {
    size_t at = i;
    while (anatomy.bones[at].part == BodyPart::Other && anatomy.bones[at].parent >= 0) at = static_cast<size_t>(anatomy.bones[at].parent);
    out.push_back(anatomy.bones[at].part == BodyPart::Other ? BodyPart::Hips : anatomy.bones[at].part);
  }
  return out;
}

// How far two regions are from each other along the body.
int StepsBetween(Region a, Region b) {
  constexpr int kDown[kRegions] = {0, 1, 0, 2, 3};
  const auto down = [&](Region r) { return kDown[static_cast<size_t>(r)]; };
  if (a == b) return 0;
  if (a == Region::Hands) return StepsBetween(Region::Top, b) + 1;
  if (b == Region::Hands) return StepsBetween(a, Region::Top) + 1;
  return std::abs(down(a) - down(b));
}

// What hangs together.
class Pieces {
public:
  explicit Pieces(size_t count) : with_(count) {
    for (u32 i = 0; i < with_.size(); ++i) with_[i] = i;
  }
  u32 Of(u32 i) {
    while (with_[i] != i) i = with_[i] = with_[with_[i]];
    return i;
  }
  void Join(u32 a, u32 b) { with_[Of(a)] = Of(b); }

private:
  std::vector<u32> with_;
};

using Shares = std::array<float, kRegions>;

// Which region each vertex is of, by how much its joints are. What hangs together with one picture on it and is only about one
// region is all of that one, so that a jacket keeps its collar and its hem, which go along with the neck and the hips, and trousers
// their waist. Where one piece covers several regions it is cut between them.
std::vector<Shares> RegionsOf(const Figure& figure, const std::vector<BodyPart>& parts) {
  using Covered = std::array<bool, kRegions>;
  const size_t count = figure.vertices.size();
  Pieces cloth(count), all(count);  // of one picture, and of any
  // The same place can be there more than once.
  constexpr float kSame = 2000.0f;  // half a millimetre
  std::map<std::array<i64, 3>, u32> places;
  std::map<std::array<i64, 4>, u32> placesOfPicture;
  for (const FigurePart& part : figure.parts) {
    for (u32 i = 0; i + 2 < part.indexCount && !part.underfoot; i += 3) {
      const u32* corner = &figure.indices[part.firstIndex + i];
      for (size_t c = 0; c < 3; ++c) {
        const Vec3 p = figure.vertices[corner[c]].position * kSame;
        const std::array<i64, 3> at{std::llround(p.x), std::llround(p.y), std::llround(p.z)};
        all.Join(corner[c], corner[0]), all.Join(corner[c], places.try_emplace(at, corner[c]).first->second);
        cloth.Join(corner[c], corner[0]), cloth.Join(corner[c], placesOfPicture.try_emplace({at[0], at[1], at[2], part.texture}, corner[c]).first->second);
      }
    }
  }
  std::array<std::optional<Region>, kParts> own;
  for (const Joint& j : kJoints) own[At(j.part)] = j.region;
  // A region is covered by what goes along with nothing but a joint that is its own.
  const auto covers = [](BodyPart part) -> std::optional<Region> {
    switch (part) {
      case BodyPart::Head: return Region::Head;
      case BodyPart::Chest: case BodyPart::LeftUpperArm: case BodyPart::RightUpperArm: return Region::Top;
      case BodyPart::LeftHand: case BodyPart::RightHand: return Region::Hands;
      case BodyPart::LeftCalf: case BodyPart::RightCalf: return Region::Legs;
      case BodyPart::LeftFoot: case BodyPart::RightFoot: return Region::Feet;
      default: return std::nullopt;
    }
  };
  std::map<u32, Covered> byCloth, byAll;
  for (u32 i = 0; i < count; ++i) {
    std::array<float, kParts> share{};
    for (size_t b = 0; b < 3; ++b) share[At(parts[figure.vertices[i].bones[b]])] += figure.vertices[i].shares[b];
    for (size_t p = 0; p < kParts; ++p) {
      if (const std::optional<Region> r = covers(static_cast<BodyPart>(p)); r && share[p] > 0.9f) byCloth[cloth.Of(i)][static_cast<size_t>(*r)] = byAll[all.Of(i)][static_cast<size_t>(*r)] = true;
    }
  }
  std::vector<Shares> out(count);
  for (u32 i = 0; i < count; ++i) {
    const Covered* covered = nullptr;
    if (const auto piece = byCloth.find(cloth.Of(i)); piece != byCloth.end()) covered = &piece->second;
    else if (const auto whole = byAll.find(all.Of(i)); whole != byAll.end()) covered = &whole->second;
    for (size_t b = 0; b < 3; ++b) {
      std::optional<Region> region = own[At(parts[figure.vertices[i].bones[b]])];
      if (!region) continue;
      if (covered && !(*covered)[static_cast<size_t>(*region)]) {
        Region nearest = *region;
        int steps = 100;
        for (size_t r = 0; r < kRegions; ++r) {
          if (const int far = StepsBetween(*region, static_cast<Region>(r)); (*covered)[r] && far < steps) steps = far, nearest = static_cast<Region>(r);
        }
        region = nearest;
      }
      out[i][static_cast<size_t>(*region)] += figure.vertices[i].shares[b];
    }
  }
  return out;
}

// A piece is cut where another's begins. What is around the cut stays on both, so that there is no gap to look into.
constexpr float kStays = 0.2f;  // the least of a triangle that has to belong to a region

// How high somebody's trousers go, all around them: one game's are worn lower than another's top is long, and what is cut off there
// then has to reach further down.
class Waist {
public:
  explicit Waist(Vec3 middle) : middle_(middle) { high_.fill(-kFar); }
  void Add(Vec3 at) { high_[Side(at)] = std::max(high_[Side(at)], at.z); }
  // Whether it is still over them, or just inside.
  bool Over(Vec3 at, float inside) const {
    constexpr float kLowest = 0.2f;  // m under the hips
    // Where they have no corner at the very top it is as high as beside it.
    const size_t side = Side(at);
    const float high = std::max(high_[side], std::min(high_[(side + 1) % kSides], high_[(side + kSides - 1) % kSides]));
    return at.z > middle_.z - kLowest && high > -kFar && at.z > high - inside;
  }

private:
  static constexpr size_t kSides = 8;
  static constexpr float kFar = 1000.0f;
  size_t Side(Vec3 at) const {
    const float turn = std::atan2(at.y - middle_.y, at.x - middle_.x) / 6.2831853f + 0.5f;
    return std::min(static_cast<size_t>(std::max(turn, 0.0f) * static_cast<float>(kSides)), kSides - 1);
  }
  Vec3 middle_;
  std::array<float, kSides> high_{};
};

struct Giver {
  const Character* who = nullptr;
  std::array<bool, kRegions> gives{};
  bool board = false;
};

void AddPieces(const Giver& giver, const Figure& from, const Places& made, const Recipe::Build& build, Waist& waist, Figure& out) {
  const Fits fits = FitTo(PlacesOf(*giver.who), made, build);
  const std::vector<BodyPart> parts = PartsOf(giver.who->anatomy);
  const std::vector<std::array<float, kRegions>> regions = RegionsOf(from, parts);
  std::vector<float> share(from.vertices.size());
  for (size_t i = 0; i < share.size(); ++i) {
    for (size_t r = 0; r < kRegions; ++r) share[i] += giver.gives[r] ? regions[i][r] : 0.0f;
  }
  const auto fitted = [&](const FigureVertex& v, float in = 1.0f) {
    Vec3 at;
    for (size_t b = 0; b < 3; ++b) {
      if (!(v.shares[b] > 0.0f)) continue;
      const Fit& fit = fits[At(parts[v.bones[b]])];
      at = at + (parts[v.bones[b]] == BodyPart::Board ? v.position - fit.from + fit.to : fit.Point(v.position, in)) * v.shares[b];
    }
    return at;
  };
  const bool givesTop = giver.gives[static_cast<size_t>(Region::Top)], givesLegs = giver.gives[static_cast<size_t>(Region::Legs)];
  std::vector<i64> moved(from.vertices.size(), -1);
  std::map<i32, i32> textures;
  const auto texture = [&](i32 t) {
    if (t < 0) return -1;
    const auto [found, added] = textures.try_emplace(t, static_cast<i32>(out.textures.size()));
    if (added) out.textures.push_back(from.textures[static_cast<size_t>(t)]);
    return found->second;
  };
  for (const FigurePart& part : from.parts) {
    if (part.underfoot && !giver.board) continue;
    FigurePart to = part;
    to.firstIndex = static_cast<u32>(out.indices.size());
    for (u32 i = 0; i + 2 < part.indexCount; i += 3) {
      const u32* corner = &from.indices[part.firstIndex + i];
      const bool reaches = givesTop && !givesLegs && std::any_of(corner, corner + 3, [&](u32 c) { return share[c] + regions[c][static_cast<size_t>(Region::Legs)] > 0.9f && waist.Over(fitted(from.vertices[c]), 0.03f); });
      if (!part.underfoot && share[corner[0]] + share[corner[1]] + share[corner[2]] < kStays * 3.0f && !reaches) continue;
      for (size_t c = 0; c < 3; ++c) {
        i64& at = moved[corner[c]];
        if (at < 0) {
          at = static_cast<i64>(out.vertices.size());
          const FigureVertex& v = from.vertices[corner[c]];
          FigureVertex skin{.uv = v.uv, .shares = v.shares};
          for (size_t b = 0; b < 3; ++b) {
            const BodyPart on = parts[v.bones[b]];
            // Bones are in the order of kJoints.
            skin.bones[b] = static_cast<u8>(std::find_if(std::begin(kJoints), std::end(kJoints), [&](const Joint& j) { return j.part == on; }) - std::begin(kJoints));
            if (v.shares[b] > 0.0f) skin.normal = skin.normal + (on == BodyPart::Board ? v.normal : fits[At(on)].swing(v.normal)) * v.shares[b];
          }
          skin.position = fitted(v);
          // What is past the cut goes under the other piece, unless that one doesn't come up to there.
          constexpr float kUnder = 0.35f;
          if (const float past = 1.0f - share[corner[c]]; !part.underfoot && past > 0.01f && !(givesTop && !givesLegs && waist.Over(skin.position, 0.0f))) skin.position = fitted(v, 1.0f - kUnder * past);
          if (givesLegs && !part.underfoot && regions[corner[c]][static_cast<size_t>(Region::Legs)] > 0.5f) waist.Add(skin.position);
          skin.normal = Unit(skin.normal);
          out.vertices.push_back(skin);
        }
        out.indices.push_back(static_cast<u32>(at));
      }
    }
    to.indexCount = static_cast<u32>(out.indices.size()) - to.firstIndex;
    if (to.indexCount == 0) continue;
    to.texture = texture(part.texture), to.shine = texture(part.shine);
    out.parts.push_back(to);
  }
}

constexpr char kBetween = ';', kIs = '=', kWears = ',', kEscape = '%';

std::string Escaped(std::string_view text) {
  std::string out;
  for (const char c : text) {
    if (c == kBetween || c == kWears || c == kEscape) out += std::format("{}{:02x}", kEscape, static_cast<unsigned>(c));
    else out += c;
  }
  return out;
}

std::optional<std::string> Unescaped(std::string_view text) {
  std::string out;
  for (size_t i = 0; i < text.size(); ++i) {
    if (text[i] != kEscape) {
      out += text[i];
      continue;
    }
    unsigned code = 0;
    if (i + 2 >= text.size() || std::from_chars(text.data() + i + 1, text.data() + i + 3, code, 16).ptr != text.data() + i + 3) return std::nullopt;
    out += static_cast<char>(code), i += 2;
  }
  return out;
}

}  // namespace

std::string WriteRecipe(const Recipe& recipe) {
  const auto from = [](const char* key, const Recipe::From& f) { return std::format("{}{}{}{}", key, kIs, Escaped(f.id), f.outfit.empty() ? std::string() : kWears + Escaped(f.outfit)); };
  std::string out = from("base", recipe.base);
  for (size_t i = 0; i < kRegions; ++i) {
    if (!recipe.regions[i].id.empty() && recipe.regions[i] != recipe.base) out += kBetween + from(kRegionKeys[i], recipe.regions[i]);
  }
  for (const BuildLimit& limit : kBuildLimits) {
    if (const int value = recipe.build.*limit.value; value != 100) out += std::format("{}{}{}{}", kBetween, limit.key, kIs, value);
  }
  return ValidOutfit(out) ? out : std::string();
}

bool ReadRecipe(std::string_view text, Recipe& out) {
  out = {};
  if (!ValidOutfit(text)) return false;
  while (!text.empty()) {
    const std::string_view entry = text.substr(0, text.find(kBetween));
    text.remove_prefix(std::min(entry.size() + 1, text.size()));
    const size_t is = entry.find(kIs);
    if (is == std::string_view::npos) return false;
    const std::string_view key = entry.substr(0, is), value = entry.substr(is + 1);
    if (const auto limit = std::find_if(std::begin(kBuildLimits), std::end(kBuildLimits), [&](const BuildLimit& l) { return key == l.key; }); limit != std::end(kBuildLimits)) {
      int number = 0;
      if (const auto [end, bad] = std::from_chars(value.data(), value.data() + value.size(), number); bad != std::errc() || end != value.data() + value.size()) return false;
      out.build.*limit->value = std::clamp(number, limit->least, limit->most);
      continue;
    }
    const auto region = std::find(kRegionKeys.begin(), kRegionKeys.end(), key);
    if (key != "base" && region == kRegionKeys.end()) continue;  // of a later version
    const size_t wears = value.find(kWears);
    const std::optional<std::string> id = Unescaped(value.substr(0, wears)), outfit = Unescaped(wears == std::string_view::npos ? std::string_view() : value.substr(wears + 1));
    // One who was made can't be a piece of another: that would go on for ever.
    if (!id || !outfit || id->empty() || !ValidOutfit(*id) || !ValidOutfit(*outfit) || ContentGame(*id) == kMadeGame) return false;
    (key == "base" ? out.base : out.regions[static_cast<size_t>(region - kRegionKeys.begin())]) = {*id, *outfit};
  }
  return !out.base.id.empty();
}

bool MakeCharacter(const Recipe& recipe, const Character& base, const std::array<const Character*, kRegions>& from, Character& out, std::string* error) {
  std::vector<Giver> givers{{.who = &base, .board = true}};
  for (size_t i = 0; i < kRegions; ++i) {
    const Character* who = from[i] ? from[i] : &base;
    auto giver = std::find_if(givers.begin(), givers.end(), [&](const Giver& g) { return g.who == who; });
    if (giver == givers.end()) giver = givers.insert(givers.end(), Giver{.who = who});
    giver->gives[i] = true;
  }
  for (const Giver& g : givers) {
    if (g.who->anatomy.bones.empty()) {
      if (error) *error = "their game doesn't say what their bones are";
      return false;
    }
    if (!ValidFigure(g.who->figure, error) || !ValidAnatomy(g.who->anatomy, g.who->figure, error)) return false;
    for (const Figure& simpler : g.who->simpler) {
      if (simpler.intoBones.size() != g.who->figure.intoBones.size() || !ValidFigure(simpler, error)) return false;
    }
  }
  const Places made = BuildUp(PlacesOf(base), recipe.build);
  out = {};
  out.name = base.name;
  out.otherBoard = base.otherBoard, out.boardType = base.boardType;
  out.anatomy.size = base.anatomy.size * static_cast<float>(recipe.build.height) / 100.0f;
  out.anatomy.goofy = base.anatomy.goofy;
  std::vector<Placement> into;
  for (const Joint& j : kJoints) {
    const auto parent = std::find_if(std::begin(kJoints), std::end(kJoints), [&](const Joint& p) { return p.part == j.parent; });
    out.anatomy.bones.push_back({j.part, parent == std::end(kJoints) ? -1 : static_cast<i32>(parent - std::begin(kJoints))});
    into.push_back(Inverse(made[At(j.part)]));
  }
  // Whose trousers they are comes first, for the others to reach down to them.
  std::stable_partition(givers.begin(), givers.end(), [](const Giver& g) { return g.gives[static_cast<size_t>(Region::Legs)]; });
  size_t levels = 0;
  for (const Giver& g : givers) levels = std::max(levels, g.who->simpler.size());
  for (size_t level = 0; level <= levels; ++level) {
    Figure& figure = level == 0 ? out.figure : out.simpler.emplace_back();
    figure.intoBones = into;
    Waist waist(made[At(BodyPart::Hips)].offset);
    for (const Giver& g : givers) {
      const std::vector<Figure>& simpler = g.who->simpler;
      AddPieces(g, level == 0 || simpler.empty() ? g.who->figure : simpler[std::min(level, simpler.size()) - 1], made, recipe.build, waist, figure);
    }
    if (!ValidFigure(figure, error)) return false;
  }
  return ValidAnatomy(out.anatomy, out.figure, error);
}

namespace {

// How they stand in menus is their base's: only a Standing of here looks into this, as no game has moves for them.
class MadeMoves final : public Moves {
public:
  MadeMoves(std::shared_ptr<const Content> content, std::shared_ptr<const Character> base, float height) : content_(std::move(content)), base_(std::move(base)), height_(height) {}
  const char* GameId() const override { return kMadeGame; }
  const Content& Game() const { return *content_; }
  const Character& Base() const { return *base_; }
  float Height() const { return height_; }  // as many times the base's

private:
  std::shared_ptr<const Content> content_;
  std::shared_ptr<const Character> base_;
  float height_;
};

// Stands as the base does in their game's menus: each part is turned as theirs is, and is as far from the one before it as the
// made one's build has it, with the feet on the same ground. The light is that game's too, so whoever draws them by it repaints them
// to that game's Content::PaintWhite first: it can be more than full, so it can't be dimmed in place of that.
class MadeStanding final : public Standing {
public:
  MadeStanding(std::unique_ptr<Standing> base, const MadeMoves& moves, const Character& made)
      : base_(std::move(base)), who_(moves.Base().id), height_(moves.Height()) {
    // What stands there can be a finer figure than they ride with, on other bones.
    const std::shared_ptr<const Figure> finer = base_->Finer();
    const std::vector<Placement>& into = finer ? finer->intoBones : moves.Base().figure.intoBones;
    const Anatomy& anatomy = moves.Base().anatomy;
    const Places rests = PlacesOf(moves.Base());
    for (size_t i = 0; i < anatomy.bones.size(); ++i) {
      const size_t part = At(anatomy.bones[i].part);
      if (anatomy.bones[i].part == BodyPart::Other) continue;
      const auto away = [&](size_t b) { return Length(Inverse(into[b]).offset - rests[part].offset); };
      size_t best = std::min(i, into.size() - 1);
      for (size_t b = 0; b < into.size() && away(best) > 0.001f; ++b) {
        if (away(b) < away(best)) best = b;
      }
      bones_[part] = best, into_[part] = into[best], rests_[part] = Inverse(into[best]);
    }
    made_ = PlacesOf(made);
    Show();
  }
  void Follow(const Standing& before) override {
    const auto& b = static_cast<const MadeStanding&>(before);  // both are made
    if (b.who_ != who_) return;  // another base moves in their own way
    base_->Follow(*b.base_);
    Show();
  }
  void Step(const Look& look, float seconds) override {
    base_->Step(look, seconds);
    Show();
  }
  const State& Now() const override { return state_; }
  const std::vector<Image>& Pictures() const override { return none_; }

private:
  void Show() {
    const State& from = base_->Now();
    std::array<Placement, kParts> turned;  // from how the base is modelled to how they stand
    for (const Joint& j : kJoints) {
      const size_t part = At(j.part);
      turned[part] = bones_[part] < from.bones.size() ? Combine(into_[part], from.bones[bones_[part]]) : Placement{};
    }
    const auto was = [&](BodyPart part) { return turned[At(part)].Point(rests_[At(part)].offset); };
    std::array<Vec3, kParts> at{};
    const Vec3 hips = was(BodyPart::Hips);
    for (const Joint& j : kJoints) {
      const size_t part = At(j.part);
      if (j.parent != BodyPart::Other) at[part] = at[At(j.parent)] + turned[At(j.parent)].Direction(made_[part].offset - made_[At(j.parent)].offset) * height_;
      else at[part] = hips + (was(j.part) - hips) * height_;
    }
    constexpr float kAnkle = 0.1f;  // m over the ground, as they are modelled
    const float size = Length(turned[At(BodyPart::Hips)].z);
    const float ground = std::min(was(BodyPart::LeftFoot).z, was(BodyPart::RightFoot).z) - kAnkle * size;
    const float lower = std::min(at[At(BodyPart::LeftFoot)].z, at[At(BodyPart::RightFoot)].z) - kAnkle * size * height_ - ground;
    state_ = {.light = from.light, .rim = from.rim, .camera = from.camera};
    for (const Joint& j : kJoints) {
      const size_t part = At(j.part);
      at[part].z -= lower;
      if (j.part == BodyPart::Board) at[part].z = ground + (was(j.part).z - ground) * height_;
      const Placement& t = turned[part];
      state_.bones.push_back({t.Direction(made_[part].x) * height_, t.Direction(made_[part].y) * height_, t.Direction(made_[part].z) * height_, at[part]});
    }
    state_.head = from.head + at[At(BodyPart::Head)] - was(BodyPart::Head);
  }

  std::unique_ptr<Standing> base_;
  std::string who_;
  float height_ = 1.0f;
  std::array<size_t, kParts> bones_{};
  std::array<Placement, kParts> into_{};
  Places rests_{}, made_{};
  State state_;
  std::vector<Image> none_;
};

}  // namespace

bool LoadMade(const Recipe& recipe, const std::vector<BoardGame>& games, Character& out, std::string* error) {
  const auto game = [&](const std::string& id) {
    const auto found = std::find_if(games.begin(), games.end(), [&](const BoardGame& g) { return g.content && ContentGame(id) == g.content->GameId(); });
    return found == games.end() ? nullptr : found->content.get();
  };
  const Content* home = game(recipe.base.id);
  if (!home) {
    if (error) *error = "the game that they are from isn't installed";
    return false;
  }
  std::vector<std::pair<Recipe::From, std::shared_ptr<Character>>> loaded;
  const auto load = [&](const Recipe::From& who, std::string* why) -> const Character* {
    for (const auto& [from, character] : loaded) {
      if (from == who) return character.get();
    }
    const Content* content = game(who.id);
    auto character = std::make_shared<Character>();
    if (!content || !content->LoadCharacter(who.id, who.outfit, *character, why)) return nullptr;
    RideOtherBoard(*content, *character);
    character->otherBoard.clear();  // it is in their figure now
    Repaint(character->figure, content->PaintWhite(), kMadeWhite);
    for (Figure& figure : character->simpler) Repaint(figure, content->PaintWhite(), kMadeWhite);
    return loaded.emplace_back(who, std::move(character)).second.get();
  };
  const Character* base = load(recipe.base, error);
  if (!base) return false;
  // A piece of a game that isn't here is the base's.
  std::array<const Character*, kRegions> from{};
  for (size_t i = 0; i < kRegions; ++i) from[i] = load(recipe.Of(static_cast<Region>(i)), nullptr);
  if (!MakeCharacter(recipe, *base, from, out, error)) return false;
  const auto of = std::find_if(games.begin(), games.end(), [&](const BoardGame& g) { return g.content && ContentGame(recipe.base.id) == g.content->GameId(); });
  out.moves = std::make_shared<MadeMoves>(of->content, loaded.front().second, static_cast<float>(recipe.build.height) / 100.0f);
  return true;
}

namespace {

class MadeContent final : public Content {
public:
  explicit MadeContent(std::vector<BoardGame> games) : games_(std::move(games)) {}
  const char* GameId() const override { return kMadeGame; }
  bool LoadCourse(std::string_view, Course&, std::string* error) const override {
    if (error) *error = "made characters bring no courses";
    return false;
  }
  u8 PaintWhite() const override { return kMadeWhite; }
  bool LoadCharacter(std::string_view id, std::string_view outfit, Character& out, std::string* error) const override {
    Recipe recipe;
    if (!ReadRecipe(outfit, recipe)) {
      if (error) *error = "it isn't said how they are made";
      return false;
    }
    if (!LoadMade(recipe, games_, out, error)) return false;
    out.id = id;
    return true;
  }
  std::unique_ptr<Wardrobe> OpenWardrobe(std::string_view, std::string_view, std::string* error) const override {
    if (error) *error = "made characters have no outfits of their own";
    return nullptr;
  }
  std::unique_ptr<Standing> Stand(const Character& character, std::string* error) const override {
    if (!character.moves || std::string_view(character.moves->GameId()) != kMadeGame) {
      if (error) *error = "they weren't made here";
      return nullptr;
    }
    const auto& moves = static_cast<const MadeMoves&>(*character.moves);
    std::unique_ptr<Standing> base = moves.Game().Stand(moves.Base(), error);
    return base ? std::make_unique<MadeStanding>(std::move(base), moves, character) : nullptr;
  }

private:
  std::vector<BoardGame> games_;
};

}  // namespace

std::unique_ptr<Content> MakeMadeContent(std::vector<BoardGame> games) { return std::make_unique<MadeContent>(std::move(games)); }

}  // namespace ssx::online
