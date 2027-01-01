#include "course_world.h"

#include <cstring>

#include "ssx/host/host_api.h"
#include "ssx/core/log.h"

#include "core/arena.h"
#include "ai/focusbox.h"
#include "bx/hashname.h"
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
#include "camera/camera.h"
#include "visualfx/avalanche.h"
#include "visualfx/fxloader.h"
#include "visualfx/renderstateman.h"
#include "visualfx/worldlightman.h"
#include "worldpainter/worldpainterman.h"
#include "render/irradiance.h"
#include "visualfx/visualeffectsman.h"
#include "render/ps2graphicsman.h"
#include "render/screentint.h"
#include "port/between_steps.h"
#include "port/graphics_native.h"
#include "visualfx/boardtrailfx.h"
#include "world/chunkresolve.h"
#include "world/world.h"
#include "worldpainter/worldpainterquery.h"
#include "world/worldcache.h"
#include "world/wscriptcache.h"
#include "wscript/wscriptman.h"
#include "visualfx/fogparticleman.h"
#include "visualfx/lensfx.h"
#include "visualfx/snowfall.h"
#include "main/gameobjnodes.h"
#include "main/crowdman2d.h"
#include "ssx/games/common/ea_shape.h"
#include "object/crowdman3d.h"
#include "visualfx/crowdrender2d.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <format>

namespace ssx::online::ssx3::game {

// render/graphicsman.cpp keeps this; the world's graphics manager sets it (CourseWorld).
cGraphicsMan* GrMan = nullptr;
extern tMaterialRecord gCrowdMaterial;  // what the flat crowds are drawn with (main/crowdman2d.cpp)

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

namespace {
std::unordered_map<const void*, unsigned int> gInstanceIds;  // of the things loaded, for what sounds of them
}  // namespace

// What the world's loader has for the rest of the game (outside.h): the scripts, which things there are, and the
// sections' banks of sounds, which the sounds have from the course (cSSXAudio::AttachAudioBank).
void onlineResolve(int type, tResourceID id, char* data) {
  if (type == kBxStreamData_ColdSpell && cWorld::getTheWorld()->getWScriptCache()->hasScriptData(id.m_Section)) {
    cWScriptMan::TheWScriptMan->loadSection(id.m_Section);  // cGame::loadWScriptManSection
  }
  if (type == kBxStreamData_Instance) gInstanceIds[data] = id.m_ID;
  if (type == kBxStreamData_AudioBank) noteWorld(kSC_AttachAudioBank, id.m_ID, 0, nullptr);
}
void onlineUnresolve(int type, tResourceID id, char* data) {
  if (type == kBxStreamData_Instance) {
    gInstanceIds.erase(data);
    std::erase_if(sSoundNotes.Attached, [&](const cSoundNotes::tAttached& a) { return a.Inst == reinterpret_cast<tInstanceRecord*>(data); });
  }
  if (type == kBxStreamData_AudioBank) noteWorld(kSC_UnAttachAudioBank, id.m_ID, 0, nullptr);
}

unsigned int onlineInstanceId(const tInstanceRecord* instance) {
  const auto it = gInstanceIds.find(instance);
  return it == gInstanceIds.end() ? 0xFFFFFFFF : it->second;
}

// What sounds of the course's things (sound/ssxSFX.cpp: WorldSound, AttachSound, DetachSound, UpdateAttachedSounds and
// CollisionSound), noted with where they are; the sounds play it.
void cSoundNotes::WorldSound(tInstanceRecord* inst, int sound) {
  if (!inst || sound == 0) return;
  const t4Vector at = inst->m_fmTransform.getOffset();
  noteWorld(kSC_WorldSound, onlineInstanceId(inst), sound, &at);
}

static t4Vector AttachedAt(tInstanceRecord* inst, int mesh) {
  cInstanceNode* node = inst->m_pActiveNode;
  if (mesh == -1) return node->getRootTransform()->getOffset();
  if (node->hasAnimMats()) return node->getAnimMat(mesh)->getOffset();
  return inst->m_fmTransform.getOffset();
}

void cSoundNotes::AttachSound(tInstanceRecord* inst, int sound, int mesh) {
  if (!inst || sound == 0 || inst->m_pActiveNode == 0) return;
  std::erase_if(Attached, [&](const tAttached& a) { return a.Inst == inst && a.Sound == sound; });
  Attached.push_back({inst, sound, mesh});
  const t4Vector at = AttachedAt(inst, mesh);
  noteWorld(kSC_AttachSound, onlineInstanceId(inst), sound, &at);
}

void cSoundNotes::DetachSound(tInstanceRecord* inst, int sound, int) {
  std::erase_if(Attached, [&](const tAttached& a) { return a.Inst == inst && a.Sound == sound; });
  noteWorld(kSC_DetachSound, onlineInstanceId(inst), sound, nullptr);
}

void cSoundNotes::UpdateAttachedSounds() {
  for (size_t i = 0; i < Attached.size();) {
    const tAttached a = Attached[i];
    if (a.Inst->m_pActiveNode == 0) {
      noteWorld(kSC_DetachSound, onlineInstanceId(a.Inst), a.Sound, nullptr);
      Attached.erase(Attached.begin() + static_cast<std::ptrdiff_t>(i));
      continue;
    }
    const t4Vector at = AttachedAt(a.Inst, a.Mesh);
    noteWorld(kSC_MoveAttached, onlineInstanceId(a.Inst), a.Sound, &at);
    ++i;
  }
}

// cPS2VisualEffectsMan's part that SSX Online has: the settings its base's constructor gives the graphics manager, and the
// lightning with its thunder, which each player has their own of, as the snow that falls. The
// others only hold settings, but for the plants, which sway in cut scenes alone.
class OnlineEffects : public cVisualEffectsMan {
public:
  OnlineEffects() { m_ScreenTint = new cScreenTint; }
  ~OnlineEffects() override { delete m_ScreenTint; }
  // cPS2VisualEffectsMan::update's end, for the one view: the course's render states where the camera is (fog, tint,
  // glow, draw distance) go to the graphics manager, which the frame's full-screen passes read.
  void update() override {
    m_ScreenTint->update();
    if (cScreenTint::PlayThunder()) noteWorld(kSC_PlayThunder, 0, 0, nullptr);
    commonUpdate(eRSCamera0);
    cGraphicsMan::getGraphicsMan()->UpdateFullScreenEffects(0);
  }
  void render() override { m_ScreenTint->render(); }
};

}  // namespace ssx::online::ssx3::game

