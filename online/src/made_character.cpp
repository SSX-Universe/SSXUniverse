#include "ssx/online/made_character.h"

#include "ssx/online/content_id.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <limits>
#include <map>
#include <numeric>
#include <optional>
#include <set>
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
// `ankles`: how high the made one's are over the soles, as many times as theirs.
Fits FitTo(const Places& theirs, const Places& made, const Recipe::Build& build, float ankles) {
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
    // Boots end where the base's do, who stands on the board with them.
    if (j.part == BodyPart::LeftFoot || j.part == BodyPart::RightFoot) fit.along = {0, 0, 1}, fit.longer = ankles;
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

// Which region each vertex is of. The games' riders are made of garments: a jacket, a glove or a boot is what hangs together without a
// step in its texture. Each goes whole to one region, so that pieces end where they do in their game. Only what covers several, such
// as a suit from the neck to the ankles or an arm with its bare hand, is cut, by how much its joints are of each.
// `chest`: how high that joint is.
// `hips`: where they are, and `cut` where a suit is parted there, if it is known. `loose`: vertices of small ones beside somebody's trousers, such as a pocket, with a number for each.
std::vector<Shares> RegionsOf(const Figure& figure, const std::vector<BodyPart>& parts, float chest, Vec3 hips, const std::optional<PieceNote::Cut>& cut, std::map<u32, u32>& loose) {
  using Area = std::array<float, kParts>;
  const u32 count = static_cast<u32>(figure.vertices.size());
  Pieces garments(count);
  // The same place can be there more than once.
  constexpr float kSame = 2000.0f, kSameInTexture = 1000.0f;  // half a millimetre
  const auto place = [&](u32 v) {
    const Vec3 p = figure.vertices[v].position * kSame;
    return std::array<i64, 3>{std::llround(p.x), std::llround(p.y), std::llround(p.z)};
  };
  const auto corners = [&](auto each) {
    for (const FigurePart& part : figure.parts) {
      for (u32 i = 0; i + 2 < part.indexCount && !part.underfoot; i += 3) each(part, &figure.indices[part.firstIndex + i]);
    }
  };
  std::map<std::array<i64, 6>, u32> places;
  corners([&](const FigurePart& part, const u32* corner) {
    for (size_t c = 0; c < 3; ++c) {
      const std::array<i64, 3> at = place(corner[c]);
      const FigureVertex& v = figure.vertices[corner[c]];
      garments.Join(corner[c], corner[0]);
      garments.Join(corner[c], places.try_emplace({at[0], at[1], at[2], std::llround(v.uv.x * kSameInTexture), std::llround(v.uv.y * kSameInTexture), part.texture}, corner[c]).first->second);
    }
  });
  std::map<u32, Area> areas;  // of each garment, by the joints it goes along with
  std::map<u32, float> tops;  // and how high it goes
  corners([&](const FigurePart&, const u32* corner) {
    const Vec3 a = figure.vertices[corner[0]].position;
    const float size = Length(Cross(figure.vertices[corner[1]].position - a, figure.vertices[corner[2]].position - a));
    Area& area = areas[garments.Of(corner[0])];
    float& high = tops.try_emplace(garments.Of(corner[0]), a.z).first->second;
    for (size_t c = 0; c < 3; ++c) high = std::max(high, figure.vertices[corner[c]].position.z);
    for (size_t c = 0; c < 3; ++c) {
      for (size_t b = 0; b < 3; ++b) area[At(parts[figure.vertices[corner[c]].bones[b]])] += figure.vertices[corner[c]].shares[b] * size;
    }
  });

  using Covered = std::array<bool, kRegions>;
  const auto only = [](Region r) {
    Covered out{};
    out[static_cast<size_t>(r)] = true;
    return out;
  };
  struct Garment {
    std::optional<Covered> covers;
    float hands = 0.0f, feet = 0.0f;
  };
  std::map<u32, Garment> known;
  bool gloves = false, shoes = false;  // whether those are garments of their own
  const auto sizeOf = [](const Area& area) { return std::accumulate(area.begin(), area.end(), 0.0f); };
  float largest = 0.0f;  // of what goes down the legs
  for (const auto& [garment, area] : areas) {
    if (area[At(BodyPart::LeftCalf)] + area[At(BodyPart::RightCalf)] > sizeOf(area) * 0.1f) largest = std::max(largest, sizeOf(area));
  }
  for (const auto& [garment, area] : areas) {
    float all = 0.0f;
    for (const float a : area) all += a;
    const auto of = [&](std::initializer_list<BodyPart> some) {
      float sum = 0.0f;
      for (const BodyPart p : some) sum += area[At(p)];
      return all > 0.0f ? sum / all : 0.0f;
    };
    const float head = of({BodyPart::Head}), arms = of({BodyPart::LeftUpperArm, BodyPart::RightUpperArm}), top = arms + of({BodyPart::Chest, BodyPart::LeftCollar, BodyPart::RightCollar});
    const float hands = of({BodyPart::LeftHand, BodyPart::RightHand}), feet = of({BodyPart::LeftFoot, BodyPart::RightFoot});
    const float thighs = of({BodyPart::LeftThigh, BodyPart::RightThigh}), calves = of({BodyPart::LeftCalf, BodyPart::RightCalf});
    Garment& g = known[garment];
    g.hands = hands, g.feet = feet;
    // Long hair hangs on the chest as well, but never on an arm, as a hood's coat does.
    constexpr float kHair = 0.2f;
    if (head > 0.5f || (head > kHair && arms < 0.01f)) g.covers = only(Region::Head);
    // Overalls are trousers with a bib, which nothing is under.
    else if (calves > 0.1f && (top > 0.1f || (top > 0.02f && tops[garment] > chest))) g.covers = only(Region::Top), (*g.covers)[static_cast<size_t>(Region::Legs)] = true;
    else if (hands > 0.25f && arms < 0.05f && top < 0.1f) g.covers = only(Region::Hands), gloves = true;
    else if (feet > 0.25f && thighs < 0.05f) g.covers = only(Region::Feet), shoes = true;
    else if (top > 0.1f) g.covers = only(Region::Top);
    // A band around the thighs of who has trousers as well can be the inner side of a coat's hem: it is of what it is sewn to.
    else if (calves > 0.1f || (thighs > 0.4f && all > largest * 0.15f)) g.covers = only(Region::Legs);
  }
  // Who has no trousers to speak of wears a suit that goes further than a coat over them.
  const auto thighsOf = [&](u32 garment) { return areas[garment][At(BodyPart::LeftThigh)] + areas[garment][At(BodyPart::RightThigh)]; };
  float trousers = 0.0f;
  u32 suit = 0;
  float suited = 0.0f;
  for (const auto& [garment, g] : known) {
    if (!g.covers) continue;
    const bool top = (*g.covers)[static_cast<size_t>(Region::Top)], legs = (*g.covers)[static_cast<size_t>(Region::Legs)];
    if (legs) trousers += thighsOf(garment);
    else if (top && thighsOf(garment) > suited) suit = garment, suited = thighsOf(garment);
  }
  if (suited > trousers * 3.0f) (*known[suit].covers)[static_cast<size_t>(Region::Legs)] = true;
  std::array<std::optional<Region>, kParts> own;
  for (const Joint& j : kJoints) own[At(j.part)] = j.region;
  // Without gloves or shoes the hands and feet are part of something larger.
  for (auto& [garment, g] : known) {
    if (!g.covers) continue;
    if (!gloves && g.hands > 0.02f) (*g.covers)[static_cast<size_t>(Region::Hands)] = true;
    if (!shoes && g.feet > 0.02f) (*g.covers)[static_cast<size_t>(Region::Feet)] = true;
  }
  // What is about none in particular, such as a hem or a belt, is of what it is sewn to, or else of what it is mostly at.
  std::map<std::array<i64, 3>, std::array<u32, kRegions>> sewn;
  corners([&](const FigurePart&, const u32* corner) {
    for (size_t c = 0; c < 3; ++c) {
      if (const Garment& g = known[garments.Of(corner[c])]; g.covers) {
        for (size_t r = 0; r < kRegions; ++r) sewn[place(corner[c])][r] |= (*g.covers)[r] ? 1u : 0u;
      }
    }
  });
  std::map<u32, std::array<float, kRegions>> votes;
  corners([&](const FigurePart&, const u32* corner) {
    const u32 garment = garments.Of(corner[0]);
    if (known[garment].covers) return;
    for (size_t c = 0; c < 3; ++c) {
      if (const auto at = sewn.find(place(corner[c])); at != sewn.end()) {
        for (size_t r = 0; r < kRegions; ++r) votes[garment][r] += static_cast<float>(at->second[r]);
      }
    }
  });
  for (auto& [garment, g] : known) {
    if (g.covers) continue;
    std::array<float, kRegions>& vote = votes[garment];
    // Sewn to a suit, it is of that part of it that it is at.
    const float most = *std::max_element(vote.begin(), vote.end()), all = std::max(sizeOf(areas[garment]), 1e-9f);
    std::array<float, kRegions> near{};
    for (size_t p = 0; p < kParts; ++p) {
      if (own[p]) near[static_cast<size_t>(*own[p])] += areas[garment][p] / all;
    }
    for (size_t r = 0; r < kRegions; ++r) {
      if (vote[r] == most) vote[r] += near[r] * 0.5f;
    }
    g.covers = only(static_cast<Region>(std::max_element(vote.begin(), vote.end()) - vote.begin()));
  }

  std::vector<Shares> out(count);
  for (u32 i = 0; i < count; ++i) {
    const auto garment = known.find(garments.Of(i));
    if (garment == known.end()) continue;
    const Covered& covers = *garment->second.covers;
    if (covers == only(Region::Legs) && sizeOf(areas[garment->first]) < largest * 0.15f) loose[i] = garment->first;
    const auto covered = [&](Region r) { return covers[static_cast<size_t>(r)]; };
    for (size_t b = 0; b < 3; ++b) {
      const std::optional<Region> joint = own[At(parts[figure.vertices[i].bones[b]])];
      if (!joint) continue;
      // The nearest along the body that it covers.
      Region r = *joint;
      if (r == Region::Hands && !covered(r)) r = Region::Top;
      if (r == Region::Feet && !covered(r)) r = Region::Legs;
      if (r == Region::Head && !covered(r)) r = Region::Top;
      if (r == Region::Legs && !covered(r)) r = Region::Top;
      if (r == Region::Top && !covered(r) && covered(Region::Legs)) r = Region::Legs;
      if (!covered(r)) r = static_cast<Region>(std::find(covers.begin(), covers.end(), true) - covers.begin());
      out[i][static_cast<size_t>(r)] += figure.vertices[i].shares[b];
    }
    if (cut && (covered(Region::Top) || covered(Region::Legs))) {
      constexpr float kSoft = 0.01f;  // m to either side that is of both
      const Vec3 off = figure.vertices[i].position - hips;
      const float wide = std::max(std::hypot(off.x, off.y), 0.001f), back = 0.5f + 0.5f * off.y / wide;
      const float over = std::clamp((off.z - (cut->front + (cut->back - cut->front) * back)) / (kSoft * 2.0f) + 0.5f, 0.0f, 1.0f);
      float &top = out[i][static_cast<size_t>(Region::Top)], &legs = out[i][static_cast<size_t>(Region::Legs)];
      bool arm = false;
      for (size_t b = 0; b < 3; ++b) {
        const BodyPart on = parts[figure.vertices[i].bones[b]];
        arm |= figure.vertices[i].shares[b] > 0.0f && (on == BodyPart::LeftUpperArm || on == BodyPart::RightUpperArm || on == BodyPart::LeftForearm || on == BodyPart::RightForearm || on == BodyPart::LeftHand || on == BodyPart::RightHand);
      }
      if (const float both = top + legs; !arm) top = both * over, legs = both - top;
    }
  }
  return out;
}

// A garment that has to be cut is cut where another's begins. What is around the cut stays on both, so that there is no gap to look into.
constexpr float kStays = 0.2f;  // the least of a triangle that has to belong to a region
constexpr float kUnder = 0.35f;  // how much closer to the bone goes what is under somebody else's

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
  bool Gives(Region r) const { return gives[static_cast<size_t>(r)]; }
  PieceNote NoteAt(BodyPart at) const {
    const auto found = std::find_if(who->notes.begin(), who->notes.end(), [&](const PieceNote& n) { return n.at == at; });
    return found == who->notes.end() ? PieceNote{} : *found;
  }
};

