#pragma once

// What a rider of SSX 3 moves by: their skeleton and the animations of the player's install, held the way the game's own
// animation code (game/animation, copied from it) wants them. That code trusts its files, so they are checked here.
#include "ssx/core/image.h"
#include "ssx/core/types.h"
#include "ssx/online/figure.h"

#include <array>
#include <map>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace ssx::online::ssx3 {

namespace game {
struct tAngerPulses;  // outside.h
}

// The game's animation code keeps what it works with in globals. Whoever makes riders, or steps them outside a race, has
// this meanwhile: outfits load on a thread of their own while a rider stands there in the last one. In a race nothing is
// loaded.
std::recursive_mutex& AnimationLock();

// The game's numbers for the parts everybody has; the others hang from them.
inline constexpr u8 kBodyPart = 0, kBoardPart = 1;

// A part of a rider: its bones as the game's files have them (tMdfBone, 80 bytes each), and for each of its shapes the one
// that stands for it when riding the other way round.
struct SkeletonPart {
  static constexpr size_t kBoneBytes = 80;
  u8 id = 0;
  std::vector<std::array<u8, kBoneBytes>> bones;
  std::vector<i32> shapes;
};

// In the order of the parts' numbers.
struct Skeleton {
  std::vector<SkeletonPart> parts;
};

// Makes sure that the game's code can work with it: mends what only looks wrong, and refuses one without the bones that
// riding needs, or with more than there are bits for (64 bones and shaped parts in all, as in the game).
bool MendSkeleton(Skeleton& skeleton, std::string* error);

// Every grab that has ubers has two: a rider's own, held a short while, and one to choose (cBEBAGTInterface). The choices
// for those by the game's numbers for the grabs, as numbers into their ubers; -1 for what the rider begins with.
struct UberChoices {
  static constexpr size_t kGrabs = 15;
  std::array<i8, kGrabs> second{-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
  bool operator==(const UberChoices&) const = default;
};

struct Build {
  int who = 0;         // the game's number for the rider
  float size = 1.0f;   // 1 being the game's usual
  bool goofy = false;  // rides with the right foot in front
  int weight = 0;      // what the game has for it
  int voice = -1;      // whose voice they have, by the game's numbers; -1 their own, `who`'s
  UberChoices ubers = {};
  // What of their outfit burns, smokes or sparks (OutfitFiles::Effect), checked: kinds and places the game has.
  struct Effect {
    i32 kind = -1;
    i32 places[2] = {-1, -1};
    i32 piece = -1;  // Piece::id
  };
  std::vector<Effect> effects;
  std::string wear;  // the clothes of the outfit that LoadRider was given (Clothes::Text)
  // What is painted over their textures, by the file and the number in it, for whoever puts them together again.
  std::shared_ptr<const std::map<std::pair<std::string, size_t>, Image>> painted;
};

// What SSX 3's content gives SSX 3's style of play.
class RiderMoves final : public online::Moves {
public:
  // `clips` is the unpacked animation file. `program` is the game's executable, which says which animations can stand for
  // which; without it riders move oddly.
  RiderMoves(std::vector<u8> clips, std::span<const u8> program, Skeleton skeleton, const Build& build);
  ~RiderMoves() override;
  const char* GameId() const override { return "ssx3"; }
  const Skeleton& Bones() const { return skeleton_; }
  const Build& Who() const { return build_; }
  const game::tAngerPulses& AngerPulses() const;
  size_t Clips() const;  // how many of the game's animations there are
  size_t InFile() const;  // how many there are in the file, by whatever name
  // Has the game's code play these from now on. Whoever calls into it does this first.
  void Use() const;

private:
  struct Library;
  Skeleton skeleton_;
  Build build_;
  std::unique_ptr<Library> library_;
};

// For a rider without a figure: a plain skeleton that stands still.
std::shared_ptr<const RiderMoves> PlainMoves();

}  // namespace ssx::online::ssx3
