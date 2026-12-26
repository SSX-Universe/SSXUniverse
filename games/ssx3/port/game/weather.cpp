// Weather of the player's choice, in every race and on every course (ps2/weather.h).
//
// Snow, fog, tint, lightning and the wind on the players are the game's own effects with other settings than the
// course's. Rain, hail and fire are drawn here. What changes the ride, the wind and the big hailstones, is worked out
// from the race's own clock and nothing else, so a replay has it where the race had it; the rest is only a picture.
#include "../core/sys_alloc.h"
#include "weather.h"

#include <math.h>
#include <string.h>

#include <algorithm>
#include <atomic>
#include <unordered_map>
#include <vector>

#include "common.h"
#include "ai/ai.h"
#include "ai/rider.h"
#include "camera/camera.h"
#include "intersect/bxnash.h"
#include "intersect/intersectinfo.h"
#include "intersect/worldinttypes.h"
#include "main/game.h"
#include "main/ssxapp.h"
#include "render/depthfog.h"
#include "render/ps2graphicsman.h"
#include "render/screentint.h"
#include "replay/replay.h"
#include "sound/audiointerface.h"
#include "sound/ssxaudio.h"
#include "visualfx/renderstateman.h"
#include "visualfx/snowfall.h"
#include "ps2/tick.h"
#include "ps2/weather.h"

#include "../core/log.h"
#include "graphics_man_internal.h"
#include "port_game.h"
#include "race_rules.h"
#include "ssx/host/host_api.h"

using namespace port::weather;
using port::gfx::Vertex;

extern int gLongJumpActive; // sound/ssxMusic.cpp

