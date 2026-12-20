#pragma once

#include "ssx/core/types.h"
#include "ssx/online/vec3.h"

#include <array>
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
};

struct GroundHit {
  Vec3 place;
  Vec3 normal;         // unit length
  float along = 0.0f;  // how far along the line, 0 to 1
  u32 patch = 0;       // which of the ground's patches
};

// A course's ground, made to be asked where a line meets it. Safe to ask from several threads.
class Ground {
public:
  Ground() = default;
  explicit Ground(std::span<const GroundPatch> patches);

  const GroundPatch& Patch(u32 index) const { return patches_[index].from; }
  size_t Count() const { return patches_.size(); }
  // Adds every patch the line from `start` to `end` meets to `hits`, one hit each.
  void Hits(Vec3 start, Vec3 end, std::vector<GroundHit>& hits) const;
  // The hit nearest `wanted` along the line. False if there is none.
  bool Nearest(Vec3 start, Vec3 end, float wanted, GroundHit& hit) const;

private:
  static constexpr u32 kPoints = 10;  // along each side of a patch
  struct Cell {
    GroundPatch from;
    Vec3 low, high;
    std::array<Vec3, kPoints * kPoints> points;
  };
  std::vector<Cell> patches_;
  std::unordered_map<u64, std::vector<u32>> squares_;  // of the map seen from above: the patches over each
};

}  // namespace ssx::online