namespace ssx::online::ssx3 {
namespace {
const CourseWorld* gStatesOf = nullptr;  // whose world painter the game's render states ask (cRenderStateMan)
int gWorlds = 0;                         // worlds there are, which share the game's light sets
// The fog volumes' and light halos' managers, which cGame makes once (main/game.cpp) and every world shares.
std::unique_ptr<game::cFogParticleMan> gFog;
std::unique_ptr<game::cLensFxMan> gLens;
}  // namespace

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
  game.SnowFall = new game::cSnowFall(2);  // as cGame makes it, after the flags
  new game::cAIVisualEffectsObjNode;       // the avalanches (cGame::load): a node of bucket 6, which frees it
  w->crowd3d_ = std::make_unique<game::cCrowdMan3d>();
  w->instances_ = std::make_unique<game::cInstanceMan>(0x80, 0x40);
  game.OcclusionMan = w->occlusion_.get();
  game.World = w->world_.get();
  game.InstanceMan = w->instances_.get();
  game::SSXApp->World = w->world_.get();
  w->lights_ = std::make_unique<game::cWorldLightMan>(w->nash_.get());
  game.WorldLightMan = w->lights_.get();
  if (!gFog) gFog = std::make_unique<game::cPS2FogParticleMan>();
  if (!gLens) gLens.reset(game::cLensFxMan::construct());
  game.FogMan = gFog.get();
  game.LensFxMan = gLens.get();
  ++gWorlds;
  if (game::cIrradianceDataBase::GetTheDataBase().mNumItem == 0) LoadLight(nullptr);  // until a world of the game's own is opened
  return w;
}

std::unique_ptr<CourseWorld> CourseWorld::Empty(game::cGame& game, game::cAI& ai) {
  std::string error;
  std::unique_ptr<CourseWorld> w = Make(game, ai, &error);
  if (!w) log::Error("SSX Online: {}", error);
  // A world painter of one section with nothing painted in it: every render state is the game's own default.
  else w->world_->m_pWorldPainterMan->init(1);
  return w;
}

std::unique_ptr<CourseWorld> CourseWorld::Open(const std::string& bigPath, int location, game::cGame& game, game::cAI& ai, std::string* error,
                                               std::shared_ptr<const std::vector<u8>> stream) {
  std::unique_ptr<CourseWorld> w = Make(game, ai, error);
  if (!w) return nullptr;
  w->stream_.Hold(std::move(stream));
  if (!w->stream_.Open(bigPath, error)) return nullptr;
  LoadLight(&w->stream_);
  // The flat crowds' pictures, which the game's code takes as they are: made only when every one it asks for is there.
  if (CrowdPictures(w->stream_)) {
    w->crowd2d_ = std::make_unique<game::cCrowdMan2d>();
  } else {
    log::Warn("SSX Online: the crowds' pictures (data/textures/crwd.ssh) can't be read; the crowds won't cheer");
  }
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
  w->stream_.Hurry(true);
  const auto where = static_cast<game::eBELocationID>(location);
  w->location_ = location;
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
  w->stream_.Hurry(false);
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
  game::gVisualEffectsMan = effects_.get();
  game::TheCrowdMan2d = crowd2d_.get();
  game::TheCrowdMan3d = crowd3d_.get();
  if (crowd2d_) game::gCrowdMaterial.m_sTexture = static_cast<short>(crowd2d_->mAnim->m_iCurrentFrameTexID);  // this world's pictures
  // The render states ask this world's painter (cGame::loadTrack's cRenderStateMan::init); there is one set in the game.
  if (gStatesOf != this && world_ && game::SSXApp && game::SSXApp->getGame()->getWorld() == world_.get()) {
    game::cRenderStateMan::purge();
    game::cWorldPainterMan::m_iCurrSection = 0;  // the section asked about is one of this world's
    game::cRenderStateMan::init();
    delete game::sSoundNotes.MusicQuery;
    delete game::sSoundNotes.MixQuery;
    game::sSoundNotes.MusicQuery = world_->m_pWorldPainterMan->getQuery(game::kWPR_MusicTrigger);  // cSSXAudio::InGameInit's
    game::sSoundNotes.MixQuery = world_->m_pWorldPainterMan->getQuery(game::kWPR_Mix);
    gStatesOf = this;
    PaintAsAtTheStart();
  }
}

game::tInstanceRecord* CourseWorld::Thing(u32 id) const {
  const game::tResourceID of(id);
  if (!sections_ || of.m_Section >= world_->getNumSections() || static_cast<int>(of.m_Index) >= world_->m_pWorldCache->getNumInstances(of.m_Section)) return nullptr;
  game::tInstanceRecord* thing = world_->m_pWorldCache->getInstance(of);
  return thing && thing->m_RID == of && thing->m_pModel && thing->m_pCollideRecord ? thing : nullptr;
}

