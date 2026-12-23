// Copied from SSX 3 (the decomp's src/camera/race/racecontroller.cpp).
#include "common.h"
#include "camera/cameracontroller.h"
#include "camera/cameratarget.h"
#include "ai/rider.h"
#include "eamath.h"
#include "camera/cameraalgolist.h"

namespace ssx::online::ssx3::game {

// 3x^2 - 2x^3, capped at 1 (PSP name; inlined here, and its assertFloat range check is compiled out).
inline float smoothStep_0_to_1(const float x)
{
    float sq = x * x;
    float result = 3.0f * sq - 2.0f * sq * x;
    if (1.0f < result) {
        result = 1.0f;
    }
    return result;
}

void cChaseCameraController::switchCamera_HardReset(int viewIndex)
{
    PreferredChaseAlgoLastFrame = getPreferredChaseAlgorithm();
    TimeSinceLastSuggestedVolumeTrigger = 0.0f;
    GoingSlow = false;
    NumFramesSlowGround = 0;
    CamSwitchRecord.IsInReplay = 0;
    CamSwitchRecord.IsInVolume = 0;
    CamSwitchRecord.IsSlow = 0;
    CamSwitchRecord.LatestReplayType = getPreferredChaseAlgorithm();
    CamSwitchRecord.PlayerChoiceType = persistentPlayerChoiceType[viewIndex];
    CamSwitchRecord.TriggerAction = 0;
    CamSwitchRecord.VolumeType = getPreferredChaseAlgorithm();
}

cChaseCameraController::cChaseCameraController(int viewIndex, cCamera* camera)
    : cCameraController(camera)
{
    Type = CAMERA_CONTROLLER_CHASE;
    BlendType = CAMERA_BLEND_LOCK_ON_TARGET;
    Target = 0;
    switchCamera_HardReset(viewIndex);
}

cChaseCameraController::~cChaseCameraController()
{
    delete Target;
}

void cChaseCameraController::setTarget(cRiderCameraTarget* target)
{
    if (Target) {
        delete Target;
    }
    Target = target;
}

cRider* cChaseCameraController::getRider()
{
    return Target->getRider();
}

// Follows the player's preferred camera. A handplant switches to the slow camera until the rider is fast again.
void cChaseCameraController::processInput()
{
    eCamAlgoType preferred = getPreferredChaseAlgorithm();
    if (preferred != PreferredChaseAlgoLastFrame && LatestAlgoType != CAMERA_ALGORITHM_CHASE_REPLAY) {
        switchCamera_UserChange(preferred);
    }
    PreferredChaseAlgoLastFrame = preferred;

    float fastSpeed = 35.0f;
    float speed = cps2kph(~Target->getVelocity());
    bool handplanting = Target->getRider()->getMotionState() == MS_Handplant;

    if (!GoingSlow && handplanting) {
        GoingSlow = true;
        switchCamera_Slow();
    } else if (GoingSlow && fastSpeed < speed) {
        GoingSlow = false;
        switchCamera_EndSlow();
    }
}

// Blends the newest algorithm in at its blend rate and the older ones out at the same rate, dropping those that
// have faded out (and any replay chase camera). In a replay, a webcam shot hands back to the player's choice after
// ten seconds.
void cChaseCameraController::update()
{
    {
        processInput();
        cCameraAlgoListNode* node = getAlgorithmList()->begin();
        node->Algorithm->updateAlgorithm(false);
        float rate = node->BlendRate;
        node->Weight = rateslide(node->Weight, 1.0f, rate);
        node->SmoothWeight = smoothStep_0_to_1(node->Weight);
        node = node->getNext();
        while (node != 0) {
            // rateslide towards 0 (the zero target folded in).
            float weight = node->Weight;
            float result;
            if (rate < weight) {
                result = weight - rate;
            } else if (weight < -rate) {
                result = weight + rate;
            } else {
                result = 0.0f;
            }
            node->Weight = result;
            node->SmoothWeight = smoothStep_0_to_1(node->Weight);
            if (node->Algorithm->getType() == CAMERA_ALGORITHM_CHASE_REPLAY) {
                node->Weight = 0.0f;
            }
            if (node->Weight <= 0.0f || node->SmoothWeight <= 0.0f) {
                node = getAlgorithmList()->remove(node);
            } else {
                node->Algorithm->updateAlgorithm(true);
                node = node->getNext();
            }
        }
    }
}

// Blends the algorithm in; a full blend time first drops the others, and the only algorithm is cut to.
void cChaseCameraController::addAlgorithm(cCameraAlgorithm* algorithm, float blendTime)
{
    LatestAlgoType = algorithm->getType();
    if (getAlgorithmList()->length() == 0) {
        getAlgorithmList()->insert(algorithm, 1.0f, true);
    } else {
        if (blendTime == 1.0f) {
            getAlgorithmList()->removeAll();
        }
        getAlgorithmList()->insert(algorithm, blendTime, true);
    }
}

void cChaseCameraController::switchCamera_UserChange(eCamAlgoType type)
{
    CamSwitchRecord.PlayerChoiceType = type;
    persistentPlayerChoiceType[Target->getRider()->getViewIndex()] = type;
    if (!CamSwitchRecord.IsInVolume && !CamSwitchRecord.IsInReplay && !CamSwitchRecord.IsSlow) {
        createChaseAlgorithmCut(type, 0);
    }
}

// ONLINE: who watches somebody else picks their own camera, which every other one that isn't special then goes by as well.
void cChaseCameraController::switchCamera_Watching(eCamAlgoType type)
{
    CamSwitchRecord.PlayerChoiceType = type;
    createChaseAlgorithmBlend(type, 0, 3.0f * TICK_DT);
}

// A camera trigger volume picks an algorithm, or hands back to the player's choice. Replays other than the
// webcam keep their own camera.
void cChaseCameraController::switchCamera_Volume(eCamAlgoType type, cCTAction* action, float blendTime)
{
    if (type == CAMERA_ALGORITHM_CHASE_PREFERRED) {
        type = CamSwitchRecord.PlayerChoiceType;
        CamSwitchRecord.IsInVolume = 0;
    } else {
        CamSwitchRecord.IsInVolume = 1;
        CamSwitchRecord.VolumeType = type;
        CamSwitchRecord.TriggerAction = action;
    }
    bool allowed = CamSwitchRecord.IsInReplay ? CamSwitchRecord.LatestReplayType == CAMERA_ALGORITHM_WEBCAM : true;
    if (allowed) {
        createChaseAlgorithmBlend(type, action, blendTime);
    }
}

void cChaseCameraController::switchCamera_SoftReset()
{
    CamSwitchRecord.IsInReplay = 0;
    CamSwitchRecord.IsInVolume = 0;
    CamSwitchRecord.IsSlow = 0;
    CamSwitchRecord.VolumeType = CamSwitchRecord.PlayerChoiceType;
    GoingSlow = 0;
    NumFramesSlowGround = 0;
    CamSwitchRecord.TriggerAction = 0;
}

void cChaseCameraController::switchCamera_Restart()
{
    switchCamera_SoftReset();
    createChaseAlgorithmCut(CamSwitchRecord.PlayerChoiceType, 0);
}

// Blends to the spoke camera, unless in a volume or replay; slower on a handplant.
void cChaseCameraController::switchCamera_Slow()
{
    CamSwitchRecord.IsSlow = 1;
    if (!CamSwitchRecord.IsInVolume && !CamSwitchRecord.IsInReplay) {
        float blendSec = Target->getRider()->getMotionState() == MS_Handplant ? 1.2f : 0.6f;
        createChaseAlgorithmBlend(CAMERA_ALGORITHM_CHASE_SPOKE, 0, blendSec * TICK_DT);
    }
}

void cChaseCameraController::switchCamera_EndSlow()
{
    CamSwitchRecord.IsSlow = 0;
    if (!CamSwitchRecord.IsInVolume && !CamSwitchRecord.IsInReplay) {
        createChaseAlgorithmBlend(CamSwitchRecord.PlayerChoiceType, 0, 0.4f * TICK_DT);
    }
}

void cChaseCameraController::switchCamera_EndRace()
{
    if (!CamSwitchRecord.IsInVolume)
        createChaseAlgorithmBlend(CAMERA_ALGORITHM_CHASE_POST_RACE_1, 0, tickStep(0.016793445f));
}

void cChaseCameraController::switchCamera_EndPostRace()
{
    createChaseAlgorithmCut(CamSwitchRecord.PlayerChoiceType, 0);
}

} // namespace ssx::online::ssx3::game
