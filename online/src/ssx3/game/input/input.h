// Copied from SSX 3 (the decomp's src/input/input.h).
#ifndef INPUT_INPUT_H
#define INPUT_INPUT_H

#include "common.h"
#include "input/inputmap.h"
#include "input/inputpad.h"

namespace ssx::online::ssx3::game {

class cInputPad;

// Logical input states, looked up through the current input map. Names and values are the PS2's own:
// cSSXApp::loadInputMap compiles each state from its name string, in this order. The PSP adds
// Released states for Start, Select and the D-pad (after UIStart), so its values from 113 on differ.
enum eInputStates {
    kIS_CruiseTurn = 0,
    kIS_CruiseCrouch = 1,
    kIS_CruiseBrake = 2,
    kIS_BoardPress = 3,
    kIS_BoardPivot = 4,
    kIS_AttackLeft = 5,
    kIS_AttackRight = 6,
    kIS_PrewindTurn = 7,
    kIS_PrewindSpin = 8,
    kIS_PrewindFlip = 9,
    kIS_AirAdjRotFB = 10,
    kIS_AirAdjRotLR = 11,
    kIS_LateSpin = 12,
    kIS_RailSpin = 13,
    kIS_Spin = 14,
    kIS_Flip = 15,
    kIS_WipeoutRecover = 16,
    kIS_JumpPressed = 17,
    kIS_JumpHeld = 18,
    kIS_BoostPressed = 19,
    kIS_BoostHeld = 20,
    kIS_Tweak = 21,
    kIS_OllieHeld = 22,
    kIS_RailBalance = 23,
    kIS_HandplantBalance = 24,
    kIS_Handplant = 25,
    kIS_GateAnticipate = 26,
    kIS_UberGrind1 = 27,
    kIS_UberGrind2 = 28,
    kIS_UberGrind3 = 29,
    kIS_UberGrind4 = 30,
    kIS_Trick1 = 31,
    kIS_Trick2 = 32,
    kIS_Trick3 = 33,
    kIS_Trick4 = 34,
    kIS_Trick5 = 35,
    kIS_Trick6 = 36,
    kIS_Trick7 = 37,
    kIS_Trick8 = 38,
    kIS_Trick9 = 39,
    kIS_Trick10 = 40,
    kIS_Trick11 = 41,
    kIS_Trick12 = 42,
    kIS_Trick13 = 43,
    kIS_Trick14 = 44,
    kIS_Trick15 = 45,
    kIS_ResetPath = 46,
    kIS_CameraActivate = 47,
    kIS_CameraTurn = 48,
    kIS_CameraPitch = 49,
    kIS_CameraMove = 50,
    kIS_CameraStrafe = 51,
    kIS_CameraBoost = 52,
    kIS_CameraInGameTurn = 53,
    kIS_CameraInGamePitch = 54,
    kIS_CameraInGameZoom = 55,
    kIS_CameraInGameNext = 56,
    kIS_CameraNextStatCam = 57,
    kIS_CameraPrevStatCam = 58,
    kIS_CameraGoToStatCam = 59,
    kIS_MenuButton = 60,
    kIS_MenuKey = 61,
    kIS_MenuLeft = 62,
    kIS_MenuRight = 63,
    kIS_MenuUp = 64,
    kIS_MenuDown = 65,
    kIS_MenuLeftShift = 66,
    kIS_MenuRightShift = 67,
    kIS_EditorHelp = 68,
    kIS_EditorCursorSnap = 69,
    kIS_EditorRotateLeft = 70,
    kIS_EditorRotateRight = 71,
    kIS_EditorRotateUp = 72,
    kIS_EditorRotateDown = 73,
    kIS_EditorRotateHold = 74,
    kIS_EditorZoomIn = 75,
    kIS_EditorZoomOut = 76,
    kIS_EditorModeOrient = 77,
    kIS_EditorModeSlow = 78,
    kIS_EditorModeFast = 79,
    kIS_EditorModeFaster = 80,
    kIS_EditorModeLeft = 81,
    kIS_EditorModeRight = 82,
    kIS_EditorModeUp = 83,
    kIS_EditorModeDown = 84,
    kIS_EditorTeleportAI = 85,
    kIS_PEAddEvent = 86,
    kIS_PEStartPath = 87,
    kIS_PEMoveNode = 88,
    kIS_PEDeleteNode = 89,
    kIS_PEWaitForNoInput = 90,
    kIS_CVToggleDisplayMode = 91,
    kIS_CVMoveCursor = 92,
    kIS_CVTriggerHeld = 93,
    kIS_CVTriggerReleased = 94,
    kIS_CVMoveModelChangeAxis = 95,
    kIS_CVMoveModelToggle = 96,
    kIS_CVMoveModelCancel = 97,
    kIS_CVEditModelSelect = 98,
    kIS_CVEditModelHideMenu = 99,
    kIS_CVEditModelZeroValue = 100,
    kIS_FEAdvance = 101,
    kIS_ReplayExit = 102,
    kIS_ReplayPlay = 103,
    kIS_ReplayFForward = 104,
    kIS_ReplayFBackward = 105,
    kIS_ReplayStepForward = 106,
    kIS_ReplayStepSlow = 107,
    kIS_ReplayCycleCamera = 108,
    kIS_ReplayDebugLoad = 109,
    kIS_ReplayDebugSave = 110,
    kIS_NISSkip = 111,
    kIS_UIStart = 112,
    kIS_UISelect = 113,
    kIS_UIUp = 114,
    kIS_UIDown = 115,
    kIS_UILeft = 116,
    kIS_UIRight = 117,
    kIS_UIUp2 = 118,
    kIS_UIDown2 = 119,
    kIS_UILeft2 = 120,
    kIS_UIRight2 = 121,
    kIS_UINext = 122,
    kIS_UIPrevious = 123,
    kIS_UIOption = 124,
    kIS_UIMisc = 125,
    kIS_UIRShift1 = 126,
    kIS_UIRShift2 = 127,
    kIS_UILShift1 = 128,
    kIS_UILShift2 = 129,
    kIS_UIRShift1Held = 130,
    kIS_UIRShift2Held = 131,
    kIS_UILShift1Held = 132,
    kIS_UILShift2Held = 133,
    kIS_UICheatMode = 134,
    kIS_UICheatUp = 135,
    kIS_UICheatDown = 136,
    kIS_UICheatLeft = 137,
    kIS_UICheatRight = 138,
    kIS_UICheatButton1 = 139,
    kIS_UICheatButton2 = 140,
    kIS_UICheatButton3 = 141,
    kIS_UICheatButton4 = 142,
    kIS_UICheatAnyKey = 143,
    kIS_UICamZoom = 144,
    kIS_UICamRotate = 145,
    kIS_UICamPan = 146,
    kIS_UIUpHeld = 147,
    kIS_UIDownHeld = 148,
    kIS_UILeftHeld = 149,
    kIS_UIRightHeld = 150,
    kIS_UINextHeld = 151,
    kIS_UIPreviousHeld = 152,
    kIS_UIOptionHeld = 153,
    kIS_UIMiscHeld = 154,
    kIS_UINextReleased = 155,
    kIS_UIPreviousReleased = 156,
    kIS_UIOptionReleased = 157,
    kIS_UIMiscReleased = 158,
    kIS_ScriptMenuKey = 159,
    kIS_ScriptEditHelp = 160,
    kIS_ScriptEditHeadingDelta = 161,
    kIS_ScriptEditPitchDelta = 162,
    kIS_ScriptEditFOVDelta = 163,
    kIS_ScriptEditRollDelta = 164,
    kIS_ScriptEditJitterDelta = 165,
    kIS_ScriptEditJitterRollDelta = 166,
    kIS_ScriptEditManualForwardMove = 167,
    kIS_ScriptEditManualSideMove = 168,
    kIS_ScriptEditManualUpMove = 169,
    kIS_ScriptEditTargetForwardMove = 170,
    kIS_ScriptEditTargetSideMove = 171,
    kIS_ScriptEditTargetUpMove = 172,
    kIS_ScriptEditTargetCamDistDelta = 173,
    kIS_ScriptEditSubjectLeadDistDelta = 174,
    kIS_ScriptEditSubjectLeadHeightDelta = 175,
    kIS_ScriptEditSubjectMoveCamForward = 176,
    kIS_ScriptEditAlgoLeadDistDelta = 177,
    kIS_ScriptEditAlgoLeadHeightDelta = 178,
    kIS_ScriptEditAlgoCamDistDelta = 179,
    kIS_ScreenCapture = 180,
    kIS_VideoCapture = 181,
    kIS_NetRiderAnalyzerToggle = 182,
    kIS_MemCardKey = 183,
    kIS_TestCameraFB = 184,
    kIS_TestCameraLR = 185,
    kIS_TestCameraOnOff = 186,
    kIS_ChaseCamZoom = 187,
    kIS_ChaseCamLR = 188,
    kIS_ChaseCam = 189,
    kIS_ChaseManualCamHeading = 190,
    kIS_ChaseManualCamPitch = 191,
    kIS_ChaseManualCamStrafe = 192,
    kIS_ChaseManualCamForward = 193,
    kIS_ChaseManualCamFast = 194,
    kIS_TestTerrainType = 195,
    kIS_MissionDebugPlay = 196,
    kIS_MissionDebugPreview = 197,
    kIS_MissionDebugRecord = 198,
    kIS_MissionDebugAnyPressed = 199,
    kIS_VoipOnOff = 200,
    kIS_ConsoleReset = 201,
    kIS_ReplayMenuUp = 202,
    kIS_ReplayMenuDown = 203,
    kIS_ReplayTimeLine = 204,
    kIS_Num = 205,
};

class cInput {
public:
    cInput() {}
    cInput(cInputPad* pad, cInputMap* map)
    {
        setPad(pad);
        setMap(map);
    }
    // The pad and map setters (out of line in main/gamerender); see docs/unnamed_symbols.md.
    void setPad(cInputPad* pad);
    void setMap(cInputMap* map);
    float getValue(eInputStates state);
    // The map's getValue for this pad (unnamed).
    float getValue(int state, eButtonModifiers modifier, float c1, float c2, float c3, float c4, float c5,
                        float c6, float c7, float c8);
    bool getState(eInputStates state);
    // The map's getState for this pad: whether the expression with a button modifier and eight config values is
    // nonzero (unnamed).
    bool getState(int state, eButtonModifiers modifier, float c1, float c2, float c3, float c4, float c5, float c6,
                       float c7, float c8);
    bool isActive() const { return Pad && Pad->getNumButtons() != 0; } // PSP inline

    cInputPad* Pad;
    cInputMap* Map;
};

// Out-of-line copies in inline/game_244240 (#pragma implementation).

inline void cInput::setPad(cInputPad* pad)
{
    Pad = pad;
}

inline void cInput::setMap(cInputMap* map)
{
    Map = map;
}

} // namespace ssx::online::ssx3::game

#endif /* INPUT_INPUT_H */
