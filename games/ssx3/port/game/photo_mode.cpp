// The photo mode (Photo mode on the launcher's in-game menu): stops the game where it is, hides the HUD, and gives
// player 1's controller a camera to fly. The picture itself is the host's to save (port::save_picture). Nothing of the
// race changes: it is as long a pause as the player likes, and the camera is put back afterwards.
#include "photo_mode.h"

#include <math.h>

#include <atomic>

#include "common.h"
#include "ai/ai.h"
#include "camera/camera.h"
#include "input/padcache.h"
#include "main/game.h"
#include "main/ssxapp.h"
#include "render/font.h"
#include "render/graphicsman.h"
#include "sound/audiointerface.h"
#include "sound/ssxaudio.h"
#include "ui/uiengine.h"
#include "visualfx/splashfx.h"
#include "ps2/photo.h"
#include "ps2/tick.h"

#include "../core/log.h"
#include "port_game.h"

const char port::photo::kMenuRow[] = "photo_mode";

namespace {

constexpr float kReach = 10000.0f; // how far from where it started: 100 m, about what is loaded around the riders
constexpr float kNarrowest = 0.12f, kWidest = 1.75f; // the angle of view, in radians

// The DualShock's bits (port_game.h's PadState).
enum : uint16_t {
    kUp = 1 << 4, kDown = 1 << 6, kL2 = 1 << 8, kR2 = 1 << 9, kL1 = 1 << 10, kR1 = 1 << 11,
    kTriangle = 1 << 12, kCircle = 1 << 13, kCross = 1 << 14, kSquare = 1 << 15,
};

std::atomic<bool> g_available{false}, g_open{false};
// Game thread from here on.
bool g_on = false;
bool g_shoot = false;
bool g_hints = true;
bool g_audioWasOn = false;
int g_splashes = 1;
uint16_t g_last = 0;           // the buttons down at the last update
uint16_t g_swallow[2] = {};    // held as the photo mode ended, until let go

struct Look {
    t3Vector pos;
    float yaw, pitch, roll, view;
};
Look g_start, g_look;
float g_rightSign = 1.0f, g_upSign = 1.0f; // which way the view matrix's first two axes go
t4Matrix g_ownMat;
t4Vector g_ownPos, g_ownDirection;
float g_ownView;

float dot(const t3Vector& a, const t3Vector& b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

struct Axes {
    t3Vector right, up, front;
};

// Level axes for a heading and a pitch (z is up), then turned about the front one.
Axes axes_of(const Look& l)
{
    const float cy = cosf(l.yaw), sy = sinf(l.yaw), cp = cosf(l.pitch), sp = sinf(l.pitch);
    const t3Vector front(cy * cp, sy * cp, sp), right(sy, -cy, 0.0f), up(-cy * sp, -sy * sp, cp);
    const float cr = cosf(l.roll), sr = sinf(l.roll);
    Axes a;
    a.front = front;
    a.right = t3Vector(right.x * cr + up.x * sr, right.y * cr + up.y * sr, right.z * cr + up.z * sr);
    a.up = t3Vector(up.x * cr - right.x * sr, up.y * cr - right.y * sr, up.z * cr - right.z * sr);
    return a;
}

t3Vector column(const t4Matrix& m, int c)
{
    return t3Vector(m.Matrix.M[0][c], m.Matrix.M[1][c], m.Matrix.M[2][c]);
}

void begin(cGame* game)
{
    cCamera* camera = game->getViewMan()->getView(0);
    g_ownMat = camera->CamMat;
    g_ownPos = camera->Pose.P;
    g_ownDirection = camera->Direction;
    g_ownView = camera->View;

    const t3Vector front = column(g_ownMat, 2);
    g_start.pos = t3Vector(g_ownPos.x, g_ownPos.y, g_ownPos.z);
    g_start.yaw = atan2f(front.y, front.x);
    g_start.pitch = asinf(fmaxf(-1.0f, fminf(1.0f, front.z)));
    g_start.roll = 0.0f;
    g_start.view = g_ownView;
    const Axes level = axes_of(g_start);
    t3Vector right = column(g_ownMat, 0), up = column(g_ownMat, 1);
    g_rightSign = dot(right, level.right) < 0.0f ? -1.0f : 1.0f;
    g_upSign = dot(up, level.up) < 0.0f ? -1.0f : 1.0f;
    g_start.roll = atan2f(dot(right, level.up) * g_rightSign, dot(right, level.right) * g_rightSign);
    g_look = g_start;

    PadCache->clearAllVibrations();
    cSSXAudio* audio = cAudioInterface::bxAudio();
    g_audioWasOn = !audio->mAudioPaused;
    if (g_audioWasOn) audio->PauseAudio();
    g_splashes = cSplashToggles::m_Render; // drops on the lens belong to the other camera
    cSplashToggles::m_Render = 0;
    g_shoot = false;
    g_last = 0xFFFF; // what chose it on the menu doesn't count
    g_on = true;
    PORT_LOGI("photo mode on");
}

void end(cGame* game)
{
    cCamera* camera = game->getViewMan()->getView(0);
    camera->CamMat = g_ownMat;
    camera->Pose.P = g_ownPos;
    camera->Direction = g_ownDirection;
    camera->View = g_ownView;
    cSplashToggles::m_Render = g_splashes;
    if (g_audioWasOn) cAudioInterface::bxAudio()->ResumeAudio();
    g_swallow[0] = g_swallow[1] = 0xFFFF;
    g_on = false;
    PORT_LOGI("photo mode off");
}

// A stick's byte as -1 to 1, with a rest in the middle and finer near it.
float stick(uint8_t v)
{
    const float x = ((float)v - 128.0f) / 127.0f;
    const float size = fminf((fabsf(x) - 0.15f) / 0.85f, 1.0f);
    return size <= 0.0f ? 0.0f : (x < 0.0f ? -size * size : size * size);
}

void apply(cCamera* camera)
{
    const Axes a = axes_of(g_look);
    const t3Vector columns[3] = {t3Vector(a.right.x * g_rightSign, a.right.y * g_rightSign, a.right.z * g_rightSign),
                                 t3Vector(a.up.x * g_upSign, a.up.y * g_upSign, a.up.z * g_upSign), a.front};
    t4Matrix& m = camera->CamMat;
    for (int c = 0; c < 3; c++) {
        m.Matrix.M[0][c] = columns[c].x;
        m.Matrix.M[1][c] = columns[c].y;
        m.Matrix.M[2][c] = columns[c].z;
        m.Matrix.M[3][c] = -dot(g_look.pos, columns[c]);
    }
    camera->Pose.P = t4Vector(g_look.pos.x, g_look.pos.y, g_look.pos.z, g_ownPos.w);
    camera->Direction = t4Vector(a.front.x, a.front.y, a.front.z, 0.0f);
    camera->View = g_look.view;
}

void fly(cGame* game)
{
    port::PadState pad;
    if (!port::read_pad(0, &pad)) {
        pad.buttons = 0xFFFF;
        pad.lx = pad.ly = pad.rx = pad.ry = 0x80;
    }
    const uint16_t down = (uint16_t)~pad.buttons, pressed = down & (uint16_t)~g_last;
    g_last = down;
    const auto pull = [down](uint16_t less, uint16_t more) {
        return (float)((down & more) != 0) - (float)((down & less) != 0);
    };
    const float side = port_mirror_mode() ? -1.0f : 1.0f; // the picture is the other way round
    const float dt = TICK_DT;
    // Zoomed in, the same turn moves the picture further.
    const float turn = 1.8f * dt * fminf(g_look.view / 0.785f, 1.0f);
    g_look.yaw -= stick(pad.rx) * turn * side;
    g_look.pitch = fmaxf(-1.55f, fminf(1.55f, g_look.pitch - stick(pad.ry) * turn));
    g_look.roll += pull(kL1, kR1) * 0.8f * dt * side;
    g_look.view = fmaxf(kNarrowest, fminf(kWidest, g_look.view * expf(pull(kUp, kDown) * 0.9f * dt)));

    Look level = g_look;
    level.roll = 0.0f;
    const Axes a = axes_of(level);
    const float speed = 900.0f * dt;
    const float ahead = -stick(pad.ly) * speed, across = stick(pad.lx) * speed * side, rise = pull(kL2, kR2) * speed * 0.6f;
    t3Vector pos(g_look.pos.x + a.front.x * ahead + a.right.x * across, g_look.pos.y + a.front.y * ahead + a.right.y * across,
                 g_look.pos.z + a.front.z * ahead + rise);
    const t3Vector away(pos.x - g_start.pos.x, pos.y - g_start.pos.y, pos.z - g_start.pos.z);
    const float far = sqrtf(dot(away, away));
    if (far > kReach) {
        const float k = kReach / far;
        pos = t3Vector(g_start.pos.x + away.x * k, g_start.pos.y + away.y * k, g_start.pos.z + away.z * k);
    }
    g_look.pos = pos;

    if (pressed & kSquare) g_look = g_start;
    if (pressed & kTriangle) g_hints = !g_hints;
    if (pressed & kCross) g_shoot = true;
    if (pressed & kCircle) {
        end(game);
        return;
    }
    apply(game->getViewMan()->getView(0));
}

} // namespace

bool port::photo::available()
{
    return g_available;
}

void port::photo::open()
{
    g_open = true;
}

void port::photo::begin_update()
{
    g_available = false;
}

void port::photo::filter_pad(int port, PadState* state)
{
    if (port < 0 || port >= 2) return;
    if (!g_on) {
        g_swallow[port] &= (uint16_t)~state->buttons;
        state->buttons |= g_swallow[port];
        return;
    }
    state->buttons = 0xFFFF;
    state->rx = state->ry = state->lx = state->ly = 0x80;
    for (uint8_t& p : state->pressure) p = 0;
}

bool port_photo_mode_update(cGame* game)
{
    cGameViewMan* views = game->getViewMan();
    // Split screen has two cameras and no room for a picture.
    const bool possible = views && views->getNumView() == 1 && views->getView(0) && cAudioInterface::bxAudio();
    const bool open = g_open.exchange(false);
    if (!g_on) {
        g_available = possible;
        if (!open || !possible) return false;
        begin(game);
        apply(views->getView(0));
        return true;
    }
    if (!possible || open) {
        end(game);
        return false;
    }
    fly(game);
    return g_on;
}

bool port_photo_mode_render(cGame* game)
{
    if (!g_on) return false;
    if (g_shoot) {
        g_shoot = false;
        port::save_picture(); // this frame, without the hints
        return true;
    }
    if (!g_hints) return true;
    cFont* font = game->UI->getFontInterface()->getFont(0);
    if (!font) return true;
    static const char* const kLines[] = {
        "Left stick: move     Right stick: look     L2, R2: down, up     L1, R1: tilt     Up, down: zoom",
        "Cross: take the picture     Square: start over     Triangle: hide this     Circle: leave",
    };
    const t2Vector scale = font->getScale();
    const tARGB colour = font->Color;
    font->setScale(0.6f, 0.6f);
    font->setColor(tARGB(1.0f, 1.0f, 1.0f, 1.0f));
    font->setShadowOffset(t2Vector(1.5f, 1.5f));
    for (int i = 0; i < 2; i++) font->centertext(320.0f, 425.0f + 18.0f * i, kLines[i]);
    font->clearShadowOffset();
    font->setColor(colour);
    font->setScale(scale);
    return true;
}
