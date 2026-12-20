#pragma once

// How a rider moves in SSX 3: on the snow, off it and through the air. Ported from the decomp, whose files are named at
// each part in riding.cpp. In here the units are the game's own, centimetres and 60ths of a second, so that every number
// can be held against the original; what State() gives is in the online engine's.
//
// Not here yet: hitting each other, handplants, presses and grinds, boards that come off in a crash. A rider without a
// figure has no animations, which time landings, bumps, crashes and grabs in the game; then those last about as long as
// they do there, and nobody grabs.
#include "ride_camera.h"
#include "scoring.h"
#include "ssx/online/style.h"

#include <array>
#include <memory>
#include <span>
#include <vector>

namespace ssx::online::ssx3 {

struct Surface;
struct Pose;
class RiderMoves;
enum class Anim : u16;
enum class AnimKind : u8;

// A value that moves towards another at some rate (cSlider).
struct Slider {
  float value = 0.0f, target = 0.0f, rate = 0.0f;
  void To(float wanted, float perStep) { target = wanted, rate = perStep; }
  void Step();
};

// A rider's abilities, 0 to 1 (cBEStatInterface), and how tall they are, 1 being the game's usual.
struct Abilities {
  float speed = 0.5f, acceleration = 0.5f, braking = 0.5f, edging = 0.5f;
  float spin = 0.5f, balance = 0.5f, landing = 0.5f, trick = 0.5f;
  float size = 1.0f;
};

// What a player asks of their rider in this game.
struct Ask {
  float x = 0.0f, y = 0.0f;            // -1 to 1, right and up
  bool jump = false;                   // held
  bool boost = false;
  float trickX = 0.0f, trickY = 0.0f;  // what starts spins and flips: -1 to 1, right and up
  u8 grips = 0;                        // what is held to grab: 1 and 2 the left pair, upper and lower, 4 and 8 the right
  bool reset = false;
  online::RidePhase phase = online::RidePhase::Riding;
};
Ask AskFrom(const online::RideInput& input);

// Foretells a flight, and follows it (ai/airpredictor.cpp).
class Flight {
public:
  using Vec3 = online::Vec3;
  void Start(Vec3 place, Vec3 velocity);
  void Step(const online::Ground& ground, Vec3& place, Vec3& velocity);
  bool Landing() const { return landing_; }  // it is known where the flight ends
  bool Endless() const { return total_ > 60.0f; }
  float Left() const { return total_ - now_; }
  float Flown() const { return now_; }
  Vec3 LandingNormal() const { return landNormal_; }
  Vec3 LandingVelocity() const { return landVelocity_; }
  u32 LandingPatch() const { return landPatch_; }
  Vec3 LandingPlace() const { return landPlace_; }
  float Whole() const { return total_; }

private:
  void Foresee(const online::Ground& ground);
  Vec3 place_, velocity_;            // now
  Vec3 farPlace_, farVelocity_;      // as far as it is foreseen
  float now_ = 0.0f, total_ = 0.0f;  // seconds
  bool landing_ = false;
  Vec3 landNormal_{0, 0, 1}, landVelocity_, landPlace_;
  u32 landPatch_ = 0;
};

// How hard somebody goes up who jumps like this (cRider::VerticalJump), and what a flight means to the camera.
float JumpOf(online::Vec3 velocity, online::Vec3 normal);
void SeeFlight(const Flight& flight, Filmed& out);

class Riding final : public online::Rider {
public:
  using Vec3 = online::Vec3;
  enum class Motion { Ground, Air, Still, Crash, Rail };
  enum class Control { Cruise, WindUp, Bump, Air, Crash, Reset, Gate, Finish, Rail, Trick };
  // How the board lies on a rail: along it, along it backwards, or across it with the rider's front or back first.
  enum class Stance : u8 { None, Riding, Fakie, Front, Back };

