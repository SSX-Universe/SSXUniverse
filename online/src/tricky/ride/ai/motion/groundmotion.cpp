// Copied from SSX Tricky's decomp (ai/motion/groundmotion.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "ai/boarderhandler.h"
#include "outside.h"
#include "math/eamath.h"
#include "input/input.h"
#include "ai/animbanks.h"

namespace ssx::online::tricky::ride {
// Descriptive name: The rider's collision spheres tested while on the ground.
unsigned int kGroundSphereMask = 3;
// Descriptive name: What a surface's gravity is divided by for the force of the snow.
float kSnowForceDivisor = 30.0f;
// Descriptive name: How much the force of the snow counts for the slip force.
float kSlipSnowFactor = kSnowForceDivisor / 30.0f;

void cGroundMotion::gainFocus(int previous)
{
    RailslideMode = kRSM_None;
    ChatterTime = 0.0f;
    gpBXAudio->UnmuteBoardSounds(this);
}

// The snow's push at a depth (negative is under the surface): spring and damping.
float cGroundMotion::getSnowForce(const tSurfData* surface, float depth, float depthSpeed, float time)
{
    float force;
    if (depth > 0.0f) {
        force = -(surface->Gravity / kSnowForceDivisor) * depth;
        if (depthSpeed > 0.0f) {
            force += -surface->PowderDamping * depthSpeed;
        }
    } else if (depth > -PowderDepth1G) {
        force = -surface->Gravity * depth / PowderDepth1G;
        force += -surface->PowderDamping * depthSpeed;
    } else {
        float lowest = -PowderDepth3G;
        lowest = lowest < depth ? depth : lowest;
        force = surface->Gravity * (1.0f - (lowest + PowderDepth1G) * 2.0f / (PowderDepth3G - PowderDepth1G));
        force += -surface->PowderDamping * depthSpeed;
    }
    return force;
}

// Descriptive name: the smaller of the two.
static inline float least(const float& a, const float& b)
{
    return !(a < b) ? b : a;
}

// The forward push from boosting and from the surface's own boost, weaker when the rider faces away from the path.
float cGroundMotion::getBoostForce(const tSurfData* surface)
{
    if (Brake.X > 0.0f) {
        return 0.0f;
    }
    float force = 0.0f;
    float angle = EA::Math::fAbs(minradian(Heading - PathHeading));
    float pathFactor = (deg2rad(60.0f) - angle) / deg2rad(30.0f);
    pathFactor = least(pathFactor, 1.0f);
    float boost = BoostWarp;
    if (SpeedBoostSec > 0.0f) {
        float minimum = pathFactor * 5.5f;
        if (boost < minimum) {
            boost = minimum;
        }
    }
    if (boost > 0.0f) {
        float edge = 0.07983315f - EA::Math::fAbs(Lean.X);
        if (edge > 0.0f) {
            force += boost * edge *
                     (SlipDir.Vector.Z < 0.0f ? 2350.3096f : SlipDir.Vector.Z * 1053.4484f + 2350.3096f);
        }
    }
    float accel = kph2cps(surface->AutoBoostSpeed) - ~Velocity;
    accel = least(accel, kph2cps(40.0f));
    if (accel > 0.0f) {
        float attribute = BoardKind == kBoard_Alpine
            ? scaleAbility(Entry->Stats[kAbility_Acceleration], 0.3049984f, 1.2049915f)
            : scaleAbility(Entry->Stats[kAbility_Acceleration], 0.27690744f, 0.7380923f);
        float along = 0.0f;
        float start = 0.0f;
        if (pathFactor >= 0.0f) {
            along += pathFactor * attribute * accel;
        }
        if (RiderAnim.getCurrentAnimID(kSEQR_Body) == kAID_J_2GO) {
            start += attribute * 0.2f * accel;
        }
        force += start < along ? along : start;
    }
    return surface->AutoBoostFactor * force;
}

// The friction against slipping at slipSpeed.
float cGroundMotion::getSlipForce(const tSurfData* surface, float slipSpeed, float grip)
{
    grip = grip < 1.0f ? 1.0f : grip;
    float speed = EA::Math::fAbs(slipSpeed) * 0.001f;
    float fast = scaleAbility(Entry->Stats[kAbility_Speed], -0.29035342f, 1.2848105f);
    float brake = scaleAbility(Entry->Stats[kAbility_Braking], 0.9181778f, 0.6150995f);
    float slow = BoardKind == kBoard_Alpine ? scaleAbility(Entry->Stats[kAbility_Acceleration], -0.30197912f, 0.70764244f)
                                 : scaleAbility(Entry->Stats[kAbility_Acceleration], -0.30845523f, 1.0649822f);
    if (IsRidingFakie != Entry->IsGoofy && BoardKind != kBoard_Freestyle) {
        float scale = BoardKind == kBoard_BX ? 0.84998363f : 0.69987833f;
        fast *= scale;
        slow *= scale;
        brake *= scale;
    }
    float squared = grip * surface->SlipFrictionSpeed2 * fast;
    float linear = grip * surface->SlipFrictionSpeed;
    float constant = grip * surface->SlipFriction * slow;
    float braking = (BoostWarp * 1.2153687f + 1.0f) * 1.7513076f * Brake.X * Brake.X * brake;
    float crouch = (1.0f - Crouch.X) * 0.10572864f;
    float powder = 1.0f;
    if (SurfaceType == eST_Snow_Powder || SurfaceType == eST_Snow_DeepPowder) {
        powder = 0.5f - SnowOffset / PowderDepth3G;
    }
    return -slipSpeed * powder * (constant + crouch + braking + speed * (linear + speed * squared));
}

// The sideways push of a dug-in edge, by the forward speed and the lean.
float cGroundMotion::getDigForce(const tSurfData* surface, float speed, float slipSpeed, float lean)
{
    float size = EA::Math::fAbs(slipSpeed);
    if (size < kph2cps(20.0f)) {
        speed *= (size - 0.0f) * 0.0008899726f + 0.20103703f;
    } else if (size < kph2cps(50.0f)) {
        speed *= (size - kph2cps(20.0f)) * 0.00036129795f + 0.6954663f;
    } else {
        speed *= (size - kph2cps(50.0f)) * -0.00010441317f + 0.9965479f;
    }
    float edge = EA::Math::fAbs(lean) * 1.0001484f + 0.0f;
    speed *= edge < 1.0f ? 1.0f : edge;
    float attribute = scaleAbility(Entry->Stats[kAbility_Edging], 1.1412175f, 0.001f);
    speed *= -surface->Dig;
    if (IsRidingFakie != Entry->IsGoofy && BoardKind != kBoard_Freestyle) {
        attribute *= BoardKind == kBoard_BX ? 0.84998363f : 0.69987833f;
    }
    speed *= attribute;
    if (BoostWarp > 0.0f) {
        speed *= 1.0f / (BoostWarp * 3.4999945f + 1.0f);
    }
    return speed;
}

// Moves the rider one frame over the ground: the forces along the normal, the slide and the edge, the turn of the board
// by the lean, and what the board does close to the surface.
void cGroundMotion::resolve()
{
    float normalSpeed = Velocity * GroundNormal;
    float slipSpeed = Velocity * SlipDir;
    float digSpeed = Velocity * DigDir;
    float lean = Lean.X;
    float time = TimeWarp * TICK_DT;
    const tSurfData* surface = &cAppMan::TheAppMan->Game->SnowCache->SurfData[SurfaceType];
    float snowForce = getSnowForce(surface, SnowOffset, normalSpeed, time);
    float boostForce = getBoostForce(surface);
    float slipForce = getSlipForce(surface, slipSpeed, kSlipSnowFactor * snowForce / surface->Gravity);
    float digForce = getDigForce(surface, digSpeed, slipSpeed, lean);
    if (GroundNormal.Vector.Z < 0.0f && snowForce < 0.0f) {
        snowForce = 0.0f;
    }
    DigForce = slipForce;
    float sine;
    float cosine;
    LeanAngle = surface->MaxLeanAngle * (EA::Math::kPi / 180.0f) * Lean.X;
    fSinCos(LeanAngle, &sine, &cosine);
    // The snow carries the rider along the way they lean, up to twice their weight.
    float leanForce;
    if (surface->Gravity * 2.0f < snowForce) {
        leanForce = surface->Gravity * 2.0f / cosine;
    } else {
        leanForce = snowForce / cosine;
    }
    snowForce -= leanForce;
    t4Vector leanDirection = scaled(GroundNormal, cosine) + scaled(DigDir, sine);
    if (Brake.X == 0.0f && slipSpeed < kph2cps(-4.0f) &&
        (ControlState == CS_Cruise || ControlState == CS_FakieCruise || ControlState == CS_LandNormal)) {
        setControlState(CS_ChangeFakie);
    }
    t4Vector accel = scaled(GroundNormal, snowForce) + scaled(leanDirection, leanForce) +
                     scaled(SlipDir, slipForce + boostForce) + scaled(DigDir, digForce) +
                     t4Vector(0.0f, 0.0f, -surface->Gravity, 0.0f);

    // Keep the board out of the packed snow under the powder.
    float depth = PowderDepth3G + SnowOffset;
    depth = depth < -10.0f ? -10.0f : depth;
    if (depth < 0.0f) {
        Position -= scaled(GroundNormal, depth);
        SnowOffset -= depth;
        Velocity -= scaled(GroundNormal, normalSpeed);
        float into = accel * GroundNormal;
        if (into < 0.0f) {
            accel -= scaled(GroundNormal, into);
        }
    }
    float height = Position * DampGroundNormal;
    Position += scaled(Velocity, time);
    Velocity += scaled(accel, time);

    // The knees soak up the change in height.
    float change = height - Position * DampGroundNormal;
    KneeOffset = (KneeOffset + change) * (1.0f - time * 4.6840196f);
    float low;
    float high;
    if (BoardKind == kBoard_Alpine) {
        low = -10.0f * (1.0f - Crouch.X);
        high = 15.0f * Crouch.X;
    } else {
        low = -20.0f * (1.0f - Crouch.X);
        high = 10.0f * Crouch.X;
    }
    float knee = bracket(low, KneeOffset, high);
    if (ControlState == CS_LandHard || ControlState == CS_LandNormal) {
        knee = 0.0f;
    }
    KneeOffset = rateslide(KneeOffset, knee, tickStep(1.6666666f));

    // Turning: the lean kicks the board round, more slowly the further it faces downhill.
    if (ControlState != CS_Prewind || Lean.X != 0.0f) {
        float speed = ~Velocity;
        t4Vector up = Velocity % SlipDir / speed;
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
        angle += (flare * 0.5f * (1.0f - lean * lean) + 1.0f) * lean * kickAngle /
                 (Crouch.X * 0.01f + 1.0f);
        if (Velocity * SlipDir < 0.0f) {
            angle = -angle;
        }
        float turn = speed * 2.0029847e-05f * speed * (TimeWarp * (1.0f / 60.0f)); // PORT: tickPart below
        float rate = 1.0f < turn ? 1.0f : turn;
        float across = EA::Math::fAbs(Velocity * DownHill) / speed;
        float headSpeed = speed / kph2cps(20.0f);
        headSpeed = 1.0f < headSpeed ? 1.0f : headSpeed;
        float head = headSpeed * (0.5f - across) * 40.0f;
        head = head < 0.0f ? 0.0f : head;
        head += 0.01004205f;
        head = 1.0f < head ? 1.0f : head;
        if (!(angle > 0.0f ? lean < head : -lean < head)) {
            if (angle > 0.0f) {
                rate *= lean;
            } else {
                rate *= -lean;
            }
        } else {
            rate *= head;
        }
        rate = bracket(tickStep(deg2rad(-6.0f)), angle * tickPart(rate), tickStep(deg2rad(6.0f)));
        rotateOrientation(GroundNormal, rate);
    }
    SphereTree.sphMask = kGroundSphereMask; // the body and the head
    int hit = checkTerrainCollision();
    SphereTree.sphMask = 0xFFFFFFFF;
    int onGround = updateGround();

    // Hard surfaces take some of the speed into the ground away, keeping the speed.
    if (SurfaceType != eST_Snow_Powder && SurfaceType != eST_Snow_DeepPowder) {
        float into = Velocity * GroundNormal;
        float oldSpeed = ~Velocity;
        Velocity -= scaled(GroundNormal, into * tickPart(0.4f));
        float newSpeed = ~Velocity;
        if (newSpeed != 0.0f) {
            Velocity *= oldSpeed / newSpeed;
        }
    }
    // Off the ground, or on a surface that throws the rider.
    if (!hit && (!onGround || surface->AirHeight < SnowOffset)) {
        leaveGround();
        return;
    }
    if (!isLandableSurface(SurfaceType)) {
        tCollideInfo wipeOut;
        wipeOut.Pos = Position;
        wipeOut.Direct = !Velocity;
        wipeOut.Reflect = GroundNormal;
        wipeOut.Vel = GroundNormal * Velocity;
        rumbleOnHit(Position, Velocity, GroundNormal);
        flagEventWipeout(wipeOut);
        flagEventBoostPowerUp(RiderMetrix.evWipeout(0));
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
        float angle = -EA::Math::fASin(tilt) * tickPart(0.23333861f);
        rotateOrientation(axis, angle);
    }

    // The board chatters with speed, lean and braking.
    float shake = EA::Math::fAbs(lean) + EA::Math::fAbs(Brake.X) + 0.1f;
    float chatter = ~Velocity * 0.00036000003f;
    if (chatter > 1.0f) {
        chatter = 1.0f;
    }
    float amount = chatter * shake;
    ChatterTime += amount * tickStep(2.65f);
    if (ChatterTime >= 2.0f * EA::Math::kPi) {
        ChatterTime -= 2.0f * EA::Math::kPi;
    }
    ChatterMag = amount * 7.5f * fCos(ChatterTime);
    checkRailBoardCollisions();
    checkObjectCollisions();
}

void cGroundMotion::loseFocus(int next)
{
    ChatterMag = 0;
}

} // namespace ssx::online::tricky::ride
