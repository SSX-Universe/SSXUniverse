#pragma once

#include "ssx/core/types.h"
#include "ssx/online/areas.h"
#include "ssx/online/course_motion.h"
#include "ssx/online/placement.h"
#include "ssx/online/things.h"
#include "ssx/online/vec3.h"

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <unordered_map>
#include <vector>

namespace ssx::online {

// What can be ridden on. A style of play decides how each feels.
enum class GroundKind : u8 {
  PackedSnow, LooseSnow, Powder, DeepPowder, Ice, Water, Slush, Rock, Gravel, Wood, Metal, Glass, Sand,
  OffTrack,  // deep snow beside the course, to be stopped by
  BlackIce, Grass, Pavement, Concrete,
  Hazard,    // rock to crash on
  Count
};

// A curved piece of ground.
struct GroundPatch {
  // The place at u and v, both 0 to 1: for k from 0 to 3, p[k] = ((c[4k] u + c[4k+1]) u + c[4k+2]) u + c[4k+3], and the
  // place is ((p[0] v + p[1]) v + p[2]) v + p[3].
  std::array<Vec3, 16> c;
  GroundKind kind = GroundKind::PackedSnow;
  bool resets = false;   // whoever touches it is put back on the course
  bool landing = false;  // riders in the air turn to meet it
  bool boosts = false;   // it speeds riders up
  bool lip = false;      // the edge of a halfpipe, to take off from
  bool halfpipe = false;  // part of a course that is all halfpipe
  bool slide = false;     // hard ground made to be shot down on, such as a metal chute: next to nothing slows riders there
  i32 known = -1;         // what the course's own game calls it, for a style of that game
  // How much of the sun gets to it, 255 for all: in four by four spots, u first.
  std::array<u8, 16> sun{255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255};
  // The colour it has in that light, in the same spots: what is thrown up from it looks the same. 255 is white.
  std::array<std::array<u8, 3>, 16> colour = [] {
    std::array<std::array<u8, 3>, 16> white;
    white.fill({255, 255, 255});
    return white;
  }();
};

struct Ball {
  Vec3 centre;
  float radius = 0.0f;
};

// What something solid is made of, in its own space: triangles, or balls, or with neither of them the box around it.
struct SolidShape {
  std::vector<Vec3> points;
  std::vector<std::array<u32, 3>> faces;  // in `points`, counter-clockwise from outside
  std::vector<Ball> balls;
  bool bothSides = false;  // the triangles are as hard from behind
  bool frontOnly = false;  // riders only run into triangles whose front their middle is at, as some games have it for everything
  bool byRails = false;    // rails pass so close to such things that riders brush against them, which is no crash
  Vec3 low, high;          // the box around all of it
};

// Something solid that stands on the course: to ride on, or to bump into.
struct CourseSolid {
  u32 shape = 0;  // in Course::solidShapes
  Placement place;
  float size = 1.0f;
  i32 motion = -1;      // in Course::motions: it moves along, and `place` is inside that
  bool ridden = false;  // it counts as ground
  bool landing = false;  // and riders in the air turn to meet it
  bool slide = false;    // as GroundPatch::slide
  GroundKind kind = GroundKind::PackedSnow;
  float bounce = 0.0f;  // how much of the speed against it comes back, 0 to 1
  i32 thing = -1;       // in Course::things, for part of one
  bool loose = false;   // moved with Ground::Put
  u32 piece = 0;        // which of the thing's
  bool passes = false;  // nobody bumps into it: being in it sets something off
  i32 known = -1;       // what the course's own game calls it (CourseLife)
};

// A rail to slide along: one of Course::paths.
struct CourseRail {
  i32 path = -1;
  GroundKind kind = GroundKind::Metal;
  bool slippery = false;  // harder to keep in the middle of
  i32 known = -1;         // what the course's own game calls it (CourseLife)
  bool on = true;         // there until something changes it (Ground::SetRail)
  float reach = 0.0f;     // how far from any part of a board it may be for its game to put them on it, in metres; 0: not said
};

struct RailHit {
  Vec3 place;      // on the rail
  Vec3 direction;  // along it there, unit length
  u32 rail = 0;    // which one, for Ground::Rail
};

struct GroundHit {
  Vec3 place;
  Vec3 normal;         // unit length
  float along = 0.0f;  // how far along the line, 0 to 1
  u32 patch = 0;       // which piece of the ground, for Ground::Patch
  Vec3 velocity;       // of what was hit, m/s
  float u = 0.5f, v = 0.5f;  // where on the patch
  i32 solid = -1;      // for Ground::Solid, if it is something solid
};

// Where a body is inside something.
struct Touch {
  Vec3 place;
  Vec3 normal;         // the way out, unit length
  float depth = 0.0f;  // and how far that is
  u32 patch = 0;       // for Ground::Patch, if it is ground
  float bounce = 0.0f;
  Vec3 velocity;       // of what is touched, m/s
  i32 solid = -1;      // for Ground::Solid, if it is something solid
};

// A body as balls: the first holds all the others, and is looked at first.
struct Body {
  Ball around;
  std::span<const Ball> balls;
  bool rider = false;  // see SolidShape::frontOnly
  bool deep = false;   // its balls are in it however far behind a triangle they are, for things that push whoever is in them
};

// A course's ground and the solid things on it, made to be asked where a line or a body meets them. Safe to ask from
// several threads while nobody calls MoveTo or Put.
class Ground {
public:
  Ground() = default;
  explicit Ground(std::span<const GroundPatch> patches, std::span<const SolidShape> shapes = {}, std::span<const CourseSolid> solids = {},
                  std::span<const CourseMotion> motions = {}, std::span<const CoursePath> paths = {}, std::span<const CourseRail> rails = {});