// How far something goes, all around: a sleeve's end or a hem isn't the same on every side.
class Ring {
public:
  Ring(Vec3 middle, Vec3 along, float none) : middle_(middle), along_(along), none_(none) {
    x_ = Unit(Cross(along, std::abs(along.y) < 0.7f ? Vec3{0, 1, 0} : Vec3{1, 0, 0})), y_ = Cross(along, x_);
    values_.fill(none);
  }
  float Along(Vec3 p) const { return Dot(p - middle_, along_); }
  Vec3 Off(Vec3 p) const { return p - middle_ - along_ * Along(p); }
  Vec3 Way() const { return along_; }
  float Turned(Vec3 p) const { return std::atan2(Dot(p - middle_, y_), Dot(p - middle_, x_)) / 6.2831853f + 0.5f; }  // 0 to 1
  Vec3 Towards(float turned) const { return x_ * std::cos((turned - 0.5f) * 6.2831853f) + y_ * std::sin((turned - 0.5f) * 6.2831853f); }  // and back
  void Least(Vec3 at, float value) { values_[Side(at)] = std::min(values_[Side(at)], value); }
  void Most(Vec3 at, float value) { values_[Side(at)] = std::max(values_[Side(at)], value); }
  bool None() const {
    return std::all_of(values_.begin(), values_.end(), [&](float v) { return v == none_; });
  }
  // Sides without anything are as their neighbours.
  void Close() {
    for (size_t round = 0; round < kSides && !None(); ++round) {
      const std::array<float, kSides> had = values_;
      for (size_t i = 0; i < kSides; ++i) {
        if (had[i] != none_) continue;
        const float a = had[(i + 1) % kSides], b = had[(i + kSides - 1) % kSides];
        values_[i] = a == none_ ? b : b == none_ ? a : (a + b) * 0.5f;
      }
    }
  }
  // A side with little on it says less than the others do.
  void Within(float least, float most) {
    for (float& v : values_) v = v == none_ ? v : std::clamp(v, least, most);
  }
  // Without a step from one side to the next.
  float At(Vec3 p) const {
    const float turn = Turn(p) - 0.5f, down = std::floor(turn), part = turn - down;
    const size_t side = static_cast<size_t>(static_cast<int>(down) + static_cast<int>(kSides)) % kSides;
    return values_[side] * (1.0f - part) + values_[(side + 1) % kSides] * part;
  }

private:
  static constexpr size_t kSides = 8;
  float Turn(Vec3 p) const { return Turned(p) * static_cast<float>(kSides); }
  size_t Side(Vec3 p) const { return std::min(static_cast<size_t>(std::max(Turn(p), 0.0f)), kSides - 1); }
  Vec3 middle_, along_, x_, y_;
  float none_;
  std::array<float, kSides> values_{};
};
constexpr float kNever = 100.0f;  // m

// How far out something goes around a limb or the trunk, all along it: what is worn under it has to stay inside.
class Cover {
public:
  explicit Cover(const Ring& around) : around_(around) {}
  void Add(Vec3 a, Vec3 b, Vec3 c) {
    const int n = std::clamp(static_cast<int>(std::max({Length(b - a), Length(c - a), Length(c - b)}) / (kStep * 0.5f)) + 1, 1, 60);
    for (int i = 0; i <= n; ++i) {
      for (int j = 0; i + j <= n; ++j) {
        const float p = static_cast<float>(i) / static_cast<float>(n), q = static_cast<float>(j) / static_cast<float>(n);
        const Vec3 at = a * (1.0f - p - q) + b * p + c * q;
        float& far = far_[Key(at, 0, 0)];
        far = std::max(far, Length(around_.Off(at)));
      }
    }
  }
  // Whether it is all over that place.
  bool Over(Vec3 p) const { return far_.contains(Key(p, 0, -1)) && far_.contains(Key(p, 0, 0)) && far_.contains(Key(p, 0, 1)); }
  // `p` brought inside, where there is something over it. What is much further out isn't under it at all.
  Vec3 Inside(Vec3 p, float mostOut) const {
    constexpr float kRoom = 0.006f, kLeast = 0.6f;  // m to what is over it, and the least of what that leaves
    if (!far_.contains(Key(p, 0, 0))) return p;
    float far = kNever;
    for (int along = -1; along <= 1; ++along) {
      for (int side = -1; side <= 1; ++side) {
        if (const auto at = far_.find(Key(p, along, side)); at != far_.end()) far = std::min(far, at->second);
      }
    }
    const Vec3 off = around_.Off(p);
    const float wide = Length(off), most = std::max(far - kRoom, far * kLeast);
    return wide > most && wide < far + mostOut ? p - off * (1.0f - most / wide) : p;
  }

private:
  static constexpr float kStep = 0.015f;  // m
  static constexpr int kSides = 24;
  std::pair<int, int> Key(Vec3 p, int along, int side) const {
    return {static_cast<int>(std::floor(around_.Along(p) / kStep)) + along, (static_cast<int>(around_.Turned(p) * static_cast<float>(kSides)) + side + kSides) % kSides};
  }
  Ring around_;
  std::map<std::pair<int, int>, float> far_;
};

// Where gloves and sleeves meet, and shoes and trousers: how far each goes along the arm or the leg, from the elbow or the knee on.
// Those of two riders may overlap, and then the sleeve is outside, or leave a gap. A small one is closed by making both a little longer.
// A large one is filled with what the sleeve ended in at home, such as a long glove or a bare leg.
struct Cuff {
  Region end, sleeve;
  BodyPart above, from, to;  // the joints that it is between, and the one before
  Ring begins{{}, {0, 0, 1}, kNever}, sleeveEnds{{}, {0, 0, 1}, -kNever};
  float least = kNever, most = -kNever;  // of those
  float joint = 0.0f;                    // how far the wrist or the ankle is
  float filler = kNever;                 // where what could fill a gap begins
  Cover sleeves = Cover(begins);         // the sleeve, over what goes into it
  static constexpr float kMeet = 0.01f, kSmall = 0.06f;
  bool Meets() const { return least < kNever && most > -kNever; }
  bool Fills() const { return Meets() && least > most + kSmall && filler < most + kSmall; }
};
constexpr struct { Region end, sleeve; BodyPart above, from, to; } kCuffs[] = {{Region::Hands, Region::Top, BodyPart::LeftUpperArm, BodyPart::LeftForearm, BodyPart::LeftHand},
                                                                               {Region::Hands, Region::Top, BodyPart::RightUpperArm, BodyPart::RightForearm, BodyPart::RightHand},
                                                                               {Region::Feet, Region::Legs, BodyPart::LeftThigh, BodyPart::LeftCalf, BodyPart::LeftFoot},
                                                                               {Region::Feet, Region::Legs, BodyPart::RightThigh, BodyPart::RightCalf, BodyPart::RightFoot}};

// One rider's figure, fitted to who is made.
struct Fitted {
  Fitted(const Giver& giver, const Figure& figure, const Places& made, const Recipe::Build& build, float ankles)
      : giver(giver), from(figure), fits(FitTo(PlacesOf(*giver.who), made, build, ankles)), parts(PartsOf(giver.who->anatomy)), regions(RegionsOf(figure, parts, PlacesOf(*giver.who)[online::At(BodyPart::Chest)].offset.z, PlacesOf(*giver.who)[online::At(BodyPart::Hips)].offset, giver.NoteAt(BodyPart::Hips).cut, loose)) {
    for (const FigureVertex& v : from.vertices) {
      at.push_back(At(v));
      std::array<float, kParts> share{};
      for (size_t b = 0; b < 3; ++b) share[online::At(parts[v.bones[b]])] += v.shares[b];
      on.push_back(static_cast<BodyPart>(std::max_element(share.begin(), share.end()) - share.begin()));
    }
  }
  Vec3 At(const FigureVertex& v, float in = 1.0f) const {
    Vec3 to;
    for (size_t b = 0; b < 3; ++b) {
      if (!(v.shares[b] > 0.0f)) continue;
      const Fit& fit = fits[online::At(parts[v.bones[b]])];
      to = to + (parts[v.bones[b]] == BodyPart::Board ? v.position - fit.from + fit.to : fit.Point(v.position, in)) * v.shares[b];
    }
    return to;
  }
  bool Is(u32 vertex, Region region) const { return regions[vertex][static_cast<size_t>(region)] > 0.5f; }
  // Whether they have anything of it: a robot's hands can be part of its arms.
  bool Has(Region region) const {
    return std::any_of(from.parts.begin(), from.parts.end(), [&](const FigurePart& p) {
      return !p.underfoot && std::any_of(from.indices.begin() + p.firstIndex, from.indices.begin() + p.firstIndex + p.indexCount, [&](u32 v) { return Is(v, region); });
    });
  }
  // Also what is about the cut of a suit.
  bool About(u32 vertex, Region region) const { return regions[vertex][static_cast<size_t>(region)] > kStays; }

  const Giver& giver;
  const Figure& from;
  Fits fits;
  std::vector<BodyPart> parts;
  std::map<u32, u32> loose;
  std::vector<Shares> regions;
  std::vector<Vec3> at;       // where each vertex goes
  std::vector<BodyPart> on;   // and what it is on most
};

// How the pieces of several riders are brought together.
class Meeting {
public:
  explicit Meeting(const Places& made)
      : hips_(made[At(BodyPart::Hips)].offset), hem_(hips_, {0, 0, 1}, kNever), hemWide_(hem_),
        trousers_(hips_, {0, 0, 1}, -kNever), trousersWide_(trousers_) {
    for (const auto& c : kCuffs) {
      const Vec3 joint = made[At(c.from)].offset, along = Unit(made[At(c.to)].offset - joint);
      cuffs_.push_back({c.end, c.sleeve, c.above, c.from, c.to, Ring(joint, along, kNever), Ring(joint, along, -kNever)});
      cuffs_.back().joint = Length(made[At(c.to)].offset - joint);
    }
  }