namespace {

struct Look {
    const char* option;
    // Falling snow and what drifts over the ground, in the units of the course's settings (cSnowBox::update). Those of
    // the snowy kinds are near what the game's own stormy places have, such as the top of Peak 3.
    float flakes, flakeSize, flakeWind, fluffs, fluffWind, flurries, fall;
    float wind, gust; // what pushes players, km/h (the courses have up to about 6)
    float fogNear, fogFar, fogDensity, fog[3];
    float tint[3];
    float lightning; // flashes a minute
    float rain, howl, crackle; // how loud
};
// Distances in cm. The fog thins what is seen to about exp(-density / 10) at the far distance.
const Look kLooks[kKinds] = {
    {"course"},
    {"clear", 0, 3, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, {0, 0, 0}, {1, 1, 1}, 0, 0, 0, 0},
    {"light_snow", 0.3f, 4, 1, 0, 0, 0.7f, 0.8f, 0, 0, 8000, 60000, 5, {0.72f, 0.76f, 0.82f}, {1, 1, 1}, 0, 0, 0, 0},
    {"snow", 1.2f, 4, 1.2f, 0.2f, 5, 0.6f, 0.7f, 0, 0, 5000, 50000, 10, {0.7f, 0.74f, 0.8f}, {0.97f, 0.98f, 1}, 0, 0, 0.12f, 0},
    {"heavy_snow", 3.5f, 4.4f, 1.8f, 0.5f, 7, 0.5f, 0.8f, 0, 0, 3000, 30000, 18, {0.68f, 0.72f, 0.78f}, {0.93f, 0.95f, 1}, 0, 0, 0.25f, 0},
    {"blizzard", 4, 4.2f, 6.2f, 1.3f, 16, 0.35f, 0.4f, 28, 10, 1200, 16000, 26, {0.7f, 0.74f, 0.8f}, {0.88f, 0.92f, 1}, 0, 0, 0.8f, 0},
    {"wind", 0.8f, 3, 3.5f, 1.8f, 14, 0.75f, 0.4f, 38, 12, 6000, 60000, 6, {0.75f, 0.78f, 0.83f}, {1, 1, 1}, 0, 0, 1, 0},
    {"rain", 0, 3, 0, 0, 0, 0, 1, 0, 0, 3500, 40000, 15, {0.42f, 0.46f, 0.52f}, {0.72f, 0.77f, 0.85f}, 0, 0.8f, 0.1f, 0},
    {"thunderstorm", 0, 3, 0, 0, 0, 0, 1, 20, 8, 3000, 36000, 18, {0.26f, 0.29f, 0.36f}, {0.52f, 0.57f, 0.7f}, 7, 1, 0.5f, 0},
    {"hail", 0, 3, 0, 0, 0, 0, 1, 0, 0, 4000, 45000, 13, {0.55f, 0.6f, 0.62f}, {0.8f, 0.87f, 0.9f}, 0, 0.6f, 0.2f, 0},
    {"fire", 0.5f, 2.6f, 0.5f, 0, 0, 0.8f, 0.25f, 0, 0, 2500, 32000, 17, {0.55f, 0.22f, 0.07f}, {1.05f, 0.72f, 0.5f}, 0, 0, 0.25f, 1},
};

const Look& look()
{
    const uint8_t kind = port::race_rules().weather;
    return kLooks[kind < kKinds ? kind : 0];
}

Kind kind()
{
    return (Kind)port::race_rules().weather;
}

// Numbers from places and times, the same on every run.
uint32_t mix_bits(uint32_t h)
{
    h ^= h >> 16;
    h *= 0x7FEB352Du;
    h ^= h >> 15;
    h *= 0x846CA68Bu;
    return h ^ (h >> 16);
}
uint32_t hash(int a, int b, int c)
{
    return mix_bits((uint32_t)a * 0x9E3779B1u ^ mix_bits((uint32_t)b * 0x85EBCA77u ^ mix_bits((uint32_t)c + 0xC2B2AE3Du)));
}
// The h's n-th number, 0 to 1.
float part(uint32_t h, int n)
{
    return (float)(mix_bits(h + (uint32_t)n * 0x9E3779B9u) >> 8) / 16777216.0f;
}

// ---- the clocks ----------------------------------------------------------------------------------------------------

// The update of the recording that the race is at, in a replay the one being played again; -1 outside of it.
int race_tick()
{
    cReplay* replay = SSXApp->getGame()->getReplay();
    if (!replay) return -1;
    return (replay->isRecording() ? replay->RecordTick : replay->isPlayback() ? replay->PlaybackTick : 0) - 1;
}

double race_seconds(int tick)
{
    return tick > 0 ? port_tick_record_seconds(tick) : 0.0;
}

int g_tick = -1;         // the update last seen
double g_clock = 0.0;    // for what is only a picture: goes on before the start too
double g_stones = 0.0;   // the hail's: the race's where there is one
t3Vector g_drift;        // how far what falls has come, by the wind and by itself
float g_open[2] = {1.0f, 1.0f}; // how much of the weather gets to each view: none under a roof
int g_openWait = 0;
int g_flashed = -1;

float wind_speed(double seconds)
{
    const Look& l = look();
    if (l.wind <= 0.0f) return 0.0f;
    const float t = (float)fmod(seconds, 3600.0);
    return l.wind + l.gust * (0.65f * sinf(t * 0.9f) + 0.35f * sinf(t * 2.3f + 1.0f));
}

float wind_turn(double seconds)
{
    const float t = (float)fmod(seconds, 3600.0);
    return 35.0f * sinf(t * 0.21f) + 10.0f * sinf(t * 0.77f + 2.0f);
}

// ---- the ground and what is above it -------------------------------------------------------------------------------

bool ground_at(float x, float y, float near, float* z)
{
    t4Vector pos, normal;
    if (!SSXApp->getGame()->getNash()->getGroundHeight(t4Vector(x, y, near, 1.0f), pos, normal)) return false;
    *z = pos.z;
    return true;
}

bool under_roof(const t4Vector& at)
{
    cWorldLine up(t4Vector(at.x, at.y, at.z + 250.0f, 1.0f), t4Vector(at.x, at.y, at.z + 5000.0f, 1.0f), 0.0f,
                  kIntPrecision_Low);
    tIntersectInfo info;
    cBXNash* nash = SSXApp->getGame()->getNash();
    return nash->terrainIntersect(up, info, 0) >= 0.0f || nash->staticObjectIntersect(up, info, false) >= 0.0f;
}

// ---- big hailstones ------------------------------------------------------------------------------------------------

// The ground is a grid; every so often a stone falls somewhere in each square of it.
constexpr float kStoneCell = 700.0f;
constexpr double kStoneEvery = 2.0;
constexpr float kStoneSpeed = 3500.0f;
constexpr float kStoneReach = 50.0f; // of a rider's middle
constexpr float kRiderHeight = 180.0f;

struct Stone {
    float x, y;
    double lands;
};
Stone stone_of(int cx, int cy, int n)
{
    const uint32_t h = hash(cx, cy, n);
    return {((float)cx + part(h, 0)) * kStoneCell, ((float)cy + part(h, 1)) * kStoneCell, (n + part(h, 2)) * kStoneEvery};
}
int cell_of(float v, float size)
{
    return (int)floorf(v / size);
}

bool can_be_hit(cRider* rider)
{
    const int control = rider->getControlState();
    return control != CS_Wipeout && control != CS_Reset && control != CS_Void && rider->getMotionState() != MS_Wipeout &&
           !rider->isPastFinishLine();
}

// Whether a stone comes down on the rider between two times.
bool stone_hits(cRider* rider, double from, double to)
{
    const t4Vector at = rider->Orientation.P;
    const int cx = cell_of(at.x, kStoneCell), cy = cell_of(at.y, kStoneCell);
    const int first = (int)floor(from / kStoneEvery) - 1;
    for (int n = first; n <= first + 3; n++) {
        for (int i = -1; i <= 1; i++) {
            for (int j = -1; j <= 1; j++) {
                const Stone s = stone_of(cx + i, cy + j, n);
                const float dx = s.x - at.x, dy = s.y - at.y;
                if (s.lands < from || dx * dx + dy * dy > kStoneReach * kStoneReach) continue;
                float ground;
                if (!ground_at(s.x, s.y, at.z, &ground)) continue;
                const float before = ground + kStoneSpeed * (float)(s.lands - from);
                const float after = ground + kStoneSpeed * (float)(s.lands - to);
                if (before >= at.z && after <= at.z + kRiderHeight) return !under_roof(at);
            }
        }
    }
    return false;
}

void hail_on_riders(cAI* ai, int tick)
{
    if (kind() != kHail || tick < 1 || ai->getAIState() != AIS_Race) return;
    const double from = race_seconds(tick - 1), to = race_seconds(tick);
    for (int i = 0; i < ai->getNumRiders(); i++) {
        cRider* rider = ai->getRider(i);
        if (!rider || !can_be_hit(rider) || !stone_hits(rider, from, to)) continue;
        tCollideInfo hit;
        hit.Pos = rider->Orientation.P;
        hit.Direct = -t4Vector::ZAxis;
        hit.Reflect = t4Vector::ZAxis;
        hit.Vel = 600.0f;
        PORT_LOGI("weather: hail knocks rider %d over", i);
        rider->flagEventWipeout(kAID_WH_LB_FromFront2FwdFaceDown, false, rider->SurfaceType, hit);
    }
}

// ---- drawing -------------------------------------------------------------------------------------------------------

struct Corner {
    t3Vector at;
    float s, t;
    float rgba[4]; // 128 = 1
};
using Quads = port::sys_vector<Corner>; // four corners each

struct Camera {
    t3Vector pos, right, up, front;
};

t3Vector plus(const t3Vector& a, const t3Vector& b, float k = 1.0f)
{
    return t3Vector(a.x + b.x * k, a.y + b.y * k, a.z + b.z * k);
}
float length(const t3Vector& v)
{
    return sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
}
t3Vector across(const t3Vector& a, const t3Vector& b)
{
    return t3Vector(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}

void add_quad(Quads& out, const t3Vector& middle, const t3Vector& x, const t3Vector& y, float r, float g, float b, float a)
{
    static const float corner[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
    for (const auto& c : corner) {
        out.push_back({plus(plus(middle, x, c[0]), y, c[1]), c[0] * 0.5f + 0.5f, 0.5f - c[1] * 0.5f, {r, g, b, a}});
    }
}

// A dot that faces the camera.
void add_dot(Quads& out, const Camera& cam, const t3Vector& at, float size, float r, float g, float b, float a, float tall = 1.0f)
{
    add_quad(out, at, plus(t3Vector(0, 0, 0), cam.right, size), plus(t3Vector(0, 0, 0), cam.up, size * tall), r, g, b, a);
}

// A line from one point to another, at least about a pixel wide.
void add_streak(Quads& out, const Camera& cam, const t3Vector& from, const t3Vector& to, float width, float r, float g, float b, float a)
{
    const t3Vector along = plus(to, from, -1.0f), middle = plus(from, along, 0.5f), look = plus(middle, cam.pos, -1.0f);
    t3Vector side = across(along, look);
    const float size = length(side);
    if (size <= 0.0f) return;
    side = plus(t3Vector(0, 0, 0), side, fmaxf(width, length(look) * 0.0007f) / size);
    add_quad(out, middle, side, plus(t3Vector(0, 0, 0), along, 0.5f), r, g, b, a);
}

void draw_quads(cPS2GraphicsMan* gm, const Quads& quads, int effect, int blend)
{
    const int count = (int)quads.size() / 4;
    if (count == 0) return;
    gm->PushDrawState();
    gm->SetDefaultDrawState();
    gm->SetDepthMask(GM_ZMASK_ON);
    gm->SetDrawLayer(7);
    gm->SetBlendMode(blend);
    gm->SetAlphaSort(GM_SORT_TRANSLUCENT, 0);
    gm->SetTexture(gm->getEffectTexMap(effect), 0);
    if (gm->NetMatrixValid == 0) gm->ComputeNetMatrix();
    const port::gfx::ClipMap clip = port::gfx::clip_map(gm);
    Vertex* v = port::gfx::queue_draw(gm, port::gfx::kTriangles, true, count * 6);
    static const int order[6] = {0, 1, 2, 0, 2, 3};
    for (int q = 0; q < count; q++) {
        for (int c : order) {
            const Corner& p = quads[q * 4 + c];
            port::gfx::clip_apply(clip, t4Vector(p.at.x, p.at.y, p.at.z, 1.0f), *v);
            v->s = p.s;
            v->t = p.t;
            v->r = p.rgba[0];
            v->g = p.rgba[1];
            v->b = p.rgba[2];
            v->a = p.rgba[3];
            v++;
        }
    }
    gm->PopDrawState();
}

// The effect textures used (gFXShape's order): a soft round dot, a cloud.
constexpr int kDot = 0, kCloud = 4;
constexpr int kOver = GM_SRCxSRC_ALPHA__DSTxONE_MINUS_SRC_ALPHA, kAdded = GM_SRCxSRC_ALPHA__DSTxONE;

// Things that fill the air round the camera: each has a place in a box that repeats in every direction, and they all move
// together, so that flying through them looks right and none need to be remembered.
struct Falling {
    int count;
    float box;
    float streak; // seconds of its way that show at once; 0 for dots
    float width;
    float rgba[4];
};

void add_falling(Quads& out, const Camera& cam, const Falling& f, const t3Vector& way, float open)
{
    const t3Vector centre = plus(cam.pos, cam.front, f.box * 0.38f);
    const float half = f.box * 0.5f;
    for (int i = 0; i < f.count; i++) {
        const uint32_t h = mix_bits((uint32_t)i + 1);
        // Not all quite as fast, or the box would show.
        const float pace = 0.85f + 0.3f * part(h, 3);
        const auto wrap = [&](float place, float drift, float middle) {
            const float v = fmodf(place * f.box + drift * pace - middle, f.box);
            return v < -half ? v + f.box : v >= half ? v - f.box : v;
        };
        const t3Vector rel(wrap(part(h, 0), g_drift.x, centre.x), wrap(part(h, 1), g_drift.y, centre.y),
                           wrap(part(h, 2), g_drift.z, centre.z));
        const float edge = fmaxf(fabsf(rel.x), fmaxf(fabsf(rel.y), fabsf(rel.z))) / half;
        const float alpha = f.rgba[3] * open * fminf(1.0f, (1.0f - edge) * 5.0f);
        const t3Vector at = plus(centre, rel);
        if (alpha <= 0.5f || length(plus(at, cam.pos, -1.0f)) < 80.0f) continue;
        if (f.streak > 0.0f) {
            add_streak(out, cam, plus(at, way, -f.streak), at, f.width, f.rgba[0], f.rgba[1], f.rgba[2], alpha);
        } else {
            const float flicker = 0.6f + 0.4f * sinf((float)g_clock * (6.0f + 9.0f * part(h, 4)) + (float)i);
            add_dot(out, cam, at, f.width * (0.6f + 0.8f * part(h, 5)), f.rgba[0], f.rgba[1], f.rgba[2], alpha * flicker);
        }
    }
}

// Where the ground is under what stands on it or falls on it, once looked up.
struct Ground {
    float x, y, z;
    bool there;
};
std::unordered_map<uint64_t, Ground> g_ground;

const Ground& ground_under(uint64_t key, float x, float y, float near)
{
    auto it = g_ground.find(key);
    if (it == g_ground.end()) {
        Ground g{x, y, 0.0f, false};
        g.there = ground_at(x, y, near, &g.z);
        it = g_ground.emplace(key, g).first;
    }
    return it->second;
}

// Forgets what is far behind.
void sweep_ground(const Camera& cam)
{
    if (g_ground.size() < 4096) return;
    for (auto it = g_ground.begin(); it != g_ground.end();) {
        const float dx = it->second.x - cam.pos.x, dy = it->second.y - cam.pos.y;
        it = dx * dx + dy * dy > 8000.0f * 8000.0f ? g_ground.erase(it) : std::next(it);
    }
    if (g_ground.size() >= 4096) g_ground.clear(); // stones that fell here long ago
}

void draw_stones(cPS2GraphicsMan* gm, const Camera& cam)
{
    constexpr int kAround = 7; // squares each way
    constexpr float kFalls = 1.0f, kBurst = 0.35f;
    Quads stones, clouds;
    const int cx = cell_of(cam.pos.x + cam.front.x * 3000.0f, kStoneCell), cy = cell_of(cam.pos.y + cam.front.y * 3000.0f, kStoneCell);
    const int first = (int)floor((g_stones - kBurst) / kStoneEvery);
    for (int n = first; n <= first + 1; n++) {
        for (int i = -kAround; i <= kAround; i++) {
            for (int j = -kAround; j <= kAround; j++) {
                const Stone s = stone_of(cx + i, cy + j, n);
                const float left = (float)(s.lands - g_stones);
                if (left > kFalls || left < -kBurst) continue;
                const Ground& g = ground_under((uint64_t)hash(cx + i, cy + j, n) << 32 | (uint32_t)n, s.x, s.y, cam.pos.z);
                if (!g.there) continue;
                if (left >= 0.0f) {
                    const t3Vector at(s.x, s.y, g.z + left * kStoneSpeed + 8.0f);
                    // Where it comes down, darker the sooner.
                    add_quad(clouds, t3Vector(s.x, s.y, g.z + 6.0f), t3Vector(45, 0, 0), t3Vector(0, 45, 0), 0, 0, 0,
                             90.0f * (1.0f - left / kFalls));
                    add_streak(stones, cam, plus(at, t3Vector(0, 0, 1), 220.0f), at, 5.0f, 110, 122, 128, 45);
                    for (int k = 0; k < 2; k++) add_dot(stones, cam, at, 13.0f, 118, 125, 128, 128);
                } else {
                    const float age = -left / kBurst;
                    for (int k = 0; k < 5; k++) {
                        const float turn = 6.2832f * part(hash(cx + i, cy + j, n), 4 + k);
                        const t3Vector at(s.x + cosf(turn) * 70.0f * age, s.y + sinf(turn) * 70.0f * age,
                                          g.z + 10.0f + 110.0f * age * (1.0f - age));
                        add_dot(clouds, cam, at, 14.0f + 25.0f * age, 122, 125, 128, 90.0f * (1.0f - age));
                    }
                }
            }
        }
    }
    draw_quads(gm, clouds, kCloud, kOver);
    draw_quads(gm, stones, kDot, kOver);
}

// ---- fire ----------------------------------------------------------------------------------------------------------

struct Flame {
    t3Vector at;
    float size;
    uint32_t seed;
};
port::sys_vector<Flame> g_flames; // of the view being drawn, from the models
unsigned g_drawn = ~0u;           // the frame last drawn with weather

constexpr float kFlamesSeen = 9000.0f;
constexpr int kTongues = 8;

void draw_fire(cPS2GraphicsMan* gm, const Camera& cam)
{
    // Patches of the snow burn too.
    constexpr float kCell = 850.0f;
    constexpr int kAround = 7;
    const int cx = cell_of(cam.pos.x + cam.front.x * 4000.0f, kCell), cy = cell_of(cam.pos.y + cam.front.y * 4000.0f, kCell);
    for (int i = -kAround; i <= kAround; i++) {
        for (int j = -kAround; j <= kAround; j++) {
            const uint32_t h = hash(cx + i, cy + j, 77);
            if (part(h, 0) > 0.3f) continue;
            const float x = ((float)(cx + i) + part(h, 1)) * kCell, y = ((float)(cy + j) + part(h, 2)) * kCell;
            const Ground& g = ground_under((uint64_t)h << 32 | 0xFFFFFFFFu, x, y, cam.pos.z);
            if (!g.there) continue;
            for (int k = 0; k < 3; k++) {
                g_flames.push_back({t3Vector(x + 90.0f * (part(h, 3 + k) - 0.5f), y + 90.0f * (part(h, 6 + k) - 0.5f), g.z),
                                    45.0f + 45.0f * part(h, 9 + k), h + (uint32_t)k});
            }
        }
    }
    Quads flames, body, smoke;
    for (const Flame& f : g_flames) {
        const t3Vector away = plus(f.at, cam.pos, -1.0f);
        const float far = length(away);
        if (far > kFlamesSeen || far < 100.0f) continue;
        if (away.x * cam.front.x + away.y * cam.front.y + away.z * cam.front.z < -200.0f) continue;
        const float seen = fminf(1.0f, (1.0f - far / kFlamesSeen) * 3.0f) * fminf(1.0f, (far - 100.0f) / 250.0f);
        for (int k = 0; k < kTongues; k++) {
            const float own = part(f.seed, 20 + k);
            const float age = (float)fmod(g_clock * 1.1 + part(f.seed, 19) + (k + 0.6 * own) / kTongues, 1.0);
            const float sway = sinf((float)g_clock * 5.0f + own * 40.0f + age * 4.0f) * 0.18f * f.size;
            const t3Vector at(f.at.x + sway + 0.5f * f.size * age * age, f.at.y + sway * 0.6f, f.at.z + f.size * (0.3f + 1.6f * age));
            const float half = f.size * (0.95f - 0.75f * age);
            const float heat = 1.0f - age;
            // An orange body, for a glow alone is lost on bright snow, and the hot middle on top.
            const float shows = seen * fminf(1.0f, age * 6.0f) * sqrtf(heat);
            add_dot(body, cam, at, half * 1.2f, 128.0f, 28.0f + 50.0f * heat, 5.0f + 8.0f * heat, 88.0f * shows, 1.6f);
            if (heat > 0.4f) add_dot(flames, cam, at, half * 0.7f, 110.0f, 62.0f, 18.0f, 70.0f * shows * heat, 1.7f);
        }
        if (part(f.seed, 40) < 0.4f) {
            const float age = (float)fmod(g_clock * 0.35 + part(f.seed, 41), 1.0);
            const t3Vector at(f.at.x + 1.5f * f.size * age, f.at.y, f.at.z + f.size * (2.0f + 4.0f * age));
            add_dot(smoke, cam, at, f.size * (0.7f + 1.6f * age), 26, 20, 17, seen * 60.0f * fminf(1.0f, age * 5.0f) * (1.0f - age));
        }
    }
    g_flames.clear();
    draw_quads(gm, smoke, kCloud, kOver);
    draw_quads(gm, body, kDot, kOver);
    draw_quads(gm, flames, kDot, kAdded);
}

// ---- sound ---------------------------------------------------------------------------------------------------------

std::atomic<float> g_loud[2]; // rain, crackle, with the player's volume
std::atomic<uint32_t> g_updates{0};

// Wind is the loop that the game plays in long jumps, which goes on using it: the louder of the two is heard.
void howl(float loud)
{
    static bool ours = false;
    cSSXAudio* audio = cAudioInterface::bxAudio();
    if (!audio) return;
    if (loud <= 0.0f) {
        if (ours && !gLongJumpActive) audio->EndWind();
        ours = false;
        return;
    }
    loud *= *audio->GetCurrAppliedVolumePtr(keVolumeControl_SFX, 0);
    audio->BeginWind(); // does nothing when it plays
    audio->mWindVolume = gLongJumpActive ? fmaxf(audio->mWindVolume, loud) : loud;
    ours = true;
}

} // namespace

void port::weather::wanted(RaceRules* rules)
{
    rules->weather = kCourse;
    for (uint8_t i = kClear; i < kKinds; i++) {
        if (port::option_is("weather", kLooks[i].option)) rules->weather = i;
    }
}

void port::weather::update(cAI* ai)
{
    const Look& l = look();
    const int tick = race_tick();
    cReplay* replay = SSXApp->getGame()->getReplay();
    const bool moved = tick != g_tick || (replay && !replay->isPlayback());
    const bool on = tick >= 0 && tick != g_tick;
    g_tick = tick;
    if (!moved || kind() == kCourse || !ai || ai->getNumRiders() <= 0) return;
    if (on) hail_on_riders(ai, tick);

    g_clock += TICK_DT;
    g_stones = on ? race_seconds(tick) : g_stones + TICK_DT;
    const float angle = deg2rad(port_weather_wind_angle(cRenderStateMan::WindRotation(eRSCamera0)));
    const float speed = wind_speed(g_clock) * (100.0f / 3.6f) + (kind() == kFire ? 150.0f : 0.0f);
    const float down = kind() == kFire ? 130.0f : kind() == kHail ? -2300.0f : -2100.0f;
    g_drift = plus(g_drift, t3Vector(cosf(angle) * speed, sinf(angle) * speed, down), TICK_DT);
    // Back before it gets too big to be exact; seen, if at all, as a flicker once in ten minutes.
    if (fabsf(g_drift.z) > 1.2e6f || fabsf(g_drift.x) > 1.2e6f || fabsf(g_drift.y) > 1.2e6f) g_drift = t3Vector(0, 0, 0);

    cGameViewMan* views = SSXApp->getGame()->getViewMan();
    if (--g_openWait <= 0) {
        g_openWait = tickFrames(6);
        for (int v = 0; v < (int)views->getNumView() && v < 2; v++) {
            const float to = under_roof(views->getView(v)->Pose.P) ? 0.0f : 1.0f;
            g_open[v] += std::clamp(to - g_open[v], -0.2f, 0.2f);
        }
    }
    if (l.lightning > 0.0f) {
        // One in every stretch of time, somewhere in it.
        const double every = 60.0 / l.lightning;
        const int n = (int)(g_clock / every);
        const uint32_t h = hash(n, 5, 9);
        if (n != g_flashed && g_clock - n * every >= part(h, 0) * every * 0.9) {
            g_flashed = n;
            cScreenTint::DoLightningFlash((0.02f + 1.2f * part(h, 1) * part(h, 1)) * 100000.0f);
        }
    }
    const float volume = port::sound_volume(SSX_SOUND_EFFECTS);
    const float outside = 0.35f + 0.65f * g_open[0];
    g_loud[0] = l.rain * volume * outside;
    g_loud[1] = l.crackle * volume;
    howl(l.howl * outside * (0.75f + 0.25f * sinf((float)fmod(g_clock, 3600.0) * 0.9f)));
    g_updates++;
}

void port_weather_snow(int view, tWorldPainterSnowfallParameters& p)
{
    if (kind() == kCourse) return;
    const Look& l = look();
    const float open = g_open[view & 1];
    p.mFlakeRatio = l.flakes * open;
    p.mFlakeSize = l.flakeSize;
    p.mFlakeWindRatio = l.flakeWind;
    p.mFluffRatio = l.fluffs * open;
    p.mFluffWindRatio = l.fluffWind;
    p.mSnowFlurries = l.flurries;
    p.mGravityMultiplier = l.fall;
    p.mWindRotation = port_weather_wind_angle(p.mWindRotation);
    const bool ash = kind() == kFire;
    p.mFlakeColourR = ash ? 0.25f : 0.92f;
    p.mFlakeColourG = ash ? 0.25f : 0.96f;
    p.mFlakeColourB = ash ? 0.25f : 1.0f;
    p.mFlakeColourA = 0.8f;
    p.mFluffColourR = 0.7f;
    p.mFluffColourG = 0.85f;
    p.mFluffColourB = 1.0f;
    p.mFluffColourA = 0.09f;
}

void port_weather_look(int view)
{
    if (kind() == kCourse) return;
    cScreenTint::LightningChance() = 0.0f; // its own come from update
    const Look& l = look();
    const float open = g_open[view & 1];
    if (l.fogDensity <= 0.0f || open <= 0.01f) return;
    const auto to = [open](float& value, float weathers) { value += (weathers - value) * open; };
    if (cDepthFog::m_Density <= 0.0f) {
        cDepthFog::m_NearPlane = l.fogNear;
        cDepthFog::m_FarPlane = l.fogFar;
        cDepthFog::m_Colour.R = l.fog[0];
        cDepthFog::m_Colour.G = l.fog[1];
        cDepthFog::m_Colour.B = l.fog[2];
    }
    to(cDepthFog::m_NearPlane, l.fogNear);
    to(cDepthFog::m_FarPlane, l.fogFar);
    to(cDepthFog::m_Density, l.fogDensity);
    to(cDepthFog::m_Colour.R, l.fog[0]);
    to(cDepthFog::m_Colour.G, l.fog[1]);
    to(cDepthFog::m_Colour.B, l.fog[2]);
    cDepthFog::m_Exponent = 3; // close by, the PS2's table has steps that show
    // The course's own colour of the light less so, the thicker the weather: grey instead.
    const float grey = (cScreenTint::m_ColourR + cScreenTint::m_ColourG + cScreenTint::m_ColourB) / 3.0f;
    const float pale = open * fminf(l.fogDensity / 30.0f, 0.7f);
    for (float* c : {&cScreenTint::m_ColourR, &cScreenTint::m_ColourG, &cScreenTint::m_ColourB}) *c += (grey - *c) * pale;
    cScreenTint::m_ColourR *= 1.0f + (l.tint[0] - 1.0f) * open;
    cScreenTint::m_ColourG *= 1.0f + (l.tint[1] - 1.0f) * open;
    cScreenTint::m_ColourB *= 1.0f + (l.tint[2] - 1.0f) * open;
}

float port_weather_sun()
{
    // The thicker the weather, the less; under a roof as outside, for the sun is there.
    static const float seen[kKinds] = {1, 1, 0.6f, 0.2f, 0, 0, 0.7f, 0, 0, 0.1f, 0.5f};
    return seen[kind() < kKinds ? kind() : 0];
}

float port_weather_wind(float own)
{
    return kind() == kCourse ? own : wind_speed(race_seconds(race_tick()));
}

float port_weather_wind_angle(float own)
{
    return look().wind > 0.0f ? own + wind_turn(race_seconds(race_tick())) : own;
}

float port_weather_push(float difference, float wind)
{
    // The courses' own winds blow the way that the course goes. Against a rider, all of the difference would stop them.
    return kind() == kCourse ? difference : 0.25f * fminf(difference, wind);
}

float port_weather_flags(float own)
{
    const Look& l = look();
    return l.wind > 0.0f ? fmaxf(own, fminf(1.0f, wind_speed(g_clock) / 45.0f)) : own;
}

bool port::weather::burning()
{
    // Drawn with a race's weather at the last frame: not the front end's models.
    return kind() == kFire && port::gfx::frame_count() - g_drawn <= 1;
}

void port::weather::burn(const float* at, float size, uint32_t seed)
{
    g_flames.push_back({t3Vector(at[0], at[1], at[2]), size, seed});
}

void port_weather_render(int view)
{
    g_drawn = port::gfx::frame_count();
    if (kind() == kCourse || kind() == kClear) {
        g_flames.clear();
        return;
    }
    cPS2GraphicsMan* gm = static_cast<cPS2GraphicsMan*>(cGraphicsMan::TheGraphicsMan);
    const cCamera* camera = SSXApp->getGame()->getViewMan()->getView(view);
    const float(*m)[4] = camera->CamMat.Matrix.M;
    Camera cam;
    cam.pos = t3Vector(camera->Pose.P.x, camera->Pose.P.y, camera->Pose.P.z);
    cam.right = t3Vector(m[0][0], m[1][0], m[2][0]);
    cam.up = t3Vector(m[0][1], m[1][1], m[2][1]);
    if (cam.up.z < 0.0f) cam.up = t3Vector(-cam.up.x, -cam.up.y, -cam.up.z);
    cam.front = t3Vector(m[0][2], m[1][2], m[2][2]);
    sweep_ground(cam);

    const float open = g_open[view & 1];
    const float angle = deg2rad(port_weather_wind_angle(cRenderStateMan::WindRotation(eRSCamera0)));
    const float speed = wind_speed(g_clock) * (100.0f / 3.6f);
    const t3Vector blown(cosf(angle) * speed, sinf(angle) * speed, 0.0f);
    Quads air;
    switch (kind()) {
    case kRain:
    case kThunderstorm: {
        const Falling drops = {kind() == kRain ? 1300 : 2000, 1500.0f, 0.032f, 0.55f, {100, 110, 122, 62}};
        add_falling(air, cam, drops, plus(blown, t3Vector(0, 0, -2100.0f)), open);
        draw_quads(gm, air, kDot, kOver);
        break;
    }
    case kHail: {
        const Falling pellets = {900, 1500.0f, 0.012f, 1.1f, {122, 126, 128, 105}};
        add_falling(air, cam, pellets, t3Vector(0, 0, -2300.0f), open);
        draw_quads(gm, air, kDot, kOver);
        if (open > 0.0f) draw_stones(gm, cam);
        break;
    }
    case kFire: {
        draw_fire(gm, cam);
        const Falling embers = {260, 2200.0f, 0.0f, 3.2f, {128, 66, 16, 128}};
        add_falling(air, cam, embers, t3Vector(0, 0, 0), open);
        draw_quads(gm, air, kDot, kAdded);
        break;
    }
    default: break; // snow: the game's own (cSnowFall)
    }
}

void port::weather::mix(float* left, float* right, int frames, int rate)
{
    // The sound thread's own. Quiet once the race stops moving (a pause, the menus, a load).
    static float loud[2] = {};
    static uint32_t seen = 0, noise = 0x12345678;
    static int still = 1 << 20;
    static float soft[2] = {}, deep[2] = {}, snap[2] = {};
    const uint32_t updates = g_updates;
    still = updates != seen ? 0 : std::min(still + frames, 1 << 20);
    seen = updates;
    float to[2];
    bool any = false;
    for (int k = 0; k < 2; k++) {
        to[k] = still < rate / 6 ? g_loud[k].load() : 0.0f;
        any = any || to[k] > 0.0f || loud[k] > 0.0005f;
    }
    if (!any) return;
    const float per = 1.0f / (float)rate, step = 4.0f * per;
    for (int i = 0; i < frames; i++) {
        for (int k = 0; k < 2; k++) loud[k] += std::clamp(to[k] - loud[k], -step, step);
        for (int c = 0; c < 2; c++) {
            noise ^= noise << 13;
            noise ^= noise >> 17;
            noise ^= noise << 5;
            const float white = (float)(int32_t)noise * (1.0f / 2147483648.0f);
            soft[c] += (white - soft[c]) * 0.35f;
            const float hiss = (white - soft[c]) * 0.5f + soft[c] * 0.35f;
            deep[c] += (white - deep[c]) * 0.02f;
            // A crackle about nine times a second on each side.
            if ((float)(noise & 0xFFFF) * (float)rate < 9.0f * 65536.0f) snap[c] = 0.2f + 0.8f * fabsf(white);
            snap[c] *= 1.0f - 260.0f * per;
            (c == 0 ? left : right)[i] += loud[0] * hiss * 0.15f + loud[1] * (deep[c] * 0.9f + snap[c] * white * 0.4f);
        }
    }
}
