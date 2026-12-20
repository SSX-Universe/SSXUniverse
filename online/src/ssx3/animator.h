#pragma once

// Plays a rider's animations the way SSX 3 does: one after another with a blend between them, some led by how the rider
// steers, and hair and loose clothes on top. Ported from the decomp's animation/rideranimbase.cpp, ai/rideranim.cpp and
// animation/animsequencer.cpp (what plays) and animation/animmodel.cpp (how it is blended).
#include "clips.h"
#include "pose.h"
#include "rider_model.h"

#include <array>
#include <vector>

namespace ssx::online::ssx3 {

// The animations SSX Online plays so far (tAIAnimID). Which come one after another is made use of.
enum class Anim : u16 {
  Cruise, Crouch, CrouchSlow, Fast, AirCruise, AirCrouch, Brake, BrakeStopToes, BrakeStopHeels, Ice, CrouchIce,
  GateRock, IntoStand, Stand,  // at the start gate, and past the finish
  BobbleHeels, BobbleToes,
  ChangeFakie, GetGoing,
  BumpBehind, BumpFront, BumpToes, BumpHardToes, BumpHeels, BumpHardHeels,
  Land, LandMedium, LandHard, LandFakie, LandFakieHard,
  WindUp, IntoAir, Air,
  // Hit while on the ground, then the same in the air: from the left, the right, behind (two ways), the front (low down,
  // then five ways).
  HitLeft, HitRight, HitBackRoll, HitBackSlide, HitLow, HitFrontCart, HitFrontUp, HitFrontBackUp, HitFrontRoll, HitFrontBackDown,
  AirHitLeft, AirHitRight, AirHitBackRoll, AirHitBackSlide, AirHitLow, AirHitFrontCart, AirHitFrontUp, AirHitFrontBackUp, AirHitFrontRoll, AirHitFrontBackDown,
  OnHead, OnFace, OnBack, OnLeft, OnRight,
  // Down on the ground, in the air, getting up from the one and from the other: the same ten ways each. The first six roll,
  // the last four slide, which have one more for meeting the ground again.
  GroundRollRight, GroundRollLeft, GroundRollFront, GroundRollBack, GroundCartFront, GroundCartBack, GroundFaceDown, GroundBackDown, GroundFaceUp, GroundBackUp,
  AirRollRight, AirRollLeft, AirRollFront, AirRollBack, AirCartFront, AirCartBack, AirFaceDown, AirBackDown, AirFaceUp, AirBackUp,
  UpRollRight, UpRollLeft, UpRollFront, UpRollBack, UpCartFront, UpCartBack, UpFaceDown, UpBackDown, UpFaceUp, UpBackUp,
  AirUpRollRight, AirUpRollLeft, AirUpRollFront, AirUpRollBack, AirUpCartFront, AirUpCartBack, AirUpFaceDown, AirUpBackDown, AirUpFaceUp, AirUpBackUp,
  ImpactFaceDown, ImpactBackDown, ImpactFaceUp, ImpactBackUp,
  Stuck,
  // Sliding along a rail: the way they ride, turned to one side and to the other; landing on it in those ways; turning
  // from one to the next.
  Rail, RailFront, RailBack,
  RailLand, RailLandFront, RailLandBack,
  RegularToFront, RegularToBack, FrontToRegular, BackToRegular, FakieToFront, FakieToBack,
  // Tricks, eight ways each in the order of Way: winding up, going into one, turning, and out of it again.
  WindUpWays, WindUpLast = WindUpWays + 7, IntoWays, IntoLast = IntoWays + 7, TurnWays, TurnLast = TurnWays + 7, OutWays, OutLast = OutWays + 7,
  // The same from a rail, where there are four (a spin each way, a flip each way): winding up as they ride; then for being
  // turned to the front and to the back, winding up for a plain jump and the four, and going into those.
  RailWindUp, RailWindUpLast = RailWindUp + 3,
  FrontWindUp, FrontWindUpLast = FrontWindUp + 4, BackWindUp, BackWindUpLast = BackWindUp + 4,
  FrontInto, FrontIntoLast = FrontInto + 4, BackInto, BackIntoLast = BackInto + 4,
  Adjust, AdjustLast = Adjust + 7,  // tilting in the air, eight ways
  OutOfAir, SwitchInAir, LandSpinLeft, LandSpinRight,
  TiltedFront, TiltedBack, OnFeetBack, OnFeetFront, OnFeetCart,  // landings that go wrong
  Grab, GrabLast = Grab + 14, Tweak, TweakLast = Tweak + 14,     // by the buttons that make them
  Uber, UberLast = Uber + 45,  // in the order of the game's numbers for them: indy, method, mute, stalefish, nose and tail grab, six each, then five tails and five noses
  // Hair, loose tops and loose trousers: still, and as they are blown up, down, left, right, forwards and back.
  HairStill, HairUp, HairDown, HairLeft, HairRight, HairFront, HairBack,
  TopStill, TopUp, TopDown, TopLeft, TopRight, TopFront, TopBack,
  LegsStill, LegsUp, LegsDown, LegsLeft, LegsRight, LegsFront, LegsBack,
  Count,
  None
};

constexpr Anim After(Anim anim, int by) { return static_cast<Anim>(static_cast<int>(anim) + by); }
constexpr int Between(Anim first, Anim anim) { return static_cast<int>(anim) - static_cast<int>(first); }

// The ways of spinning and flipping: FS and BS are turning the front and the back to the way ahead first.
enum class Way : u8 { SpinFront, RodeoFront, FlipBack, RodeoBack, MistyFront, FlipFront, MistyBack, SpinBack };

enum class AnimKind : u8 { None, Rail, RailSpin, OutOfAir, Adjust, Grab, Tweak, Uber, Cruise, Bobble, Bump, Land, WindUp, IntoAir, Air, Hit, Roll, Slide, GetUp, Stuck, Loose };
AnimKind KindOf(Anim anim);

// What an animation is played by besides time: how the rider leans, brakes and balances on a rail, -1 for the heels to 1 for
// the toes, and how far they tilt in the air and have wound up, 0 to 1.
struct Led {
  float lean = 0.0f, brake = 0.0f, balance = 0.0f, tilt = 0.0f, wound = 0.0f;
};

class RiderMoves;

class Animator {
public:
  enum Layer : size_t { Body, Hair, Top, Legs, kLayers };

