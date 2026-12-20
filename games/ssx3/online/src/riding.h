#pragma once

// How a rider moves in SSX 3: on the snow, off it and through the air. Ported from the decomp, whose files are named at
// each part in riding.cpp. In here the units are the game's own, centimetres and 60ths of a second, so that every number
// can be held against the original; what State() gives is in the online engine's.
//
// Not here yet: rails, hitting each other, tricks and the boost they earn, boards that come off in a crash. A rider without a figure has no animations, which time landings, bumps and crashes in the game; then
// those last about as long as they do there.
#include "ssx/online/style.h"

namespace ssx::games::ssx3 {

struct Surface;
struct Pose;
class RiderMoves;

// A value that moves towards another at some rate (cSlider).
struct Slider {
  float value = 0.0f, target = 0.0f, rate = 0.0f;
  void To(float wanted, float perStep) { target = wanted, rate = perStep; }
  void Step();
};

// A rider's abilities, 0 to 1 (cBEStatInterface), and how tall they are, 1 being the game's usual.
struct Abilities {
  float speed = 0.5f, acceleration = 0.5f, braking = 0.5f, edging = 0.5f;
  float size = 1.0f;
};

// Foretells a flight, and follows it (ai/airpredictor.cpp).
class Flight {
public:
  using Vec3 = online::Vec3;
  void Start(Vec3 place, Vec3 velocity);
  void Step(const online::Ground& ground, Vec3& place, Vec3& velocity);
  bool Landing() const { return landing_; }  // it is known where the flight ends
  bool Endless() const { return total_ > 60.0f; }
  float Left() const { return total_ - now_; }
  Vec3 LandingNormal() const { return landNormal_; }
  Vec3 LandingVelocity() const { return landVelocity_; }
  u32 LandingPatch() const { return landPatch_; }

private:
  void Foresee(const online::Ground& ground);
  Vec3 place_, velocity_;            // now
  Vec3 farPlace_, farVelocity_;      // as far as it is foreseen
  float now_ = 0.0f, total_ = 0.0f;  // seconds
  bool landing_ = false;
  Vec3 landNormal_{0, 0, 1}, landVelocity_;
  u32 landPatch_ = 0;
};

class Riding final : public online::Rider {
public:
  using Vec3 = online::Vec3;
  enum class Motion { Ground, Air, Still, Crash };
  enum class Control { Cruise, WindUp, Bump, Air, Crash, Reset, Gate, Finish };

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
    float boostBar = 1.0f;
    float onPath = 1.0f;  // how much the rider faces along the course's path, 0 to 1
    bool fakie = false, goofy = false;
    Slider lean, crouch, brake;
    Motion motion = Motion::Ground;
    Control control = Control::Cruise;
    int groundedAt = -500, leftGroundAt = -500;  // steps
    int bumpEnds = 0;
    // A crash: whether it is on the ground, when it began and when the rider is up again (-1 for not yet), how much of
    // it has been shaken off by pressing jump, and how far round they have tumbled.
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
  void Steer(const online::RideInput& input);
  void StartReset();
  void SteerGate(float push, bool open);
  void SteerFinish();
  void FollowRoute(bool look);
  void SetBoost(bool held);
  void LeanTo(float lean);
  void CrouchAndBrake(float crouch, float brake);
  void Jump(float strength);
  bool TurnRound();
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
  void Crash(const Hit* hit);
  void EndCrash();
  void CrashGroundStep();
  void CrashResolve();
  void SteerCrash(bool pressed);
  void ToAir();
  void ToGround();
  void Show();
  // The body (riding_body.cpp). Without a figure these do nothing, or what is said.
  struct Figure;
  int OneOf(int count) const;
  void ResetBody();
  void BodyMet();                         // a new piece of ground
  void BodyRose(Vec3 by);
  void BodyTurnedRound();
  void KeepBoardOut();
  void PlayLanding(bool turned, float closing);
  void PlayIntoAir();
  void CruiseBody(float turn, float crouch);  // turns round if need be
  void WindUpBody(float turn);                // leans, and turns round if need be
  void AirBody();
  bool BumpBody(Vec3 normal, float speed);
  bool BumpOver();
  void StartFall(int anim);
  void CrashBody(const Hit* hit);
  void FallLanded(Vec3 velocity);
  bool SlidesDown() const;
  void SteerFall(bool shaken);
  ssx3::Pose Leaning() const;
  void BlowLoose();
  void NewStep();
  void GateBody(float lean);
  void PlayIfNew(int anim);  // plays it unless it plays already
  void Animate();
  void MoveBones(Vec3 by);
  bool BodyBalls(std::array<Vec3, 10>& out) const;  // false if there are no bones
  void ShowBones();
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
  bool putBack_ = false;
  Vec3 look_;  // which way the camera looks
  bool snapCamera_ = true;
  const Balls* pose_ = nullptr;
  std::array<online::Ball, 10> balls_;  // the body, in metres
  online::Ball around_;
  bool jumpHeld_ = false;
  online::RiderState state_;
  std::unique_ptr<Figure> figure_;
};

}  // namespace ssx::games::ssx3
