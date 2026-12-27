// Copied from SSX (2000)'s decomp (ai/airpredictor.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "intersect/intersect.h"
#include "intersect/worldline.h"
#include "ai/riderscore.h"
#include "ai/boarderhandler.h"
#include "outside.h"

namespace ssx::online::ssx1::ride {
// Descriptive name: the rider of the prediction with this game's layout.
#define rider() (ps2_ptr_cast<cBoarder*>(Rider))

// Without a rider yet.
cAirPredictor::cAirPredictor()
{
    Rider = 0;
    reset();
}

// Clears the prediction (SSX 3's cAirPredictor::reset).
void cAirPredictor::reset()
{
    AirTimeLeft = 0.0f;
    CurAirTime = 0.0f;
    TotalAirTime = 0.0f;
    ApexTimeLeft = 0.0f;
    ApexTime = 0.0f;
    GuessLandNormal = t4Vector(0.0f, 0.0f, 1.0f, 0.0f);
    GuessLandVelocity = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
}

// Predicts the flight of a rider who leaves the ground: the time of its highest point, then where, when and how fast he
// lands, from line tests along steps that grow (compare SSX 3's cAirPredictor::startLaunchIntoAir and simStep).
void cAirPredictor::startLaunchIntoAir()
{
    t4Vector position;
    t4Vector velocity;
    reset();
    float time = 0.0f;
    if (rider()->Velocity.Vector.Z > 0.0f) {
        float low = 0.0f;
        float high = 4.0f;
        int i = 0;
        time = 2.0f;
        float range;
        do {
            position = rider()->Position;
            velocity = rider()->Velocity;
            rider()->predictFlight(time, position, velocity);
            if (velocity.Vector.Z >= 0.0f) {
                low = time;
            } else {
                high = time;
            }
            i++;
            if (i >= 10) {
                break;
            }
            range = high - low;
            time = (high + low) * 0.5f;
        } while (!(range < 0.01f));
        ApexTime = time;
    }

    float step = 8.0f / 60.0f;
    position = rider()->Position;
    velocity = rider()->Velocity;
    AirTimeLeft = step;
    rider()->predictFlight(step, position, velocity);
    t4Vector lastPosition = position;
    t4Vector lastVelocity = velocity;
    float scale = 1.0f;
    for (int i = 0; i < 25; i++) {
        step = scale * (1.0f / 60.0f);
        AirTimeLeft += step;
        rider()->predictFlight(step, position, velocity);
        t4Vector start = lastPosition;
        t4Vector end = position;
        t4Vector extension = end - start;
        extension *= 0.02f;
        start -= extension;
        end += extension;
        tIntersectInfo info;
        cWorldLine line(start, end, 0.0f, kIntPrecision_Low);
        float depth = terrainIntersect(&gCourseData, &line, &info, 0);
        if (depth >= 0.0f) {
            AirTimeLeft -= step * (1.0f - depth);
            GuessLandPosition = info.Ipos;
            GuessLandVelocity = lastVelocity * depth + velocity * (1.0f - depth);
            GuessLandNormal = info.Inorm;
            GuessLandSurface = info.Stype;
            TotalAirTime = AirTimeLeft;
            ApexTimeLeft = ApexTime;
            ASSERT(GuessLandVelocity.w() == 0.0f);
            return;
        }
        lastPosition = position;
        lastVelocity = velocity;
        scale *= 1.25f;
    }
    AirTimeLeft = 0.0f;
    GuessLandPosition = rider()->Position;
    GuessLandVelocity = rider()->Velocity;
    GuessLandNormal = rider()->GroundNormal;
    GuessLandSurface = -1;
    ApexTimeLeft = 0.0f;
    TotalAirTime = 0.0f;
    ASSERT(GuessLandVelocity.w() == 0.0f);
}

// Moves the prediction's times on by a frame.
void cAirPredictor::updateTimes()
{
    CurAirTime += TICK_DT;
    AirTimeLeft = TotalAirTime - CurAirTime;
    ApexTimeLeft = ApexTime - CurAirTime;
}

void cAirPredictor::land()
{
    TotalAirTime = 0.0f;
}

// Writes its state to a frame of the replay.

// Reads its state back from a frame of the replay.
} // namespace ssx::online::ssx1::ride