  void Measure(const std::vector<Fitted>& all) {
    for (const Fitted& f : all) {
      Each(f, [&](u32 v) {
        const Vec3 p = f.at[v];
        if (Cuff* c = CuffOf(f.on[v])) {
          const float along = c->begins.Along(p);
          if (f.giver.Gives(c->end) && f.Is(v, c->end)) c->begins.Least(p, along), c->least = std::min(c->least, along);
          if (f.giver.Gives(c->sleeve) && f.Is(v, c->sleeve)) c->sleeveEnds.Most(p, along), c->most = std::max(c->most, along);
          if (f.giver.Gives(c->sleeve) && !f.giver.Gives(c->end) && f.Is(v, c->end)) c->filler = std::min(c->filler, along);
        }
        if (f.giver.Gives(Region::Top) && f.Is(v, Region::Top) && !Arm(f.on[v]) && p.z < hips_.z + kWaist) hem_.Least(p, hem_.Along(p));
        if (f.giver.Gives(Region::Legs) && f.About(v, Region::Legs)) trousers_.Most(p, trousers_.Along(p));
      });
    }
    constexpr float kSlant = 0.05f, kLow = 0.15f;  // m from one side of a cuff to the other; a shoe can be higher at the heel
    for (Cuff& c : cuffs_) c.begins.Within(c.least, std::max(c.least + kSlant, std::min(c.least + kLow, c.joint))), c.sleeveEnds.Within(c.most - kSlant, c.most), c.begins.Close(), c.sleeveEnds.Close();
    for (Ring* r : {&hem_, &trousers_}) r->Close();
    // And how wide they are there. Legs that begin below the hips, such as a snowman's, don't go all around.
    std::array<bool, 8> hips{};
    for (const Fitted& f : all) {
      Each(f, [&](u32 v) {
        const Vec3 p = f.at[v];
        constexpr float kThere = 0.04f;  // m
        const auto wide = [&](const Ring& at) { return Length(at.Off(p)); };
        const auto there = [&](const Ring& at) { return std::abs(at.Along(p) - at.At(p)) < kThere; };
        if (f.giver.Gives(Region::Top) && f.Is(v, Region::Top) && !Arm(f.on[v]) && there(hem_)) hemWide_.Least(p, wide(hem_));
        if (f.giver.Gives(Region::Legs) && f.About(v, Region::Legs) && there(trousers_)) trousersWide_.Most(p, wide(trousers_)), hips[static_cast<size_t>(trousers_.Turned(p) * 8.0f) % 8] = true;
      });
    }
    for (Ring* r : {&hemWide_, &trousersWide_}) r->Close();
    onlyLegs_ = std::count(hips.begin(), hips.end(), true) < 6;
    // And where they are over somebody else's, as they are placed.
    for (const Fitted& f : all) {
      for (const FigurePart& part : f.from.parts) {
        for (u32 i = 0; i + 2 < part.indexCount && !part.underfoot && !part.seeThrough; i += 3) {
          const u32* corner = &f.from.indices[part.firstIndex + i];
          const auto each = [&](auto is) { return std::all_of(corner, corner + 3, is); };
          const auto add = [&](Cover& to) { to.Add(Place(f, corner[0], f.at[corner[0]]), Place(f, corner[1], f.at[corner[1]]), Place(f, corner[2], f.at[corner[2]])); };
          if (Cuff* c = CuffOf(f.on[corner[0]]); c && f.giver.Gives(c->sleeve) && each([&](u32 v) { return CuffOf(f.on[v]) == c && f.Is(v, c->sleeve); })) add(c->sleeves);
          // Of a suit also what is about its cut, which goes closer to the bone (AddPieces).
          const auto share = [&](u32 v) { return f.regions[v][static_cast<size_t>(Region::Top)]; };
          if (f.giver.Gives(Region::Top) && each([&](u32 v) { return !Arm(f.on[v]); }) && share(corner[0]) + share(corner[1]) + share(corner[2]) >= kStays * 3.0f) {
            std::array<Vec3, 3> at;
            for (size_t c = 0; c < 3; ++c) {
              const float past = 1.0f - f.regions[corner[c]][static_cast<size_t>(Region::Top)] - (f.giver.Gives(Region::Head) ? f.regions[corner[c]][static_cast<size_t>(Region::Head)] : 0.0f);
              at[c] = past > 0.01f ? f.At(f.from.vertices[corner[c]], 1.0f - kUnder * past) : f.at[corner[c]];
            }
            coat_.Add(at[0], at[1], at[2]);
          }
        }
      }
    }
  }

  // Which small garments of somebody's trousers are mostly under somebody else's top.
  void UnderTop(const Fitted& f) {
    if (!f.giver.Gives(Region::Legs) || f.giver.Gives(Region::Top)) return;
    std::map<u32, std::array<int, 2>> counts;
    for (const auto& [v, garment] : f.loose) ++counts[garment][coat_.Over(Place(f, v, f.at[v])) ? 1 : 0];
    for (const auto& [garment, count] : counts) {
      if (count[1] >= count[0]) under_.insert(garment);
    }
  }
  // Where something of somebody's goes for the pieces to meet.
  Vec3 Place(const Fitted& f, u32 v, Vec3 p) const {
    const Giver& g = f.giver;
    if (const Cuff* c = CuffOf(f.on[v]); c && c->Meets()) {
      if (g.Gives(c->sleeve) && !g.Gives(c->end)) {
        if (f.Is(v, c->end)) return c->Fills() ? Trimmed(*c, p) : p;
        p = Longer(*c, p);  // and what is on a thigh can be at the waist as well
      }
      if (g.Gives(c->end) && !g.Gives(c->sleeve) && f.Is(v, c->end)) return Upward(*c, p);
    }
    if (g.Gives(Region::Legs) && !g.Gives(Region::Top) && !Arm(f.on[v]) && !f.Is(v, Region::Head) && !f.Is(v, Region::Feet)) return Tucked(p, g.NoteAt(BodyPart::Hips).loose);
    return p;
  }
  // And brought inside what somebody else has over it, so that nothing comes through.
  Vec3 Inside(const Fitted& f, u32 v, Vec3 p) const {
    const Giver& g = f.giver;
    if (const Cuff* c = CuffOf(f.on[v]); c && f.Is(v, c->end) && g.Gives(c->end) && !g.Gives(c->sleeve)) {
      constexpr float kEdge = 0.005f, kFree = 0.02f, kMostOut = 0.08f;  // m; toes and fingers stay as they are
      return c->begins.Along(p) < std::min(c->sleeveEnds.At(p) - kEdge, c->joint - kFree) ? c->sleeves.Inside(p, kMostOut) : p;
    }
    return g.Gives(Region::Legs) && !g.Gives(Region::Top) && !Arm(f.on[v]) && !f.Is(v, Region::Head) && !f.Is(v, Region::Feet) ? coat_.Inside(p, kNever) : p;
  }
  // And something that is sewn in under what goes over a joint: `limb` is the one before it.
  Vec3 Under(Region end, Region sleeve, BodyPart limb, Vec3 p) const {
    if (end == Region::Legs) return coat_.Inside(p, kNever);
    const auto cuff = std::find_if(cuffs_.begin(), cuffs_.end(), [&](const Cuff& c) { return c.end == end && c.sleeve == sleeve && c.from == limb; });
    return cuff == cuffs_.end() ? p : cuff->sleeves.Inside(p, kNever);
  }
  // Whether a triangle of somebody's trousers needn't be drawn: well up under a top, or a pocket that is mostly there, or the inner side of a hem that hung over
  // them at home.
  bool Hidden(const Fitted& f, const u32* corner) const {
    constexpr float kDeep = 0.04f;  // m that it still goes on under the hem
    if (!f.giver.Gives(Region::Legs) || f.giver.Gives(Region::Top)) return false;
    if (const auto loose = f.loose.find(corner[0]); loose != f.loose.end() && under_.contains(loose->second)) return true;
    constexpr float kHem = 0.2f, kInner = -0.35f;  // m under the hips; and how much it faces them
    const Vec3 normal = f.from.vertices[corner[0]].normal + f.from.vertices[corner[1]].normal + f.from.vertices[corner[2]].normal;
    if (std::all_of(corner, corner + 3, [&](u32 v) { return !Arm(f.on[v]) && f.Is(v, Region::Legs) && f.at[v].z > hips_.z - kHem; }) &&
        Dot(Unit(normal), Unit(trousers_.Off((f.at[corner[0]] + f.at[corner[1]] + f.at[corner[2]]) * (1.0f / 3.0f)))) < kInner) return true;
    return std::all_of(corner, corner + 3, [&](u32 v) {
      const Vec3 p = Place(f, v, f.at[v]);
      return !Arm(f.on[v]) && !f.Is(v, Region::Head) && !f.Is(v, Region::Feet) && p.z > hips_.z - 0.25f && coat_.Over(p) && coat_.Over(p - Vec3{0, 0, kDeep});
    });
  }
  // How far (0 to 1) a glove or a shoe is under what somebody else gives.
  float Under(const Fitted& f, u32 v) const {
    constexpr float kEdge = 0.04f, kDeeper = 0.06f;  // m
    const Cuff* c = CuffOf(f.on[v]);
    if (!c || !c->Meets() || !f.Is(v, c->end) || !f.giver.Gives(c->end) || f.giver.Gives(c->sleeve)) return 0.0f;
    return std::clamp((c->sleeveEnds.At(f.at[v]) - c->begins.Along(f.at[v]) - kEdge) / kDeeper, 0.0f, 1.0f);
  }
  // Whether it fills the gap between their sleeve and somebody else's glove.
  bool Fills(const Fitted& f, const u32* corner) const {
    const Cuff* c = CuffOf(f.on[corner[0]]);
    if (!c || !c->Fills() || !f.giver.Gives(c->sleeve) || f.giver.Gives(c->end)) return false;
    return std::all_of(corner, corner + 3, [&](u32 v) { return f.Is(v, c->end); }) && std::any_of(corner, corner + 3, [&](u32 v) { return c->begins.Along(f.at[v]) < c->begins.At(f.at[v]) + kInside; });
  }
  bool IsFiller(const Fitted& f, u32 v) const {
    const Cuff* c = CuffOf(f.on[v]);
    return c && c->Fills() && f.giver.Gives(c->sleeve) && !f.giver.Gives(c->end) && f.Is(v, c->end);
  }
  // Whether the trousers don't get up to the top there, however far they are pulled.
  bool Bare(Vec3 p) const { return hem_.None() || trousers_.None() || onlyLegs_ || trousers_.At(p) + kPulled < hem_.At(p); }

private:
  static constexpr float kWaist = 0.25f;    // m over the hips that a hem can be
  static constexpr float kInside = 0.03f;   // how far one goes on inside the other
  static constexpr float kPulled = 0.16f;   // the most that trousers are pulled up

  static bool Arm(BodyPart on) {
    return on == BodyPart::LeftUpperArm || on == BodyPart::RightUpperArm || on == BodyPart::LeftForearm || on == BodyPart::RightForearm || on == BodyPart::LeftHand || on == BodyPart::RightHand;
  }
  template <class Do>
  static void Each(const Fitted& f, Do each) {
    for (const FigurePart& part : f.from.parts) {
      for (u32 i = 0; i < part.indexCount && !part.underfoot; ++i) each(f.from.indices[part.firstIndex + i]);
    }
  }
  const Cuff* CuffOf(BodyPart part) const {
    const auto found = std::find_if(cuffs_.begin(), cuffs_.end(), [&](const Cuff& c) { return c.above == part || c.from == part || c.to == part; });
    return found == cuffs_.end() ? nullptr : &*found;
  }
  Cuff* CuffOf(BodyPart part) { return const_cast<Cuff*>(std::as_const(*this).CuffOf(part)); }

