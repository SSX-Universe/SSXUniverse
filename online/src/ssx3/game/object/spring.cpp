// Copied from SSX 3 (the decomp's src/object/spring.cpp).
#include "common.h"
#include "outside.h"
#include "object/spring.h"

namespace ssx::online::ssx3::game {

cSpring::cSpring()
{
    Nodes = 0;
}

cSpring::~cSpring()
{
    delete[] Nodes;
}

// Takes the spring settings from the world data and allocates the nodes; length is the strip's full length.
void cSpring::setupSpring(tSpringData* data, float length)
{
    Width = data->Width;
    LSpring = data->LSpring;
    LDamp = data->LDamp;
    ASpring = data->ASpring;
    ADamp = data->ADamp;
    ForceScale = data->ForceScale;
    TorqueScale = data->TorqueScale * 1.0e-6f;
    Length = data->LengthScale;
    SegLen = length / (Width - 1);
    setupNodes();
}

// Reads the saved state and then the nodes back from a replay frame.
void cSpring::setupNodes()
{
    tSpringNode*& nodes = Nodes;
    nodes = new tSpringNode[Width];
    tSpringNode* node = Nodes;
    for (int i = 0; i < Width; i++) {
        node->P = t4Vector::Zero;
        node->V = t4Vector::Zero;
        node->F = t4Vector::Zero;
        node->W = 0.0f;
        node->O = 0.0f;
        node->T = 0.0f;
        node++;
    }
}

// 98.91%: only the third loop's counter and pointer increments are scheduled later (docs/problematic_functions.md).
// Steps the spring strip by one frame: spring, damping and gravity forces on each inner node, the forces applied
// from outside, then a semi-implicit integration of the velocities and positions. The two end nodes stay fixed.
void cSpring::update()
{
    t4Vector gravity(0.0f, 0.0f, -980.0f, 0.0f);
    float dt = 1.0f / cAppMan::getAppMan()->getTimerHz();
    t4Vector forces[16];
    float torques[16];

    forces[0] = forces[Width - 1] = t4Vector::Zero;
    torques[0] = torques[Width - 1] = 0.0f;

    for (int i = 1; i < Width - 1; i++) {
        t4Vector a = Nodes[i - 1].P - Nodes[i].P;
        t4Vector b = Nodes[i + 1].P - Nodes[i].P;
        a *= 1.0f - Length * SegLen / ~a;
        b *= 1.0f - Length * SegLen / ~b;
        forces[i] = LSpring * (a + b);
        forces[i] += (dt * LSpring) * ((Nodes[i - 1].V + Nodes[i + 1].V) - Nodes[i].V * 2.0f);
        torques[i] = ASpring * (Nodes[i - 1].O - Nodes[i].O + Nodes[i + 1].O - Nodes[i].O);
        torques[i] += dt * ASpring * (Nodes[i - 1].W + Nodes[i + 1].W - (Nodes[i].W + Nodes[i].W));
        forces[i] += Nodes[i].V * -LDamp + gravity;
        torques[i] += -ADamp * Nodes[i].W;
    }

    for (int i = 1; i < Width - 1; i++) {
        forces[i] += Nodes[i].F;
        torques[i] += Nodes[i].T;
    }

    for (int i = 1; i < Width - 1; i++) {
        t4Vector dv = forces[i] * dt + (dt * dt * dt * LSpring) * (forces[i - 1] + forces[i + 1]) /
                                           ((dt * dt + dt * dt) * LSpring + 1.0f);
        dv = dv / ((dt * dt + dt * dt) * LSpring + 1.0f);
        Nodes[i].V += dv;
        Nodes[i].P += Nodes[i].V * dt;
        Nodes[i].W += (dt * torques[i] + dt * dt * dt * ASpring * (torques[i - 1] + torques[i + 1]) /
                                             ((dt * dt + dt * dt) * ASpring + 1.0f)) /
                      ((dt * dt + dt * dt) * ASpring + 1.0f);
        Nodes[i].O += dt * Nodes[i].W;
    }

    for (int i = 0; i < Width; i++) {
        Nodes[i].F = t4Vector::Zero;
        Nodes[i].T = 0.0f;
    }
}

// Writes the saved state and then the nodes.

} // namespace ssx::online::ssx3::game
