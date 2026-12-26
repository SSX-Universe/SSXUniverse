// What the copies of the game's world, objects and scripts find in parts of the game that aren't copied yet, or in the
// port. This file is ours, like outside.cpp. Each is copied from where it is named, or (marked) stands in for it.
#include "common.h"
#include "outside.h"

#include "ai/focusbox.h"
#include "bx/bxvertex.h"
#include "intersect/worldinttypes.h"
#include "main/sectionman.h"
#include "object/objnode.h"
#include "render/garbageman.h"
#include "render/graphicsman.h"
#include "render/particle.h"
#include "render/vu0patch.h"
#include "wscript/wscriptman.h"
#include "render/detailsystem.h"
#include "visualfx/lightglow.h"
#include "render/bezierman.h"
#include "render/depthfog.h"
#include "render/bxps2tex.h"
#include "render/irradiance.h"
#include "visualfx/visualeffectsman.h"
#include "visualfx/renderstateman.h"
#include "visualfx/fogparticleman.h"
#include "visualfx/boardtrailfx.h"
#include "render/snowfalltoggles.h"
#include "confman/cfm_sav.h"
#include "render/ps2graphicsman.h"
#include "render/tube.h"
#include "visualfx/avalanche.h"
#include "visualfx/aivisualeffectsman.h"
#include "eamath.h"
#include "world/worldinterface.h"
#include "visualfx/worldlightman.h"

