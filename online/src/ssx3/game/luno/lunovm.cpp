// Copied from SSX 3 (the decomp's src/luno/lunovm.cpp).
#include "common.h"
#include "luno/lunovm.h"
#include "luno/lunofunc.h"
#include "luno/lunotable.h"
#include "outside.h"

namespace ssx::online::ssx3::game {

namespace luno {
class cLunoCArg;
}

// The script functions execute calls (defined in the wscript units).
luno::cLunoVar MakeObjectFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar MakeDebounceFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar MakeDeadFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar MakeAnimObjectFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar MakeAnimDeltaFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar MakeAnimComboFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar MakeAnimTeeterFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar MakeBoostFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar MakeConveyorFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar MakeCounterFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar MakeFenceFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar MakeFlexBridgeFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar MakeFlagFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar MakeMeshAnimFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar MakeFloatingFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar AddRollerFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar MakeParticleFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar AddParentFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar AddChildFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar AddSplineFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar AddMultiSplineFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar AddUVScrollFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar AddTexFlipFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar AddRiderPositionFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar AddBoostFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar AddParticleFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar AddDynamicParticleFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar AIEventFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar SignalFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar HideInstanceFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar PlayAudioFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar AttachAudioFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar ExpireFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar LoseFocusFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar TransportFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar RailFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar NISFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar CollectPoolFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar CollectInstFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar CollectFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar MissionFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar MovieFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar IsGamePathFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar IsGameModeFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar SetCurrentInstanceFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar ProcessFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar EndProcessFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar EndTaskFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar AddRailFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar MakeFloatRailFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar RiderActionFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar EndMissionFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar HasActiveObjectFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar CollectCountFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar AnimFrameFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar FrameUpdateEventFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar GotoTaskFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar AdvanceToTaskFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar ShowInstanceFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar RiderDistanceFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar RiderSpeedFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar CurrentInstanceFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar CurrentTaskFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar CurrentRailFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar SetupMissionRiderFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar RiderInVolumeFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar SetGamePathFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar SetGameModeFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar SectionFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar RemoveModifierFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar MakeSpringRailFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar MakeDeadFadeFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar RiderIsHumanFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar DetachAudioFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar RiderInTunnelFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar UpdateDisplayCountFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar UpdateDisplayTicksFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar AIRandomFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar CurrentTrickFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar RiderMetricFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar Crowd3dFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar UpdateDisplayHeightFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar PassthroughGateFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar UpdateDisplayTrickFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar AddFadeFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar ReplayFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar RiderHeightFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar AddDebounceFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar Crowd2dFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar CameraFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar AddMagnetFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar CameraShakeFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar LightningFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar MiniAvalancheFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar TriggerMiniAvalancheFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar AddAvaSplineFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar SetAvalancheEmitterDataFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar AddHaloFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar UpdateDisplayPointsFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar IsIconEnabledFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar MessageCenterFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar DangerStartFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar DangerEndFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar EnableDangerZoneFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar DisableDangerZoneFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar MultiParticleFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar MultiParticleInstFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar IsGameEventFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar AnimDirFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar CheckGateFunc(int numArgs, luno::cLunoCArg* args);
luno::cLunoVar ShowMessageIconFunc(int numArgs, luno::cLunoCArg* args);

typedef luno::cLunoVar (*tLunoCFunc)(int numArgs, luno::cLunoCArg* args);
tLunoCFunc gLunoCFuncHooks[114] = {
    MakeObjectFunc,
    MakeDebounceFunc,
    MakeDeadFunc,
    MakeAnimObjectFunc,
    MakeAnimDeltaFunc,
    MakeAnimComboFunc,
    MakeAnimTeeterFunc,
    MakeBoostFunc,
    MakeConveyorFunc,
    MakeCounterFunc,
    MakeFenceFunc,
    MakeFlexBridgeFunc,
    MakeFlagFunc,
    MakeMeshAnimFunc,
    MakeFloatingFunc,
    AddRollerFunc,
    MakeParticleFunc,
    AddParentFunc,
    AddChildFunc,
    AddSplineFunc,
    AddMultiSplineFunc,
    AddUVScrollFunc,
    AddTexFlipFunc,
    AddRiderPositionFunc,
    AddBoostFunc,
    AddParticleFunc,
    AddDynamicParticleFunc,
    AIEventFunc,
    SignalFunc,
    HideInstanceFunc,
    PlayAudioFunc,
    AttachAudioFunc,
    ExpireFunc,
    LoseFocusFunc,
    TransportFunc,
    RailFunc,
    NISFunc,
    CollectPoolFunc,
    CollectInstFunc,
    CollectFunc,
    MissionFunc,
    MovieFunc,
    IsGamePathFunc,
    IsGameModeFunc,
    SetCurrentInstanceFunc,
    ProcessFunc,
    EndProcessFunc,
    EndTaskFunc,
    AddRailFunc,
    MakeFloatRailFunc,
    RiderActionFunc,
    EndMissionFunc,
    HasActiveObjectFunc,
    CollectCountFunc,
    AnimFrameFunc,
    FrameUpdateEventFunc,
    GotoTaskFunc,
    AdvanceToTaskFunc,
    ShowInstanceFunc,
    RiderDistanceFunc,
    RiderSpeedFunc,
    CurrentInstanceFunc,
    CurrentTaskFunc,
    CurrentRailFunc,
    SetupMissionRiderFunc,
    RiderInVolumeFunc,
    SetGamePathFunc,
    SetGameModeFunc,
    SectionFunc,
    RemoveModifierFunc,
    MakeSpringRailFunc,
    MakeDeadFadeFunc,
    RiderIsHumanFunc,
    DetachAudioFunc,
    RiderInTunnelFunc,
    UpdateDisplayCountFunc,
    UpdateDisplayTicksFunc,
    AIRandomFunc,
    CurrentTrickFunc,
    RiderMetricFunc,
    Crowd3dFunc,
    UpdateDisplayHeightFunc,
    PassthroughGateFunc,
    UpdateDisplayTrickFunc,
    AddFadeFunc,
    ReplayFunc,
    RiderHeightFunc,
    AddDebounceFunc,
    Crowd2dFunc,
    CameraFunc,
    AddMagnetFunc,
    CameraShakeFunc,
    LightningFunc,
    MiniAvalancheFunc,
    TriggerMiniAvalancheFunc,
    AddAvaSplineFunc,
    SetAvalancheEmitterDataFunc,
    AddHaloFunc,
    UpdateDisplayPointsFunc,
    IsIconEnabledFunc,
    MessageCenterFunc,
    DangerStartFunc,
    DangerEndFunc,
    EnableDangerZoneFunc,
    DisableDangerZoneFunc,
    MultiParticleFunc,
    MultiParticleInstFunc,
    CheckGateFunc,
    IsGameEventFunc,
    AnimDirFunc,
    ShowMessageIconFunc,
    0,
    0,
    0,
};

extern "C" int func_002224A0()
{
    return 0;
}

// Registers is left unset here.
luno::cLunoVM::cLunoVM()
{
}

void func_002224B0() {}

// Runs func with the table in register 0 and nil in register 1.
void luno::cLunoVM::run(const cLunoFunc& func, const cLunoTable& table, cLunoVar& result)
{
    const tChunkHeader* chunk = func.getChunk();
    const tLunoFunctionArea* functions = reinterpret_cast<const tLunoFunctionArea*>(
        reinterpret_cast<const char*>(chunk) + chunk->FunctionOffset);
    Registers = new cLunoVar[functions->NumRegisters];
    Registers[0] = table;
    Registers[1] = gLunoNil;
    execute(func, result);
}

// Runs func with the table in register 0 and arg in register 1.
void luno::cLunoVM::run(const cLunoFunc& func, const cLunoTable& table, const cLunoVar& arg, cLunoVar& result)
{
    const tChunkHeader* chunk = func.getChunk();
    const tLunoFunctionArea* functions = reinterpret_cast<const tLunoFunctionArea*>(
        reinterpret_cast<const char*>(chunk) + chunk->FunctionOffset);
    Registers = new cLunoVar[functions->NumRegisters];
    Registers[0] = table;
    Registers[1] = arg;
    execute(func, result);
}

// cLunoVar::operator+ as execute has it inline (the same code as the out-of-line copy in luno/lunovar). No PSP
// counterpart under this name.
static inline luno::cLunoVar addInline(const luno::cLunoVar& a, const luno::cLunoVar& b)
{
    if (b.Type == a.Type) {
        if (a.Type == luno::kLunoVarFloat) {
            return luno::cLunoVar(a.Float + b.Float);
        } else if (a.Type == luno::kLunoVarInt) {
            return luno::cLunoVar(a.Int + b.Int);
        } else if (a.Type == luno::kLunoVarIndex) {
            return luno::cLunoVar(static_cast<unsigned int>(a.Int + b.Int));
        }
    } else if (a.Type == luno::kLunoVarFloat && b.Type == luno::kLunoVarInt) {
        return luno::cLunoVar(a.Float + static_cast<float>(b.Int));
    } else if (a.Type == luno::kLunoVarInt && b.Type == luno::kLunoVarFloat) {
        return luno::cLunoVar(a.Int + static_cast<int>(b.Float));
    }
    return luno::gLunoNil;
}

// The remainder of two ints; nil for any other types. No PSP counterpart (the PSP's cLunoVar has no operator%).
static inline luno::cLunoVar modulo(const luno::cLunoVar& a, const luno::cLunoVar& b)
{
    if (b.Type == a.Type) {
        if (a.Type == luno::kLunoVarInt) {
            return luno::cLunoVar(a.Type, a.Int % b.Int);
        }
        return luno::gLunoNil;
    }
    return luno::gLunoNil;
}
// The table of C functions a script calls (in the wscript units).
extern tLunoCFunc gLunoCFuncHooks[114];

// One instruction or literal in a compiled chunk. Jumps use the upper half as a single target.
union tLunoWord {
    unsigned int Word;
    int Int;
    float Float;
    struct {
        unsigned char Opcode, A, B, C;
    };
    struct {
        unsigned short Low, Target;
    };
};

// Runs func from its first instruction until a return or the end of the code. Each instruction word holds the op
// code in its low byte and operands A, B and C in the next three (a jump's target is the high half). The C-call
// arguments are pushed on a stack of the function's NumArgs entries. Frees that stack and the registers at the end.
void luno::cLunoVM::execute(const cLunoFunc& func, cLunoVar& result)
{
    const char* chunk = reinterpret_cast<const char*>(func.getChunk());
    const tLunoFunctionArea* entry = reinterpret_cast<const tLunoFunctionArea*>(
        chunk + func.getChunk()->FunctionOffset);
    entry += func.FuncNum;
    const unsigned int* code = reinterpret_cast<const unsigned int*>(chunk + sizeof(tChunkHeader));
    int numOps = (func.getChunk()->FunctionOffset - sizeof(tChunkHeader)) / sizeof(int);
    cLunoCArg* args = 0;
    int numArgs = 0;
    int maxArgs = entry->NumArgs;
    if (maxArgs > 0) {
        args = new (kOnlineClear) cLunoCArg[maxArgs];
    }
    int pc = entry->Start;
    while (pc < numOps) {
        tLunoWord op;
        op.Word = code[pc++];
        switch (op.Opcode) {
        case 32:
            args[numArgs].Index = op.A;
            args[numArgs].Arg = Registers[op.B];
            numArgs++;
            break;
        case 23: {
            tLunoWord value;
            value.Word = code[pc++];
            Registers[op.A] = value.Float;
            break;
        }
        case 22: {
            tLunoWord value;
            value.Word = code[pc++];
            Registers[op.A] = value.Int;
            break;
        }
        case 1:
            if (Registers[op.A].isTrue()) {
                pc = op.Target;
            }
            break;
        case 2:
            if (Registers[op.A].isFalse()) {
                pc = op.Target;
            }
            break;
        case 0:
            pc = op.Target;
            break;
        case 34:
            Registers[op.A] = !Registers[op.B];
            break;
        case 35:
            Registers[op.A] = -Registers[op.B];
            break;
        case 3:
            Registers[op.A] = Registers[op.B] == Registers[op.C];
            break;
        case 4:
            Registers[op.A] = Registers[op.B] != Registers[op.C];
            break;
        case 5:
            Registers[op.A] = Registers[op.B] >= Registers[op.C];
            break;
        case 6:
            Registers[op.A] = Registers[op.B] > Registers[op.C];
            break;
        case 7:
            Registers[op.A] = Registers[op.B] <= Registers[op.C];
            break;
        case 8:
            Registers[op.A] = Registers[op.B] < Registers[op.C];
            break;
        case 9:
            Registers[op.A] = Registers[op.B] || Registers[op.C];
            break;
        case 10:
            Registers[op.A] = Registers[op.B] && Registers[op.C];
            break;
        case 11:
            Registers[op.A] = Registers[op.B];
            break;
        case 12:
            Registers[op.A] = addInline(Registers[op.B], Registers[op.C]);
            break;
        case 13:
            Registers[op.A] = Registers[op.B] - Registers[op.C];
            break;
        case 14:
            Registers[op.A] = Registers[op.B] * Registers[op.C];
            break;
        case 15:
            Registers[op.A] = Registers[op.B] / Registers[op.C];
            break;
        case 17:
            Registers[op.A] = modulo(Registers[op.B], Registers[op.C]);
            break;
        case 16:
            Registers[op.A] = Registers[op.B] ^ Registers[op.C];
            break;
        case 27:
            if (!Registers[op.B].isNil()) {
                const cLunoVar& arg = Registers[op.C];
                cLunoVM vm;
                vm.run(Registers[op.B].asFunc(), *Registers[0].castTable(), arg,
                       Registers[op.A]);
            } else {
                func_002224A0();
            }
            break;
        case 33: {
            if (SSXApp->OnlyGives && op.B != 27 && op.B != 39) { // ONLINE: all but AIEvent and Collect
                Registers[op.A] = gLunoNil;
                numArgs -= op.C;
                break;
            }
            Registers[op.A] = gLunoCFuncHooks[op.B](op.C, &args[numArgs - op.C]);
            numArgs -= op.C;
            break;
        }
        case 18:
            Registers[op.A].castTable()->set(Registers[op.B], Registers[op.C]);
            break;
        case 28:
            Registers[op.A].castTable()->set(Registers[op.B], Registers[op.C]);
            Registers[op.B].Index++;
            break;
        case 19:
            Registers[op.A] = Registers[op.B];
            break;
        case 20: {
            unsigned int value = code[pc++];
            Registers[op.A] = value;
            break;
        }
        case 21: {
            tLunoWord value;
            value.Word = code[pc++];
            Registers[op.A] = value.Int;
            break;
        }
        case 29: {
            int funcNum = code[pc++];
            cLunoFunc newFunc(chunk, funcNum);
            Registers[op.A] = newFunc;
            break;
        }
        case 36: {
            int target = code[pc++];
            if (Registers[op.C] < cLunoVar(0.0f)) {
                if (Registers[op.A] >= Registers[op.B]) {
                    Registers[op.A] += Registers[op.C];
                    pc = target;
                }
            } else {
                if (Registers[op.A] <= Registers[op.B]) {
                    Registers[op.A] += Registers[op.C];
                    pc = target;
                }
            }
            break;
        }
        case 24:
            Registers[op.A] = Registers[op.B].castTable()->get(Registers[op.C]);
            break;
        case 25:
            Registers[op.A] = *new cLunoTable(0x20);
            break;
        case 30:
            Registers[op.A] = gLunoNil;
            break;
        case 31:
            result = Registers[op.A];
            pc = numOps;
            break;
        case 37: {
            tLunoWord value;
            value.Word = code[pc++];
            args[numArgs].Index = op.A;
            args[numArgs].Arg = value.Int;
            numArgs++;
            break;
        }
        case 38: {
            tLunoWord value;
            value.Word = code[pc++];
            args[numArgs].Index = op.A;
            args[numArgs].Arg = value.Float;
            numArgs++;
            break;
        }
        case 39: {
            tLunoWord value;
            value.Word = code[pc++];
            args[numArgs].Index = op.A;
            args[numArgs].Arg = value.Int;
            numArgs++;
            break;
        }
        case 40:
            args[numArgs].Index = op.A;
            args[numArgs].Arg = op.B;
            numArgs++;
            break;
        case 41:
            args[numArgs].Index = op.A;
            args[numArgs].Arg = static_cast<float>(op.B);
            numArgs++;
            break;
        case 42:
            result = gLunoNil;
            pc = numOps;
            break;
        }
    }
    delete[] args;
    delete[] Registers;
}

} // namespace ssx::online::ssx3::game