  // A sleeve is pulled as far as it needs to go into the glove, all along it, and a glove comes the rest of the way.
  static float Missing(const Cuff& c, Vec3 p) { return c.Fills() ? 0.0f : std::max(c.begins.At(p) + kInside * 0.5f - c.sleeveEnds.At(p), 0.0f); }
  static float ByTheSleeve(const Cuff& c, Vec3 p) { return std::min(Missing(c, p), std::max(c.sleeveEnds.At(p) + kStart, 0.0f) * 0.6f); }
  static constexpr float kStart = 0.1f;  // m before the joint that a sleeve is pulled from
  static Vec3 Longer(const Cuff& c, Vec3 p) {
    const float ends = c.sleeveEnds.At(p), at = c.begins.Along(p);
    const float by = std::min(ByTheSleeve(c, p) * std::clamp((at + kStart) / (ends + kStart), 0.0f, 1.0f), c.begins.At(p) + kInside - at);
    return by > 0.0f ? p + c.begins.Way() * by : p;
  }
  static Vec3 Upward(const Cuff& c, Vec3 p) {
    const float by = Missing(c, p) - ByTheSleeve(c, p), begins = c.begins.At(p);
    constexpr float kOver = 0.08f;  // m that it is stretched over
    return by > 0.0f ? p - c.begins.Way() * (by * std::clamp(1.0f - (c.begins.Along(p) - begins) / kOver, 0.0f, 1.0f)) : p;
  }
  // What fills a gap ends just inside what begins there.
  static Vec3 Trimmed(const Cuff& c, Vec3 p) {
    constexpr float kWidest = 0.05f;  // m
    const float over = c.begins.Along(p) - c.begins.At(p) - kInside;
    if (over <= 0.0f) return p;
    const Vec3 off = c.begins.Off(p), on = p - off - c.begins.Way() * over;
    const float wide = Length(off);
    return on + off * (wide > kWidest ? kWidest / wide : 1.0f);
  }
  // Trousers go up to the top's hem and in under it, as wide as that lets them.
  Vec3 Tucked(Vec3 p, bool loose) const {
    if (hem_.None() || trousers_.None()) return p;
    constexpr float kBefore = 0.08f, kRoom = 0.94f, kLoose = 0.85f, kWider = 1.3f;  // before the hem, of its width, and of their own
    const float high = trousers_.At(p), hem = hem_.At(p), from = std::min(high - 0.15f, -0.12f);  // what is below that stays
    constexpr float kDrawn = 0.26f;  // m under their own edge that loose ones begin to be drawn in
    const float drawn = loose ? std::clamp((trousers_.Along(p) - high + kDrawn) / (kDrawn * 0.8f), 0.0f, 1.0f) : 0.0f;
    if (const float by = std::clamp(hem + kInside - high, 0.0f, kPulled); by > 0.0f) p.z += by * std::clamp((trousers_.Along(p) - from) / (high - from), 0.0f, 1.0f);
    // Further up under a long top they are as they were (Inside).
    // Under a short one they are pressed down to just inside it, or they would come through it at the back as somebody bends.
    constexpr float kShort = 0.0f, kPressed = 0.15f;  // m over the hips that its hem is, and what is left of how far they go up
    if (const float up = trousers_.Along(p) - hem - kInside; up > 0.0f && hem > kShort) p.z -= up * (1.0f - kPressed);
    const float over = trousers_.Along(p) - hem;
    const float in = std::max(drawn, std::clamp((over + kBefore) / kBefore, 0.0f, 1.0f)) * std::clamp(1.0f - (over - kInside) / kBefore, 0.0f, 1.0f);
    if (in <= 0.0f || hemWide_.None()) return p;
    const Vec3 off = trousers_.Off(p);
    const float wide = Length(off), most = std::max(hemWide_.At(p) * kRoom, 0.03f);
    if (wide > most) return p - off * ((1.0f - most / wide) * in);
    const float wider = trousersWide_.None() ? 1.0f : std::clamp(hemWide_.At(p) * kLoose / std::max(trousersWide_.At(p), 0.03f), 1.0f, kWider);
    return p + off * ((wider - 1.0f) * in);
  }
  std::vector<Cuff> cuffs_;
  std::set<u32> under_;
  Vec3 hips_;
  bool onlyLegs_ = false;
  Cover coat_ = Cover(Ring(hips_, {0, 0, 1}, 0.0f));
  Ring hem_, hemWide_, trousers_, trousersWide_;
};

// The edges where each rider's pieces were cut, or end by themselves, and how those of two riders are sewn together at a neck, a waist, a wrist or an ankle.
// It is by the edges themselves, wherever the pieces didn't come to lie over each other. On each side they are brought into one outline around the joint, however
// many corners that has. Between two outlines goes a shape in rows, which leaves the one the way its surface was going and comes into the other the same way.
// Its last row and the other outline are then joined corner by corner (Zip). It goes with the bones of both, more and more with those of the second.
// Where the one is under the other, such as trousers under a coat, the shape is folded back between them, as a lining. Nobody sees it while they stand straight,
// but they bend, and then there would be a gap.
class Seams {
public:
  explicit Seams(const Places& made) {
    const auto at = [&](BodyPart p) { return made[At(p)].offset; };
    const Vec3 up{0, 0, 1};
    // From what goes in (the first) towards what it goes into.
    seams_.push_back({Region::Head, Region::Top, Ring(at(BodyPart::Neck), up * -1.0f, 0.0f), {BodyPart::Neck, BodyPart::Chest, BodyPart::Head, BodyPart::LeftCollar, BodyPart::RightCollar}, -Length(at(BodyPart::Head) - at(BodyPart::Neck)) - 0.02f, 0.2f, 0.22f, 0.25f, BodyPart::Neck});
    seams_.push_back({Region::Legs, Region::Top, Ring(at(BodyPart::Hips), up, 0.0f), {BodyPart::Hips, BodyPart::LowerBack, BodyPart::Chest, BodyPart::LeftThigh, BodyPart::RightThigh}, -0.3f, 0.3f, 0.35f, 0.18f, BodyPart::Hips});
    for (const auto& c : kCuffs) {
      const float limb = Length(at(c.to) - at(c.from));
      seams_.push_back({c.end, c.sleeve, Ring(at(c.to), Unit(at(c.from) - at(c.to)), 0.0f), {c.from, c.to}, -0.06f, limb * 0.8f, 0.16f, 0.12f, c.to});
    }
  }

  // Every edge that only one of the triangles drawn has, and where cloth is folded over to its inner side.
  void Record(const Giver& giver, const Figure& out, const std::vector<size_t>& parts) {
    for (Seam& s : seams_) {
      if ((giver.Gives(s.in) || giver.Gives(s.into)) && !giver.NoteAt(s.at).sewn) s.sewn = false;
    }
    using Spot = std::array<i64, 3>;
    const auto spot = [&](u32 v) {
      const Vec3 p = out.vertices[v].position * 2000.0f;  // half a millimetre
      return Spot{std::llround(p.x), std::llround(p.y), std::llround(p.z)};
    };
    std::map<std::pair<Spot, Spot>, std::pair<int, Edge>> sides;
    std::map<const std::pair<int, Edge>*, Edge> others;  // the other side of a fold
    std::set<std::array<Spot, 3>> known;  // cloth can be there twice, once for each side of it
    for (const size_t part : parts) {
      const FigurePart& p = out.parts[part];
      bool again = false;
      for (u32 i = p.firstIndex; i < p.firstIndex + p.indexCount; ++i) {
        if ((i - p.firstIndex) % 3 == 0) {
          std::array<Spot, 3> triangle{spot(out.indices[i]), spot(out.indices[i + 1]), spot(out.indices[i + 2])};
          std::sort(triangle.begin(), triangle.end());
          again = !known.insert(triangle).second;
        }
        if (again) continue;
        const u32 a = out.indices[i], b = out.indices[(i - p.firstIndex) % 3 == 2 ? i - 2 : i + 1];
        const Spot at = spot(a), to = spot(b);
        if (at == to) continue;
        auto& side = sides[at < to ? std::pair(at, to) : std::pair(to, at)];
        const Edge edge{a, b, p.firstIndex + (i - p.firstIndex) / 3 * 3 + ((i - p.firstIndex) % 3 + 2) % 3, part};
        if (++side.first == 1) side.second = edge;
        else if (side.first == 2 && Folded(out, side.second, edge)) others[&side] = edge;
      }
    }
    for (const auto& [at, side] : sides) {
      const auto other = others.find(&side);
      if (side.first != 1 && (side.first != 2 || other == others.end())) continue;
      for (Seam& s : seams_) {
        const bool in = giver.Gives(s.in) && !giver.Gives(s.into), into = giver.Gives(s.into) && !giver.Gives(s.in);
        if ((in || into) && Near(s, out, side.second.a) && Near(s, out, side.second.b)) {
          // Of a fold the outer side.
          const auto wide = [&](const Edge& e) { return Length(s.around.Off(out.vertices[out.indices[e.c]].position)); };
          const Edge& e = side.first == 2 && wide(other->second) > wide(side.second) ? other->second : side.second;
          (in ? s.ins : s.intos).push_back({e.a, e.b, out.indices[e.c], e.part});
        }
      }
    }
  }

  void Stitch(const Meeting& meeting, Figure& out) const {
    for (const Seam& s : seams_) {
      if (s.sewn) Sew(s, meeting, out);
    }
  }

private:
  struct Edge {
    u32 a = 0, b = 0, c = 0;  // c is the third corner of its triangle
    size_t part = 0;
  };
  struct Seam {
    Region in, into;
    Ring around;
    std::vector<BodyPart> on;
    float least, most;  // m along it that edges count
    float wide;         // and around it
    float longest;      // m of a gap that is closed
    BodyPart at;
    bool sewn = true;
    std::vector<Edge> ins{}, intos{};
  };
  // Whether two triangles at one edge lie on each other. Their third corners are given as indices.
  static bool Folded(const Figure& out, const Edge& one, const Edge& other) {
    constexpr float kFlat = 0.6f;
    const Vec3 a = out.vertices[one.a].position, edge = Unit(out.vertices[one.b].position - a);
    const auto back = [&](const Edge& e) { const Vec3 to = out.vertices[out.indices[e.c]].position - a; return Unit(to - edge * Dot(to, edge)); };
    return Dot(back(one), back(other)) > kFlat;
  }
  static bool Near(const Seam& s, const Figure& out, u32 v) {
    const FigureVertex& skin = out.vertices[v];
    const float along = s.around.Along(skin.position);
    if (along < s.least || along > s.most || Length(s.around.Off(skin.position)) > s.wide) return false;
    float share = 0.0f;
    for (size_t b = 0; b < 3; ++b) share += std::find(s.on.begin(), s.on.end(), kJoints[skin.bones[b]].part) != s.on.end() ? skin.shares[b] : 0.0f;
    return share > 0.5f;
  }
  // A piece of an outline: the part of an edge that is the furthest one there. `from` and `to` are how far around the joint (0 to 1).
  struct Piece {
    Edge edge;
    float from = 0.0f, to = 0.0f;
  };
  using Outline = std::vector<Piece>;
  // A place on an outline: its skin, and which way the surface goes on past the edge.
  struct Place {
    float turn = 0.0f;
    FigureVertex skin;
    Vec3 on;
    Vec2 along;         // how the texture goes back from the edge,
    float deep = 0.0f;  // over so many m
    size_t part = 0;
  };