  void SetWind(CourseAreas<CourseWind> wind) { wind_ = std::move(wind); }
  const CourseWind* WindAt(Vec3 place) const { return wind_.At(place); }  // null where none ever blows

  void SetDetails(std::shared_ptr<const CourseDetails> details) { details_ = std::move(details); }
  const CourseDetails* Details() const { return details_.get(); }  // may be null

  // Puts what moves where it is at that time on the course. `step` (seconds) is how long it is until the next time.
  void MoveTo(double time, double step);
  size_t Moving() const { return moving_; }
  // Puts a loose solid somewhere, or takes it away. One that moves by itself goes only where it is put from then on.
  void Put(u32 solid, bool there, const Placement& place);
  size_t SolidCount() const { return solids_.size(); }
  const CourseSolid& Solid(i32 index) const { return solids_[static_cast<size_t>(index)].from; }

  // What a piece of ground is like. Solid things that are ridden on come after the patches, and have no curve.
  const GroundPatch& Patch(u32 index) const { return index < patches_.size() ? patches_[index].from : solidGround_[index - patches_.size()]; }
  size_t Count() const { return patches_.size() + solidGround_.size(); }
  size_t PatchCount() const { return patches_.size(); }  // without the things
  // Adds everything to ride on that the line from `start` to `end` meets to `hits`: one hit for each patch and each
  // triangle of a thing.
  void Hits(Vec3 start, Vec3 end, std::vector<GroundHit>& hits) const;
  // The same for things to bump into, of those that are made of triangles.
  void HitsThings(Vec3 start, Vec3 end, std::vector<GroundHit>& hits) const;
  // The hit nearest `wanted` along the line. False if there is none.
  bool Nearest(Vec3 start, Vec3 end, float wanted, GroundHit& hit) const;
  // The ground straight above or below a place, the nearest up to `reach` metres away; the place itself if there is none.
  Vec3 Onto(Vec3 place, float reach) const;
  // How deep the ground covers the worst part of a board that lies there, in metres, less than 0 where all of it is over the
  // ground; nothing where there is no ground close by.
  std::optional<float> Covers(const Placement& board) const;
  // How much of the sun gets to someone there, 0 to 1, going by the ground under them.
  float Sun(Vec3 place) const;
  // The ground under a place: what it is and what colour it has in its light. False where there is none.
  bool Under(Vec3 place, GroundKind& kind, Vec3& colour) const;

  // The place on a rail nearest to `place`, looking about `within` metres around. False if no rail is that close.
  // Rails that `without` has a 1 for don't count.
  bool NearestRail(Vec3 place, float within, RailHit& hit, std::span<const u8> without = {}) const;
  const CourseRail& Rail(u32 index) const { return rails_[index]; }
  size_t RailCount() const { return rails_.size(); }
  // Whether there is a rail for now.
  void SetRail(u32 index, bool on) {
    if (index < rails_.size()) rails_[index].on = on;
  }
  // Where a rail is now that is fixed to something that moves: from where it was at first.
  void PutRail(u32 index, const Placement& moved);

