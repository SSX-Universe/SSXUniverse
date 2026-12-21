#include "course_world.h"

#include "ssx/host/host_api.h"
#include "ssx/core/log.h"

#include "core/arena.h"
#include "ai/focusbox.h"
#include "intersect/bxnash.h"
#include "main/occlude.h"
#include "main/sectionman.h"
#include "object/instancenode.h"
#include "object/particlenode.h"
#include "object/flagnode.h"
#include "object/objnode.h"
#include "object/skybox.h"
#include "port/port_game.h"
#include "render/bezierman.h"
#include "render/ps2bezierman.h"
#include "visualfx/fxloader.h"
#include "visualfx/visualeffectsman.h"
#include "render/ps2graphicsman.h"
#include "world/chunkresolve.h"
#include "world/world.h"
#include "world/worldcache.h"
#include "world/wscriptcache.h"
#include "wscript/wscriptman.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace ssx::online::ssx3::game {

// render/graphicsman.cpp keeps this; the world's graphics manager sets it (CourseWorld).
cGraphicsMan* GrMan = nullptr;

namespace port {
namespace {
const SsxGfxFrame* gFrame = nullptr;  // the last one the graphics manager finished, while it is valid
float gAspect = 4.0f / 3.0f;
}  // namespace

// port_game.h: the frame stays where the drawing layer keeps it until its next one; CourseWorld::Draw hands it on.
void present_frame(const SsxGfxFrame& frame) { gFrame = &frame; }
float display_aspect() { return gAspect; }
bool& debug_switch(const char*) {
  static bool off = false;
  return off;
}
}  // namespace port

// What the world's loader has for the rest of the game (outside.h). Of it, what is copied so far is the scripts.
void onlineResolve(int type, tResourceID id, char*) {
  if (type == kBxStreamData_ColdSpell && cWorld::getTheWorld()->getWScriptCache()->hasScriptData(id.m_Section)) {
    cWScriptMan::TheWScriptMan->loadSection(id.m_Section);  // cGame::loadWScriptManSection
  }
}
void onlineUnresolve(int, tResourceID, char*) {}

// cPS2VisualEffectsMan's part that SSX Online has: the settings its base's constructor gives the graphics manager. The
// effects themselves (render/plants, shadow, snowsurface and the rest) aren't copied yet: TODO(weather).
class OnlineEffects : public cVisualEffectsMan {
public:
  // cPS2VisualEffectsMan::update's end, for the one view: the effects' settings go to the graphics manager, which the
  // frame's full-screen passes (fog, glow, tint) read.
  void update() override { cGraphicsMan::getGraphicsMan()->UpdateFullScreenEffects(0); }
  void render() override {}
};

}  // namespace ssx::online::ssx3::game