  // `moves` must outlive it.
  explicit Animator(const RiderMoves& moves) : moves_(moves) {}

  void Reset(bool fakie);
  void Play(Anim anim);
  Anim Now(Layer layer = Body) const { return now_[layer]; }
  AnimKind Kind() const { return KindOf(now_[Body]); }
  bool Ended() const { return layers_[Body].empty() || layers_[Body].front().ended; }
  float Part() const;    // how far through the newest one is, 0 to 1
  float Length() const;  // and how long it is, in seconds
  float LengthOf(Anim anim) const;
  bool Passed(size_t mark) const;  // whether the newest one has come to its clip's nth mark
  void SetPart(float part);
  void SetSpeed(Layer layer, float speed);

  // What plays from now on is for riding the other way round; what plays already turns as the rider does (doChangeFakie).
  void TurnRound(bool fakie);
  // What plays from now on is mirrored, and turned this far from the way the rider faces (setIsFlipped, setHeadingOffset).
  void Face(bool mirrored, float heading);
  // The rider has turned by this much: what plays already stays as it was (changeHeadingOffset).
  void Turned(float heading);
  // The rider now is at `by` from where they were; what plays already stays where it was (changeOrientationOffset).
  void MoveRoot(const Pose& by);
  // Where the rider's hips are from where the rider is, as `anim` begins (getFrameRoot). Full size, in centimetres.
  Pose RootOf(Anim anim) const;