  static FigureVertex Mix(const FigureVertex& a, const FigureVertex& b, float t) {
    FigureVertex out{.position = a.position * (1.0f - t) + b.position * t, .normal = Unit(a.normal * (1.0f - t) + b.normal * t), .uv = {a.uv.x + (b.uv.x - a.uv.x) * t, a.uv.y + (b.uv.y - a.uv.y) * t}};
    std::array<std::pair<float, u8>, 6> pulls{};
    size_t count = 0;
    for (const auto& [v, much] : {std::pair{&a, 1.0f - t}, std::pair{&b, t}}) {
      for (size_t i = 0; i < 3; ++i) {
        const auto same = std::find_if(pulls.begin(), pulls.begin() + count, [&](const auto& p) { return p.second == v->bones[i]; });
        if (same == pulls.begin() + count) pulls[count++] = {v->shares[i] * much, v->bones[i]};
        else same->first += v->shares[i] * much;
      }
    }
    std::stable_sort(pulls.begin(), pulls.begin() + count, [](const auto& x, const auto& y) { return x.first > y.first; });
    const float sum = pulls[0].first + pulls[1].first + pulls[2].first;
    for (size_t i = 0; i < 3; ++i) out.bones[i] = pulls[i].second, out.shares[i] = sum > 0.0f ? pulls[i].first / sum : i == 0 ? 1.0f : 0.0f;
    return out;
  }
  // How far along the edge that side of the joint is, if it goes over it.
  static std::optional<float> Across(const Seam& s, const Figure& out, const Edge& e, Vec3 way) {
    const Vec3 across = Cross(s.around.Way(), way), a = s.around.Off(out.vertices[e.a].position), b = s.around.Off(out.vertices[e.b].position);
    const float p = Dot(a, across), q = Dot(b, across);
    if ((p > 0.0f) == (q > 0.0f)) return std::nullopt;
    const float part = p / (p - q);
    return Dot(a + (b - a) * part, way) > 0.0f ? std::optional(part) : std::nullopt;
  }
  // Only what goes some way around the joint is an end of a sleeve or a neck. What else has edges there, such as a strand of hair or a pocket, isn't.
  static std::vector<Edge> Around(const Seam& s, const Figure& out, const std::vector<Edge>& edges) {
    constexpr int kSides = 24, kEnough = 7;
    std::map<std::array<i64, 3>, size_t> spots;
    std::vector<size_t> set(edges.size() * 2);
    std::iota(set.begin(), set.end(), size_t{0});
    const auto root = [&](size_t i) {
      while (set[i] != i) i = set[i] = set[set[i]];
      return i;
    };
    const auto of = [&](u32 v) {
      const Vec3 p = out.vertices[v].position * 500.0f;  // 2 mm
      return spots.try_emplace({std::llround(p.x), std::llround(p.y), std::llround(p.z)}, spots.size()).first->second;
    };
    for (const Edge& e : edges) set[root(of(e.a))] = root(of(e.b));
    std::map<size_t, std::array<bool, kSides>> sides;
    for (const Edge& e : edges) {
      auto& had = sides[root(of(e.a))];
      for (int i = 0; i <= 8; ++i) {
        const float part = static_cast<float>(i) / 8.0f;
        had[static_cast<size_t>(s.around.Turned(out.vertices[e.a].position * (1.0f - part) + out.vertices[e.b].position * part) * kSides) % kSides] = true;
      }
    }
    std::vector<Edge> whole;
    for (const Edge& e : edges) {
      const auto& had = sides[root(of(e.a))];
      if (std::count(had.begin(), had.end(), true) >= kEnough) whole.push_back(e);
    }
    return whole;
  }
  // The outline of the edges on one side: all around, the furthest ones towards (1) or away from (-1) what they go into.
  // What goes in can be past the first edge there and still not under anything, as where something has an open back: then the next edge is the one, going by how
  // many it is past, as each is where the cloth begins or ends.
  static Outline OutlineOf(const Seam& s, const Figure& out, const std::vector<Edge>& all, float towards, const Outline& ins = {}) {
    const std::vector<Edge> edges = Around(s, out, all);
    std::vector<float> turns{0.0f, 1.0f};
    for (const Edge& e : edges) turns.push_back(s.around.Turned(out.vertices[e.a].position)), turns.push_back(s.around.Turned(out.vertices[e.b].position));
    std::sort(turns.begin(), turns.end());
    Outline outline;
    for (size_t i = 0; i + 1 < turns.size(); ++i) {
      if (turns[i + 1] - turns[i] < 0.0005f) continue;
      const Vec3 way = s.around.Towards((turns[i] + turns[i + 1]) * 0.5f);
      const Edge *best = nullptr, *next = nullptr;
      float furthest = -kNever, nearest = kNever;
      int past = 0;
      const std::optional<Place> in = ins.empty() ? std::nullopt : On(s, out, ins, (turns[i] + turns[i + 1]) * 0.5f);
      const float at = in ? s.around.Along(in->skin.position) : kNever;
      for (const Edge& e : edges) {
        const std::optional<float> part = Across(s, out, e, way);
        if (!part) continue;
        const float along = s.around.Along(out.vertices[e.a].position * (1.0f - *part) + out.vertices[e.b].position * *part);
        if (along * towards > furthest) furthest = along * towards, best = &e;
        if (along <= at) ++past;
        else if (along < nearest) nearest = along, next = &e;
      }
      if (past > 0 && past % 2 == 0 && next && nearest - at < s.longest) best = next;
      if (!best) continue;
      if (!outline.empty() && outline.back().edge.a == best->a && outline.back().edge.b == best->b && turns[i] - outline.back().to < 0.001f) outline.back().to = turns[i + 1];
      else outline.push_back({*best, turns[i], turns[i + 1]});
    }
    return outline;
  }
  static Place PlaceOn(const Seam& s, const Figure& out, const Piece& piece, float turn) {
    const Edge& e = piece.edge;
    const FigureVertex &a = out.vertices[e.a], &b = out.vertices[e.b], &c = out.vertices[e.c];
    // Right at the end of an edge the last bit can decide whether it still goes over it.
    std::optional<float> part = Across(s, out, e, s.around.Towards(turn));
    if (!part) {
      const auto off = [&](const FigureVertex& v) { const float by = std::abs(s.around.Turned(v.position) - turn); return std::min(by, 1.0f - by); };
      part = off(a) < off(b) ? 0.0f : 1.0f;
    }
    Place place{.turn = turn, .skin = Mix(a, b, *part), .part = e.part};
    const Vec3 edge = b.position - a.position;
    const float foot = std::clamp(Dot(c.position - a.position, edge) / std::max(Dot(edge, edge), 1e-8f), 0.0f, 1.0f);
    const Vec3 back = c.position - (a.position + edge * foot);
    const float deep = std::max(Length(back), 0.002f);
    place.on = back * (-1.0f / deep);
    place.along = {(c.uv.x - a.uv.x - (b.uv.x - a.uv.x) * foot) / deep, (c.uv.y - a.uv.y - (b.uv.y - a.uv.y) * foot) / deep};
    // No further back than the texture of that triangle goes.
    const float most = deep * 0.7f;
    place.along = {place.along.x * most, place.along.y * most};
    place.deep = most;
    return place;
  }
  // The outline there; in a break of it, such as a coat's open front, what is between its two ends.
  static std::optional<Place> On(const Seam& s, const Figure& out, const Outline& outline, float turn) {
    constexpr float kBreak = 0.25f;
    turn -= std::floor(turn);
    const auto next = std::find_if(outline.begin(), outline.end(), [&](const Piece& p) { return p.to >= turn; });
    if (next != outline.end() && next->from <= turn) return PlaceOn(s, out, *next, turn);
    if (outline.empty()) return std::nullopt;
    const Piece &after = next == outline.end() ? outline.front() : *next, &before = next == outline.begin() ? outline.back() : *std::prev(next);
    const float gap = after.from - before.to + (after.from < before.to ? 1.0f : 0.0f), in = turn - before.to + (turn < before.to ? 1.0f : 0.0f);
    if (gap > kBreak || gap <= 0.0f) return std::nullopt;
    const Place a = PlaceOn(s, out, before, before.to), b = PlaceOn(s, out, after, after.from);
    Place place = a;
    place.turn = turn, place.skin = Mix(a.skin, b.skin, in / gap), place.on = Unit(a.on + b.on);
    return place;
  }
  // What goes from the end of one piece to that of the other, at one side of the joint.
  struct Column {
    Place from, to;
    bool open = false;  // whether there is a gap, or else the one is under the other
    float Long() const { return Length(to.skin.position - from.skin.position); }
  };
  // Joins two rows of corners, of whatever number each has: of all ways to go along both to their ends, the one with the shortest edges between them.
  // It says for each triangle which corner of the first row and of the second it begins at, and whether it goes on along the second.
  struct Step {
    size_t i = 0, j = 0;
    bool second = false;
  };
  static std::vector<Step> Zip(const std::vector<Vec3>& a, const std::vector<Vec3>& b) {
    std::vector<Step> steps;
    if (a.empty() || b.empty()) return steps;
    const size_t wide = b.size();
    std::vector<float> cost(a.size() * wide, kNever * kNever);
    std::vector<bool> second(cost.size());
    for (size_t i = 0; i < a.size(); ++i) {
      for (size_t j = 0; j < wide; ++j) {
        const float first = i > 0 ? cost[(i - 1) * wide + j] : kNever * kNever, other = j > 0 ? cost[i * wide + j - 1] : kNever * kNever;
        second[i * wide + j] = other < first;
        cost[i * wide + j] = Length(a[i] - b[j]) + (i + j > 0 ? std::min(first, other) : 0.0f);
      }
    }
    for (size_t i = a.size() - 1, j = wide - 1; i + j > 0;) {
      const bool on = i == 0 || (j > 0 && second[i * wide + j]);
      (on ? j : i) -= 1;
      steps.push_back({i, j, on});
    }
    std::reverse(steps.begin(), steps.end());
    return steps;
  }

