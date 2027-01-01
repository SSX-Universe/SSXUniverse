#pragma once

// An SSX 3 course as the game itself has it: its world (game/world/), loaded a location at a time by its section manager
// (game/main/sectionman) and streamed in pages around where it is looked at; the collision tree its riders ride on
// (game/intersect/), and the things on it with their scripts (game/object/, game/wscript/). Set up the way cGame's
// constructor and loadTrack do (main/game.cpp), for one race.
//
// The copies reach it through the race's cSSXApp, so that has to be entered while it is made, used and destroyed.
#include "world_stream.h"

#include "ssx/online/free_camera.h"

#include "common.h"
#include "outside.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <span>
#include <string>

struct SsxGfxFrame;

namespace ssx::online::ssx3::game {
class cMultiParticleMan;
class cCrowdMan2d;
class cCrowdMan3d;
class cGraphicsMan;
class cBezierMan;
class cVisualEffectsMan;
class cFXLoader;
class cWorldLightMan;
class bxSphereTree;
}

namespace ssx::online::ssx3 {

// The address space kept for what the game's code refers to by 32-bit offsets (game/core/arena.h): only what is used of it
// is taken.
inline constexpr size_t kWorldArena = size_t{1} << 30;

class CourseWorld {
public:
  // Opens the world in `bigPath` (DATA/WORLDS/BAM.BIG) for the race's game, and waits until `location` (eBELocationID) is
  // loaded, as the game does before a race starts. Null, with why, if it can't be.
  static std::unique_ptr<CourseWorld> Open(const std::string& bigPath, int location, game::cGame& game, game::cAI& ai, std::string* error,
                                           std::shared_ptr<const std::vector<u8>> stream = nullptr);
  // For a course that isn't the game's own: a world of the game's own kind with nothing in it, so that its code finds
  // one (its scripts need one). Null only if the arena can't be had.
  static std::unique_ptr<CourseWorld> Empty(game::cGame& game, game::cAI& ai);
  ~CourseWorld();
  CourseWorld(const CourseWorld&) = delete;
  CourseWorld& operator=(const CourseWorld&) = delete;