namespace ssx::online::ssx3 {

std::unique_ptr<CourseWorld> CourseWorld::Make(game::cGame& game, game::cAI& ai, std::string* error) {
  std::unique_ptr<CourseWorld> w(new CourseWorld());
  if (!game::port::arena_reserve(kWorldArena)) {
    if (error) *error = "the world's memory can't be reserved";
    return nullptr;
  }
  // As cSSXApp's constructor makes them (main/ssxapp.cpp), and cGame::load sets the textures up.
  w->graphics_.reset(game::cGraphicsMan::construct());
  game::cGraphicsMan::TheGraphicsMan = w->graphics_.get();
  w->graphics_->Init();
  w->bezier_.reset(game::cBezierMan::construct());
  w->bezier_->Init();
  w->graphics_->InitTextures(0);
  w->bezier_->ClearPatches();
  w->bezier_->Reset();
  w->effects_ = std::make_unique<game::OnlineEffects>();
  w->game_ = &game;
  w->ai_ = &ai;

  // As cGame's constructor and loadTrack make them, in that order.
  w->nash_ = std::make_unique<game::cBXNash>();
  w->occlusion_ = std::make_unique<game::cOcclusionMan>();
  w->world_ = std::make_unique<game::cWorld>();
  w->scripts_ = std::make_unique<game::cWScriptMan>();
  w->particles_ = std::make_unique<game::cMultiParticleMan>();  // TODO(drawing): the crowds come with the drawing
  // cGame::gainFocus's, for its two views: a node in the buckets, which give it back.
  game.FlagManager = new game::cFlagManager(2);
  w->instances_ = std::make_unique<game::cInstanceMan>(0x80, 0x40);
  game.OcclusionMan = w->occlusion_.get();
  game.World = w->world_.get();
  game.InstanceMan = w->instances_.get();
  game::SSXApp->World = w->world_.get();
  return w;
}

std::unique_ptr<CourseWorld> CourseWorld::Empty(game::cGame& game, game::cAI& ai) {
  std::string error;
  std::unique_ptr<CourseWorld> w = Make(game, ai, &error);
  if (!w) log::Error("SSX Online: {}", error);
  return w;
}

std::unique_ptr<CourseWorld> CourseWorld::Open(const std::string& bigPath, int location, game::cGame& game, game::cAI& ai, std::string* error) {
  std::unique_ptr<CourseWorld> w = Make(game, ai, error);
  if (!w || !w->stream_.Open(bigPath, error)) return nullptr;
  game.Nash = w->nash_.get();  // what riders ride on (a course that isn't the game's has its own, ../stage.cpp)
  w->world_->load("data/worlds/BAM", w->nash_.get());
  w->effectTextures_ = std::make_unique<game::cFXLoader>(false);  // as cGame::load, after the world
  w->sky_ = std::make_unique<game::cSkyBox>();
  game.SkyBox = w->sky_.get();
  w->sections_ = std::make_unique<game::cSectionMan>(&game);
  game.SectionMan = w->sections_.get();
  w->nash_->initTheAIFwdDiffCache();

  game::cWorldCache& cache = *w->world_->m_pWorldCache;
  cache.m_StreamMan.limitBandWidth(false);
  const auto where = static_cast<game::eBELocationID>(location);
  w->sections_->activate(where, game::kSMMode_None);
  w->sections_->tiggerskyswap();
  // The game waits for it; so that a damaged file can't keep it waiting forever, here only as long as it takes to read
  // the whole world.
  constexpr int kMostSteps = 100000;
  int steps = 0;
  while (!w->sections_->isLoaded(where) && steps++ < kMostSteps) {
    w->sections_->update();
    w->world_->update();
  }
  cache.m_StreamMan.limitBandWidth(true);
  if (!w->sections_->isLoaded(where)) {
    if (error) *error = std::format("the world's location {} doesn't load", location);
    return nullptr;
  }
  int loaded = 0;
  for (unsigned int i = 0; i < w->world_->getNumSections(); ++i) loaded += w->world_->isSectionLoaded(i) ? 1 : 0;
  log::Info("SSX Online: SSX 3's world has location {} loaded, {} sections, in {} steps", location, loaded, steps);
  return w;
}

void CourseWorld::Use() const {
  game::cGraphicsMan::TheGraphicsMan = graphics_.get();
  game::GrMan = graphics_.get();
  game::cBezierMan::TheBezierMan = bezier_.get();
}

CourseWorld::~CourseWorld() {
  if (!game_) return;
  Use();
  // As cGame's destructor: the managers that use the world before it, and the things on it. The buckets themselves
  // are the race's.
  game::cBucketMan& buckets = *game::SSXApp->Buckets;
  buckets.mergeBucket(1);
  for (int i = 0; i < buckets.NumBuckets; ++i) buckets.purgeBucket(i);
  sections_.reset();
  game_->SectionMan = nullptr;
  sky_.reset();
  game_->SkyBox = nullptr;
  instances_.reset();
  game_->FlagManager = nullptr;  // the buckets gave it back
  particles_.reset();
  scripts_.reset();
  world_.reset();
  game_->World = nullptr;
  game::SSXApp->World = nullptr;
  occlusion_.reset();
  if (game_->Nash == nash_.get()) game_->Nash = nullptr;
  nash_.reset();
  if (game_->ViewMan == &views_) game_->ViewMan = nullptr;
  effectTextures_.reset();
  effects_.reset();
  bezier_.reset();
  game::cBezierMan::TheBezierMan = nullptr;
  game::cGraphicsMan::TheGraphicsMan = nullptr;
  game::GrMan = nullptr;
  graphics_.reset();
}

// cCamera::updateStreamFocus, for the one view there is.
void CourseWorld::Focus(const game::t4Vector& at, float far) {
  if (!sections_) return;
  const float radius = far * 1.5f;
  world_->enableStreamFocus(game::kStreamFocus_0, true);
  world_->setStreamFocus(game::kStreamFocus_0, at, radius);
}

// cGame::updateStreamLoading's part once the stream is ready.
void CourseWorld::Update() {
  if (!sections_) return;
  // The world lets go of what it no longer needs once some frames have been drawn since (cWorldCache::updatePages). A
  // frame here is in the player's hands as soon as it is made, so a step with none drawn (nobody looking, or a check
  // run) counts as one too.
  auto& graphics = static_cast<game::cPS2GraphicsMan&>(*graphics_);
  if (graphics.m_iRenderFrame == framesSeen_) {
    ++graphics.m_iRenderFrame;
    // A frame with no patches drawn, for the patch cache too: it forgets patches within a few frames, before the world
    // lets their memory go five frames after their section (cPS2BezierMan::DrawPatches ages it once a drawn frame).
    static_cast<game::cPS2BezierMan&>(*bezier_).mCache.Age();
  }
  framesSeen_ = graphics.m_iRenderFrame;
  world_->update();
  sections_->update();
  effects_->update();  // as the visual effects object node does in cGame's update (TODO(weather): the course's own settings)
}

// cGame::updateAI's, around AI->update().
void CourseWorld::UpdateThingsBefore() {
  game::cBucketMan& buckets = *game::SSXApp->Buckets;
  buckets.updateBucket(1);
  buckets.updateBucket(5);
  buckets.updateBucket(6);
  buckets.applyBucket(1);
}

void CourseWorld::UpdateThingsAfter(bool scripts) {
  game::cBucketMan& buckets = *game::SSXApp->Buckets;
  buckets.updateBucket(2);
  buckets.updateBucket(3);
  if (scripts) scripts_->update();
  particles_->update();
  buckets.mergeBucket(1);
  buckets.updateBucket(4);
}

// cGame::gainFocus (World->init) and resetWorld.
void CourseWorld::Begin() {
  scripts_->initMissions();
  game::cBucketMan& buckets = *game::SSXApp->Buckets;
  buckets.mergeBucket(1);
  buckets.purgeBucket(1);
  buckets.purgeBucket(8);
  ai_->FocusMan->reset();
  world_->resetMap();
  scripts_->runGlobalScripts();
  scripts_->setupMissions();
}

// cGame::render, for a picture of the course from `view`.
const SsxGfxFrame* CourseWorld::Draw(const online::CameraView& view, float aspect, float nearCm, float farCm, float* depthNear,
                                     float* depthFar) {
  if (!sections_ || !game_->SkyBox) return nullptr;
  game::port::gAspect = aspect;
  game::port::gFrame = nullptr;
  // The game's view matrix (cCamera::updateCamMat's CamMat): the world into the camera's axes, x to the right, y up and z
  // ahead (CamAxisFlip), rows times the point, in cm.
  const online::Vec3 f = view.Forward(), r = view.Right(), u = online::Cross(r, f), eye = view.position * 100.0f;
  game::t4Matrix camMat = game::t4Matrix::Identity;
  const online::Vec3 axes[3] = {r, u, f};
  for (int c = 0; c < 3; ++c) {
    camMat.Matrix.M[0][c] = axes[c].x;
    camMat.Matrix.M[1][c] = axes[c].y;
    camMat.Matrix.M[2][c] = axes[c].z;
    camMat.Matrix.M[3][c] = -online::Dot(axes[c], eye);
  }
  // The game's angle is half of what a 4:3 picture shows across (cCamera::View); the view's is all of what any shows up
  // and down.
  const float half = std::atan(std::tan(view.fieldOfView * 0.5f) / 0.75f);
  if (!game_->ViewMan) game_->ViewMan = &views_;
  game_->renderView(camMat, half, nearCm, farCm);
  if (!game::port::gFrame) return nullptr;
  // GS z goes as A + B / distance (cm) through the screen matrix of the view (port/graphics_3d.cpp keeps it, as for the
  // depth fog); the host's depth is 1 - z / 2^24.
  const auto& graphics = static_cast<game::cPS2GraphicsMan&>(*graphics_);
  const auto z = [&](float d) {
    const game::t4Vector p = graphics.SavedScreenMatrix[0] * game::t4Vector(0.0f, 0.0f, d, 1.0f);
    return p.z / p.w;
  };
  constexpr float kZMax = 16777215.0f;
  const float d1 = 100.0f, d2 = 10000.0f, z1 = z(d1), z2 = z(d2);
  const float b = (z1 - z2) / (1.0f / d1 - 1.0f / d2), a = z1 - b / d1;
  *depthNear = 1.0f - a / kZMax;
  *depthFar = -b / kZMax / 100.0f;
  return game::port::gFrame;
}

}  // namespace ssx::online::ssx3