  using Colour = std::array<float, 3>;
  static Colour ColourAt(const Figure& out, size_t part, Vec2 uv) {
    const i32 t = out.parts[part].texture;
    if (t < 0) return {128.0f, 128.0f, 128.0f};
    const Image& image = out.textures[static_cast<size_t>(t)];
    const auto texel = [](float v, u32 n) { return std::min(static_cast<u32>((v - std::floor(v)) * static_cast<float>(n)), n - 1); };
    const size_t pixel = (size_t{texel(uv.y, image.height)} * image.width + texel(uv.x, image.width)) * 4;
    return {static_cast<float>(image.rgba[pixel]), static_cast<float>(image.rgba[pixel + 1]), static_cast<float>(image.rgba[pixel + 2])};
  }
  // Whether it could be somebody's skin, and not a red collar or a white shirt.
  static bool IsSkin(const Colour& c) {
    const float strong = (c[0] - c[2]) / std::max(c[0], 1.0f);
    return c[0] > 40.0f && c[0] > c[1] && c[1] > c[2] && strong > 0.22f && strong < 0.68f && c[1] > c[0] * 0.5f;
  }
  static void Sew(const Seam& s, const Meeting& meeting, Figure& out) {
    const Outline ins = OutlineOf(s, out, s.ins, 1.0f), intos = OutlineOf(s, out, s.intos, -1.0f, ins);
    // Ribs or straps don't go all around: nothing can be sewn to them.
    constexpr float kEnough = 0.45f;
    const auto around = [](const Outline& o) { return std::accumulate(o.begin(), o.end(), 0.0f, [](float sum, const Piece& p) { return sum + p.to - p.from; }); };
    if (ins.empty() || around(intos) < kEnough) return;
    std::map<size_t, std::vector<u32>> sewn;  // by the part that it goes on from
    Close(s, meeting, ins, intos, out, sewn);
    for (const auto& [part, indices] : sewn) {
      FigurePart to = out.parts[part];
      to.firstIndex = static_cast<u32>(out.indices.size()), to.indexCount = static_cast<u32>(indices.size());
      out.indices.insert(out.indices.end(), indices.begin(), indices.end());
      out.parts.push_back(to);
    }
  }
  static void Close(const Seam& s, const Meeting& meeting, const Outline& ins, const Outline& intos, Figure& out, std::map<size_t, std::vector<u32>>& sewn) {
    // All around, in parts small enough for a round shape. A run ends where there is no gap, or nothing to sew.
    constexpr float kWidth = 1.0f / 28.0f, kBreak = 0.06f;
    std::vector<std::vector<Column>> runs(1);
    const auto end = [&] {
      if (!runs.back().empty()) runs.emplace_back();
    };
    float last = ins.front().from;
    for (const Piece& piece : ins) {
      if (piece.from - last > kBreak) end();
      last = piece.to;
      const int parts = std::max(static_cast<int>(std::ceil((piece.to - piece.from) / kWidth)), 1);
      std::vector<Column> columns;
      for (int i = 0; i <= parts; ++i) {
        const float turn = piece.from + (piece.to - piece.from) * static_cast<float>(i) / static_cast<float>(parts);
        Column c{.from = PlaceOn(s, out, piece, turn)};
        const std::optional<Place> to = On(s, out, intos, turn);
        c.to = to.value_or(c.from), c.to.turn = turn;
        constexpr float kLongestLining = 0.35f;  // m
        c.open = to && s.around.Along(c.to.skin.position) > s.around.Along(c.from.skin.position);
        const bool there = to && c.Long() <= (c.open ? s.longest : kLongestLining);
        if (!there) c.to.turn = -1.0f;
        columns.push_back(c);
      }
      for (size_t i = 0; i < columns.size(); ++i) {
        if (columns[i].to.turn >= 0.0f) runs.back().push_back(columns[i]);
        else end();
      }
    }
    // The first and the last run are one if they meet.
    if (runs.back().empty()) runs.pop_back();
    if (runs.size() > 1 && runs.front().front().from.turn + 1.0f - runs.back().back().from.turn < kBreak) {
      for (Column c : runs.front()) c.from.turn += 1.0f, runs.back().push_back(c);
      runs.erase(runs.begin());
    } else if (runs.size() == 1 && runs[0].size() > 2 && runs[0].front().from.turn + 1.0f - runs[0].back().from.turn < kBreak) {
      Column c = runs[0].front();
      c.from.turn += 1.0f, runs[0].push_back(c);
    }
    for (std::vector<Column>& run : runs) {
      if (run.size() > 1) Fill(s, meeting, run, intos, out, sewn);
    }
  }
  static void Fill(const Seam& s, const Meeting& meeting, std::vector<Column>& run, const Outline& intos, Figure& out, std::map<size_t, std::vector<u32>>& sewn) {
    constexpr float kRow = 0.015f, kLeast = 0.35f;  // m between rows; and how much of the way it goes along the limb at each end
    constexpr int kMostRows = 8;
    // Which way it leaves and comes in, without a jump from one column to the next.
    for (int round = 0; round < 3; ++round) {
      const std::vector<Column> had = run;
      for (size_t i = 0; i < run.size(); ++i) {
        const Column &before = had[i > 0 ? i - 1 : 0], &after = had[std::min(i + 1, run.size() - 1)];
        run[i].from.on = Unit(before.from.on + had[i].from.on * 2.0f + after.from.on), run[i].to.on = Unit(before.to.on + had[i].to.on * 2.0f + after.to.on);
      }
    }
    float longest = 0.0f;
    for (Column& c : run) {
      longest = std::max(longest, c.Long());
      if (!c.open) continue;
      const auto forward = [&](Vec3 way) { return Unit(way + s.around.Way() * std::max(kLeast - Dot(way, s.around.Way()), 0.0f)); };
      c.from.on = forward(c.from.on), c.to.on = forward(c.to.on * -1.0f);
    }
    const int rows = std::clamp(static_cast<int>(std::ceil(longest / kRow)), 1, kMostRows);
    // A lining is of the cloth that it is on the inner side of, and what closes a gap goes on from what goes in there.
    const auto at = [&](const Column& c, float t, bool lining) {
      FigureVertex skin = Mix(c.from.skin, c.to.skin, t);
      const Vec3 straight = c.to.skin.position - c.from.skin.position;
      if (lining) {
        const float back = std::min(c.Long() / c.to.deep, 1.0f) * (1.0f - t);
        skin.uv = {c.to.skin.uv.x + c.to.along.x * back, c.to.skin.uv.y + c.to.along.y * back};
      }
      if (!c.open) {
        // The light is that of outer cloth: it is seen when they bend and it is stretched out between the two. In something wider than what comes out of it, such as
        // a large glove, it is the inner side that is seen.
        if (Length(s.around.Off(c.from.skin.position)) > Length(s.around.Off(c.to.skin.position))) skin.normal = Unit(Cross(Unit(straight), Cross(c.from.skin.normal, c.from.on)));
        skin.position = t <= 0.0f || t >= 1.0f ? skin.position : meeting.Under(s.in, s.into, s.on.front(), c.from.skin.position + straight * t);
        if (!lining) skin.uv = c.from.skin.uv;
        return skin;
      }
      const float t2 = t * t, t3 = t2 * t, far = c.Long();
      skin.position = c.from.skin.position * (2.0f * t3 - 3.0f * t2 + 1.0f) + c.from.on * (far * (t3 - 2.0f * t2 + t)) + c.to.skin.position * (3.0f * t2 - 2.0f * t3) + c.to.on * (far * (t3 - t2));
      if (t > 0.0f && t < 1.0f) skin.position = meeting.Under(s.in, s.into, s.on.front(), skin.position);
      const float back = std::min(far / c.from.deep, 1.0f) * t;
      if (!lining) skin.uv = {c.from.skin.uv.x + c.from.along.x * back, c.from.skin.uv.y + c.from.along.y * back};
      return skin;
    };
    const auto add = [&](const FigureVertex& v) {
      out.vertices.push_back(v);
      return static_cast<u32>(out.vertices.size() - 1);
    };
    // The other outline first, as that is read from the corners there are.
    std::vector<FigureVertex> other;
    const float begin = run.front().from.turn, finish = run.back().from.turn;
    std::vector<std::pair<float, FigureVertex>> corners;
    for (const Piece& p : intos) {
      for (const float more : {0.0f, 1.0f}) {
        for (const float turn : {p.from, p.to}) {
          if (turn + more > begin && turn + more < finish) corners.push_back({turn + more, PlaceOn(s, out, p, turn).skin});
        }
      }
    }
    std::stable_sort(corners.begin(), corners.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    other.push_back(run.front().to.skin);
    for (const auto& [turn, skin] : corners) {
      if (Length(skin.position - other.back().position) > 0.0005f) other.push_back(skin);
    }
    other.push_back(run.back().to.skin);
    // One rider's neck on another's bare shoulders: a picture of its own, that goes from the one skin to the other.
    constexpr u32 kPictureWide = 64, kPictureHigh = 32;
    std::optional<Image> skins;
    if (s.in == Region::Head && std::all_of(run.begin(), run.end(), [](const Column& c) { return c.open; })) {
      Colour from{}, to{};
      std::vector<Colour> ends;
      constexpr float kIn = 0.4f;  // of the way back from the edge, as that itself can be a line in the picture
      for (const Column& c : run) {
        const Colour a = ColourAt(out, c.from.part, {c.from.skin.uv.x + c.from.along.x * kIn, c.from.skin.uv.y + c.from.along.y * kIn}), b = ColourAt(out, c.to.part, {c.to.skin.uv.x + c.to.along.x * kIn, c.to.skin.uv.y + c.to.along.y * kIn});
        for (size_t k = 0; k < 3; ++k) from[k] += a[k] / static_cast<float>(run.size()), to[k] += b[k] / static_cast<float>(run.size());
        ends.push_back(b);
      }
      if (IsSkin(from) && IsSkin(to)) {
        skins = Image{};
        skins->width = kPictureWide, skins->height = kPictureHigh;
        skins->rgba.resize(size_t{kPictureWide} * kPictureHigh * 4);
        for (u32 y = 0; y < kPictureHigh; ++y) {
          const float t = static_cast<float>(y) / static_cast<float>(kPictureHigh - 1), soft = t * t * (3.0f - 2.0f * t);
          for (u32 x = 0; x < kPictureWide; ++x) {
            const float along = static_cast<float>(x) / static_cast<float>(kPictureWide - 1) * static_cast<float>(run.size() - 1);
            const size_t i = std::min(static_cast<size_t>(along), run.size() - 2);
            const float part = along - static_cast<float>(i);
            const Vec2 a = at(run[i], t, false).uv, b = at(run[i + 1], t, false).uv;
            const bool same = run[i].from.part == run[i + 1].from.part;
            const Colour near = ColourAt(out, run[i].from.part, same ? Vec2{a.x + (b.x - a.x) * part, a.y + (b.y - a.y) * part} : a);
            for (size_t k = 0; k < 3; ++k) {
              const float far = ends[i][k] + (ends[i + 1][k] - ends[i][k]) * part;
              // What the neck has of its own goes over into the colour of the shoulders, half of it evened out on the way.
              const float neck = near[k] + (from[k] - near[k]) * std::min(t * 2.0f, 1.0f) * 0.7f;
              skins->rgba[(size_t{y} * kPictureWide + x) * 4 + k] = static_cast<u8>(std::clamp(neck + (far - neck) * soft, 0.0f, 255.0f));
            }
            skins->rgba[(size_t{y} * kPictureWide + x) * 4 + 3] = 255;
          }
        }
      }
    }
    const auto onSkins = [&](size_t column, float t) {
      const float x = static_cast<float>(column) / static_cast<float>(run.size() - 1);
      return Vec2{(0.5f + x * static_cast<float>(kPictureWide - 1)) / static_cast<float>(kPictureWide), (0.5f + t * static_cast<float>(kPictureHigh - 1)) / static_cast<float>(kPictureHigh)};
    };
    std::vector<u32> skin;  // what is drawn with it
    // Each corner once for either cloth, as those have textures of their own.
    using Row = std::array<std::vector<u32>, 2>;
    const auto rowAt = [&](float t) {
      Row row;
      for (const bool lining : {false, true}) {
        for (size_t i = 0; i < run.size(); ++i) {
          FigureVertex v = at(run[i], t, lining);
          if (skins) v.uv = onSkins(i, t);
          row[lining].push_back(add(v));
        }
      }
      return row;
    };
    const auto lining = [&](size_t i) { return !run[i].open && !run[std::min(i + 1, run.size() - 1)].open; };
    const auto part = [&](size_t i) { return lining(i) ? run[i].to.part : run[i].from.part; };
    Row row = rowAt(0.0f);
    for (int r = 1; r < rows; ++r) {
      const Row next = rowAt(static_cast<float>(r) / static_cast<float>(rows));
      for (size_t i = 0; i + 1 < run.size(); ++i) {
        const std::vector<u32>&had = row[lining(i)], &has = next[lining(i)];
        for (const u32 v : {had[i], had[i + 1], has[i], has[i], had[i + 1], has[i + 1]}) (skins ? skin : sewn[part(i)]).push_back(v);
      }
      row = next;
    }
    std::vector<Vec3> a, b;
    for (const u32 v : row[0]) a.push_back(out.vertices[v].position);
    for (const FigureVertex& v : other) b.push_back(v.position);
    for (const Step& step : Zip(a, b)) {
      const Column& c = run[step.i];
      const auto corner = [&](size_t j) {
        FigureVertex v = other[j];
        v.uv = skins ? onSkins(step.i, 1.0f) : at(c, 1.0f, lining(step.i)).uv;
        return add(v);
      };
      std::vector<u32>& to = skins ? skin : sewn[part(step.i)];
      const std::vector<u32>& had = row[lining(step.i)];
      if (step.second) to.insert(to.end(), {had[step.i], corner(step.j), corner(step.j + 1)});
      else to.insert(to.end(), {had[step.i], had[step.i + 1], corner(step.j)});
    }
    if (skins) {
      FigurePart to = out.parts[run.front().from.part];
      to.firstIndex = static_cast<u32>(out.indices.size()), to.indexCount = static_cast<u32>(skin.size());
      to.texture = static_cast<i32>(out.textures.size());
      out.textures.push_back(std::move(*skins));
      out.indices.insert(out.indices.end(), skin.begin(), skin.end());
      out.parts.push_back(to);
    }
  }
  std::vector<Seam> seams_;
};

// What somebody gives has openings where the rest of them was: a coat without its trousers, or a jersey that a beard hung over. Whatever it is sewn to, each is
// closed by itself too, a little further in, so that nobody ever looks into somebody hollow.
class Openings {
public:
  Openings(const Figure& out, const std::vector<size_t>& parts) : out_(out), cloth_(out.vertices.size()) {
    std::set<std::array<Spot, 3>> known;  // cloth can be there twice, once for each side of it
    for (const size_t part : parts) {
      const FigurePart& p = out.parts[part];
      if (p.seeThrough) continue;
      for (u32 i = p.firstIndex; i + 2 < p.firstIndex + p.indexCount; i += 3) {
        const std::array<u32, 3> corner{out.indices[i], out.indices[i + 1], out.indices[i + 2]};
        const std::array<Spot, 3> at{SpotOf(corner[0]), SpotOf(corner[1]), SpotOf(corner[2])};
        std::array<Spot, 3> triangle = at;
        std::sort(triangle.begin(), triangle.end());
        if (triangle[0] == triangle[1] || triangle[1] == triangle[2] || !known.insert(triangle).second) continue;
        for (size_t c = 0; c < 3; ++c) {
          const size_t to = (c + 1) % 3;
          cloth_.Join(IdOf(at[0]), IdOf(at[c]));
          Side& side = sides_[at[c] < at[to] ? std::pair(at[c], at[to]) : std::pair(at[to], at[c])];
          ++side.triangles, side.a = corner[c], side.b = corner[to], side.c = corner[(c + 2) % 3], side.part = part;
        }
        areas_[IdOf(at[0])] += Length(Cross(out.vertices[corner[1]].position - out.vertices[corner[0]].position, out.vertices[corner[2]].position - out.vertices[corner[0]].position));
      }
    }
    for (const auto& [id, area] : areas_) cloths_[cloth_.Of(id)] += area;
  }

