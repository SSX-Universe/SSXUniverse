// Copied from SSX (2000)'s decomp (ai/motion/groundmotion.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "ai/boarderhandler.h"
#include "math/eamath.h"
#include "ai/riderplayer.h"
#include "ai/riderscore.h"
#include "math/quat.h"
#include "outside.h"

namespace ssx::online::ssx1::ride {
static inline const tSurfData* getSurface(const cSurfPropCache* table, int surface)
{
    ASSERT(static_cast<unsigned int>(surface) < eST_Num);
    return &table->SurfData[surface];
}

// The snow's push at a depth (negative is under the surface): spring and damping.
float cGroundMotion::getSnowForce(const tSurfData* surface, float depth, float depthSpeed, float time)
{
    float force;
    if (depth > 0.0f) {
        force = -(surface->Gravity / 30.0f) * depth;
        if (depthSpeed > 0.0f) {
            force += -surface->PowderDamping * depthSpeed;
        }
    } else if (depth > -PowderDepth1G) {
        force = -surface->Gravity * depth / PowderDepth1G;
        force += -surface->PowderDamping * depthSpeed;
    } else {
        float lowest = -PowderDepth3G < depth ? depth : -PowderDepth3G;        force = surface->Gravity * (1.0f - (lowest + PowderDepth1G) * 2.0f / (PowderDepth3G - PowderDepth1G));
        force += -surface->PowderDamping * depthSpeed;
    }
    return force;
}

// Descriptive name: the smaller of the two, taken to be a min helper of the original. With the comparison written in
// getBoostForce it matches less, and so does one that takes values.
static inline float least(const float& a, const float& b)
{
    return !(a < b) ? b : a;
}

// The push of the rider's boost, while he hardly leans, and the one that brings any rider who heads along the path up
// to the surface's AutoBoostSpeed.
float cGroundMotion::getBoostForce(const tSurfData* surface)
{
    if (Brake.X > 0.0f || ControlState == CS_LandHard || ControlState == CS_LandNormal) {
        return 0.0f;
    }
    if (Velocity * Forward < 0.0f) {
        return 0.0f;
    }
    float boost = 0.0f;
    float angle = Heading - PathHeading;
    float aim = (1.0471976f - EA::Math::fAbs(angle - EA::Math::fFloor(angle * 0.15915494f + 0.5f) * 6.2831855f)) / 0.52359879f;
    aim = least(aim, 1.0f);
    float drive = BoostWarp;
    if (SpeedBoostSec > 0.0f) {
        float least = aim * 5.5f;
        if (drive < least) {
            drive = least;
        }
    }
    if (drive > 0.0f) {
        float straight = 0.08823055f - EA::Math::fAbs(Lean.X);
        if (straight > 0.0f) {
            boost += drive * straight *
                     (SlipDir.Vector.Z < 0.0f ? 2300.334f : SlipDir.Vector.Z * 1053.4484f + 2300.334f);
        }
    }
    float room = surface->AutoBoostSpeed * 27.777777f - Speed;
    room = least(room, 1111.1111f);
    if (room > 0.0f) {
        float push = 0.0f;
        float ability = Entry->Stats[kAbility_Acceleration] * 0.27690744f * (1.0f / 255.0f) + 0.7380923f;
        float board = push;
        if (0.0f <= aim) {
            board = aim * ability * room + push;
        }
        if (RiderAnim->CurrentAnimID == kAID_J_2GO) {
            push += ability * 0.2f * room;
        }
        boost += push < board ? board : push;
    }
    return surface->AutoBoostFactor * boost;
}

// The friction against slipping at slipSpeed.
float cGroundMotion::getSlipForce(const tSurfData* surface, float slipSpeed, float grip)
{
    grip = grip < 1.0f ? 1.0f : grip;
    float speed = EA::Math::fAbs(slipSpeed) * 0.001f;
    float fast = Entry->Stats[kAbility_Speed] * -0.29035342f * (1.0f / 255.0f) + 1.2848105f;
    float slow = Entry->Stats[kAbility_Acceleration] * -0.30845523f * (1.0f / 255.0f) + 1.0649822f;
    float brake = Entry->Stats[kAbility_Braking] * 0.9181778f * (1.0f / 255.0f) + 0.6150995f;
    // The entry's word at 0x28 (which foot is forward) is Unknown20[2] in main/gamedata.h.
    if (IsRidingFakie != *ps2_ptr_cast<const int*>(&Entry->Goofy) && BoardKind != kBoard_Freestyle) {
        float scale = BoardKind == kBoard_BX ? 0.84998363f : 0.69987833f;
        fast *= scale;
        slow *= scale;
        brake *= scale;
    }
    float braking = (BoostWarp + 1.0f) * 1.7513076f * Brake.X * Brake.X * brake;
    float a = grip * surface->SlipFriction * slow;
    float c = grip * surface->SlipFrictionSpeed2 * fast;
    float crouch = (1.0f - Crouch.X) * 0.10572864f;
    float b = grip * surface->SlipFrictionSpeed;
    float powder = 1.0f;
    if (SurfaceType == eST_Snow_Powder || SurfaceType == eST_Snow_DeepPowder) {
        powder = 0.5f - SnowOffset / PowderDepth3G;
    }
    return -slipSpeed * powder * (a + crouch + braking + speed * (b + speed * c));
}

// The sideways push of a dug-in edge, by the forward speed and the lean.
float cGroundMotion::getDigForce(const tSurfData* surface, float speed, float slipSpeed, float lean)
{
    float size = EA::Math::fAbs(slipSpeed);
    if (size < 555.55554f) {
        speed *= (size - 0.0f) * 0.0008899726f + 0.20103703f;
    } else if (size < 1388.8888f) {
        speed *= (size - 555.55554f) * 0.00036129795f + 0.6954663f;
    } else {
        speed *= (size - 1388.8888f) * -0.00010441317f + 0.9965479f;
    }
    float edge = EA::Math::fAbs(lean) * 1.0001484f + 0.0f;
    speed *= edge < 1.0f ? 1.0f : edge;
    float attribute = Entry->Stats[kAbility_Edging] * 1.1412175f * (1.0f / 255.0f) + 0.001f;
    speed *= -surface->Dig;
    if (IsRidingFakie != *ps2_ptr_cast<const int*>(&Entry->Goofy) && BoardKind != kBoard_Freestyle) {
        attribute *= BoardKind == kBoard_BX ? 0.84998363f : 0.69987833f;
    }
    speed *= attribute;
    if (BoostWarp > 0.0f) {
        speed *= 1.0f / (BoostWarp * 0.0f + 1.0f);
    }
    return speed;
}

extern unsigned int gGroundSphereMask; // the spheres to test on the ground

// Descriptive names. By reference: retail's registers are those of values whose address was taken.
static inline float smallerOf(const float& a, const float& b) { return a < b ? a : b; }
static inline float largerOf(const float& a, const float& b) { return a < b ? b : a; }
static inline void scaleBy(float& value, float scale) { value *= scale; }

// Moves the rider one frame over the ground: the forces along the normal, the slide and the edge, the turn of the board
// by the lean, and what the board does close to the surface.
void cGroundMotion::resolve()
{
    float time = TimeWarp * TICK_DT;
    const tSurfData* surface = getSurface(gApplication.getGame()->SnowCache, SurfaceType);
    float lean = Lean.X;
    float slipSpeed = Velocity * SlipDir;
    float digSpeed = Velocity * DigDir;
    float normalSpeed = Velocity * GroundNormal;
    float snowForce = getSnowForce(surface, SnowOffset, normalSpeed, time);
    float boostForce = getBoostForce(surface);
    float slipForce = getSlipForce(surface, slipSpeed, snowForce / surface->Gravity);
    float digForce = getDigForce(surface, digSpeed, slipSpeed, lean);
    if (GroundNormal.Vector.Z < 0.0f && snowForce < 0.0f) {
        snowForce = 0.0f;
    }
    float sine;
    float cosine;
    DigForce = slipForce;
    fSinCos(LeanAngle, &sine, &cosine);
    float leanForce;
    if (surface->Gravity * 2.0f < snowForce) {
        leanForce = surface->Gravity * 2.0f / cosine;
    } else {
        leanForce = snowForce / cosine;
    }
    snowForce -= leanForce;
    t4Vector leanDirection = GroundNormal * cosine + DigDir * sine;
    if (Brake.X == 0.0f && slipSpeed < -111.11111f &&
        (ControlState == CS_Cruise || ControlState == CS_FakieCruise || ControlState == CS_LandNormal)) {
        setControlState(CS_ChangeFakie);
    }
    t4Vector accel = GroundNormal * snowForce + leanDirection * leanForce + SlipDir * (slipForce + boostForce) +
                     DigDir * digForce + t4Vector(0.0f, 0.0f, -surface->Gravity, 0.0f);

    // Keep the board out of the packed snow under the powder.
    float depth = PowderDepth3G + SnowOffset;
    depth = depth < -10.0f ? -10.0f : depth;
    if (depth < 0.0f) {
        Position -= GroundNormal * depth;
        SnowOffset -= depth;
        Velocity -= GroundNormal * normalSpeed;
        float into = accel * GroundNormal;
        if (into < 0.0f) {
            accel -= GroundNormal * into;
        }
    }
    float height = Position * DampGroundNormal;
    Position += Velocity * time;
    Velocity += accel * time;
    Speed = ~Velocity;

    // The knees soak up the change in height.
    KneeOffset = (KneeOffset + (height - Position * DampGroundNormal)) * (1.0f - time * 4.6840196f);
    float low;
    float high;
    if (BoardKind == kBoard_Alpine) {
        low = -10.0f * (1.0f - Crouch.X);
        high = 15.0f * Crouch.X;
    } else {
        low = -20.0f * (1.0f - Crouch.X);
        high = 10.0f * Crouch.X;
    }
    KneeOffset = bracket(low, KneeOffset, high);

    // Turning: the lean kicks the board round, more slowly the further it faces downhill.
    if (ControlState != CS_Prewind || Lean.X != 0.0f) {
        t4Vector up = Velocity % SlipDir / Speed;
        float side = bracket(-0.99999f, up * GroundNormal, 0.99999f);
        float angle = -EA::Math::fASin(side);
        float flare;
        float kickAngle;
        if (BoardKind == kBoard_Alpine) {
            flare = 0.20833896f;
            kickAngle = 0.2622103f;
        } else if (BoardKind == kBoard_BX) {
            flare = 0.3001892f;
            kickAngle = 0.34918553f;
        } else {
            flare = 0.4f;
            kickAngle = 0.5239824f;
        }
        angle += (flare * 0.5f * (1.0f - lean * lean) + 1.0f) * lean * kickAngle / (Crouch.X * 0.01f + 1.0f);
        if (Velocity * SlipDir < 0.0f) {
            angle = -angle;
        }
        float turn = Speed * 2.0029847e-05f * Speed * (TimeWarp * (1.0f / 60.0f)); // PORT: tickPart below
        float rate = 1.0f < turn ? 1.0f : turn;
        float across = EA::Math::fAbs(Velocity * DownHill) / Speed;
        float headSpeed = smallerOf(1.0f, Speed / 555.55554f);
        float head = headSpeed * (0.5f - across) * 40.0f;
        head = largerOf(head, 0.0f);
        head += 0.01004205f;
        head = smallerOf(1.0f, head);
        if (!(angle > 0.0f ? lean < head : -lean < head)) {
            if (angle > 0.0f) {
                scaleBy(rate, lean);
            } else {
                scaleBy(rate, -lean);
            }
        } else {
            scaleBy(rate, head);
        }
        rotateOrientation(GroundNormal, angle * tickPart(rate));
    }
    SphereTree.setSphMask(gGroundSphereMask);
    int hit = checkTerrainCollision();
    SphereTree.setSphMask(0xFFFFFFFF);
    bool onGround = updateGround();

    // Hard surfaces take some of the speed into the ground away, keeping the speed.
    if (SurfaceType != eST_Snow_Powder && SurfaceType != eST_Snow_DeepPowder) {
        Speed = ~Velocity;
        Velocity -= GroundNormal * (Velocity * GroundNormal * tickPart(0.4f));
        float newSpeed = ~Velocity;
        if (newSpeed != 0.0f) {
            Velocity *= Speed / newSpeed;
        }
    }
    if (!hit && (!onGround || surface->AirHeight < SnowOffset)) {
        leaveGround();
        return;
    }
    bool safe = SurfaceType != 6 && SurfaceType != eST_Rock_Surface && SurfaceType != eST_Rock_WipeOut;
    if (!safe) {
        tCollideInfo wipeOut;
        wipeOut.Pos = Position;
        wipeOut.Direct = !Velocity;
        wipeOut.Reflect = GroundNormal;
        wipeOut.Vel = GroundNormal * Velocity;
        rumbleOnHit(Position, Velocity, GroundNormal);
        startWipeout(&wipeOut);
        flagEventBoostPowerUp(getScoring()->evWipeout(false));
        return;
    }

    // Close to the surface the board turns to lie along it.
    t4Vector target = !(GroundNormal + t4Vector(0.0f, 0.0f, GroundNormal.Vector.Z * 0.5f, 0.0f));
    t4Vector axis = target % Up;
    float tilt = ~axis;
    if (tilt > 1e-05f) {
        axis /= tilt;
        if (0.99999f < tilt) {
            tilt = 0.99999f;
        }
        float turn = -EA::Math::fASin(tilt) * tickPart(0.23333861f);
        rotateOrientation(axis, turn);
    }

    // The board chatters with speed, lean and braking.
    float shake = EA::Math::fAbs(lean) + EA::Math::fAbs(Brake.X) + 0.1f;
    float chatter = Speed * 0.00036000003f;
    if (chatter > 1.0f) {
        chatter = 1.0f;
    }
    float amount = chatter * shake;
    ChatterTime += amount * tickStep(2.65f);
    if (ChatterTime >= 6.2831855f) {
        ChatterTime -= 6.2831855f;
    }
    ChatterMag = amount * 7.5f * fCos(ChatterTime);
    catchRail();
    checkObjectCollisions();
}

void cGroundMotion::loseFocus(int next)
{
    ChatterMag = 0;
}

// Writes its state to a frame of the replay.

// Reads its state back from a frame of the replay.

// Nothing: a rider who is held in place does not move.
void cStaticMotion::resolve()
{
}

// The unit's small variables.
unsigned int gGroundSphereMask = 3;        // the spheres to test on the ground
} // namespace ssx::online::ssx1::ride
