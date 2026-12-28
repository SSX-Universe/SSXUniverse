// Copied from SSX 3 (the decomp's src/camera/trigger/cameratriggerman.cpp and cameratriggervolumes.cpp), cut down to what
// the courses' zones use during play.
#include "camera/trigger/cameratriggerman.h"
#include "outside.h"
#include "ai/rider.h"
#include "animation/animmodel.h"
#include "camera/camera.h"
#include "camera/cameraalgorithms.h"
#include "camera/cameracontroller.h"

#include <algorithm>

namespace ssx::online::ssx3::game {

// Takes the point into the unit sphere the ellipse is scaled, turned and moved from, and tests its length.
static bool ellipseContainsPoint(const t3Vector& Pos, const t3Vector& Scale, float Heading, float Pitch, float Roll, const t4Vector& point)
{
    t4Matrix m;
    m.setIdentity();
    m = m.scale(t4Vector(1.0f / Scale.x, 1.0f / Scale.y, 1.0f / Scale.z, 1.0f));
    m.rotate(t4Vector::ZAxis, -Heading);
    m.rotate(t4Vector::YAxis, -Roll);
    m.rotate(t4Vector::XAxis, -Pitch);
    m.translate(t4Vector(t3Vector(-Pos.x, -Pos.y, -Pos.z), 1.0f));
    t4Vector local = m * point;
    return local.x * local.x + local.y * local.y + local.z * local.z <= 1.0f;
}

// Takes the point into the box's frame (undoing the pitch, heading and position) and tests it against the six
// faces at +-Scale.
static bool boxContainsPoint(const t3Vector& Pos, const t3Vector& Scale, float Heading, float Pitch, const t4Vector& point)
{
    t4Matrix m;
    m.setIdentity();
    m.rotate(t4Vector::XAxis, -Pitch);
    m.rotate(t4Vector::ZAxis, -Heading);
    m.translate(t4Vector(t3Vector(-Pos.x, -Pos.y, -Pos.z), 1.0f));
    t4Vector local = m * point;
    local.w = 1.0f;
    t4Vector low = local - t4Vector(t3Vector(-Scale.x, -Scale.y, -Scale.z), 1.0f);
    t4Vector high = local - t4Vector(Scale, 1.0f);
    static t4Vector axes[3] = { t4Vector::XAxis, t4Vector::YAxis, t4Vector::ZAxis };
    for (int i = 0; i < 3; i++) {
        float distance = axes[i] * -1.0f * low;
        if (distance > 0.0f) {
            return false;
        }
        distance = axes[i] * high;
        if (distance > 0.0f) {
            return false;
        }
    }
    return true;
}

bool cCTVolume::containsPoint(const t4Vector& point) const
{
    return Type == eCTVolumeEllipse ? ellipseContainsPoint(Pos, Scale, Heading, Pitch, Roll, point)
                                    : boxContainsPoint(Pos, Scale, Heading, Pitch, point);
}

void cCameraTriggerStack::init()
{
    NumTriggers = 0;
    LastEnterPlayed = 0;
}

cCameraTriggerStack::cCameraTriggerStack()
{
    init();
}

void cCameraTriggerStack::recordEnter(unsigned int id)
{
    TriggerIDStack.resize(NumTriggers);
    TriggerIDStack.push_back(id);
    LastEnterPlayed = id;
    NumTriggers++;
}

bool cCameraTriggerStack::recordExitGetNext(unsigned int id, bool* haveNext, unsigned int* next)
{
    for (unsigned int i = 0; i < NumTriggers; i++) {
        if (TriggerIDStack[i] == id) {
            for (unsigned int j = i + 1; j < NumTriggers; j++) {
                TriggerIDStack[j - 1] = TriggerIDStack[j];
            }
            NumTriggers--;
            break;
        }
    }
    if (NumTriggers != 0) {
        unsigned int top = TriggerIDStack[NumTriggers - 1];
        if (top == LastEnterPlayed) {
            *haveNext = false;
        } else {
            *haveNext = true;
            *next = top;
        }
        return false;
    }
    *haveNext = false;
    return true;
}

void cCamTriggerMan::checkCollisions(cRider& rider)
{
    if (SSXApp->Game->CameraTriggers != 0) {
        SSXApp->Game->CameraTriggers->checkCollisions(rider);
    }
}

// Finds the triggers a local human rider is inside. Each one it has left plays its exit action, or, while
// triggers are still around it, the entry action of the one now on top; each new one plays its entry action.
void cCameraTriggerMan::checkCollisions(cRider& rider)
{
    if (SSXApp->Game->ViewMan == 0) { // ONLINE
        return;
    }
    for (unsigned int view = 0; view < SSXApp->Game->ViewMan->getNumView(); view++) {
        checkCollisions(rider, view);
    }
}

void cCameraTriggerMan::checkCollisions(cRider& rider, int view)
{
    std::vector<unsigned int>& Active = Views[view].Active;
    cCameraTriggerStack& CameraTriggerStack = Views[view].CameraTriggerStack;
    const cRider* const Followed = Views[view].Followed;
    // ONLINE: whoever the camera follows, which may be somebody without a view of their own; the game's lists of nodes are a list of places in Triggers.
    if (Triggers == 0 || (Followed ? &rider != Followed : rider.ViewIndex != view)) {
        return;
    }
    std::vector<unsigned int> entered;
    std::vector<unsigned int> left;
    for (unsigned int i = 0; i < Triggers->size(); i++) {
        bool inside = (*Triggers)[i].Volume.containsPoint(rider.getPosition());
        bool listed = std::find(Active.begin(), Active.end(), i) != Active.end();
        if (inside && !listed) {
            entered.push_back(i);
        } else if (!inside && listed) {
            left.push_back(i);
        }
    }
    for (unsigned int i : left) {
        bool haveNext;
        unsigned int next;
        if (CameraTriggerStack.recordExitGetNext((*Triggers)[i].TriggerID, &haveNext, &next)) {
            doTriggerAction((*Triggers)[i].ExitAction, view);
        } else if (haveNext) {
            for (unsigned int top : Active) {
                if ((*Triggers)[top].TriggerID == next) {
                    doTriggerAction((*Triggers)[top].EnterAction, view);
                    break;
                }
            }
        }
        std::erase(Active, i);
    }
    for (unsigned int i : entered) {
        Active.insert(Active.begin(), i);
        CameraTriggerStack.recordEnter((*Triggers)[i].TriggerID);
        doTriggerAction((*Triggers)[i].EnterAction, view);
    }
}

// Switches the rider's view to the camera the action asks for. A blend time of 0 cuts at once; otherwise the
// blend runs at 1/time per second (per frame at 60 frames per second).
void cCameraTriggerMan::doTriggerAction(const cCTAction& action, int view)
{
    if (action.None) {
        return;
    }
    cChaseCameraController* controller = SSXApp->Game->ViewMan->getView(view)->getChaseController();
    float blend = action.BlendTime == 0.0f ? 1.0f : 1.0f / action.BlendTime * TICK_DT;
    eCamAlgoType type;
    switch (action.SwitchType) {
    case eCTSwitchHalfPipe:
        type = CAMERA_ALGORITHM_CHASE_HALFPIPE;
        break;
    case eCTSwitchFirstPerson:
        type = CAMERA_ALGORITHM_CHASE_FIRST_PERSON;
        break;
    case eCTSwitchNear:
        type = CAMERA_ALGORITHM_CHASE_NEAR;
        break;
    case eCTSwitchFar:
        type = CAMERA_ALGORITHM_CHASE_FAR;
        break;
    case eCTSwitchIdle:
        type = CAMERA_ALGORITHM_CHASE_IDLE;
        break;
    case eCTSwitchTight:
        type = CAMERA_ALGORITHM_CHASE_TIGHT;
        break;
    case eCTSwitchSlopeStyle:
        type = CAMERA_ALGORITHM_CHASE_SLOPE_STYLE;
        break;
    case eCTSwitchTricky:
        type = CAMERA_ALGORITHM_CHASE_TRICKY;
        break;
    case eCTSwitchMidRight:
        type = CAMERA_ALGORITHM_CHASE_MID_RIGHT;
        break;
    case eCTSwitchMidLeft:
        type = CAMERA_ALGORITHM_CHASE_MID_LEFT;
        break;
    case eCTSwitchManual:
        type = CAMERA_ALGORITHM_CHASE_MANUAL;
        break;
    case eCTSwitchMidFOV:
        type = CAMERA_ALGORITHM_CHASE_MID_FOV;
        break;
    case eCTSwitchLazy:
        type = CAMERA_ALGORITHM_CHASE_LAZY;
        break;
    case eCTSwitchStubborn:
        type = CAMERA_ALGORITHM_CHASE_STUBBORN;
        break;
    case eCTSwitchVeryFar:
        type = CAMERA_ALGORITHM_CHASE_VERY_FAR;
        break;
    case eCTSwitchBootLeft:
        type = CAMERA_ALGORITHM_CHASE_BOOT_LEFT;
        break;
    case eCTSwitchBootRight:
        type = CAMERA_ALGORITHM_CHASE_BOOT_RIGHT;
        break;
    case eCTSwitchDirection_N:
        type = CAMERA_ALGORITHM_CHASE_DIRECTION_N;
        break;
    case eCTSwitchDirection_NW:
        type = CAMERA_ALGORITHM_CHASE_DIRECTION_NW;
        break;
    case eCTSwitchDirection_W:
        type = CAMERA_ALGORITHM_CHASE_DIRECTION_W;
        break;
    case eCTSwitchDirection_SW:
        type = CAMERA_ALGORITHM_CHASE_DIRECTION_SW;
        break;
    case eCTSwitchDirection_S:
        type = CAMERA_ALGORITHM_CHASE_DIRECTION_S;
        break;
    case eCTSwitchDirection_SE:
        type = CAMERA_ALGORITHM_CHASE_DIRECTION_SE;
        break;
    case eCTSwitchDirection_E:
        type = CAMERA_ALGORITHM_CHASE_DIRECTION_E;
        break;
    case eCTSwitchDirection_NE:
        type = CAMERA_ALGORITHM_CHASE_DIRECTION_NE;
        break;
    case eCTSwitchPaulStubborn:
        type = CAMERA_ALGORITHM_CHASE_PAUL_STUBBORN;
        break;
    case eCTSwitchLarryStubborn:
        type = CAMERA_ALGORITHM_CHASE_LARRY_STUBBORN;
        break;
    case eCTSwitchDynamicLarryStubborn:
        type = CAMERA_ALGORITHM_CHASE_DYNAMIC_LARRY_STUBBORN;
        break;
    case eCTSwitchDynamicPaulStubborn:
        type = CAMERA_ALGORITHM_CHASE_DYNAMIC_PAUL_STUBBORN;
        break;
    case eCTSwitchDynamicStubborn:
        type = CAMERA_ALGORITHM_CHASE_DYNAMIC_STUBBORN;
        break;
    case eCTSwitchHighStubborn:
        type = CAMERA_ALGORITHM_CHASE_HIGH_STUBBORN;
        break;
    case eCTSwitchLookBack:
        type = CAMERA_ALGORITHM_CHASE_LOOKBACK;
        break;
    case eCTSwitchMatrix:
        type = CAMERA_ALGORITHM_CHASE_MATRIX;
        break;
    case eCTSwitchRelativeFront:
    case eCTSwitchRelativeFrontLeft:
    case eCTSwitchRelativeLeft:
    case eCTSwitchRelativeRearLeft:
    case eCTSwitchRelativeRear:
    case eCTSwitchRelativeRearRight:
    case eCTSwitchRelativeRight:
    case eCTSwitchRelativeFrontRight:
        // the relative cameras are in the same order in both enums
        type = static_cast<eCamAlgoType>(action.SwitchType - eCTSwitchRelativeFront + CAMERA_ALGORITHM_CHASE_RELATIVE_FRONT);
        break;
    case eCTSwitchARA1:
        type = CAMERA_ALGORITHM_CHASE_ARA1;
        break;
    case eCTSwitchASS1:
        type = CAMERA_ALGORITHM_CHASE_ASS1;
        break;
    case eCTSwitchABA1:
        type = CAMERA_ALGORITHM_CHASE_ABA1;
        break;
    case eCTSwitchABC1:
        type = CAMERA_ALGORITHM_CHASE_ABC1;
        break;
    case eCTSwitchBRA2:
        type = CAMERA_ALGORITHM_CHASE_BRA2;
        break;
    case eCTSwitchBHP1:
        type = CAMERA_ALGORITHM_CHASE_BHP1;
        break;
    case eCTSwitchCRA3:
        type = CAMERA_ALGORITHM_CHASE_CRA3;
        break;
    case eCTSwitchCHP2:
        type = CAMERA_ALGORITHM_CHASE_CHP2;
        break;
    case eCTSwitchCBA2:
        type = CAMERA_ALGORITHM_CHASE_CBA2;
        break;
    case eCTSwitchDRA4:
        type = CAMERA_ALGORITHM_CHASE_DRA4;
        break;
    case eCTSwitchDBC2:
        type = CAMERA_ALGORITHM_CHASE_DBC2;
        break;
    case eCTSwitchDSS2:
        type = CAMERA_ALGORITHM_CHASE_DSS2;
        break;
    case eCTSwitchERA5:
        type = CAMERA_ALGORITHM_CHASE_ERA5;
        break;
    case eCTSwitchESS3:
        type = CAMERA_ALGORITHM_CHASE_ESS3;
        break;
    case eCTSwitchEBA3:
        type = CAMERA_ALGORITHM_CHASE_EBA3;
        break;
    case eCTSwitchEHP3:
        type = CAMERA_ALGORITHM_CHASE_EHP3;
        break;
    case eCTSwitchEBC3:
        type = CAMERA_ALGORITHM_CHASE_EBC3;
        break;
    case eCTSwitchDEFAULT_1:
        type = CAMERA_ALGORITHM_CHASE_DEFAULT_1;
        break;
    case eCTSwitchDEFAULT_2:
        type = CAMERA_ALGORITHM_CHASE_DEFAULT_2;
        break;
    case eCTSwitchDEFAULT_3:
        type = CAMERA_ALGORITHM_CHASE_DEFAULT_3;
        break;
    case eCTSwitchDEFAULT_4:
        type = CAMERA_ALGORITHM_CHASE_DEFAULT_4;
        break;
    case eCTSwitchDEFAULT_5:
        type = CAMERA_ALGORITHM_CHASE_DEFAULT_5;
        break;
    case eCTSwitchSAFE_LOW:
        type = CAMERA_ALGORITHM_CHASE_SAFE_LOW;
        break;
    case eCTSwitchSAFE_HIGH:
        type = CAMERA_ALGORITHM_CHASE_SAFE_HIGH;
        break;
    case eCTSwitchSPOKE:
        type = CAMERA_ALGORITHM_CHASE_SPOKE;
        break;
    case eCTSwitchSUPERPIPE:
        type = CAMERA_ALGORITHM_CHASE_SUPERPIPE;
        break;
    case eCTSwitchPOST_RACE_1:
        type = CAMERA_ALGORITHM_CHASE_POST_RACE_1;
        break;
    case eCTSwitchPOST_RACE_2:
        type = CAMERA_ALGORITHM_CHASE_POST_RACE_2;
        break;
    case eCTSwitchPOST_RACE_3:
        type = CAMERA_ALGORITHM_CHASE_POST_RACE_3;
        break;
    case eCTSwitchPOST_RACE_4:
        type = CAMERA_ALGORITHM_CHASE_POST_RACE_4;
        break;
    case eCTSwitchPOST_RACE_5:
        type = CAMERA_ALGORITHM_CHASE_POST_RACE_5;
        break;
    case eCTSwitchPOST_RACE_6:
        type = CAMERA_ALGORITHM_CHASE_POST_RACE_6;
        break;
    case eCTSwitchPreferred:
        type = CAMERA_ALGORITHM_CHASE_PREFERRED;
        break;
    case eCTSwitchMid:
    case eCTSwitchCustom:
    default:
        type = CAMERA_ALGORITHM_CHASE_MID;
        break;
    }
    controller->switchCamera_Volume(type, 0, blend);
}

} // namespace ssx::online::ssx3::game
