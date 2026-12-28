// Copied from SSX 3 (the decomp's src/visualfx/angerfx.cpp).
#include "common.h"
#include "visualfx/fxworld.h"
#include "visualfx/angerfx.h"
#include "ai/riderhandler.h"
#include "animation/animmodel.h"
#include "be/beintaggression.h"
#include "camera/camera.h"
#include "camera/cameracontroller.h"
#include "camera/cameratarget.h"
#include "eamath.h"
#include "outside.h"

namespace ssx::online::ssx3::game {

// The anger effect's colours by aggression level (4 or more, 3, 2, below; visualfx/cheatfx_init.cpp).
tARGB gAngerColour1(1.0f, 1.0f, 0.0f, 0.0f);
tARGB gAngerColour2(1.0f, 1.0f, 0.5f, 0.0f);
tARGB gAngerColour3(1.0f, 1.0f, 1.0f, 0.0f);
tARGB gAngerColour4(1.0f, 1.0f, 1.0f, 1.0f);

cAngerFX::cAngerFX()
{
    Unknown04 = new tAngerRecord[cGameViewMan::kMostViews]; // ONLINE
    reset();
}

cAngerFX::~cAngerFX()
{
    if (Unknown04) {
        delete[] Unknown04;
    }
}

void cAngerFX::reset()
{
    MEM_fill(Unknown04, 0, sizeof(tAngerRecord) * cGameViewMan::kMostViews);
}

// Updates the anger indicator of a computer rider for each viewing player: the aggression between the rider
// that player's camera follows and this one picks a colour and drives the level and the glow pulses.
void cAngerFX::update()
{
    // ONLINE: whom another machine moves is as angry as only that one knows.
    if (isHuman() || Elsewhere || !SSXApp->Game->ViewMan || !SSXApp->Game->ViewMan->View) {
        return;
    }
    for (unsigned int i = 0; i < SSXApp->Game->ViewMan->getNumView(); i++) {
        cRider* viewed = SSXApp->Game->ViewMan->getView(i)->getChaseController()->getTarget()->getRider();
        if (!viewed) {
            continue;
        }
        tAngerRecord* streamer = &Unknown04[i];
        if (mPlayingNIS) {
            streamer->Level = 0.0f;
            return;
        }
        cBEAggressionInterface* aggressionInterface = cBEAggressionInterface::getThis();
        int ownIndex = getAIIndex();
        int viewedIndex = viewed->getAIIndex();
        int aggression = aggressionInterface->getAggression(ownIndex, viewedIndex);
        int previous = streamer->Aggression;
        streamer->Aggression = aggression;
        if (aggression >= kAGG_CHASE) {
            streamer->Colour = gAngerColour1;
        } else if (aggression >= kAGG_HARD) {
            streamer->Colour = gAngerColour2;
        } else if (aggression >= kAGG_MOD) {
            streamer->Colour = gAngerColour3;
        } else {
            streamer->Colour = gAngerColour4;
        }
        if (aggression >= kAGG_MOD) {
            streamer->Level = rateslide(streamer->Level, 1.0f, 0.10000000894f);
        } else {
            streamer->Level = rateslide(streamer->Level, 0.0f, 1.0f / 15.0f);
        }
        streamer->Colour.A = streamer->Level * 0.8f;
        if (streamer->PulseA > 0 || previous != aggression) {
            streamer->PulseA++;
            streamer->PulseA %= 41;
        }
        if (streamer->PulseB > 0 || (aggression >= 4 && streamer->PulseA == 0)) {
            streamer->PulseB++;
            streamer->PulseB %= 31;
        }
        if (streamer->PulseC > 0 || previous < aggression) {
            if (previous < aggression) {
                streamer->PulseC = 0;
            }
            streamer->PulseC++;
            streamer->PulseC %= 24;
            if (streamer->PulseA > 0 || streamer->PulseB > 0) {
                streamer->PulseC = 0;
            }
        }
        float level = streamer->Level;
        float glowA = level * SSXApp->AngerPulses.AA[streamer->PulseA] * SSXApp->AngerPulses.AB[streamer->PulseB]
            * SSXApp->AngerPulses.AC[streamer->PulseC];
        float glowB = level * SSXApp->AngerPulses.BA[streamer->PulseA] * SSXApp->AngerPulses.BB[streamer->PulseB]
            * SSXApp->AngerPulses.BC[streamer->PulseC];
        streamer->GlowA = glowA;
        streamer->GlowB = glowB;
    }
}

// Fills one strip vertex (PSP name, as in cPlayerIndicatorFX's beam; the alpha is scaled by 128 on the PS2).
static inline void makebxvert(tBxVertex& vert, const t4Vector& l, const tARGB& col, float u, float v)
{
    vert.r = (int)(col.R * 255.0f);
    vert.g = (int)(col.G * 255.0f);
    vert.b = (int)(col.B * 255.0f);
    vert.a = (int)(col.A * 128.0f);
    vert.one = 1.0f;
    vert.p = l;
    vert.u = u;
    vert.v = v;
}

// Draws the anger glow of a computer rider for the current view: a camera-facing quad over its head, taller
// and wider with the glow pulses, faded out past 1500 units.
void cAngerFX::render()
{
    if (isHuman()) {
        return;
    }
    float fade = 1.0f;
    tAngerRecord* streamer = &Unknown04[SSXApp->Game->ViewMan->getCurrentViewNum()];
    if (streamer->Level == 0.0f) {
        return;
    }
    if (!SSXApp->Game->ViewMan->View) {
        return;
    }
    cCamera& camera = *SSXApp->Game->ViewMan->View;
    const t4Matrix& headMat = AnimModel->SkelMatrices[HeadSkelIndex];
    t4Vector head = headMat.getOffset();
    const t4Vector ahead = !camera.getDirection();
    float depth = (head - camera.getPosition()) * ahead;
    if (depth <= 0.0f) {
        return;
    }
    if (2000.0f <= depth) {
        return;
    }
    float widen = depth * 0.003f;
    float glowA = streamer->GlowA + widen;
    float glowB = streamer->GlowB + widen;
    if (1500.0f < depth) {
        fade = (2000.0f - depth) * 0.002f;
    }
    // ONLINE: the view's axes, from the camera in place of its matrix.
    t4Vector right = !(ahead % t4Vector(0.0f, 0.0f, 1.0f, 0.0f));
    t4Vector up = right % ahead;
    t4Vector low = head + up * 35.0f;
    t4Vector high = low + up * (glowB * 18.0f);
    t4Vector side = right * (glowA * 9.0f);

    tARGB colour = streamer->Colour;
    colour.A *= fade;
    tBxVertex verts[4];
    makebxvert(verts[0], low - side, colour, 0.0f, 1.0f);
    makebxvert(verts[1], low + side, colour, 1.0f, 1.0f);
    makebxvert(verts[2], high - side, colour, 0.0f, 0.0f);
    makebxvert(verts[3], high + side, colour, 1.0f, 0.0f);
    // ONLINE: for the online engine to draw (visualfx/fxworld.h).
    const t4Vector step = Velocity * TICK_DT;
    drawStrip(23, 4, verts, step, step, false, false, SSXApp->Effects[getAIIndex()]);
}

} // namespace ssx::online::ssx3::game