// As intersect::instanceIntersect finds them: only the meshes with something in them are counted.
game::bxSphereTree* CourseWorld::Balls(const game::tInstanceRecord& thing, int mesh) const {
  constexpr int kByBalls = 3;
  if (thing.m_pCollideRecord->Method != kByBalls || mesh < 0 || mesh >= thing.m_pModel->m_iNumMeshes || !thing.m_pCollideRecord->CollideModel) return nullptr;
  game::tSphTreeList* all = world_->getSphereTreeInfo(&thing);
  const auto* meshes = game::ps2_ptr_cast<game::tMeshHeirarchyRecord*>(thing.m_pModel->m_MeshHeirarchy);
  if (!all || !all->MeshTree || !meshes[mesh].m_Mesh.m_pMesh) return nullptr;
  int number = 0;
  for (int i = 0; i < mesh; ++i) number += meshes[i].m_Mesh.m_pMesh ? 1 : 0;
  return number < all->NumMesh ? all->getMeshTree(number) : nullptr;
}

game::tSplineRecord* CourseWorld::Spline(u32 id) const {
  const game::tResourceID of(id);
  if (!sections_ || of.m_Section >= world_->getNumSections()) return nullptr;
  if (static_cast<int>(of.m_Index) >= world_->m_pWorldCache->mp_DataHeader->m_pSection[of.m_Section].m_iTable[game::kBxStreamData_Spline]) return nullptr;
  return world_->m_pWorldCache->getSpline(of);
}

void CourseWorld::PaintAsAtTheStart() const {
  if (!sections_ || gStatesOf != this) return;
  // The painter is asked about the section whose snow the player is on (cRenderStateMan::update), and nobody is on any
  // before the race's first step. In the game that is the course's from its film before the race on (m_inNIS); without it
  // the picture would be left untinted at the gate and only fade to the course's colours on the way down.
  for (const int location : {location_, static_cast<int>(sections_->mBELocationID)}) {
    if (location < 0) continue;
    const int section = sections_->getWorldSectionIDFromBELocationID(static_cast<game::eBELocationID>(location));
    if (section < 0 || static_cast<unsigned int>(section) >= world_->getNumSections() || !world_->m_pWorldPainterMan->hasLayerData(section)) continue;
    game::cWorldPainterMan::m_iCurrSection = section;
    for (int i = 0; i < game::kNumRenderStateQueryIds; ++i) {
      for (game::tWorldPainterQuery* query : game::cRenderStateMan::m_state[i].m_query) query->m_data->setDefaults();
      game::cRenderStateMan::resetQueries(static_cast<game::eRenderStateQueryId>(i));
    }
    if (effects_) effects_->update();  // for a picture before the first step
    break;
  }
}

CourseWorld::~CourseWorld() {
  if (!game_) return;
  Use();
  if (sections_ && sections_->KeepsAll) game::cAvalanche::keepAll(false);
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
  game_->SnowFall = nullptr;     // so did the snowfall
  game::gAIVisualEffectsMan = nullptr;  // and the avalanches' manager
  particles_.reset();
  crowd2d_.reset();  // its pictures go back to this world's graphics manager
  crowd3d_.reset();
  scripts_.reset();
  if (gStatesOf == this) {
    game::cRenderStateMan::purge();
    delete game::sSoundNotes.MusicQuery;
    delete game::sSoundNotes.MixQuery;
    game::sSoundNotes.MusicQuery = game::sSoundNotes.MixQuery = nullptr;
    gStatesOf = nullptr;
  }
  if (game_->WorldLightMan == lights_.get()) game_->WorldLightMan = nullptr;
  lights_.reset();
  world_.reset();
  game_->World = nullptr;
  game::SSXApp->World = nullptr;
  occlusion_.reset();
  if (game_->Nash == nash_.get()) game_->Nash = nullptr;
  nash_.reset();
  if (game_->ViewMan == &views_) game_->ViewMan = nullptr;
  effectTextures_.reset();
  if (gWorlds == 1) {  // the last world: they go before the graphics manager, which the lens manager tells
    game_->FogMan = nullptr;
    game_->LensFxMan = nullptr;
    gLens.reset();
    gFog.reset();
  }
  effects_.reset();
  game::gVisualEffectsMan = nullptr;
  bezier_.reset();
  game::cBezierMan::TheBezierMan = nullptr;
  game::cGraphicsMan::TheGraphicsMan = nullptr;
  game::GrMan = nullptr;
  graphics_.reset();
  if (--gWorlds == 0) game::cIrradianceDataBase::GetTheDataBase().Purge();  // given back with the last world
}

// Whether the flat crowds' pictures are there for the game's code (visualfx/crowdrender2d.cpp's loadCrowdTextures), which
// looks each one up in data/textures/crwd.ssh by name and draws it as it finds it.
bool CourseWorld::CrowdPictures(const WorldStream& stream) {
  std::vector<u8> bytes;
  std::vector<games::common::ShapeImage> shapes;
  if (!stream.ReadLoose("data/textures/crwd.ssh", bytes) || !games::common::ReadShapeFile(bytes, shapes)) return false;
  const game::tCrowdAnim& set = game::gCrowdTexSets[0];
  for (int i = 0; i < set.iNumFrame; ++i) {
    const auto found = std::find_if(shapes.begin(), shapes.end(), [&](const games::common::ShapeImage& s) { return s.shortName == set.sFrames[i]; });
    if (found == shapes.end() || found->image.Empty()) return false;
  }
  return set.iNumFrame > 0;
}

