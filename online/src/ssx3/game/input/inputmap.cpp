// Copied from SSX 3 (the decomp's src/input/inputmap.cpp).
#include "common.h"
#include "outside.h"
#include "input/inputmap.h"
#include "input/input.h"
#include "input/inputparse.h"

namespace ssx::online::ssx3::game {

void cInputMap::init(int maxMaps)
{
    MaxMaps = maxMaps;
    MapOffset = new int[maxMaps];
    MEM_fill(MapOffset, 0xFFFFFFFF, MaxMaps * sizeof(int));
    OpCodeBuf = 0;
    OpCodeLen = 0;
    OpCodeTop = 0;
}

void cInputMap::purge()
{
    if (MapOffset) {
        delete[] MapOffset;
    }
    if (OpCodeBuf) {
        delete[] OpCodeBuf;
    }
}

void cInputMap::loadMapFile(const char* file, int length)
{
    Parser = new cInputMapParser(file, length);
}

// Appends the map's code to the op code buffer, growing the buffer when it gets short.
void cInputMap::compileMap(int map, const char* code)
{
    if (OpCodeLen - OpCodeTop < 0x100) {
        int newLen = OpCodeLen + 0x400;
        tInputOpCode* temp = new tInputOpCode[newLen];
        if (OpCodeBuf != 0) {
            MEM_copy(temp, OpCodeBuf, OpCodeLen * sizeof(tInputOpCode));
            delete[] OpCodeBuf;
        }
        OpCodeBuf = temp;
        OpCodeLen = newLen;
    }
    MapOffset[map] = OpCodeTop;
    OpCodeTop += Parser->compileStatement(code, &OpCodeBuf[OpCodeTop], OpCodeLen - OpCodeTop,
                                          kButtonModifier_Default);
}

// Drops the parser and trims the compiled code to the part in use.
void cInputMap::purgeMapFile()
{
    if (Parser) {
        delete Parser;
    }
    Parser = 0;
    tInputOpCode* code = new tInputOpCode[OpCodeTop];
    MEM_copy(code, OpCodeBuf, OpCodeTop * sizeof(tInputOpCode));
    delete[] OpCodeBuf;
    OpCodeBuf = code;
    OpCodeLen = OpCodeTop;
}

float cInputMap::getValue(cInputPad* pad, int state)
{
    cInputExec exec;
    return exec.execute(pad, &OpCodeBuf[MapOffset[state]]);
}

float cInputMap::getValue(cInputPad* pad, int state, eButtonModifiers modifier, float c1, float c2, float c3,
                               float c4, float c5, float c6, float c7, float c8)
{
    cInputExec exec;
    exec.DefaultButtonModifier = modifier;
    exec.Config[1] = c1;
    exec.Config[2] = c2;
    exec.Config[3] = c3;
    exec.Config[4] = c4;
    exec.Config[5] = c5;
    exec.Config[6] = c6;
    exec.Config[7] = c7;
    exec.Config[8] = c8;
    return exec.execute(pad, &OpCodeBuf[MapOffset[state]]);
}

bool cInputMap::getState(cInputPad* pad, int state)
{
    cInputExec exec;
    return exec.execute(pad, &OpCodeBuf[MapOffset[state]]) != 0.0f;
}

// Whether the map's expression for the state is nonzero, with a button modifier and eight config values (Config[1-8])
// (devvy: cInputMap::getState1; getValue compared with 0.0).
bool cInputMap::getState(cInputPad* pad, int state, eButtonModifiers modifier, float c1, float c2, float c3,
                              float c4, float c5, float c6, float c7, float c8)
{
    cInputExec exec;
    exec.DefaultButtonModifier = modifier;
    exec.Config[1] = c1;
    exec.Config[2] = c2;
    exec.Config[3] = c3;
    exec.Config[4] = c4;
    exec.Config[5] = c5;
    exec.Config[6] = c6;
    exec.Config[7] = c7;
    exec.Config[8] = c8;
    return exec.execute(pad, &OpCodeBuf[MapOffset[state]]) != 0.0f;
}

// cSSXApp::loadInputMap (main/ssxapp.cpp), ONLINE: given the file's text.
// Compiles every game action by name.
cInputMap* loadInputMap(const char* text, int length)
{
    cInputPreProcessor loader;
    int size;
    char* data = loader.loadFileSize("INPUT.MAP", text, length, &size);
    cInputMap* map = new cInputMap;
    map->init(kIS_Num);
    map->loadMapFile(data, size);
    delete[] data;
    map->compileMap(kIS_CruiseTurn, "CruiseTurn");
    map->compileMap(kIS_CruiseCrouch, "CruiseCrouch");
    map->compileMap(kIS_CruiseBrake, "CruiseBrake");
    map->compileMap(kIS_BoardPress, "BoardPress");
    map->compileMap(kIS_BoardPivot, "BoardPivot");
    map->compileMap(kIS_AttackLeft, "AttackLeft");
    map->compileMap(kIS_AttackRight, "AttackRight");
    map->compileMap(kIS_PrewindTurn, "PrewindTurn");
    map->compileMap(kIS_PrewindSpin, "PrewindSpin");
    map->compileMap(kIS_PrewindFlip, "PrewindFlip");
    map->compileMap(kIS_AirAdjRotFB, "AirAdjRotFB");
    map->compileMap(kIS_AirAdjRotLR, "AirAdjRotLR");
    map->compileMap(kIS_LateSpin, "LateSpin");
    map->compileMap(kIS_RailSpin, "RailSpin");
    map->compileMap(kIS_Spin, "Spin");
    map->compileMap(kIS_Flip, "Flip");
    map->compileMap(kIS_WipeoutRecover, "WipeoutRecover");
    map->compileMap(kIS_JumpPressed, "JumpPressed");
    map->compileMap(kIS_JumpHeld, "JumpHeld");
    map->compileMap(kIS_BoostPressed, "BoostPressed");
    map->compileMap(kIS_BoostHeld, "BoostHeld");
    map->compileMap(kIS_Tweak, "Tweak");
    map->compileMap(kIS_OllieHeld, "OllieHeld");
    map->compileMap(kIS_RailBalance, "RailBalance");
    map->compileMap(kIS_HandplantBalance, "HandplantBalance");
    map->compileMap(kIS_Handplant, "Handplant");
    map->compileMap(kIS_GateAnticipate, "GateAnticipate");
    map->compileMap(kIS_UberGrind1, "UberGrind1");
    map->compileMap(kIS_UberGrind2, "UberGrind2");
    map->compileMap(kIS_UberGrind3, "UberGrind3");
    map->compileMap(kIS_UberGrind4, "UberGrind4");
    map->compileMap(kIS_Trick1, "Trick1");
    map->compileMap(kIS_Trick2, "Trick2");
    map->compileMap(kIS_Trick3, "Trick3");
    map->compileMap(kIS_Trick4, "Trick4");
    map->compileMap(kIS_Trick5, "Trick5");
    map->compileMap(kIS_Trick6, "Trick6");
    map->compileMap(kIS_Trick7, "Trick7");
    map->compileMap(kIS_Trick8, "Trick8");
    map->compileMap(kIS_Trick9, "Trick9");
    map->compileMap(kIS_Trick10, "Trick10");
    map->compileMap(kIS_Trick11, "Trick11");
    map->compileMap(kIS_Trick12, "Trick12");
    map->compileMap(kIS_Trick13, "Trick13");
    map->compileMap(kIS_Trick14, "Trick14");
    map->compileMap(kIS_Trick15, "Trick15");
    map->compileMap(kIS_ResetPath, "ResetPath");
    map->compileMap(kIS_CameraInGameTurn, "CameraInGameTurn");
    map->compileMap(kIS_CameraInGamePitch, "CameraInGamePitch");
    map->compileMap(kIS_CameraInGameZoom, "CameraInGameZoom");
    map->compileMap(kIS_CameraInGameNext, "CameraInGameNext");
    map->purgeMapFile();
    return map;
}

} // namespace ssx::online::ssx3::game
