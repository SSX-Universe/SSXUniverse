// Copied from SSX 3 (the decomp's src/luno/lunovar.cpp).
#include "common.h"
#include "outside.h"
#include "luno/lunotable.h"
#include "luno/lunofunc.h"

namespace ssx::online::ssx3::game {

// Releases the table reference of a table value.
luno::cLunoVar::~cLunoVar()
{
    if (Type == kLunoVarTable) {
        ((cLunoTable*)&TableData)->~cLunoTable();
    }
    Type = kLunoVarNil;
}

// Saves the type, then the value in the form that type needs.
namespace luno {
const cLunoVar gLunoNil;
}

// The static initialiser and destroyer, which GCC builds from cfm_sav.h's colours and gLunoNil. Its
// symbol and its two stubs (func_002267F0, func_00226810) get these names through config/static_inits.txt.

void luno::cLunoFunc::init(const char* chunk, int funcNum)
{
    Chunk = reinterpret_cast<const tChunkHeader*>(chunk);
    FuncNum = funcNum;
}

int* luno::cLunoVar::castInt() const
{
    return reinterpret_cast<int*>(const_cast<luno::cLunoVar*>(this));
}

float* luno::cLunoVar::castFloat() const
{
    return reinterpret_cast<float*>(const_cast<luno::cLunoVar*>(this));
}

unsigned int* luno::cLunoVar::castIndex() const
{
    return reinterpret_cast<unsigned int*>(const_cast<luno::cLunoVar*>(this));
}

// Adds two numeric values; the sum takes the left value's type. Other types give nil.
luno::cLunoVar luno::cLunoVar::operator+(const luno::cLunoVar& other) const
{
    if (other.Type == Type) {
        if (Type == kLunoVarFloat) {
            return cLunoVar(Float + other.Float);
        } else if (Type == kLunoVarInt) {
            return cLunoVar(Int + other.Int);
        } else if (Type == kLunoVarIndex) {
            return cLunoVar(static_cast<unsigned int>(Int + other.Int));
        }
    } else if (Type == kLunoVarFloat && other.Type == kLunoVarInt) {
        return cLunoVar(Float + static_cast<float>(other.Int));
    } else if (Type == kLunoVarInt && other.Type == kLunoVarFloat) {
        return cLunoVar(Int + static_cast<int>(other.Float));
    }
    return gLunoNil;
}

// Deleting an entry deletes the rest of its bucket chain.
luno::cLunoTableEntry::~cLunoTableEntry()
{
    delete Next;
}

} // namespace ssx::online::ssx3::game