// The named sets of light (cIrradianceDataBase::Load, data/worlds/irr.dat: a count, the names, 8 bytes each, then the
// sets), checked first: the game's code trusts it. Without a readable file (or a stream) there is one plain white set,
// as every name asked for then gives the first.
void CourseWorld::LoadLight(const WorldStream* stream) {
  game::cIrradianceDataBase& base = game::cIrradianceDataBase::GetTheDataBase();
  base.Purge();
  std::vector<u8> file;
  constexpr size_t kName = 8, kSet = sizeof(game::cIrradiance);
  i32 count = 0;
  if (stream && stream->ReadLoose("DATA/WORLDS/IRR.DAT", file) && file.size() >= 4) std::memcpy(&count, file.data(), 4);
  const bool ok = count > 0 && static_cast<size_t>(count) <= (file.size() - 4) / (kName + kSet);
  if (!ok && stream) log::Warn("SSX 3: the world's light sets (irr.dat) can't be read; models have plain light");
  const int n = ok ? count : 1;
  base.mNumItem = n;
  base.mIrradianceNames = new char[static_cast<size_t>(n) * kName]();
  base.mIrradianceArray = reinterpret_cast<game::cIrradiance*>(new char[static_cast<size_t>(n) * kSet]);
  if (ok) {
    std::memcpy(base.mIrradianceNames, file.data() + 4, static_cast<size_t>(n) * kName);
    std::memcpy(base.mIrradianceArray, file.data() + 4 + static_cast<size_t>(n) * kName, static_cast<size_t>(n) * kSet);
    for (int i = 0; i < n; ++i) base.mIrradianceNames[i * kName + kName - 1] = 0;  // the names are compared as strings
  } else {
    base.mIrradianceArray[0].Clear();
    base.mIrradianceArray[0].AddAmbient(game::t3Vector(1.0f, 1.0f, 1.0f));
  }
}

void CourseWorld::KeepAll() {
  if (!sections_) return;
  sections_->KeepsAll = true;
  game::cAvalanche::keepAll(true);
}

void CourseWorld::FocusAgain() {
  for (int v = 0; v < looks_; ++v) Focus(focuses_[v].at, focuses_[v].far, v);
}

// cCamera::updateStreamFocus.
void CourseWorld::Focus(const game::t4Vector& at, float far, int view) {
  if (!sections_ || view >= game::cGameViewMan::kMostViews) return;
  looks_ = std::max(looks_, view + 1);
  Look& look = focuses_[view];
  look.at = at, look.far = far;
  const auto id = static_cast<game::eStreamFocusID>(game::kStreamFocus_0 + view);
  const float near = far / game::SSXApp->RenderDistance;  // the race only ever waits for what the PS2 waited for
  const float safe = std::clamp(near * (2.0f / 3.0f), 15000.0f, 30000.0f);
  world_->enableStreamFocus(id, true);
  world_->setStreamFocus(id, at, far * 1.5f);
  game::t4Vector position;
  float radius = 0.0f;
  look.ready = world_->getStreamFocus(id, position, radius) && (safe <= radius || near <= radius);
}

// cGame::updateStreamLoading while the view or the section manager waits for data: the game stands still, frame after
// frame, until both have it. A race here goes by a clock that others may share, so it is all waited for within the step.
void CourseWorld::Wait() {
  if (Ready() && sections_->m_bStreamReady) return;
  const bool section = !sections_->m_bStreamReady;
  game::cWorldCache& cache = *world_->m_pWorldCache;
  cache.m_StreamMan.limitBandWidth(false);
  stream_.Hurry(true);
  bool flush = true;
  int steps = 0;
  // As in Open: never longer than it takes to read the whole world, so a damaged file can't keep the race waiting.
  constexpr int kMostSteps = 100000;
  while ((!Ready() || !sections_->m_bStreamReady) && steps++ < kMostSteps) {
    Stream();
    FocusAgain();
    if (!sections_->m_bStreamReady) sections_->update();
    if (flush && !Ready()) {
      FocusAgain();
      cache.flushInActivePages();
      flush = false;
    }
  }
  cache.m_StreamMan.limitBandWidth(true);
  stream_.Hurry(false);
  if (steps > kMostSteps) log::Warn("SSX 3: the course around the rider doesn't load; the race goes on without it");
  else log::Debug("SSX 3: waited {} steps for {} at ({:.0f}, {:.0f}, {:.0f})", steps, section ? "a section" : "the course around the view", focuses_[0].at.x, focuses_[0].at.y, focuses_[0].at.z);
}

void CourseWorld::StreamIn(const game::t4Vector& at, float times, int view) {
  if (!sections_ || view >= game::cGameViewMan::kMostViews) return;
  const auto id = static_cast<game::eStreamFocusID>(game::kStreamFocus_0 + view);
  const float focus = 45000.0f * times, enough = 20000.0f * times;  // cm, as cGFNextHeatState has them
  world_->enableStreamFocus(id, true);
  world_->setStreamFocus(id, at, focus);
  game::cWorldCache& cache = *world_->m_pWorldCache;
  cache.m_StreamMan.limitBandWidth(false);
  stream_.Hurry(true);
  // As in Open: never longer than it takes to read the whole world, so a damaged file can't keep the race waiting.
  constexpr int kMostSteps = 100000;
  // Farther than the game asks for there may be nothing more to come, so that only goes on while something does.
  constexpr int kMostForNothing = 60;
  int steps = 0, since = 0;
  game::t4Vector pos;
  float radius = 0.0f, before = 0.0f;
  while (steps++ < kMostSteps) {
    Stream();
    if (cache.m_WorldView.getTestFocus(id, pos, radius) && radius >= enough) break;
    since = radius > before ? 0 : since + 1;
    before = std::max(before, radius);
    if (times > 1.0f && radius >= enough / times && since > kMostForNothing) break;
  }
  cache.m_StreamMan.limitBandWidth(true);
  stream_.Hurry(false);
  if (steps > 1) log::Debug("SSX 3: {:.0f} cm around ({:.0f}, {:.0f}, {:.0f}) streamed in, in {} steps", radius, at.x, at.y, at.z, steps);
}

