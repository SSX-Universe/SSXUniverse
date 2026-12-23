// Copied from SSX 3 (the decomp's src/camera/camera.cpp).
#include "common.h"
#include "visualfx/renderstateman.h"
#include "camera/race/fromfrontchasealgo.h"
#include "camera/camera.h"
#include "eamath.h"
#include "camera/cameracontroller.h"
#include "camera/cameratarget.h"
#include "ai/airpredictor.h"
#include "ai/rider.h"
#include "ai/riderhandler.h"
#include "intersect/bxnash.h"
#include "intersect/worldinttypes.h"

namespace ssx::online::ssx3::game {

// camera/race/racealgorithms: the static axis-swap matrix a view matrix starts from.
extern t4Matrix CamAxisFlip;

cSimpleCamera::cSimpleCamera()
{
    {
        t4Vector position;
        position.x = 0.0f;
        position.y = 0.0f;
        position.z = 0.0f;
        position.w = 0.0f;
        setPosition(position);
    }
    {
        t4Vector orientation;
        orientation.w = 1.0f;
        orientation.x = 0.0f;
        orientation.y = 1.0f;
        orientation.z = 0.0f;
        setOrientation(orientation);
    }
    Direction = t4Vector::XAxis;
}

void cSimpleCamera::init(float view, float nearPlane, float farPlane, int viewIndex)
{
    MaxView = view;
    MinNear = nearPlane;
    MaxFar = farPlane;
    View = view;
    Near = nearPlane;
    Far = farPlane;
    {
        t4Vector position;
        position.x = 0.0f;
        position.y = 0.0f;
        position.z = 0.0f;
        position.w = 0.0f;
        setPosition(position);
    }
    {
        t4Vector orientation;
        orientation.w = 1.0f;
        orientation.x = 0.0f;
        orientation.y = 1.0f;
        orientation.z = 0.0f;
        setOrientation(orientation);
    }
    Direction = t4Vector::XAxis;
    updateCamMat();
}

float cSimpleCamera::getHeading()
{
    // the pose rotation's Y axis
    const t4Vector& q = Pose.Q;
    t4Vector axis;
    axis.x = 2.0f * (q.y * q.x - q.w * q.z);
    axis.y = 1.0f - 2.0f * (q.z * q.z + q.x * q.x);
    axis.z = 2.0f * (q.y * q.z + q.w * q.x);
    axis.w = 0.0f;
    return EA::Math::fATan2(axis.y, axis.x);
}

float cSimpleCamera::getPitch()
{
    // the pose rotation's Y axis
    const t4Vector& q = Pose.Q;
    t4Vector axis;
    axis.x = 2.0f * (q.y * q.x - q.w * q.z);
    axis.y = 1.0f - 2.0f * (q.z * q.z + q.x * q.x);
    axis.z = 2.0f * (q.y * q.z + q.w * q.x);
    axis.w = 0.0f;
    return EA::Math::fASin(axis.z / ~axis);
}

// The view matrix: the rotation of Pose.Q, then the position moved to the camera's origin.
void cSimpleCamera::updateCamMat()
{
    CamMat = CamAxisFlip;
    t4Matrix rotation;
    static_cast<const tquat&>(Pose.Q).matrix(rotation);
    CamMat *= rotation;
    CamMat.translate(t4Vector(-t3Vector(Pose.P), 1.0f));
}

cCamera::cCamera(int viewIndex)
{
    ChaseController = new cChaseCameraController(viewIndex, this);
    Controller = ChaseController; // ONLINE: the only one there is
    MaxShakeVariance = 0.0f;
    DoingCamShake = false;
    DoingCamShakeLastFrame = false;
    DominantCamShakeType = eCST_Avalanche;
    LastGroundMove = 0.0f;
    LastGroundNormal = t4Vector::ZAxis;
    LastSafePosition = t4Vector::Origin;
    UsingSafePositionLastFrame = false;
    LastSafePositionInvalid = true;
}

cCamera::~cCamera()
{
    ChaseController->clearAlgorithms();
    delete ChaseController;
}

// Sets the view's limits and puts its chase camera on the view's rider.
void cCamera::init(float view, float nearPlane, float farPlane, int viewIndex, cRider* rider)
{
    MaxView = view;
    MinNear = nearPlane;
    MaxFar = farPlane;
    ViewIndex = viewIndex;
    LastGroundMove = 0.0f;
    cRiderCameraTarget* target = new cRiderCameraTarget;
    target->setRider(rider);
    ChaseController->setTarget(target);
    ChaseController->switchCamera_Volume(CAMERA_ALGORITHM_CHASE_PREFERRED, 0, 1.0f);
    ResultAlgorithm.setTarget(target);
    snapResultAlgorithm();
    MaxShakeVariance = 0.0f;
    DoingCamShake = false;
    DoingCamShakeLastFrame = false;
}

void cCamera::update()
{
    Controller->update();
    updateCamMat();
}

void cCamera::snapResultAlgorithm()
{
    ResultAlgorithm.snapCurrent();
}

float kCamShakeValues[eCST_Num][4];
bool kCamShakeDependsOnDistance[eCST_Num];

void InitCamShakeValuesTable()
{
    kCamShakeValues[eCST_Avalanche][0] = 0.05f;
    kCamShakeValues[eCST_Avalanche][1] = 0.01f;
    kCamShakeValues[eCST_Avalanche][2] = 0.4f;
    kCamShakeValues[eCST_Avalanche][3] = 20000.0f;
    kCamShakeDependsOnDistance[eCST_Avalanche] = false;
    kCamShakeValues[eCST_MinBoost][0] = 0.02f;
    kCamShakeValues[eCST_MinBoost][1] = 0.01366f;
    kCamShakeValues[eCST_MinBoost][2] = 0.07f;
    kCamShakeValues[eCST_MinBoost][3] = -1.0f;
    kCamShakeDependsOnDistance[eCST_MinBoost] = true;
    kCamShakeValues[eCST_MedBoost][0] = 0.02f;
    kCamShakeValues[eCST_MedBoost][1] = 0.01366f;
    kCamShakeValues[eCST_MedBoost][2] = 0.08f;
    kCamShakeValues[eCST_MedBoost][3] = -1.0f;
    kCamShakeDependsOnDistance[eCST_MedBoost] = true;
    kCamShakeValues[eCST_MaxBoost][0] = 0.02f;
    kCamShakeValues[eCST_MaxBoost][1] = 0.01366f;
    kCamShakeValues[eCST_MaxBoost][2] = 0.09f;
    kCamShakeValues[eCST_MaxBoost][3] = -1.0f;
    kCamShakeDependsOnDistance[eCST_MaxBoost] = true;
    kCamShakeValues[eCST_Wipeout][0] = 0.1f;
    kCamShakeValues[eCST_Wipeout][1] = 0.03f;
    kCamShakeValues[eCST_Wipeout][2] = 1.4f;
    kCamShakeValues[eCST_Wipeout][3] = -1.0f;
    kCamShakeDependsOnDistance[eCST_Wipeout] = true;
}

// Starts a shake unless a stronger one is running. With a time
// given, the strength fades from full at half the type's duration to nothing at all of it.
void cCamera::shakeCamera(eCamShakeType type, float intensity, float time)
{
    float duration = kCamShakeValues[type][3];
    float scale;
    if (time > 0.0f && duration > 0.0f) {
        float fade = 2.0f - 2.0f * time / duration;
        scale = (0.0f <= (fade <= 1.0f ? fade : 1.0f)) ? (fade <= 1.0f ? fade : 1.0f) : 0.0f;
    } else {
        scale = 1.0f;
    }
    float variance = intensity * scale * kCamShakeValues[type][2];
    if (MaxShakeVariance < variance) {
        DominantCamShakeType = type;
        MaxShakeVariance = variance;
    }
    DoingCamShake = true;
}

// A boosting target shakes the camera harder the faster it goes (from 60 to 120 km/h). Then
// this frame's strongest shake is passed to the result algorithm.
void cCamera::applyCameraShake()
{
    cRiderCameraTarget* target = ChaseController->getTarget();
    float boost = target->getBoostWarp();
    if (boost > 0.1f) {
        float speed = ~target->getVelocity() * 0.036f;
        float intensity;
        if (speed >= 60.0f) {
            if (speed <= 120.0f) {
                intensity = (speed - 60.0f) / 60.0f;
            } else {
                intensity = 1.0f;
            }
        } else {
            intensity = 0.0f;
        }
        if (boost > 0.7f) {
            shakeCamera(eCST_MaxBoost, intensity, 0.0f);
        } else if (boost > 0.4f) {
            shakeCamera(eCST_MedBoost, intensity, 0.0f);
        } else {
            shakeCamera(eCST_MinBoost, intensity, 0.0f);
        }
    }

    eCamShakeType type = DominantCamShakeType;
    float base = kCamShakeValues[type][0];
    bool useDistance = kCamShakeDependsOnDistance[type];
    float spread = kCamShakeValues[type][1];
    float variance = MaxShakeVariance;
    if (DoingCamShake && !DoingCamShakeLastFrame) {
        ResultAlgorithm.setupCameraShake(base, spread, variance);
    }
    ResultAlgorithm.updateCameraShake(DoingCamShake, useDistance, base, spread, variance);
    DoingCamShakeLastFrame = DoingCamShake;
    DoingCamShake = false;
    MaxShakeVariance = 0.0f;
}

// The pose comes from the controller's only algorithm (or a replay chase camera); otherwise the result algorithm
// blends every algorithm's position and target by smoothed weight. A chase camera then avoids the ground and
// shakes. The lens blends by weight too, and the far plane is limited by the draw distance.
void cCamera::updateCamMat()
{
    tPose pose;
    float totalWeight = 0.0f;
    Pose.setIdentity();

    cCameraAlgoListNode* node = Controller->getAlgorithmList()->begin();
    cCameraAlgorithm* algorithm = node->Algorithm;
    bool single = Controller->getAlgorithmList()->length() == 1;
    if (single || algorithm->getType() == CAMERA_ALGORITHM_CHASE_REPLAY) {
        Pose = algorithm->getPose();
        if (Controller == ChaseController) {
            ResultAlgorithm.Position = Pose.P;
            ResultAlgorithm.CamTargetPos = algorithm->getTargetPos();
        }
    } else {
        ResultAlgorithm.CamTargetPos = t4Vector::Zero;
        ResultAlgorithm.Position = t4Vector::Zero;
        for (node = Controller->getAlgorithmList()->begin(); node; node = node->getNext()) {
            float weight = node->SmoothWeight;
            if (weight > 0.0001f) {
                totalWeight += weight;
                float blend = weight / totalWeight;
                pose = node->Algorithm->getPose();
                t4Vector position = pose.P;
                t4Vector currentPosition = ResultAlgorithm.Position;
                ResultAlgorithm.Position = blend * position + (1.0f - blend) * currentPosition;
                t4Vector target = node->Algorithm->getTargetPos();
                t4Vector currentTarget = ResultAlgorithm.CamTargetPos;
                ResultAlgorithm.CamTargetPos = blend * target + (1.0f - blend) * currentTarget;
            }
        }
        ResultAlgorithm.Position.w = 1.0f;
        ResultAlgorithm.CamTargetPos.w = 1.0f;
        ResultAlgorithm.calcPitchHeading(true);
        ResultAlgorithm.calcPose();
        Pose = ResultAlgorithm.getPose();
    }

    if (Controller == ChaseController) {
        avoidGround();
        applyCameraShake();
        ResultAlgorithm.calcPitchHeading(false);
        ResultAlgorithm.calcPose();
        Pose = ResultAlgorithm.getPose();
    }

    // The view matrix, as in cSimpleCamera::updateCamMat (written out here, as in the PSP build).
    CamMat = CamAxisFlip;
    t4Matrix rotation;
    static_cast<const tquat&>(Pose.Q).matrix(rotation);
    CamMat *= rotation;
    CamMat.translate(t4Vector(-t3Vector(Pose.P), 1.0f));
    Direction = t4Vector(CamMat.Matrix.M[0][2], CamMat.Matrix.M[1][2], CamMat.Matrix.M[2][2], 0.0f);

    View = 0.0f;
    Near = 0.0f;
    Far = 0.0f;
    totalWeight = 0.0f;
    for (node = Controller->getAlgorithmList()->begin(); node; node = node->getNext()) {
        float weight = node->Weight;
        if (weight != 0.0f) {
            totalWeight += weight;
            float blend = weight / totalWeight;
            float keep = 1.0f - blend;
            View = blend * node->Algorithm->View + keep * View;
            Near = blend * node->Algorithm->Near + keep * Near;
            Far = blend * node->Algorithm->Far + keep * Far;
        }
    }

    // The view camera ids (eRSCamera0, eRSCamera1) follow the six player ids.
    cRenderStateMan::update(static_cast<eRenderStateQueryId>(ViewIndex + eRSCamera0), Pose.P.x, Pose.P.y, -99999.0f);
    Far = bracket(MinNear, Far, cRenderStateMan::DrawDistance(static_cast<eRenderStateQueryId>(ViewIndex + eRSCamera0)));
    cRenderStateMan::setFarPlane(Far);
    View = bracket(0.0f, View, MaxView);
    Near = bracket(MinNear, Near, MaxFar);
    Far = bracket(MinNear, Far, MaxFar);
    Far *= SSXApp->RenderDistance; // PORT: the Render distance setting
}

void cCamera::switchChaseControllerTargetRider(cRider* rider)
{
    ChaseController->getTarget()->setRider(rider);
    ChaseController->snapCurrent();
}

void cCamera::avoidGround()
{
    tIntersectInfo info;
    cBXNash* nash = SSXApp->Game->getNash();
    float lowest = 0.0f;
    float one = 1.0f;
    t4Vector raised = ResultAlgorithm.Position + t4Vector::ZAxis * LastGroundMove;
    t4Vector toTarget = ResultAlgorithm.CamTargetPos - raised;
    float fullLength = ~toTarget;
    t4Vector flat = toTarget;
    flat.z = lowest;
    float flatLength = ~flat;
    float distance = ~(ResultAlgorithm.CamTargetPos - ResultAlgorithm.Position);
    float ratio = flatLength / EA::Math::fSqrt(flatLength * flatLength + fullLength * fullLength);
    t4Vector middle = ResultAlgorithm.Position + t4Vector::ZAxis * LastGroundMove;
    float scalar = one / (ps2_max(ratio, 0.05f));
    float reach = scalar * 300.0f;
    float margin = scalar * 50.0f;
    t4Vector vertical = t4Vector::ZAxis * reach;
    t4Vector bottom = middle - vertical;
    t4Vector top = middle + vertical;
    t4Vector sideways = toTarget % t4Vector::ZAxis;
    float sign = one;
    if (lowest < LastGroundNormal * sideways) {
        sign = -1.0f;
    }
    float sideLength = ~sideways;
    float scale = sign * 50.0f / sideLength;
    sideways *= scale;
    cWorldLine line(top + sideways, bottom + sideways, 0.5f, kIntPrecision_High);
    float overlap = nash->terrainIntersect(line, info, 0);
    if (lowest < overlap) {
        float adjust;
        if (0.5f < overlap) {
            float depth = reach * (overlap + overlap - one);
            if (lowest < info.Inorm.z) {
                adjust = lowest;
                if (depth < margin) {
                    adjust = margin - depth;
                }
                LastGroundMove = LastGroundMove + adjust;
            } else {
                adjust = depth + margin;
                if (150.0f < adjust) {
                    adjust = lowest;
                }
                LastGroundMove = LastGroundMove - adjust;
            }
        } else {
            float depth = reach * (one - (overlap + overlap));
            if (lowest < info.Inorm.z) {
                adjust = depth + margin;
                if (150.0f < adjust) {
                    adjust = lowest;
                }
                LastGroundMove = LastGroundMove + adjust;
            } else {
                adjust = lowest;
                if (depth < margin) {
                    adjust = margin - depth;
                }
                LastGroundMove = LastGroundMove - adjust;
            }
        }
        LastGroundNormal = info.Inorm;
    }
    ResultAlgorithm.Position += t4Vector::ZAxis * LastGroundMove;
    t4Vector back = ResultAlgorithm.CamTargetPos - ResultAlgorithm.Position;
    back *= distance / ~back;
    ResultAlgorithm.Position = ResultAlgorithm.CamTargetPos - back;
    LastGroundMove = LastGroundMove * tickKeep(0.97f);
    if (ChaseController->shouldDoExtraGroundTest()) {
        t4Vector probeStart = ResultAlgorithm.CamTargetPos + t4Vector::ZAxis * 100.0f;
        t4Vector probeEnd = ResultAlgorithm.Position;
        cWorldLine probe(probeStart, probeEnd, 0.5f, kIntPrecision_High);
        tIntersectInfo probeInfo;
        if (SSXApp->Game->getNash()->terrainIntersect(probe, probeInfo, 0) > 0.0f) {
            if (LastSafePositionInvalid) {
                ResultAlgorithm.Position = ResultAlgorithm.CamTargetPos + t4Vector::ZAxis * 180.0f
                    + t4Vector::XAxis * 180.0f;
            } else {
                ResultAlgorithm.Position = LastSafePosition;
            }
            if (!UsingSafePositionLastFrame) {
                ResultAlgorithm.Position += probeInfo.Inorm * 50.0f;
            }
            UsingSafePositionLastFrame = true;
            t4Vector gap = ResultAlgorithm.CamTargetPos - ResultAlgorithm.Position;
            if (~gap < 2.0f || (fabsf(gap.x) < 1.0f && fabsf(gap.y) < 1.0f)) {
                ResultAlgorithm.Position = ResultAlgorithm.CamTargetPos + t4Vector::ZAxis * 150.0f
                    + t4Vector::XAxis * 100.0f;
            }
        } else {
            UsingSafePositionLastFrame = false;
        }
        LastSafePosition = ResultAlgorithm.Position;
    } else {
        UsingSafePositionLastFrame = false;
    }
    LastSafePositionInvalid = false;
}

t4Vector cRiderCameraTarget::getPosition() const
{
    return Rider->getHipPosition();
}

t4Vector cRiderCameraTarget::getRotation() const
{
    return Rider->getRotation();
}

t4Vector cRiderCameraTarget::getVelocity() const
{
    return Rider->getVelocity();
}

t4Vector cRiderCameraTarget::getFront() const
{
    return Rider->getFront();
}

t4Vector cRiderCameraTarget::getSide() const
{
    return Rider->getSide();
}

t4Vector cRiderCameraTarget::getUp() const
{
    return Rider->getUp();
}

float cRiderCameraTarget::getLean() const
{
    return Rider->Lean.Value;
}

t4Vector cRiderCameraTarget::getNormal() const
{
    return Rider->getGroundNormal();
}

t4Vector cRiderCameraTarget::getLastGroundNormal() const
{
    return Rider->LastGroundNormal;
}

const t4Vector& cRiderCameraTarget::getHandplantSplineTangent() const
{
    return Rider->getRiderHandler()->SplineDir;
}

const t4Vector& cRiderCameraTarget::getHandplantTarget() const
{
    return Rider->getRiderHandler()->SplinePos;
}

float cRiderCameraTarget::getTotalAirTime() const
{
    return Rider->getAirPredictor()->TotalAirTime;
}

float cRiderCameraTarget::getRemainingAirTime() const
{
    return Rider->getAirPredictor()->getAirTimeLeft();
}

float cRiderCameraTarget::getApexTime() const
{
    cAirPredictor* predictor = Rider->getAirPredictor();
    return predictor->ApexTime - predictor->CurAirTime;
}

const t4Vector& cRiderCameraTarget::getApexPos() const
{
    return Rider->getAirPredictor()->ApexPos;
}

const t4Vector& cRiderCameraTarget::getHalfPipeNormal() const
{
    return Rider->HalfPipeNormal;
}

float cRiderCameraTarget::getBoostWarp() const
{
    return Rider->BoostWarp;
}

float cRiderCameraTarget::getCrouch() const
{
    return Rider->Crouch.Value;
}

bool cRiderCameraTarget::isAirPredictorDone() const
{
    return Rider->getAirPredictor()->isSimDone();
}

eSurfaceType cRiderCameraTarget::getSurfaceType() const
{
    return Rider->SurfaceType;
}

float cRiderCameraTarget::getVerticalJump() const
{
    return Rider->getVerticalJump();
}

bool cRiderCameraTarget::didPop() const
{
    return Rider->didPop();
}

// The landing angle: between the land normal and the reversed land velocity (the PSP build calls
// t4vect::angleInRadians, the same body as the racealgorithms helper, inlined here).
float cRiderCameraTarget::getLandingAngle() const
{
    cAirPredictor* predictor = Rider->getAirPredictor();
    t4Vector normal = predictor->getLandNormal();
    t4Vector velocity = predictor->getLandVelocity();
    bool valid = false;
    if (normal * normal > 0.0f && velocity * velocity > 0.0f) {
        valid = true;
    }
    if (valid) {
        t4Vector dir = velocity * -1.0f;
        float length = EA::Math::fSqrt((normal * normal) * (dir * dir));
        if (length < 0.001f) {
            return 0.0f;
        }
        float sine = (normal * dir) / length;
        return EA::Math::fACos(-1.0f <= sine ? ps2_min(sine, 1.0f) : -1.0f);
    }
    return 0.0f;
}

bool cRiderCameraTarget::isRidingFlexRail() const
{
    return Rider->isRidingFlexRail();
}

const t4Vector& cRiderCameraTarget::getLandingNormal() const
{
    return Rider->getAirPredictor()->getLandNormal();
}

const t4Vector& cRiderCameraTarget::getLandingVelocity() const
{
    return Rider->getAirPredictor()->getLandVelocity();
}

} // namespace ssx::online::ssx3::game