  struct Body {
    online::Placement at;  // x right, y front, z up
    Vec3 velocity;
    Vec3 normal{0, 0, 1}, lastNormal{0, 0, 1};  // the ground's
    Vec3 slip{0, 1, 0}, dig{-1, 0, 0};          // along the board, and to its left, on the ground
    online::GroundKind kind = online::GroundKind::PackedSnow;
    u32 patch = ~0u;
    float snow = 0.0f;  // over the ground; less than 0 is sunk into it
    float depth1 = 0.0f, depth3 = 0.0f;
    float topSpeed = 0.0f;
    float boost = 0.0f;  // how strong, 0 when off
    float boostBar = 0.0f;  // what tricks have earned, up to 1
    float onPath = 1.0f;  // how much the rider faces along the course's path, 0 to 1
    bool fakie = false, goofy = false;
    Slider lean, crouch, brake;
    Motion motion = Motion::Ground;
    Control control = Control::Cruise;
    int groundedAt = -500, leftGroundAt = -500;  // steps
    int bumpEnds = 0;
    // A crash: whether it is on the ground, when it began and when the rider is up again (-1 for not yet), how much of
    // it has been shaken off by pressing boost, and how far round they have tumbled.
    bool crashGround = false;
    int crashedAt = 0, upAt = -1;
    float recovered = 0.0f, tumble = 0.0f;
  };

  // `moves` may be null, for a rider without a figure.
  Riding(const online::Ground& ground, const online::CourseRoute& route, std::shared_ptr<const RiderMoves> moves, Vec3 start, Vec3 direction);
  ~Riding() override;
  void Step(const online::RideInput& input) override;
  const online::RiderState& State() const override { return state_; }