// cGame::updateStreamLoading's part once the stream is ready.
void CourseWorld::Update() {
  if (!sections_) return;
  if (sections_->mbLocationIsActivated && (been_.empty() || been_.back().location != sections_->mBELocationID)) {
    std::erase_if(been_, [&](const Been& b) { return b.location == sections_->mBELocationID; });
    been_.push_back({sections_->mBELocationID, sections_->mMode});
    log::Debug("SSX 3: the race is on location {}, mode {}", static_cast<int>(sections_->mBELocationID), static_cast<int>(sections_->mMode));
  }
  Wait();
  if (sections_->KeepsAll) FindSkies();
  // The world lets go of what it no longer needs once some frames have been drawn since (cWorldCache::updatePages). A
  // frame here is in the player's hands as soon as it is made, so a step with none drawn (nobody looking, or a check
  // run) counts as one too.
  Stream();
  sections_->update();
  effects_->update();  // as the visual effects object node does in cGame's update
}

// Whether `at` is in the location's own section (its course's or station's, not the ways to and from it), going by the box
// around the section's tree, which the world's index has for every section, loaded or not.
bool CourseWorld::On(int location, const game::t4Vector& at, bool ways) const {
  constexpr float kAboveBelow = 2000.0f;  // cm: riders in the air above it are on it
  if (location < 0 || location >= static_cast<int>(std::size(game::cSectionMan::mLocationMap))) return false;
  const game::tLocationMap& map = game::cSectionMan::mLocationMap[location];
  game::cWorldView& view = world_->m_pWorldCache->m_WorldView;
  for (int i = 0; i < std::min(map.iNumSection, static_cast<int>(std::size(map.iBESectionID))); ++i) {
    const int id = map.iBESectionID[i];
    if (id < 0 || id >= static_cast<int>(std::size(game::cBELibrary::sectionDB))) continue;
    const game::eBESectionType type = game::cBELibrary::sectionDB[id].type;
    if (type != game::kSECTIONTYPE_COURSE && type != game::kSECTIONTYPE_HUB && !(ways && type == game::kSECTIONTYPE_SPOKE)) continue;
    const int section = sections_->getWorldSectionIDFromBESectionID(static_cast<game::eBESectionID>(id));
    if (section < 0 || static_cast<unsigned int>(section) >= view.getNumSections() || !view.mp_Section[section].m_pRootNode) continue;
    const game::tBxBSPNode& box = *view.mp_Section[section].m_pRootNode;
    if (at.x >= box.m_v4BoxMin.x && at.x <= box.m_v4BoxMax.x && at.y >= box.m_v4BoxMin.y && at.y <= box.m_v4BoxMax.y &&
        at.z >= box.m_v4BoxMin.z - kAboveBelow && at.z <= box.m_v4BoxMax.z + kAboveBelow) {
      return true;
    }
  }
  return false;
}

// The game has one sky, that of the peak that was gone on to last (cSectionMan::skySwap). Players at one window may be on
// different ones, so each sees that of the latest location they are on; between two it stays as it is.
void CourseWorld::FindSkies() {
  for (int v = 0; v < looks_; ++v) {
    for (auto b = been_.rbegin(); b != been_.rend(); ++b) {
      if (!On(b->location, focuses_[v].at)) continue;
      focuses_[v].skyOf = b->location;
      break;
    }
  }
}

namespace {
// Where a part of the mountain is, or for one of the ways between two locations, which one it goes to: from a peak's lodge to its
// courses, and from a race course or the backcountry down to the next lodge. -1 for what is neither.
int LocationOfPart(int part) {
  const auto& all = game::cSectionMan::mLocationMap;
  if (part < 0 || part >= static_cast<int>(std::size(game::cBELibrary::sectionDB))) return -1;
  const game::eBESectionType type = game::cBELibrary::sectionDB[part].type;
  if (type == game::kSECTIONTYPE_COURSE || type == game::kSECTIONTYPE_HUB) {
    for (int i = 0; i < game::kLOCATION_DEBUG; ++i) {
      if (all[i].iBESectionID[0] == part) return i;
    }
  }
  if (type != game::kSECTIONTYPE_SPOKE) return -1;
  for (int i = 0; i < game::kLOCATION_HUB_A; ++i) {
    const game::tLocationMap& course = all[i];
    const bool backcountry = i == game::kLOCATION_ABC1 || i == game::kLOCATION_DBC2 || i == game::kLOCATION_EBC3;
    if (course.iBESectionID[1] == part && !backcountry) return i;
    if (course.iBESectionID[backcountry ? 1 : 2] != part) continue;
    for (int hub = game::kLOCATION_HUB_A; hub < game::kLOCATION_DEBUG; ++hub) {
      if (std::find(std::begin(all[hub].iBESectionID), std::end(all[hub].iBESectionID), part) != std::end(all[hub].iBESectionID)) return hub;
    }
  }
  return -1;
}
}  // namespace

