// Copied from SSX 3 (the decomp's src/camera/cameracontroller.cpp), without the cameras that races never use.
#include "common.h"
#include "camera/camera.h"
#include "camera/cameracontroller.h"
#include "camera/cameraalgolist.h"
#include "camera/cameraalgorithms.h"
#include "camera/race/fromfrontchasealgo.h"

namespace ssx::online::ssx3::game {

cCameraController::cCameraController(cCamera* camera)
{
    AlgorithmList = new cCameraAlgoList;
    Camera = camera;
    Input = 0;
    Type = CAMERA_CONTROLLER_GENERIC;
    BlendType = CAMERA_BLEND_NORMAL;
}

cCameraController::~cCameraController()
{
    delete AlgorithmList;
}

// Snaps every algorithm in the list, then the camera's result.
void cCameraController::snap(int viewIndex)
{
    for (cCameraAlgoListNode* node = getAlgorithmList()->begin(); node; node = node->getNext()) {
        node->getAlgorithm()->snap(viewIndex);
    }
    Camera->snapResultAlgorithm();
}

// Snaps every algorithm in the list, then the camera's result.
void cCameraController::snapCurrent()
{
    for (cCameraAlgoListNode* node = getAlgorithmList()->begin(); node; node = node->getNext()) {
        node->getAlgorithm()->snapCurrent();
    }
    Camera->snapResultAlgorithm();
}

void cCameraController::clearAlgorithms()
{
    AlgorithmList->removeAll();
}

bool cChaseCameraController::shouldDoExtraGroundTest()
{
    return CamSwitchRecord.IsInReplay
        && CamSwitchRecord.LatestReplayType != CAMERA_ALGORITHM_WEBCAM
        && CamSwitchRecord.LatestReplayType != CAMERA_ALGORITHM_CHASE_DEFAULT_2;
}

void cChaseCameraController::createChaseAlgorithmCut(eCamAlgoType type, cCTAction* action)
{
    createChaseAlgorithmBlend(type, action, 1.0f);
}

// Makes the chase algorithm for a camera type, adds it with the blend time (no blend in a replay) and snaps it.
// The cases are in the retail block order.
void cChaseCameraController::createChaseAlgorithmBlend(eCamAlgoType type, cCTAction* action, float blendTime)
{
    cChaseAlgorithm* algorithm = 0;
    if (CamSwitchRecord.IsInReplay) {
        blendTime = 1.0f;
    }
    switch (type) {
    case CAMERA_ALGORITHM_CHASE_NEAR:
    case CAMERA_ALGORITHM_CHASE_DEFAULT_2:
        algorithm = new cDEFAULT_2ChaseAlgorithm;
        break;
    case CAMERA_ALGORITHM_CHASE_FAR:
    case CAMERA_ALGORITHM_CHASE_DEFAULT_4:
        algorithm = new cDEFAULT_4ChaseAlgorithm;
        break;
    case CAMERA_ALGORITHM_CHASE_MID:
    case CAMERA_ALGORITHM_CHASE_FIRST_PERSON:
    case CAMERA_ALGORITHM_CHASE_HALFPIPE:
    case CAMERA_ALGORITHM_CHASE_TIGHT:
    case CAMERA_ALGORITHM_CHASE_SLOPE_STYLE:
    case CAMERA_ALGORITHM_CHASE_TRICKY:
    case CAMERA_ALGORITHM_CHASE_MID_FOV:
    case CAMERA_ALGORITHM_CHASE_STUBBORN:
    case CAMERA_ALGORITHM_CHASE_VERY_FAR:
    case CAMERA_ALGORITHM_CHASE_BOOT_LEFT:
    case CAMERA_ALGORITHM_CHASE_BOOT_RIGHT:
    case CAMERA_ALGORITHM_CHASE_PAUL_STUBBORN:
    case CAMERA_ALGORITHM_CHASE_LARRY_STUBBORN:
    case CAMERA_ALGORITHM_CHASE_DYNAMIC_LARRY_STUBBORN:
    case CAMERA_ALGORITHM_CHASE_DYNAMIC_PAUL_STUBBORN:
    case CAMERA_ALGORITHM_CHASE_DYNAMIC_STUBBORN:
    case CAMERA_ALGORITHM_CHASE_HIGH_STUBBORN:
    case CAMERA_ALGORITHM_CHASE_ARA1:
    case CAMERA_ALGORITHM_CHASE_ASS1:
    case CAMERA_ALGORITHM_CHASE_ABA1:
    case CAMERA_ALGORITHM_CHASE_ABC1:
    case CAMERA_ALGORITHM_CHASE_BRA2:
    case CAMERA_ALGORITHM_CHASE_BHP1:
    case CAMERA_ALGORITHM_CHASE_CRA3:
    case CAMERA_ALGORITHM_CHASE_CHP2:
    case CAMERA_ALGORITHM_CHASE_CBA2:
    case CAMERA_ALGORITHM_CHASE_DRA4:
    case CAMERA_ALGORITHM_CHASE_DBC2:
    case CAMERA_ALGORITHM_CHASE_DSS2:
    case CAMERA_ALGORITHM_CHASE_ERA5:
    case CAMERA_ALGORITHM_CHASE_ESS3:
    case CAMERA_ALGORITHM_CHASE_EBA3:
    case CAMERA_ALGORITHM_CHASE_EHP3:
    case CAMERA_ALGORITHM_CHASE_EBC3:
    case CAMERA_ALGORITHM_CHASE_DEFAULT_1:
    case CAMERA_ALGORITHM_CHASE_DEFAULT_3:
    case CAMERA_ALGORITHM_CHASE_DEFAULT_5:
    case CAMERA_ALGORITHM_CHASE_SAFE_LOW:
    case CAMERA_ALGORITHM_CHASE_SAFE_HIGH:
    case CAMERA_ALGORITHM_CHASE_REPLAY:
        // ONLINE: from as near or far as who watches somebody wants it (switchCamera_Watching).
        if (CamSwitchRecord.PlayerChoiceType == CAMERA_ALGORITHM_CHASE_NEAR) {
            algorithm = new cDEFAULT_2ChaseAlgorithm;
        } else if (CamSwitchRecord.PlayerChoiceType == CAMERA_ALGORITHM_CHASE_FAR) {
            algorithm = new cDEFAULT_4ChaseAlgorithm;
        } else {
            algorithm = new cDEFAULT_3ChaseAlgorithm;
        }
        break;
    case CAMERA_ALGORITHM_CHASE_SPOKE:
        algorithm = new cSPOKEChaseAlgorithm;
        break;
    case CAMERA_ALGORITHM_CHASE_POST_RACE_1:
        algorithm = new cPOST_RACE_1ChaseAlgorithm(Target);
        break;
    default:
        algorithm = new cDEFAULT_3ChaseAlgorithm;
        break;
    }
    algorithm->setTarget(Target);
    addAlgorithm(algorithm, blendTime);
    algorithm->snapCurrent();
}

} // namespace ssx::online::ssx3::game
