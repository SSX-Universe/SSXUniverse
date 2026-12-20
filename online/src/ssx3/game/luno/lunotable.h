// A script's values as the functions copied from SSX 3 take them (luno/lunotable.h), without tables and functions, which no
// course passes around. Ours.
#ifndef LUNO_LUNOTABLE_H
#define LUNO_LUNOTABLE_H

#include "common.h"

namespace ssx::online::ssx3::game::luno {

enum eLunoVarType { kLunoVarNil = 0, kLunoVarInt = 1, kLunoVarFloat = 2, kLunoVarIndex = 3 };

class cLunoVar {
public:
    cLunoVar() : Type(kLunoVarNil), Int(0) {}
    cLunoVar(int value) : Type(kLunoVarInt), Int(value) {}
    cLunoVar(unsigned int value) : Type(kLunoVarInt), Int(static_cast<int>(value)) {}
    cLunoVar(float value) : Type(kLunoVarFloat), Float(value) {}

    eLunoVarType Type;
    union {
        int Int;
        float Float;
    };
};
inline const cLunoVar gLunoNil;

class cLunoCArg {
public:
    // Copies the value to data, which is of the type asked for.
    void getData(char* data, eLunoVarType type) const
    {
        if (type == kLunoVarNil) {
            return;
        }
        if (type == kLunoVarFloat) {
            float value = Arg.Type == kLunoVarFloat ? Arg.Float : static_cast<float>(Arg.Int);
            memcpy(data, &value, sizeof(value));
        } else {
            memcpy(data, &Arg.Int, sizeof(Arg.Int));
        }
    }

    int Index;
    cLunoVar Arg;
};

} // namespace ssx::online::ssx3::game::luno

namespace ssx::online::ssx3::game {
// Calls one of the game's script functions by its number; nil for those that do nothing here.
luno::cLunoVar callScriptFunc(unsigned int function, int numArgs, luno::cLunoCArg* args);
} // namespace ssx::online::ssx3::game

#endif // LUNO_LUNOTABLE_H