bool CourseWorld::FollowOn(int part, bool keeps) {
  const int to = LocationOfPart(part), now = static_cast<int>(sections_->mBELocationID);
  if (to < 0) return false;
  const bool onTheWay = game::cBELibrary::sectionDB[part].type == game::kSECTIONTYPE_SPOKE;
  // Steps down the way to the next location. What they come from goes as that one is loaded, so it must be behind them: the
  // scripts stand two and a half seconds or more down the way, and those that go over six more, when all of it is in.
  constexpr int kLoad = 150, kGoOver = kLoad + 360;
  onTheWay_ = onTheWay ? onTheWay_ + 1 : 0;
  const bool busy = sections_->getNextActiveEvent(nullptr) != nullptr;
  const auto been = std::find_if(been_.begin(), been_.end(), [&](const Been& b) { return b.location == to; });
  const auto mode = been != been_.end() ? static_cast<game::eSectionManMode>(been->mode) : game::kSMMode_Default;
  if (to == now) {
    if (!sections_->mbLocationIsActivated && (!onTheWay || (!busy && onTheWay_ >= kGoOver))) {
      log::Info("SSX Online: the world goes over to location {}, which the rider watched {}", to, onTheWay ? "is on the way to" : "is on");
      sections_->activate(static_cast<game::eBELocationID>(to), mode);
    }
    return true;
  }
  const game::tLocationMap& here = game::cSectionMan::mLocationMap[now];
  const bool ahead = onTheWay && sections_->mbLocationIsActivated && std::find(std::begin(here.iBESectionID), std::end(here.iBESectionID), part) != std::end(here.iBESectionID);
  if (busy || (ahead && onTheWay_ < kLoad)) return true;
  if (keeps) KeepAll();
  log::Info("SSX Online: location {} is {}, as the rider watched is on part {}", to, ahead ? "brought in" : "gone over to", part);
  if (ahead) sections_->load(static_cast<game::eBELocationID>(to), mode);
  else sections_->activate(static_cast<game::eBELocationID>(to), mode);
  sections_->tiggerskyswap();
  return true;
}

void CourseWorld::Follow(const game::t4Vector& at, std::span<const int> route, int part, bool keeps) {
  if (sections_ && FollowOn(part, keeps)) return;
  if (!sections_ || !sections_->mbLocationIsActivated || On(sections_->mBELocationID, at)) return;
  if (sections_->getNextActiveEvent(nullptr)) return;  // a part that is still on its way in or out can't be turned round
  // The latest of them that they are on: places where two meet are left to the one gone on to.
  for (auto b = been_.rbegin(); b != been_.rend(); ++b) {
    if (b->location == sections_->mBELocationID || !On(b->location, at)) continue;
    log::Info("SSX Online: the world goes over to location {}, where the rider watched is", b->location);
    if (keeps) KeepAll();
    sections_->activate(static_cast<game::eBELocationID>(b->location), static_cast<game::eSectionManMode>(b->mode));
    sections_->tiggerskyswap();
    return;
  }
  if (On(sections_->mBELocationID, at, true)) return;  // on its way out of what is there
  // The furthest on of the route, which is where somebody between two is going.
  constexpr int kLocations = static_cast<int>(std::size(game::cSectionMan::mLocationMap)) - 1;  // without the one for tests
  const int count = route.empty() ? kLocations : static_cast<int>(route.size());
  for (const bool ways : {false, true}) {
    for (int i = count - 1; i >= 0; --i) {
      const int location = route.empty() ? i : route[static_cast<size_t>(i)];
      if (location < 0 || location >= kLocations || location == sections_->mBELocationID || !On(location, at, ways)) continue;
      log::Info("SSX Online: the world goes over to location {}, where this race hasn't been but the rider watched is", location);
      if (keeps) KeepAll();
      sections_->activate(static_cast<game::eBELocationID>(location), been_.empty() ? game::kSMMode_None : static_cast<game::eSectionManMode>(been_.back().mode));
      sections_->tiggerskyswap();
      return;
    }
  }
}

void CourseWorld::Settle() {
  constexpr int kMostSteps = 10000;  // far more than it takes; a damaged file can't keep the race waiting
  game::cWorldCache& cache = *world_->m_pWorldCache;
  cache.m_StreamMan.limitBandWidth(false);
  stream_.Hurry(true);
  int steps = 0;
  while (sections_->getNextActiveEvent(nullptr) && steps < kMostSteps) sections_->update(), Stream(), ++steps;
  cache.m_StreamMan.limitBandWidth(true);
  stream_.Hurry(false);
  if (steps == kMostSteps) log::Warn("SSX 3: parts of the mountain are neither in nor out; the race goes on");
  else if (steps) log::Debug("SSX 3: the parts of the mountain were settled in {} steps", steps);
}