  // `gone`: whether something that isn't given was at a vertex.
  template <class Gone>
  void Close(Figure& out, const Gone& gone) {
    std::map<Spot, std::vector<const Side*>> at;
    for (const auto& [ends, side] : sides_) {
      if (side.triangles == 1) at[ends.first].push_back(&side), at[ends.second].push_back(&side);
    }
    std::set<const Side*> done;
    std::map<size_t, std::vector<u32>> added;
    for (const auto& [ends, side] : sides_) {
      if (side.triangles != 1 || done.contains(&side)) continue;
      // Along the edge until it comes back.
      std::vector<Step> way;
      Spot from = SpotOf(side.a);
      const Spot start = from;
      for (const Side* on = &side; on;) {
        done.insert(on);
        const bool forward = SpotOf(on->a) == from;
        way.push_back({on, forward ? on->a : on->b, forward ? on->b : on->a});
        from = SpotOf(way.back().to);
        if (from == start) break;
        const auto& next = at[from];
        const auto found = std::find_if(next.begin(), next.end(), [&](const Side* s) { return !done.contains(s); });
        on = found == next.end() ? nullptr : *found;
      }
      if (from == start) Plug(way, gone, out, added);
    }
    for (const auto& [part, indices] : added) {
      FigurePart to = out.parts[part];
      to.firstIndex = static_cast<u32>(out.indices.size()), to.indexCount = static_cast<u32>(indices.size());
      out.indices.insert(out.indices.end(), indices.begin(), indices.end());
      out.parts.push_back(to);
    }
  }

private:
  using Spot = std::array<i64, 3>;
  struct Side {
    int triangles = 0;
    u32 a = 0, b = 0, c = 0;  // c is the third corner of its triangle
    size_t part = 0;
  };
  struct Step {
    const Side* side;
    u32 from, to;
  };
  Spot SpotOf(u32 v) const {
    const Vec3 p = out_.vertices[v].position * 1000.0f;  // a millimetre
    return {std::llround(p.x), std::llround(p.y), std::llround(p.z)};
  }
  u32 IdOf(const Spot& spot) { return ids_.try_emplace(spot, static_cast<u32>(ids_.size())).first->second; }

  struct Shade {
    Vec2 uv;
    size_t part = 0;
    float size = 0.0f;
    std::array<float, 3> colour{};
  };
  // Of the triangles of that cloth that are near, the one whose colour is the least away from all the others'.
  Shade Usual(const Figure& out, const std::vector<Step>& way, Vec3 middle, float around) {
    std::vector<Shade> all;
    const u32 cloth = cloth_.Of(IdOf(SpotOf(way.front().from)));
    for (const auto& [ends, side] : sides_) {
      const FigureVertex &a = out.vertices[side.a], &b = out.vertices[side.b], &c = out.vertices[side.c];
      const Vec3 at = (a.position + b.position + c.position) * (1.0f / 3.0f);
      if (cloth_.Of(IdOf(SpotOf(side.a))) != cloth || Length(at - middle) > around * 0.5f) continue;
      Shade s{.uv = {(a.uv.x + b.uv.x + c.uv.x) / 3.0f, (a.uv.y + b.uv.y + c.uv.y) / 3.0f}, .part = side.part, .size = Length(Cross(b.position - a.position, c.position - a.position))};
      if (const i32 t = out.parts[side.part].texture; t >= 0) {
        const Image& image = out.textures[static_cast<size_t>(t)];
        const auto texel = [](float v, u32 n) { return std::min(static_cast<u32>((v - std::floor(v)) * static_cast<float>(n)), n - 1); };
        const size_t pixel = (size_t{texel(s.uv.y, image.height)} * image.width + texel(s.uv.x, image.width)) * 4;
        for (size_t k = 0; k < 3; ++k) s.colour[k] = image.rgba[pixel + k];
      }
      all.push_back(s);
    }
    constexpr size_t kEnough = 300;
    const size_t every = all.size() / kEnough + 1;
    Shade best{.part = way.front().side->part};
    float least = std::numeric_limits<float>::max();
    for (size_t i = 0; i < all.size(); i += every) {
      float away = 0.0f;
      for (size_t j = 0; j < all.size(); j += every) {
        for (size_t k = 0; k < 3; ++k) away += std::abs(all[i].colour[k] - all[j].colour[k]) * all[j].size;
      }
      if (away < least) least = away, best = all[i];
    }
    return best;
  }

  template <class Gone>
  void Plug(const std::vector<Step>& way, const Gone& gone, Figure& out, std::map<size_t, std::vector<u32>>& added) {
    constexpr float kLeast = 0.15f, kDeep = 0.03f, kCloth = 1.8f;  // m around; m; and how much more cloth there has to be than what would close it
    float around = 0.0f, missing = 0.0f, area = 0.0f;
    Vec3 middle, on, normal;
    std::array<float, std::size(kJoints)> pulls{};
    for (const Step& s : way) {
      const FigureVertex &a = out.vertices[s.from], &b = out.vertices[s.to];
      const Vec3 edge = b.position - a.position, back = out.vertices[s.side->c].position - a.position;
      const float length = Length(edge);
      around += length, missing += gone(s.from) ? length : 0.0f;
      middle = middle + (a.position + b.position) * (length * 0.5f), normal = normal + (a.normal + b.normal) * (length * 0.5f);
      on = on - Unit(back - edge * (Dot(back, edge) / std::max(length * length, 1e-8f))) * length;
      for (size_t i = 0; i < 3; ++i) pulls[a.bones[i]] += a.shares[i] * length;
    }
    if (around < kLeast || missing < around * 0.5f) return;
    middle = middle * (1.0f / around);
    for (const Step& s : way) area += Length(Cross(out.vertices[s.from].position - middle, out.vertices[s.to].position - middle));
    // A strand of hair or a strap has an edge all around, and nothing in it.
    if (cloths_[cloth_.Of(IdOf(SpotOf(way.front().from)))] < area * kCloth) return;
    // Further in than any of its edge, for one that is lower on one side; a hole in the middle of a garment is closed as it is.
    float deep = kDeep;
    if (constexpr float kEnd = 0.4f; Length(on) > around * kEnd) {
      for (const Step& s : way) deep = std::max(deep, Dot(out.vertices[s.from].position - middle, Unit(on)) * -1.0f + kDeep);
    }
    FigureVertex centre{.position = middle - Unit(on) * (Length(on) > around * 0.1f ? deep : 0.0f), .normal = Unit(on + normal)};
    float sum = 0.0f;
    for (size_t b = 0; b < 3; ++b) {
      const auto most = std::max_element(pulls.begin(), pulls.end());
      centre.bones[b] = static_cast<u8>(most - pulls.begin()), centre.shares[b] = *most, sum += *most;
      *most = 0.0f;
    }
    for (float& share : centre.shares) share /= sum;
    // In one colour, as any picture would be drawn out into streaks: the most usual one of the cloth around it.
    const Shade shade = Usual(out, way, middle, around);
    centre.uv = shade.uv;
    std::vector<u32>& to = added[shade.part];
    for (const Step& s : way) {
      for (const u32 v : {s.from, s.to}) {
        FigureVertex skin = out.vertices[v];
        skin.normal = Unit(skin.normal * 0.3f + centre.normal), skin.uv = centre.uv;
        out.vertices.push_back(skin), to.push_back(static_cast<u32>(out.vertices.size() - 1));
      }
      out.vertices.push_back(centre), to.push_back(static_cast<u32>(out.vertices.size() - 1));
    }
  }

