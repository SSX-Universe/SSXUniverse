// Copied from SSX (2000)'s decomp (object/scriptnode.h): changed only to run in SSX Online (// ONLINE:); what a script is made of.
// Started from the SSX Tricky decomp (GlitcherOG/SSXTrickyDecomp, commit 14b0829). This game's matching functions check
// the members that they use; the others may still be Tricky's.
#ifndef OBJECT_SCRIPTRECORDS_H
#define OBJECT_SCRIPTRECORDS_H

#include "common.h"

namespace ssx::online::ssx1::game {

// Descriptive names (SSX Tricky's); only the values this game's code was seen to share.
enum tInstanceScriptEvent {
    kInstanceScript_OnGainFocus = 0, // when its group comes near a rider (startGroupInstances)
    kInstanceScript_OnCollide = 1,
    kInstanceScript_OnLoseFocus = 2,
    kInstanceScript_OnExpire = 3,
    kInstanceScript_OnTrigger = 4,
};

// Descriptive names (SSX Tricky's; its numbers are one higher from 1 on): what a script's command does (runCommand).
enum tScriptCommandType {
    kScript_MakeNode = 0,
    kScript_MakeEffect = 1,
    kScript_Signal = 2,
    kScript_Wait = 3,
    kScript_Check = 4,
    kScript_AddPoints = 5,
    kScript_RunScriptOnOther = 6,
    kScript_PlaySound = 7,
    kScript_SignalUnchecked = 8, // the same as kScript_Signal, but the script must have an instance
    kScript_Expire = 9,
    kScript_LoseFocus = 10,
    // 11: a sound of the instance's node; cBXAudio's function only asks the node for its bounds
    kScript_ResetRider = 12,
    kScript_TrickMultiplier = 13,
    kScript_BoostPowerUp = 14,
    kScript_TimeBonus = 15,
    kScript_SpeedBoost = 16,
    kScript_TrickBoost = 17
};

// Descriptive names (Tricky's): what kScript_Check asks; the script ends if it isn't so.
enum tScriptCheck { kScriptCheck_Speed = 0, kScriptCheck_Random = 1 };

// Descriptive names (Tricky's): how kScript_Check compares a speed or a random number with the command's limit.
enum tScriptLimit { kScriptLimit_AtMost = 0, kScriptLimit_AtLeast = 1 };

// Descriptive names: the effects of kScript_MakeEffect.
enum tScriptEffect {
    kScriptEffect_Emitter = 0,
    kScriptEffect_SplinePath = 1,
    kScriptEffect_CrowdBox = 2 // one more kind of spectator for the instance's crowd
};

// Descriptive names: what runCommand returns.
enum tScriptResult { kScriptResult_End = -1, kScriptResult_Wait = 0, kScriptResult_GoOn = 1 };

// Descriptive names (Tricky's): how an object of the course is tested for hits (tInstanceScripts::Method).
enum tIntersectMethod {
    kIntersect_Meshes = 1,
    kIntersect_Boxes = 2, // the boxes around its meshes
    kIntersect_SphereTrees = 3
};

// A script of the script table (unnamed): a run of commands, each starting with its type and its size.
struct tScriptCommand {
    // This game's header: the size is the halfword at 2 (cScriptNode::runCommands steps by it). Tricky has two
    // ints. The header is 8 bytes in both.
    /* 0x00 */ short Type; // a tScriptCommandType
    /* 0x02 */ unsigned short Size;
};
// Descriptive name: a command with numbers after its type and size. Which of them it reads, and as what, depends on
// its type. In this game they start at 4 (Tricky: 8); a command that makes a node is that node's tMake...Data, whose
// 8-byte header is the type, the size and the first number, the kind of node.
struct tScriptArgCommand : tScriptCommand {
    union tArg {
        int Integer;
        float Real;
    };
    /* 0x04 */ tArg Args[3];
};
struct tScriptData {
    /* 0x00 */ int NumCommands;
    /* 0x04 */ union {
        int CommandsOffset; // resolved to a pointer
        ps2::ptr32<char> Commands;
    };
};
} // namespace ssx::online::ssx1::game

#endif /* OBJECT_SCRIPTRECORDS_H */