  // For checking against rides recorded in the game: the body as it was there, and one step of it as the sliders are.
  const Body& Now() const { return b_; }
  void SetNow(const Body& body);
  void Steered(const Body& body) { b_ = body; }  // as SetNow, without starting a flight afresh
  // Where the ten balls of the body are from the board, right, front and up; as they usually are if null.
  using Balls = std::array<Vec3, 10>;
  void SetPose(const Balls* pose) { pose_ = pose; }
  void SetAbilities(const Abilities& abilities) { abilities_ = abilities; }
  void Move();

private:
  void PutAt(Vec3 place, Vec3 direction, float height);
  void UpdateTopSpeed();
  void Steer(const Ask& input);
  // `asked` by the player; `offLimits` for having ridden where nobody may.
  void StartReset(bool asked = false, bool offLimits = false);
  // On rails (riding_rails.cpp).
  struct Board {
    Vec3 place, along, up, side;  // its middle, and towards its nose, off its top and to one side
  };
  Board BoardNow() const;
  bool OnRail(Vec3 place, Vec3 direction) const;
  bool MeetsRail(online::RailHit& hit) const;
  bool TouchRail();
  void ToRail();
  void FaceStance();
  void StandStraight(Stance from);
  void LeaveRail();
  Vec3 RailUp(Vec3 direction) const;
  void RailStep();
  void RailResolve();
  void RailMeetsGround();
  void RailAgainstBody();
  void Balance(float to);
  void SteerRail(const Ask& input, float turn, float spin);
  void TurnOnRail(bool left);
  // Tricks (riding_tricks.cpp).
  struct Tricks {
    enum class Turn : u8 { None, Into, Going, OutOf };
    enum class Stick : u8 { None, Adjust, Spin };  // what the steering stick does in the air
    enum class Grab : u8 { Reach, Close, Hold, TweakClose, TweakHold, Over };
    Slider windSpin, windFlip;    // how far they have wound up for each, -1 to 1
    Slider tiltSide, tiltFront;   // how far over they are tilted, -1 to 1
    Turn turn = Turn::None;
    Stick stick = Stick::Adjust;
    float spin = 0.0f, flip = 0.0f, wantSpin = 0.0f, wantFlip = 0.0f;  // of this trick, in radians
    float doneSpin = 0.0f, doneFlip = 0.0f;                            // since they took off
    float adjustSpin = 0.0f, adjustFlip = 0.0f;                        // and what tilting adds to that
    float totalSpin = 0.0f, totalFlip = 0.0f;
    float spinSpeed = 0.0f, flipSpeed = 0.0f, mostSpin = 4.4996614f, mostFlip = 4.4996614f;  // a second
    float tipped = 0.0f;  // how far the axis of a flip is tipped over, 0 to 1
    float spinHeld = 0.0f, flipHeld = 0.0f, letGo = 0.0f;  // seconds
    float pullSpin = 0.0f, pullFlip = 0.0f;                // what the stick asks for
    bool partly = false;
    Grab grabbing = Grab::Reach;
    int grab = -1;
  };
  void SteerWindUp(float turn, float flip, float spin);
  void LetGo();
  void PlayWound(bool into);
  void BeginTrick();
  void EndTrick();
  void WantTurns(float flip, float spin);
  float TipOf() const;
  ssx3::Pose SpunPose() const;
  online::Placement Root() const;  // of the rider as they are turned now
  bool TurnRoundInAir();
  void SteerTrick(const Ask& input, float adjustX, float adjustY, float flip, float spin);
  void TrickBody(Tricks::Turn before, float flip, float spin);
  bool SteerGrab(int grab, bool tweak);
  bool HandsFull() const;
  void PowerUp(float amount);
  void Landed(Stance stance);
  void CountBoost();
  void SteerGate(float push, bool open);
  void SteerFinish();
  void FollowRoute(bool look);
  void SetBoost(bool held);
  void LeanTo(float lean);
  void CrouchAndBrake(float crouch, float brake);
  void Jump(float strength);
  bool TurnRound();
  void SwapEnds();
  void SwapStance();
  void Turn(Vec3 axis, float angle);
  void AlignTo(Vec3 up, Vec3 velocity, float part, float fastest);
  bool FindGround(float& aside);
  void GroundStep();
  void AirStep();
  void AirResolve();
  void Land();
  // Hitting things (ai/ridercollide.cpp).
  struct Hit {
    Vec3 place, normal, velocity;
    float speed = 0.0f;  // into it
  };
  void PlaceBody();
  void Push(Vec3 by);
  void MeetWalls();
  bool MeetGround(Vec3& normal);
  void MeetThings(const Vec3* flat);
  void TurnAlong(Vec3 wall);
  void React(const Hit& hit);
  void Bump(const Hit& hit);
  static const online::Touch* Deepest(const std::vector<online::Touch>& touches);
  void Crash(const Hit* hit, int fall = -1);  // `fall`: the animation, where the hit doesn't say
  void EndCrash();
  void CrashGroundStep();
  void CrashResolve();
  void SteerCrash(bool pressed);
  void ToAir();
  void ToGround();
  Filmed Seen() const;
  void Show();
  void Heard(u32 what) { noise_.happened |= what; }
  void ShowNoise(RideShow& show);
  // The body (riding_body.cpp). Without a figure these do nothing, or what is said.
  struct Figure;
  int OneOf(int count) const;
  void ResetBody();
  void BodyMet();                         // a new piece of ground
  void BodyRose(Vec3 by);
  void BodyTurnedRound();
  void PlayLanding(bool turned, float closing);
  void CruiseBody(float turn, float crouch);  // turns round if need be
  void AirBody();
  bool BumpBody(Vec3 normal, float speed);
  bool BumpOver();
  void StartFall(int anim);
  void CrashBody(const Hit* hit, int fall);
  int LandsWrong(Vec3 normal) const;  // the animation of it, or -1 if all is well
  void FallLanded(Vec3 velocity);
  bool SlidesDown() const;
  RideNoise::Fall FallNow() const;
  void SteerFall(bool shaken);
  int Who() const;          // the game's number for the rider
  bool GettingUp() const;  // from a crash, so that there is nothing more to shake off
  ssx3::Pose Leaning() const;
  void BlowLoose();
  void NewStep();
  void GateBody(float lean);
  void PlayIfNew(int anim);  // plays it unless it plays already
  void PlayBody(int anim, float speed);
  void SetBodyPace(float speed);
  int BodyAnim() const;
  AnimKind BodyKind() const;
  bool BodyPassed(size_t mark) const;
  bool BodyEnded() const;
  float BodyLength(int anim) const;
  bool TurningRound() const;
  Vec3 HipsFromBoard() const;
  void HipsNow(Vec3& place, Vec3& spine) const;
  void TurnBody(float heading);                // what plays already stays as it was, though the rider turned
  void FaceBody(bool mirrored, float heading);  // how what comes next is turned from the way the rider faces
  void StraightenUp();                         // what leaning did to where the rider is stays, the leaning goes
  void Animate();
  void MoveBones(Vec3 by);
  bool BodyBalls(std::array<Vec3, 10>& out) const;  // false if there are no bones
  void ShowBones();
  online::Pressing Track() const;
  void LightUp();
  bool InHalfpipe() const { return b_.patch < ground_.Count() && ground_.Patch(b_.patch).halfpipe; }