// With several players nothing goes while they ride (KeepAll), so that nobody loses the ground to another who is further on.
// When one of them travels (`view`, to `location`), what is nowhere near anybody can: all stays that is in the location of
// one of them, in those that share a part with it, and in those that share one with these.
void CourseWorld::LetGo(int location, int view) {
  if (!sections_->KeepsAll) return;
  constexpr int kSections = 50, kFirstSky = 43;  // cSectionMan's; the skies, and what is there for all of them, are kept
  bool kept[kSections] = {};
  const auto keep = [&](const game::tLocationMap& map) {
    for (int i = 0; i < std::min(map.iNumSection, static_cast<int>(std::size(map.iBESectionID))); ++i) {
      if (map.iBESectionID[i] >= 0 && map.iBESectionID[i] < kSections) kept[map.iBESectionID[i]] = true;
    }
  };
  for (int v = 0; v < looks_; ++v) {
    const int at = v == view ? location : focuses_[v].skyOf;
    if (at < 0) return;  // nobody knows where they are yet
    keep(game::cSectionMan::mLocationMap[at]);
  }
  for (int further = 0; further < 2; ++further) {
    bool before[kSections];
    std::copy(std::begin(kept), std::end(kept), before);
    for (const game::tLocationMap& map : game::cSectionMan::mLocationMap) {
      const int parts = std::min(map.iNumSection, static_cast<int>(std::size(map.iBESectionID)));
      if (std::any_of(map.iBESectionID, map.iBESectionID + parts, [&](int id) { return id >= 0 && id < kSections && before[id]; })) keep(map);
    }
  }
  int gone = 0;
  for (int id = 0; id < kFirstSky; ++id) {
    if (kept[id] || !sections_->isSectionLoaded(static_cast<game::eBESectionID>(id))) continue;
    sections_->unloadSection(static_cast<game::eBESectionID>(id));
    ++gone;
  }
  if (!gone) return;
  log::Debug("SSX 3: {} parts of the mountain that nobody is near go", gone);
  Settle();
}

void CourseWorld::GoTo(int location, const game::t4Vector& at, int view) {
  if (location < 0 || location >= static_cast<int>(std::size(game::cSectionMan::mLocationMap))) location = location_;
  if (!sections_ || location < 0) return;
  Settle();
  LetGo(location, view);
  if (!sections_->mbLocationIsActivated || sections_->mBELocationID != location) {
    log::Info("SSX 3: the world goes over to location {}", location);
    const auto first = std::find_if(been_.begin(), been_.end(), [&](const Been& b) { return b.location == location; });
    sections_->activate(static_cast<game::eBELocationID>(location), first != been_.end() ? static_cast<game::eSectionManMode>(first->mode) : game::kSMMode_Default);
    sections_->tiggerskyswap();
    Settle();
  }
  StreamIn(at, 1.0f, view);
  log::Debug("SSX 3: the mountain takes {} MB", game::port::arena_bytes_in_use() >> 20);
}

void CourseWorld::GoOn(const game::t4Vector& at, bool putBack, int view) {
  if (view >= game::cGameViewMan::kMostViews) return;
  int& ridingOn = focuses_[view].ridingOn;
  constexpr int kLate = 600;  // steps, 10 s: boxes reach over a part's upper end, where they ride up to 7 s before the place
  if (!sections_ || sections_->mbLocationIsActivated || sections_->mBELocationID == game::kLOCATION_DEBUG) {
    ridingOn = 0;
    return;
  }
  ridingOn = On(static_cast<int>(sections_->mBELocationID), at) ? ridingOn + 1 : 0;
  if (!putBack && ridingOn < kLate) return;
  ridingOn = 0;
  log::Info("SSX Online: the world goes on to location {}, as the rider {}", static_cast<int>(sections_->mBELocationID),
            putBack ? "was put back while it waited" : "is past where its scripts do it");
  sections_->activate(sections_->mBELocationID, game::kSMMode_Default);
}

void CourseWorld::Stream() {
  auto& graphics = static_cast<game::cPS2GraphicsMan&>(*graphics_);
  if (graphics.m_iRenderFrame == framesSeen_) {
    ++graphics.m_iRenderFrame;
    // A frame with no patches drawn, for the patch cache too: it forgets patches within a few frames, before the world
    // lets their memory go five frames after their section (cPS2BezierMan::DrawPatches ages it once a drawn frame).
    static_cast<game::cPS2BezierMan&>(*bezier_).mCache.Age();
  }
  framesSeen_ = graphics.m_iRenderFrame;
  world_->update();
}

void CourseWorld::Work(Gate gate) {
  if (!sections_ || location_ < 0 || gate <= gate_) return;
  gate_ = gate;
  const int section = sections_->getWorldSectionIDFromBELocationID(static_cast<game::eBELocationID>(location_));
  if (section < 0 || static_cast<unsigned int>(section) >= world_->getNumSections()) return;
  // cGFGateState::runScript.
  const char* const name = gate == Gate::Open ? "StartgateOpen" : "StartlightBegin";
  const bool there = scripts_->isFunc(static_cast<unsigned int>(section), game::GetHashValue32(name));
  log::Debug("SSX 3: the starting gate: {}{}", name, there ? "" : ", which this course hasn't");
  if (there) scripts_->runFunc(static_cast<unsigned int>(section), game::GetHashValue32(name));
  game::SSXApp->Buckets->mergeBucket(1);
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
  game::port::world_stepped();
  game::cBucketMan& buckets = *game::SSXApp->Buckets;
  buckets.updateBucket(2);
  buckets.updateBucket(3);
  if (scripts) scripts_->update();
  if (crowd2d_) crowd2d_->update();
  if (crowd3d_) crowd3d_->update();
  particles_->update();
  buckets.mergeBucket(1);
  buckets.updateBucket(4);
}

// cGame::gainFocus (World->init) and resetWorld.
void CourseWorld::Begin() {
  gate_ = Gate::Closed;
  game::sSoundNotes.PaintedMix = game::sSoundNotes.PaintedType = game::sSoundNotes.PaintedValue = -2;  // said again
  scripts_->initMissions();
  game::cBucketMan& buckets = *game::SSXApp->Buckets;
  buckets.mergeBucket(1);
  buckets.purgeBucket(1);
  buckets.purgeBucket(8);
  ai_->FocusMan->reset();
  world_->resetMap();
  if (crowd2d_) crowd2d_->clear();
  if (crowd3d_) crowd3d_->reset();
  particles_->reset();
  scripts_->runGlobalScripts();
  scripts_->setupMissions();
  PaintAsAtTheStart();
}