  game::cBXNash& Nash() { return *nash_; }
  bool Loaded() const { return sections_ != nullptr; }
  // Where it is looked from, and how far (cm): the world streams in what is near (cCamera::updateStreamFocus).
  void Focus(const game::t4Vector& at, float far, int view = 0);
  // With several players at one window: nothing that they have been on goes again, as others of them may still be there.
  void KeepAll();
  // A step of the world's: what is streamed in, and the sections the scripts asked for (cGame::updateStreamLoading).
  // Makes this world's graphics and patch managers the game's (GrMan, cGraphicsMan::TheGraphicsMan, cBezierMan::TheBezierMan): there is one at a
  // time in the game, and here as many as there are stages.
  void Use() const;
  // One of its things or splines by its resource id, as long as its part of the world is loaded; null otherwise.
  game::tInstanceRecord* Thing(u32 id) const;
  // The balls one of its meshes is made of, for those that are hit by balls; null for the others.
  game::bxSphereTree* Balls(const game::tInstanceRecord& thing, int mesh) const;
  game::tSplineRecord* Spline(u32 id) const;
  // Streams in what is around `at` before a race shows it, as the game does before it lets a heat start
  // (cGFNextHeatState::update: the start, 45000 cm about it, is waited for until at least 20000 cm of it is in); also
  // for a check of a recorded ride, wherever it is.
  void StreamIn(const game::t4Vector& at, float times = 1.0f, int view = 0);
  // How far `at` is from where it is looked at, seen from above (cm).
  float FromView(const game::t4Vector& at) const {
    float least = 1e37f;
    for (int v = 0; v < looks_; ++v) least = std::min(least, std::hypot(at.x - focuses_[v].at.x, at.y - focuses_[v].at.y));
    return least;
  }
  void Update();
  // While somebody else is watched: the world goes over to whichever of the locations this race has been on they are on
  // (`at`, cm), as the course's scripts would have it for this player there (cSectionMan::activate). Somebody between two
  // leaves it as it is. Who came to watch a race that is on has been on none of them: then it is one of the `route`, the
  // locations the event goes through (all, if it is empty).
  // `part`: of the mountain (eBESectionID), that is under them; then the next location is brought in on the way to it, as the
  // scripts do it for who rides there, so that nobody has to wait for it. Below 0 if that isn't known: it is found by `at` then, once
  // they are there. `keeps`: somebody still rides elsewhere, so nothing may go that was there.
  void Follow(const game::t4Vector& at, std::span<const int> route, int part = -1, bool keeps = false);
  // The world goes over to a location (eBELocationID; below 0 for the one the race began on), as the game's transport does it
  // (cSectionMan::load), and what is around `at` (cm) is waited for.
  void GoTo(int location, const game::t4Vector& at, int view = 0);
  // Each step, where a player of this machine is (cm), and whether they were just put back on the course. Its scripts load the
  // next part of the mountain at one place and have it go on at another, further down. Who gets past the second without
  // touching it, as nobody should, finds no ground in that part, falls and is put back below that place, over and over; or,
  // in another game's riding, which has a ground of its own, rides on with nothing there. So this does the same then.
  void GoOn(const game::t4Vector& at, bool putBack, int view = 0);
  // The things' part of a step, before the riders' and after (cGame::updateAI): the AI's focus and danger managers are
  // the stage's.
  void UpdateThingsBefore();
  void UpdateThingsAfter(bool scripts);
  // A race's starting gate, as cGFGateState (main/gamestate.cpp) works it: the lights as the countdown begins, and the gate
  // as it ends, each a function in the scripts of the course's section that has one. Before UpdateThingsBefore.
  enum class Gate : unsigned char { Closed, Lights, Open };
  void Work(Gate gate);
  // The things set back to how they start, and their scripts started (cGame::gainFocus and resetWorld).
  void Begin();
  // Draws what `view` sees of the course (metres), in a picture `aspect` wide (width / height), with the game's own drawing
  // (game/main/gamerender.cpp, cGame::renderView), its camera's near and far planes in cm. Gives the frame it made (valid
  // until the next), or null, for the view of that number; and how its depth goes with distance (course_picture.h: near + far / metres).
  const SsxGfxFrame* Draw(int number, const online::CameraView& view, float aspect, float between, float nearCm, float farCm, float* depthNear, float* depthFar,
                          online::CourseGlow* glow, online::CourseTint* tint);

private:
  bool FollowOn(int part, bool keeps);
  int onTheWay_ = 0;  // for how many steps who is watched has been on the way out of a location
  // Until no part of the mountain is on its way in or out: before then no other can be gone to.
  void Settle();
  // Has the painter say how the course looks at its start, at once instead of fading to it.
  void PaintAsAtTheStart() const;
  CourseWorld() = default;
  void Stream();  // a step of the world's streaming, counted as a frame (Update)
  void Wait();    // until what the race needs of the world next is loaded
  static bool CrowdPictures(const WorldStream& stream);
  static std::unique_ptr<CourseWorld> Make(game::cGame& game, game::cAI& ai, std::string* error);
  static void LoadLight(const WorldStream* stream);
  game::cGame* game_ = nullptr;
  game::cAI* ai_ = nullptr;
  WorldStream stream_;
  std::unique_ptr<game::cBXNash> nash_;
  std::unique_ptr<game::cOcclusionMan> occlusion_;
  std::unique_ptr<game::cWorld> world_;
  std::unique_ptr<game::cWorldLightMan> lights_;  // the lights on it (visualfx/worldlightman)
  std::unique_ptr<game::cWScriptMan> scripts_;
  std::unique_ptr<game::cMultiParticleMan> particles_;
  std::unique_ptr<game::cCrowdMan2d> crowd2d_;  // its flat crowds (main/crowdman2d), when their pictures can be read
  std::unique_ptr<game::cCrowdMan3d> crowd3d_;  // and its blocks of people (object/crowdman3d)
  std::unique_ptr<game::cInstanceMan> instances_;
  std::unique_ptr<game::cSkyBox> sky_;
  std::unique_ptr<game::cSectionMan> sections_;
  // The game's graphics manager (the port's, game/port/graphics_man.cpp) and its patch drawing, which the world's pages hand
  // their textures to as they load; made first, gone last.
  std::unique_ptr<game::cGraphicsMan> graphics_;
  std::unique_ptr<game::cBezierMan> bezier_;
  // What cGame::load makes for the drawing: the effects' settings (TODO(weather): their update from the course's render
  // states) and the effect textures, from the install's DATA/TEXTURES.
  std::unique_ptr<game::cVisualEffectsMan> effects_;
  std::unique_ptr<game::cFXLoader> effectTextures_;
  game::cGameViewMan views_{};
  // Where the view was last (Focus), and whether enough around it is loaded (cCamera::bStreamIsReady).
  struct Look {
    game::t4Vector at{};
    float far = 0.0f;
    bool ready = true;
    int ridingOn = 0;  // steps, that its player has been riding in a part that waits (GoOn)
    int skyOf = -1;    // the location whose sky it sees, with several views
  };
  Look focuses_[game::cGameViewMan::kMostViews];  // each view's
  int looks_ = 1;  // how many there are
  bool Ready() const {
    return std::all_of(focuses_, focuses_ + looks_, [](const Look& l) { return l.ready; });
  }
  void FocusAgain();
  int location_ = -1;            // eBELocationID it was opened for
  Gate gate_ = Gate::Closed;     // how far the gate is (Work)
  int framesSeen_ = 0;  // the graphics manager's frame count at the last Update
  struct Been {
    int location;  // eBELocationID
    int mode;      // eSectionManMode it was activated in
  };
  std::vector<Been> been_;  // the locations activated this race, first first
  bool On(int location, const game::t4Vector& at, bool ways = false) const;  // with `ways`, also on those to and from it
  void FindSkies();
  void LetGo(int location, int view);
};

}  // namespace ssx::online::ssx3