  float SnowForce(const Surface& s, float depth, float depthSpeed) const;
  float BoostForce(const Surface& s) const;
  float SlipForce(const Surface& s, float slipSpeed) const;
  float DigForce(const Surface& s, float edge, float speed, float lean) const;

  const online::Ground& ground_;
  const online::CourseRoute& route_;
  online::RouteFollower line_;  // the one they ride, to face along and be put back on
  Abilities abilities_;
  Body b_;
  Flight flight_;
  int step_ = 0;
  struct RailRide {
    Stance stance = Stance::None;
    Vec3 direction{0, 1, 0};  // along the rail, the way they go
    float lean = 0.0f, time = 0.0f, aside = 0.0f, crooked = 0.0f, stuck = 0.0f, turned = 0.0f;
    bool off = false;         // it no longer holds them
    int turnsAgain = 0;       // the step from which they can turn once more, without animations
    Vec3 before;
    Slider balance, shown;
    Slider reach{1.0f, 1.0f, 0.0f};  // how far from a rail counts: hardly, for who has just left one
  } rail_;
  Tricks tricks_;
  Scoring scoring_;
  RideNoise noise_;
  int uber_ = 0;           // how far they are with ubers: 0 for never a full bar, then one more than they landed, up to 10
  float uberLeft_ = 0.0f;  // seconds in which a tweak is an uber
  // At the start gate (cGateControl): how far forward they lean, how long they have kept still, how far they rocked.
  struct Gate {
    float lean = 0.0f, still = 0.0f, least = 0.0f, most = 0.0f, speed = 0.0f;
    bool open = false;
  } gate_;
  enum class Stopping { Brake, Settle, Done } stopping_ = Stopping::Brake;
  // Where to go back to on a course without a route: places ridden over without trouble, of which the older one is used.
  Vec3 goodPlace_, goodDirection_, nextPlace_, nextDirection_;
  int goodAt_ = 0;
  float resetPart_ = 0.0f;
  bool putBack_ = false, askedBack_ = false;
  RideCamera camera_;
  Vec3 pipeNormal_{1, 0, 0};  // out of the wall they last jumped off
  float jumped_ = 0.0f;       // and how hard, cm/s
  const Balls* pose_ = nullptr;
  std::array<online::Ball, 10> balls_;  // the body, in metres
  online::Ball around_;
  bool boostHeld_ = false;
  online::RiderState state_;
  float sun_ = -1.0f;  // how much of it the ground gives off where they are; -1 for not known yet
  std::unique_ptr<Figure> figure_;
};

}  // namespace ssx::online::ssx3