  // Adds what of the ground the body is in to `touches`, but for what faces within about 37 degrees of `floor`: that is
  // ridden on, not run into.
  void TouchesGround(const Body& body, Vec3 floor, std::vector<Touch>& touches) const;
  // Adds the things to bump into that it is in.
  void TouchesThings(const Body& body, std::vector<Touch>& touches) const;
  // Adds what it is in that nobody bumps into.
  void PassesThings(const Body& body, std::vector<Touch>& touches) const;
  // Whether it is in one solid, whatever that is for, and where.
  bool TouchesOne(u32 solid, const Body& body, Touch& touch) const;

  // For a style that tests bodies by its own game's rules: what may touch a box, in the order the course has it, and what that
  // is made of. Of the solid things, those to ride on (`ridden`) or those to bump into.
  static constexpr u32 kPoints = 10;  // along each side of a patch
  void PatchesNear(Vec3 low, Vec3 high, std::vector<u32>& patches) const;
  std::span<const Vec3, kPoints * kPoints> PatchPoints(u32 patch) const { return patches_[patch].points; }  // u first
  void SolidsNear(Vec3 low, Vec3 high, bool ridden, std::vector<u32>& solids) const;
  const SolidShape& Shape(u32 solid) const { return shapes_[solids_[solid].from.shape]; }
  const Placement& PlaceNow(u32 solid) const { return solids_[solid].place; }
  u32 GroundOf(u32 solid) const { return solids_[solid].ground; }  // for Patch

private:
  struct Box {
    Vec3 low, high;
  };
  struct Cell {
    GroundPatch from;
    Vec3 low, high;
    std::array<Box, kPoints - 1> rows;  // around the squares between two rows of points
    std::array<Vec3, kPoints * kPoints> points;
  };
  struct Standing {
    CourseSolid from;
    Placement place;    // now, on the course
    Placement next;     // and a step later
    Vec3 low, high;     // the box around it, as `place` has it
    float step = 1.0f;  // seconds from one to the other
    u32 ground = 0;     // its number for Patch
    bool there = true;
    bool adrift = false;  // put somewhere else
  };
  using Squares = std::unordered_map<u64, std::vector<u32>>;  // of the map seen from above: what is over each
  void Place(Standing& solid) const;
  Vec3 VelocityAt(const Standing& solid, Vec3 place) const;
  void HitsSolid(Vec3 start, Vec3 end, const Standing& solid, const SolidShape& shape, std::vector<GroundHit>& hits) const;
  void TouchesSolid(const Body& body, const Vec3* floor, const Standing& solid, const SolidShape& shape, std::vector<Touch>& touches) const;
  template <typename Use> void ForSolids(Vec3 low, Vec3 high, bool ridden, Use&& use) const;

  std::vector<Cell> patches_;
  std::vector<Box> boxes_;  // around each patch, close together: most of those that a line comes by are only looked at here
  Squares squares_;
  std::vector<SolidShape> shapes_;
  std::vector<Standing> solids_;  // those that move first
  size_t moving_ = 0;
  Squares solidSquares_;       // without those that move
  std::vector<u32> adrift_;    // of the loose ones
  std::vector<GroundPatch> solidGround_;
  std::vector<CourseMotion> motions_;
  std::vector<CoursePath> paths_;
  std::vector<Placement> places_, nextPlaces_;
  struct RailPiece {
    u32 rail = 0;
    std::array<Vec3, 4> first;  // as CoursePath::Piece has them
    std::array<Vec3, 4> c;      // and as they are now
    Vec3 low, high;
  };
  std::vector<CourseRail> rails_;
  void Reach(u32 piece);  // its box, and the squares that is over
  std::vector<RailPiece> railPieces_;
  std::unordered_map<u32, Placement> movedRails_;
  Squares railSquares_;
  CourseAreas<CourseWind> wind_;
  std::shared_ptr<const CourseDetails> details_;
};

}  // namespace ssx::online