  // Goes on by `seconds` and blends everything into how each bone is turned and moved from the one it hangs from.
  void Step(float seconds, const Led& led);
  const std::vector<Pose>& Bones() const { return bones_; }  // at the rider's size
  const std::vector<float>& Shapes() const { return shapes_; }

private:
  struct Track {
    i32 clip = -1;
    float time = 0.0f, length = 0.0f, weight = 1.0f;
    bool on = false, loops = false;
  };
  struct Sequence {
    Anim anim = Anim::None;
    std::array<Track, 2> tracks;
    Pose offset;
    bool mirrored = false;
    float speed = 1.0f;
    float weight = 1.0f, target = 1.0f, fade = 0.0f;  // `fade`: seconds left until it has the weight it is after
    bool leaves = false;   // once faded out
    bool follows = false;  // something else plays when it ends
    bool ended = false;
  };
  using Playing = std::vector<Sequence>;  // the newest first
  void SetTrack(Track& track, i32 clip) const;
  void Start(Layer layer, Anim anim);
  static void Advance(Track& track, float seconds, Sequence& of);
  static bool Fade(Sequence& s, float seconds);
  bool Update(Sequence& s, float seconds, const Led& led);
  void Three(Sequence& s, float seconds, const std::array<i32, 3>& clips, float value);
  void Five(Sequence& s, float seconds, const std::array<i32, 5>& clips, float value);
  void Blend();

  const RiderMoves& moves_;
  std::array<Playing, kLayers> layers_;
  std::array<Anim, kLayers> now_{Anim::None, Anim::None, Anim::None, Anim::None};
  bool mirrored_ = false;
  Pose offset_;
  size_t played_ = 0;  // so that those with several clips take turns
  std::vector<Pose> bones_;
  std::vector<float> shapes_;
};

// A rider's animations and skeleton: what SSX 3's content gives SSX 3's style of play.
class RiderMoves final : public online::Moves {
public:
  struct Leg {
    i32 thigh = -1, shin = -1, foot = -1;
    Pose onBoard;  // where the foot is from the middle of the board
  };
  // What something loose hangs from, and which way that is turned when riding normally and the other way round, undone.
  struct Loose {
    i32 bone = -1;
    Quat usual, fakie;
    bool worn = false;
  };

  RiderMoves(Clips clips, Skeleton skeleton, float size, bool goofy, int who = 0);
  const char* GameId() const override { return "ssx3"; }

  Clips clips;
  Skeleton skeleton;
  float size = 1.0f;   // 1 being the game's usual
  bool goofy = false;  // rides with the right foot in front
  int who = 0;         // the game's number for the rider, by which they have their own ubers
  std::array<std::vector<i32>, static_cast<size_t>(Anim::Count)> clipsOf;  // what each animation can be played by
  std::array<i32, 5> cruise{}, crouch{}, fast{}, ice{}, crouchIce{};  // on the heels, a little, upright, on the toes a little, on them
  std::array<i32, 3> crouchSlow{}, air{}, airCrouch{}, brake{};
  std::array<std::array<i32, 3>, 3> rail{};  // as they ride, turned to the front and to the back
  std::array<i32, 8> adjust{};
  i32 airLater = -1;
  i32 hips = -1, head = -1, board = -1, boardMiddle = -1;
  std::array<i32, 10> balls{};  // which bone each ball of the body is on
  std::array<Leg, 2> legs;
  std::array<Loose, 3> loose;   // hair, top, legs

  // Every bone on the course from what `bones` says about each, with the rider at `riderAt` and the board at `boardAt`.
  void Place(const std::vector<Pose>& bones, const Pose& riderAt, const Pose& boardAt, std::vector<Pose>& out) const;
  // Bends the legs so that the feet are on the board, as much as `part` says (cRider::doLegIK).
  void StandOnBoard(float part, std::vector<Pose>& placed) const;
};

}  // namespace ssx::online::ssx3