  const Figure& out_;
  std::map<Spot, u32> ids_;
  std::map<std::pair<Spot, Spot>, Side> sides_;
  std::map<u32, float> areas_, cloths_;
  Pieces cloth_;
};

void AddPieces(const Fitted& f, const Meeting& meeting, Waist& waist, Figure& out, Seams& seams) {
  std::vector<size_t> drawn;  // parts of `out`
  const Giver& giver = f.giver;
  const Figure& from = f.from;
  std::vector<float> share(from.vertices.size());
  for (size_t i = 0; i < share.size(); ++i) {
    for (size_t r = 0; r < kRegions; ++r) share[i] += giver.gives[r] ? f.regions[i][r] : 0.0f;
  }
  const bool hangs = giver.Gives(Region::Top) && !giver.Gives(Region::Legs);
  std::vector<i64> moved(from.vertices.size(), -1);
  // Where they had something that isn't taken over from them.
  constexpr float kNear = 0.06f;  // m
  const auto cell = [&](Vec3 p) { return std::array<int, 3>{static_cast<int>(std::floor(p.x / kNear)), static_cast<int>(std::floor(p.y / kNear)), static_cast<int>(std::floor(p.z / kNear))}; };
  std::set<std::array<int, 3>> left;
  const auto leave = [&](const u32* corner) {
    const Vec3 a = f.at[corner[0]], b = f.at[corner[1]], c = f.at[corner[2]];
    for (const Vec3 p : {a, b, c, (a + b) * 0.5f, (b + c) * 0.5f, (c + a) * 0.5f}) left.insert(cell(p));
  };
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
      const bool reaches = hangs && std::any_of(corner, corner + 3, [&](u32 c) { return share[c] + f.regions[c][static_cast<size_t>(Region::Legs)] > 0.9f && waist.Over(f.at[c], 0.03f) && meeting.Bare(f.at[c]); });
      if (!part.underfoot && share[corner[0]] + share[corner[1]] + share[corner[2]] < kStays * 3.0f && !reaches && !meeting.Fills(f, corner)) {
        leave(corner);
        continue;
      }
      if (!part.underfoot && meeting.Hidden(f, corner)) {
        leave(corner);
        continue;
      }
      for (size_t c = 0; c < 3; ++c) {
        i64& at = moved[corner[c]];
        if (at < 0) {
          at = static_cast<i64>(out.vertices.size());
          const FigureVertex& v = from.vertices[corner[c]];
          FigureVertex skin{.uv = v.uv, .shares = v.shares};
          for (size_t b = 0; b < 3; ++b) {
            const BodyPart on = f.parts[v.bones[b]];
            // Bones are in the order of kJoints.
            skin.bones[b] = static_cast<u8>(std::find_if(std::begin(kJoints), std::end(kJoints), [&](const Joint& j) { return j.part == on; }) - std::begin(kJoints));
            if (v.shares[b] > 0.0f) skin.normal = skin.normal + (on == BodyPart::Board ? v.normal : f.fits[At(on)].swing(v.normal)) * v.shares[b];
          }
          skin.position = f.at[corner[c]];
          if (!part.underfoot) {
            // What is past a cut goes under the other piece, unless that one doesn't come up to there.
            const float past = meeting.IsFiller(f, corner[c]) || (hangs && waist.Over(skin.position, 0.0f)) ? 0.0f : 1.0f - share[corner[c]];
            if (const float under = std::max(past, meeting.Under(f, corner[c])); under > 0.01f) skin.position = f.At(v, 1.0f - kUnder * under);
            skin.position = meeting.Inside(f, corner[c], meeting.Place(f, corner[c], skin.position));
            if (giver.Gives(Region::Legs) && f.Is(corner[c], Region::Legs)) waist.Add(skin.position);
          }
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
    if (!part.underfoot) drawn.push_back(out.parts.size() - 1);
  }
  seams.Record(giver, out, drawn);
  std::map<u32, u32> origin;
  for (u32 v = 0; v < moved.size(); ++v) {
    if (moved[v] >= 0) origin[static_cast<u32>(moved[v])] = v;
  }
  constexpr BodyPart kEnds[] = {BodyPart::Neck, BodyPart::Hips, BodyPart::LeftHand, BodyPart::RightHand, BodyPart::LeftFoot, BodyPart::RightFoot};
  Openings(out, drawn).Close(out, [&](u32 v) {
    const auto away = [&](BodyPart end) { return Length(f.at[origin.at(v)] - f.fits[At(end)].to); };
    if (!giver.NoteAt(*std::min_element(std::begin(kEnds), std::end(kEnds), [&](BodyPart a, BodyPart b) { return away(a) < away(b); })).closed) return false;
    const std::array<int, 3> at = cell(f.at[origin.at(v)]);
    for (int i = 0; i < 27; ++i) {
      if (left.contains({at[0] + i % 3 - 1, at[1] + i / 3 % 3 - 1, at[2] + i / 9 - 1})) return true;
    }
    return false;
  });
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
    (key == "base" ? out.base : out.regions[static_cast<size_t>(region - kRegionKeys.begin())]) = Recipe::From{*id, *outfit};
  }
  return !out.base.id.empty();
}

std::string VoiceOf(const std::string& characterId, std::string_view outfit) {
  Recipe recipe;
  return ContentGame(characterId) == kMadeGame && ReadRecipe(outfit, recipe) ? recipe.base.id : characterId;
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
  const Places made = PlacesOf(base);
  out = {};
  out.name = base.name;
  out.otherBoard = base.otherBoard, out.boardType = base.boardType;
  out.anatomy.size = base.anatomy.size;
  out.anatomy.goofy = base.anatomy.goofy;
  out.anatomy.stance = StanceOf(base);
  const auto ankles = [](const Character& c) { return PlacesOf(c)[At(BodyPart::LeftFoot)].offset.z - StanceOf(c).sole; };
  std::vector<Placement> into;
  for (const Joint& j : kJoints) {
    const auto parent = std::find_if(std::begin(kJoints), std::end(kJoints), [&](const Joint& p) { return p.part == j.parent; });
    out.anatomy.bones.push_back({j.part, parent == std::end(kJoints) ? -1 : static_cast<i32>(parent - std::begin(kJoints))});
    // The base's own numbers, not worked out again: the last bit of them already makes another ride of it.
    const auto bone = std::find_if(base.anatomy.bones.begin(), base.anatomy.bones.end(), [&](const Anatomy::Bone& b) { return b.part == j.part; });
    into.push_back(base.figure.intoBones[static_cast<size_t>(bone - base.anatomy.bones.begin())]);
  }
  // Whose trousers they are comes first, for the others to reach down to them.
  std::stable_partition(givers.begin(), givers.end(), [](const Giver& g) { return g.gives[static_cast<size_t>(Region::Legs)]; });
  size_t levels = 0;
  for (const Giver& g : givers) levels = std::max(levels, g.who->simpler.size());
  for (size_t level = 0; level <= levels; ++level) {
    Figure& figure = level == 0 ? out.figure : out.simpler.emplace_back();
    figure.intoBones = into;
    Waist waist(made[At(BodyPart::Hips)].offset);
    std::vector<Fitted> fitted;
    Meeting meeting(made);
    for (const Giver& g : givers) {
      const std::vector<Figure>& simpler = g.who->simpler;
      fitted.emplace_back(g, level == 0 || simpler.empty() ? g.who->figure : simpler[std::min(level, simpler.size()) - 1], made, recipe.build, Ratio(ankles(base), ankles(*g.who)));
    }
    // Whose head, hands or feet are part of what they are on, such as a robot's, has none to give: then those stay with that.
    for (const auto& [end, with] : {std::pair{Region::Head, Region::Top}, std::pair{Region::Hands, Region::Top}, std::pair{Region::Feet, Region::Legs}}) {
      const auto gives = [&](Region r) { return static_cast<size_t>(std::find_if(givers.begin(), givers.end(), [&](const Giver& g) { return g.Gives(r); }) - givers.begin()); };
      const size_t whose = gives(end), other = gives(with);
      if (level == 0 && whose != other && !fitted[whose].Has(end)) givers[whose].gives[static_cast<size_t>(end)] = false, givers[other].gives[static_cast<size_t>(end)] = true;
    }
    meeting.Measure(fitted);
    for (const Fitted& f : fitted) meeting.UnderTop(f);
    Seams seams(made);
    for (const Fitted& f : fitted) AddPieces(f, meeting, waist, figure, seams);
    seams.Stitch(meeting, figure);
    if (!ValidFigure(figure, error)) return false;
  }
  return ValidAnatomy(out.anatomy, out.figure, error);
}

namespace {

// How they stand in menus is their base's: only a Standing of here looks into this, as no game has moves for them.
class MadeMoves final : public Moves {
public:
  MadeMoves(std::shared_ptr<const Content> content, std::shared_ptr<const Character> base) : content_(std::move(content)), base_(std::move(base)) {}
  const char* GameId() const override { return kMadeGame; }
  const Content& Game() const { return *content_; }
  const Character& Base() const { return *base_; }

private:
  std::shared_ptr<const Content> content_;
  std::shared_ptr<const Character> base_;
};

// Stands as the base does in their game's menus: each part goes with theirs, as the skeleton is the same. The light is that game's too, so whoever draws them by it repaints them
// to that game's Content::PaintWhite first: it can be more than full, so it can't be dimmed in place of that.
class MadeStanding final : public Standing {
public:
  MadeStanding(std::unique_ptr<Standing> base, const MadeMoves& moves, const Character& made)
      : base_(std::move(base)), who_(moves.Base().id) {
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
      bones_[part] = best, into_[part] = into[best];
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
    state_ = {.light = from.light, .rim = from.rim, .camera = from.camera};
    for (const Joint& j : kJoints) {
      const size_t part = At(j.part);
      state_.bones.push_back(bones_[part] < from.bones.size() ? Combine(Combine(made_[part], into_[part]), from.bones[bones_[part]]) : made_[part]);
    }
    state_.head = from.head;
  }

  std::unique_ptr<Standing> base_;
  std::string who_;
  std::array<size_t, kParts> bones_{};
  std::array<Placement, kParts> into_{};
  Places made_{};
  State state_;
  std::vector<Image> none_;
};

}  // namespace

bool LoadMade(const Recipe& recipe, const std::vector<BoardGame>& games, Character& out, std::string* error) {
  const auto game = [&](const std::string& id) {
    const auto found = std::find_if(games.begin(), games.end(), [&](const BoardGame& g) { return g.content && ContentGame(id) == g.content->GameId(); });
    return found == games.end() ? nullptr : found->content.get();
  };
  // Where the game of the body isn't here, whoever gives them the first piece that is here lends it, or else somebody of a game that is.
  // A party's players then all see somebody, with as much of who was made as there can be.
  Recipe::From body = recipe.base;
  for (size_t i = 0; i < kRegions && !game(body.id); ++i) {
    if (game(recipe.regions[i].id)) body = recipe.regions[i];
  }
  if (!game(body.id)) {
    const auto any = std::find_if(games.begin(), games.end(), [](const BoardGame& g) { return g.content != nullptr; });
    if (any == games.end()) {
      if (error) *error = "none of the games is installed";
      return false;
    }
    body = {std::string(any->content->GameId()) + "/", {}};  // whom that has for who picked nobody
  }
  std::vector<std::pair<Recipe::From, std::shared_ptr<Character>>> loaded;
  const auto load = [&](const Recipe::From& who, std::string* why) -> const Character* {
    for (const auto& [from, character] : loaded) {
      if (from == who) return character.get();
    }
    const Content* content = game(who.id);
    auto character = std::make_shared<Character>();
    if (!content || !content->LoadCharacter(who.id.ends_with("/") ? std::string() : who.id, who.outfit, *character, why)) return nullptr;
    RideOtherBoard(*content, *character);
    character->otherBoard.clear();  // it is in their figure now
    Repaint(character->figure, content->PaintWhite(), kMadeWhite);
    for (Figure& figure : character->simpler) Repaint(figure, content->PaintWhite(), kMadeWhite);
    return loaded.emplace_back(who, std::move(character)).second.get();
  };
  const Character* base = load(body, error);
  if (!base) return false;
  // A piece of a game that isn't here is the base's.
  std::array<const Character*, kRegions> from{};
  for (size_t i = 0; i < kRegions; ++i) from[i] = load(recipe.Of(static_cast<Region>(i)), nullptr);
  if (!MakeCharacter(recipe, *base, from, out, error)) return false;
  out.wears = recipe.base.outfit;
  out.as = recipe.base.id;  // also where a stand-in lends the body, so that they ride and sound the same everywhere
  const auto of = std::find_if(games.begin(), games.end(), [&](const BoardGame& g) { return g.content && ContentGame(body.id) == g.content->GameId(); });
  out.moves = std::make_shared<MadeMoves>(of->content, loaded.front().second);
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