namespace ssx::online::ssx3::game {

// visualfx/visualeffectsman (set by its constructor)
cVisualEffectsMan* gVisualEffectsMan = 0;

// render/vifpacket.cpp
sTextureState sTextureState::s_defaultTextureState;
sDrawState sDrawState::s_defaultDrawState;
tVu0Patch gVu0Patch;

// visualfx/cheatfx_init.cpp: the lines avalanches draw for the developers.
tBxVertex vertlist[2048];
tBxVertex collisionvertlist[64];

// visualfx/cheatfx_init.cpp and avalanche.cpp's zeroed .bss: the avalanches and their parts.
tActiveAvalancheNode cAvalanche::m_activeNodes[64];
tAvalancheNode* cAvalanche::m_nodeList[256];
tActiveAvalanche cAvalanche::m_activeAvalanches[16];
// visualfx/airstreamer.cpp: the manager of the avalanches, made with the course's world (../course_world.cpp).
cAIVisualEffectsMan* gAIVisualEffectsMan = 0;

// render/vifpacket.cpp: the tubes' vertices, and the records of the path arrows they draw; a table of sines.
tBxVertex cSimpleTube::m_vertices[262];
float* buildSinTable(float* table)
{
    for (int i = 0; i < 640; i++) {
        table[i] = EA::Math::fSin(i * 0.012271846f);
    }
    return table;
}


// render/vifpacket.cpp: the patch grids' base matrix, with the grids' texture coordinates kept after it
// (render/ps2bezierman.cpp's tBezierUvTables), and the VU1 bezier programs' places, which nothing natively runs.
namespace {
struct tPatchBase {
    tPatchBase() : Matrix(0.5f, 0.0f, 0.0f, 0.5f, 0.0f, -0.5f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f) {}
    t4Matrix Matrix;
    t2Vector Grid6[8][6];
    t2Vector Grid8[8][8];
};
tPatchBase sPatchBase;
} // namespace
t4Matrix& gPatchBaseMatrix = sPatchBase.Matrix;
int64_t kBezierVUProgramsLevel0[12];
int64_t kBezierVUProgramsLevel1[12];
int64_t kBezierVUProgramsLevel2[12];
int64_t kBezierVUProgramsLevel3[12];

// render/bxshadow.cpp
cBezierMan* cBezierMan::TheBezierMan = 0;
int cDepthFog::m_Enable = 1;
int cDepthFog::m_OverrideWP = 0;
float cDepthFog::m_NearPlane = 8500.0f;
float cDepthFog::m_FarPlane = 30000.0f;
int cDepthFog::m_Exponent = 1;
float cDepthFog::m_Density = 5.0f;
float cDepthFog::m_XBoxDensityScale = 0.8f;
int cDetailSystem::m_Enable = 1;
float cDetailSystem::m_SpinScale = -0.0045f;
float cDetailSystem::m_PS2SparkleCount = 8.0f;
float cDetailSystem::m_PS2SparkleSize = 10.0f;
float cDetailSystem::m_PS2MinSparkleSize = 0.0f;
float cDetailSystem::m_PS2MaxSparkleSize = 3.0f;
float cDetailSystem::m_XBoxNumSparkles = 8.0f;
float cDetailSystem::m_XBoxSize = 10.0f;
float cDetailSystem::m_XBoxMinSize = 0.0f;
float cDetailSystem::m_XBoxMaxSize = 3.0f;

// render/vifpacket.cpp
tARGB cDepthFog::m_Colour(1.0f, 0.462f, 0.568f, 0.741f);
t4Vector gLightSetup[3];
cIrradianceDataBase cIrradianceDataBase::TheDataBase;
const t4Vector cIrradiance::kv4White(1.0f, 1.0f, 1.0f, 1.0f);

// render/ps2glow.cpp and bxps2ds.cpp: zeroed .bss, as the PS2 had them.
int gGlowNearIndex[2];
int gGlowFarIndex[2];
int gGlowFogColour[2];
int gGlowFogExponent[2];
float gGlowFogDensity[2];
tTexUsage mTexStats[16000];

// ai/all_in_one_ai.cpp
const t4Vector kRiderBoxOffset(15000.0f, 15000.0f, 15000.0f, 0.0f);

// The game's zeroed globals, which the decomp still takes from the program's .bss (render/graphicsman.cpp,
// object/objnode.cpp).
int cGarbageMan::mCurCan;
cGarbageMan* cGarbageMan::mCan[4];
unsigned int cSortObjNode::ObjNodeSortIndex;
unsigned int cSortObjNode::ObjNodeNoSortIndex;

// The folders cSectionMan loads from (main/sectionman.cpp): the world's name follows, after an underscore where the
// world has more than one section.
extern const char D_0047B470[] = "data/worlds/_";
extern const char D_0047B480[] = "data/worlds/";

// The port's (game/graphics_ps2.cpp and graphics_record.cpp): the VU1 programs' addresses, which the loader writes
// into the world's DMA lists, and whether the VU0 routines cull. Nothing here runs those lists.
char D_2270[16];
char D_22C8[16];
char D_2320[16];
char D_2358[16];
char D_2400[16];

// The port's (game/interface_bases.cpp): cWorldIntersectType's own virtuals, which every kind of test overrides.
void cWorldIntersectType::Transform(const t4Matrix&, float) {}
void cWorldIntersectType::UnTransform() {}
float cWorldIntersectType::GetIdealParam() const { return 0.0f; }
bool cWorldIntersectType::IsTriInt(const t4Vector&, const t4Vector&, const t4Vector&, const t4Vector&, t4Vector&, t4Vector&, float&) const { return false; }
bool cWorldIntersectType::Is2SidedTriInt(const t4Vector&, const t4Vector&, const t4Vector&, const t4Vector&, t4Vector&, t4Vector&, float&) const { return false; }
int cWorldIntersectType::IsSphTreeInt(bxSphereTree*, tIntersectInfo*, int) const { return 0; }
int cWorldIntersectType::IsBoxInt(const t3Vector&, const t3Vector&, tIntersectInfo*, int) const { return 0; }
bool cWorldIntersectType::IsInBoxTransformed(const t3Vector&, const t3Vector&) const { return false; }

// main/sectionman.cpp's changes of the mode of play, as a race online has them: a peak's scripts move it from one
// location to the next (cSectionMan::load and activate in another mode). The game's front end isn't there, so what
// these do to it is left out; what they do to the world and its scripts is the game's.
// eventbegin only ever starts the world circuit's events in free ride.
void cSectionMan::eventbegin(eSectionManMode) {}

// The race goes on in the new location (newRace->setLocationID); the game then preloads its front end.
void cSectionMan::preLoadMode()
{
    SSXApp->Location = mBELocationID;
}

// The front end has nothing to preload here.
bool cSectionMan::isPreLoadModeDone()
{
    return true;
}

// The location's sky, then what cGFTrackStartState::gainFocus (main/gamestate.cpp) does to the course: its missions and
// global scripts are set up again, now with the new location's. Online riders ride on, so the AI isn't restarted.
void cSectionMan::changeMode()
{
    setSky(mBELocationID);
    mModeReset = false;
    cWScriptMan::TheWScriptMan->initMissions();
    cWScriptMan::TheWScriptMan->runGlobalScripts();
    // Its loseFocus, which follows: Conquer the Mountain's challenges put their gates and other things away.
    cWScriptMan::TheWScriptMan->purgeMissions();
    cWScriptMan::TheWScriptMan->setupMissions();
}

// world/worldinterface.cpp: the course's lights forget what they lit when things go. The riders keep no lights here.
void cWorldInterface::flushWorldLightCache()
{
    if (SSXApp && SSXApp->getGame()->WorldLightMan) {
        SSXApp->getGame()->WorldLightMan->flushOverlapCache();
    }
}

// render/graphicsman.cpp waits for the PS2's render thread here; the port's drawing hands each frame on as it is made.
void cGraphicsMan::FlushRenderer() {}

// TODO(drawing): render/graphicsman.cpp's characters' textures and plants' sway in a cut scene come with the riders' drawing.
int cGraphicsMan::GetTextureID(char*) { return -1; }
void cGraphicsMan::DeformMeshMatrix(t4Matrix&) {}

// visualfx/airstreamer.cpp: how much of the light where a rider is reaches them in a step.
float kIrradianceBlend = 0.5f;
// visualfx/cheatfx_init.cpp: the render states, and their colours (cfm_def's, which the saved settings keep).
tRenderState cRenderStateMan::m_state[kNumRenderStateQueryIds];
tWPNameField cRenderStateMan::m_customIrradiance;
tARGB ColourScale = tARGB(1.0f, 0.55f, 0.535f, 0.55f);
tARGB kDefaultGroundColour = tARGB(1.0f, 1.0f, 1.0f, 1.0f);
tARGB kDefaultLightMapColour = tARGB(1.0f, 1.0f, 1.0f, 1.0f);
// visualfx/renderstateman.cpp (.sdata): set up by init.
bool cRenderStateMan::m_initialized = false;
// The 2D crowds' material and the names they load and allocate by (main/crowdman2d.cpp, visualfx/crowdrender2d.cpp).
tMaterialRecord gCrowdMaterial;
extern const char D_0047B320[] = "cCrowdRender2D";
extern const char D_004875C0[] = "data/textures/crwd.ssh";
extern const char D_004875D8[] = "cCrowdAnim2D";
// The falling snow's colours (render/vifpacket.cpp).
tARGB cSnowfallToggles::m_SnowFlakeColour(1.0f, 1.0f, 1.0f, 1.0f);
tARGB cSnowfallToggles::m_SnowFluffColour(0.06f, 1.0f, 1.0f, 1.0f);
// How far above the snow the board trail lies, and how fast it fades (visualfx/transitions.cpp).
float gBoardTrailTime = 0.0f;
float kBoardTrailRate = 5.0f;
// The fog volumes' sort keys (visualfx/fog.cpp): kept with the retail data in the port, as the .bss it was.
tFogSortKey cFogParticleMan::mSortKey[cFogParticleMan::kMaxSprites];
// The sun's lens flare colours (visualfx/cheatfx_init.cpp).
tARGB kLens0Colour = cfm_sav::Render_Halo_SUN_LENS0_kLens0Colour;
tARGB kLens1Colour = cfm_sav::Render_Halo_SUN_LENS1_kLens1Colour;
tARGB kLens2Colour = cfm_sav::Render_Halo_SUN_LENS2_kLens2Colour;
tARGB kLens3Colour = cfm_sav::Render_Halo_SUN_LENS3_kLens3Colour;
tARGB kLens4Colour = cfm_sav::Render_Halo_SUN_LENS4_kLens4Colour;
tARGB kLens5Colour = cfm_sav::Render_Halo_SUN_LENS5_kLens5Colour;
tARGB kLens6Colour = cfm_sav::Render_Halo_SUN_LENS6_kLens6Colour;
tARGB kLens7Colour = cfm_sav::Render_Halo_SUN_LENS7_kLens7Colour;
tARGB kLens8Colour = cfm_sav::Render_Halo_SUN_LENS8_kLens8Colour;

// TODO(drawing): the riders' matrices, board trails and falling snow are SSX Online's own for now.
void cPS2GraphicsMan::InitCharMatrices(float) {}

} // namespace ssx::online::ssx3::game