// cGame::render, for a picture of the course from `view`.
const SsxGfxFrame* CourseWorld::Draw(int number, const online::CameraView& view, float aspect, float between, float nearCm, float farCm, float* depthNear,
                                     float* depthFar, online::CourseGlow* glow, online::CourseTint* tint) {
  if (!sections_ || !game_->SkyBox) return nullptr;
  game::port::gAspect = aspect;
  game::port::gFrame = nullptr;
  game::port::gfx::later_passes = {};
  game::gBoardTrailBetween = between;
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
  // With several views the game's drawing always finds the one that is drawn as its first: the weather, light and air there
  // change places with the first one's until the picture is done.
  game::cGameViewMan& views = *game_->ViewMan;
  const bool several = views.NumViews > 1 && number < views.NumViews;
  auto& counted = static_cast<game::cPS2GraphicsMan&>(*graphics_);
  const int frames = counted.m_iRenderFrame;
  const auto change = [&] {
    if (number > 0) std::swap(game::cRenderStateMan::m_state[game::eRSCamera0], game::cRenderStateMan::m_state[game::eRSCamera0 + number]);
  };
  if (several) {
    views.View = views.Views[number], views.m_uiCurrentView = static_cast<unsigned int>(number);
    change();
    effects_->commonUpdate(game::eRSCamera0);  // not the lightning, which goes by steps
    graphics_->UpdateFullScreenEffects(0);
  }
  // What is drawn around the camera (the sky, cSkyBox::render; lens flares) goes by the game camera's position, which is
  // where its last step left it; the view is drawn from between steps, so for the picture the camera is put at its eye.
  // Avalanches (cAvalanche::render) even set the camera's view and planes again, for all that is drawn after them: with those
  // of its last step the course shook under the riders, and its depths didn't fit what was drawn before.
  game::cCamera* camera = game_->ViewMan->View;
  game::t4Vector stepped, steppedAhead;
  game::t4Matrix steppedMat;
  float steppedView = 0.0f, steppedNear = 0.0f, steppedFar = 0.0f;
  if (camera) {
    stepped = camera->getPose().P, steppedAhead = camera->Direction, steppedMat = camera->CamMat;
    steppedView = camera->View, steppedNear = camera->Near, steppedFar = camera->Far;
    camera->setPosition(game::t4Vector(eye.x, eye.y, eye.z, 1.0f));
    camera->CamMat = camMat;
    camera->Direction = game::t4Vector(f.x, f.y, f.z, 0.0f);
    camera->View = half, camera->Near = nearCm, camera->Far = farCm;
  }
  game::cSkyBox& sky = *game_->SkyBox;
  const int skyBefore = sky.getSection();
  if (const int of = several && sections_->KeepsAll ? focuses_[number].skyOf : -1; of >= 0) {
    const auto id = static_cast<game::eBESectionID>(game::cSectionMan::mLocationMap[of].iBESkySectionID);
    if (id >= 0 && sections_->isSectionLoaded(id)) sky.setSection(sections_->getWorldSectionIDFromBESectionID(id));
  }
  game::port::gfx::set_exact_eye({double{view.position.x} * 100.0, double{view.position.y} * 100.0, double{view.position.z} * 100.0});
  game_->renderView(camMat, half, nearCm, farCm);
  if (sky.getSection() != skyBefore) sky.reset(), sky.setSection(skyBefore);
  if (camera) {
    camera->setPosition(stepped);
    camera->CamMat = steppedMat, camera->Direction = steppedAhead;
    camera->View = steppedView, camera->Near = steppedNear, camera->Far = steppedFar;
  }
  if (several) {
    change();
    views.View = views.Views[0], views.m_uiCurrentView = 0;
    if (number > 0) counted.m_iRenderFrame = frames;  // one picture of several parts: what goes after so many frames goes no sooner
  }
  if (!game::port::gFrame) return nullptr;
  // GS z goes as A + B / distance (cm) through the screen matrix of the view (port/graphics_3d.cpp keeps it, as for the
  // depth fog); the host's depth is z / 2^24.
  const auto& graphics = static_cast<game::cPS2GraphicsMan&>(*graphics_);
  constexpr float kZMax = 16777215.0f;
  const float(*screen)[4] = graphics.SavedScreenMatrix[0].Matrix.M;
  *depthNear = screen[2][2] / screen[2][3] / kZMax;
  *depthFar = screen[3][2] / screen[2][3] / kZMax / 100.0f;
  // The glow and the tint of the whole picture, for when the riders are in it too (graphics_record.cpp's passes, in whose
  // units 128 is 1).
  *glow = {}, *tint = {};
  if (const auto& g = game::port::gfx::later_passes.glow) {
    const float kept = static_cast<float>(g->thresholdFix) / 128.0f;  // of what is over the threshold
    glow->threshold = static_cast<float>(g->threshold) / 255.0f * kept;
    glow->gain = static_cast<float>(g->captureGrey) / 128.0f * kept;
    glow->blurGain = static_cast<float>(g->tapGrey) * 4.0f / 128.0f;
    glow->picture = static_cast<float>(g->frameFix) / 128.0f;
    glow->wide = static_cast<float>(g->strength[2]) / 128.0f;
    glow->widest = static_cast<float>(g->strength[3]) / 128.0f;
  }
  if (const auto& t = game::port::gfx::later_passes.tint) {
    tint->scale = {t->scale[0], t->scale[1], t->scale[2]};
    tint->add = {t->add[0], t->add[1], t->add[2]};
  }
  return game::port::gFrame;
}

}  // namespace ssx::online::ssx3
