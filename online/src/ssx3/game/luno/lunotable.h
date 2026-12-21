// Copied from SSX 3 (the decomp's src/luno/lunotable.h).
#ifndef LUNO_LUNOTABLE_H
#define LUNO_LUNOTABLE_H

#include "common.h"
#include "luno/lunofunc.h"

namespace ssx::online::ssx3::game {

class cBxReplayFrame;

namespace luno {
class cLunoVar;

// The nil value that a failed table lookup returns.
extern const cLunoVar gLunoNil;

// A Luno script table. Only what decompiled code uses is declared.
// A table's shared, reference-counted storage. Only what decompiled code uses is declared.
class cLunoTableEntry;

class cLunoTableData {
public:
    cLunoTableData()
    {
        Entries = 0;
        RefCount = 0;
        Modulus = 0;
    }
    ~cLunoTableData();

    /* 0x00 */ char Unknown0[0x8]; // cLunoTableDataState
    /* 0x08 */ int RefCount;
    /* 0x0C */ int Modulus;
    /* 0x10 */ cLunoTableEntry* Entries;
};

class cLunoTable {
public:
    cLunoTable(int size);
    cLunoTable(const cLunoTable& other);
    ~cLunoTable();
    cLunoTable& operator=(const cLunoTable& other);
    void constructTable(int size);
    void destroyTable();
    void emptyTable();
    void writeToReplayFrame(cBxReplayFrame* frame, const char* scriptBase) const;
    const cLunoVar& get(const cLunoVar& index) const;
    void set(const cLunoVar& index, const cLunoVar& value);
    const cLunoVar& get(unsigned int index) const;

    /* 0x0 */ cLunoTableData* Data;
};

enum eLunoVarType {
    kLunoVarNil = 0,
    kLunoVarInt = 1,
    kLunoVarFloat = 2,
    kLunoVarIndex = 3,
    kLunoVarTable = 4,
    kLunoVarFunc = 5,
};

// A Luno script value. Size 0xC: the value (a table reference when the type is 4) at 0x0 and its type at 0x8.
class cLunoVar {
public:
    cLunoVar()
    {
        Type = kLunoVarNil;
        TableData = 0; // PORT: the whole value (Int = 0 left a table pointer's high half set)
    }
    cLunoVar(int value)
    {
        Type = kLunoVarInt;
        *castInt() = value;
    }
    cLunoVar(float value)
    {
        Type = kLunoVarFloat;
        *castFloat() = value;
    }
    cLunoVar(unsigned int index)
    {
        Type = kLunoVarIndex;
        *castIndex() = index;
    }
    // A value of the given type (the arithmetic operators build their results with these).
    cLunoVar(eLunoVarType type, int value)
    {
        Type = type;
        *castInt() = value;
    }
    cLunoVar(eLunoVarType type, float value)
    {
        Type = type;
        *castFloat() = value;
    }
    cLunoVar(eLunoVarType type, unsigned int value)
    {
        Type = type;
        *castIndex() = value;
    }
    ~cLunoVar();
    cLunoVar operator+(const cLunoVar& other) const;
    // The value's address in each type; they return this.
    int* castInt() const;
    float* castFloat() const;
    unsigned int* castIndex() const;
    bool isNil() const { return Type == kLunoVarNil; }
    const unsigned int& asIndex() const { return Index; }
    bool isFunc() const { return Type == kLunoVarFunc; }
    cLunoTable* castTable() const { return reinterpret_cast<cLunoTable*>(const_cast<cLunoVar*>(this)); }
    cLunoFunc* castFunc() const { return reinterpret_cast<cLunoFunc*>(const_cast<cLunoVar*>(this)); }
    const cLunoFunc& asFunc() const { return *castFunc(); }
    // Releases a table value and leaves the value nil.
    void remove()
    {
        if (Type == kLunoVarTable) {
            castTable()->~cLunoTable();
        } else if (Type == kLunoVarFunc) {
            castFunc()->~cLunoFunc();
        }
        Type = kLunoVarNil;
        TableData = 0; // PORT: the whole value (Int = 0 left a table pointer's high half set)
    }
    const cLunoVar& operator=(const cLunoVar& other)
    {
        remove();
        if (other.Type == kLunoVarTable) {
            *castTable() = *other.castTable();
        } else if (other.Type == kLunoVarFunc) {
            *castFunc() = other.asFunc();
        } else {
            Int = other.Int;
        }
        Type = other.Type;
        return *this;
    }
    const cLunoVar& operator=(const int& value)
    {
        remove();
        Int = value;
        Type = kLunoVarInt;
        return *this;
    }
    const cLunoVar& operator=(const float& value)
    {
        remove();
        Float = value;
        Type = kLunoVarFloat;
        return *this;
    }
    const cLunoVar& operator=(const unsigned int& value)
    {
        remove();
        Index = value;
        Type = kLunoVarIndex;
        return *this;
    }
    const cLunoVar& operator=(const cLunoTable& table)
    {
        remove();
        *castTable() = table;
        Type = kLunoVarTable;
        return *this;
    }
    const cLunoVar& operator=(const cLunoFunc& func)
    {
        remove();
        *castFunc() = func;
        Type = kLunoVarFunc;
        return *this;
    }
    void writeToReplayFrame(cBxReplayFrame* frame, const char* scriptBase) const;
    // Reads a saved value; a script function's chunk is saved as its offset from scriptBase.

    int isTrue() const
    {
        if (Type == kLunoVarNil) {
            return 0;
        }
        if (Type == kLunoVarInt) {
            return Int != 0;
        }
        if (Type == kLunoVarFloat) {
            return Float != 0.0f;
        }
        if (Type == kLunoVarIndex) {
            return Index != 0;
        }
        return 1;
    }
    int isFalse() const
    {
        if (Type == kLunoVarNil) {
            return 1;
        }
        if (Type == kLunoVarInt) {
            return Int == 0;
        }
        if (Type == kLunoVarFloat) {
            return Float == 0.0f;
        }
        if (Type == kLunoVarIndex) {
            return Index == 0;
        }
        return 0;
    }

    // The comparisons work across the numeric types: an int compares with a float or an index by value.
    int operator==(const cLunoVar& other) const
    {
        if (other.Type == Type) {
            return Int == other.Int;
        } else if (Type == kLunoVarFloat && other.Type == kLunoVarInt) {
            return Float == static_cast<float>(other.Int);
        } else if (Type == kLunoVarInt && other.Type == kLunoVarFloat) {
            return Int == static_cast<int>(other.Float);
        } else if (Type == kLunoVarIndex && other.Type == kLunoVarInt) {
            return Int == other.Int;
        }
        return 0;
    }
    int operator!=(const cLunoVar& other) const
    {
        if (other.Type == Type) {
            return Int != other.Int;
        }
        if (Type == kLunoVarFloat && other.Type == kLunoVarInt) {
            return Float != static_cast<float>(other.Int);
        }
        if (Type == kLunoVarInt && other.Type == kLunoVarFloat) {
            return Int != static_cast<int>(other.Float);
        }
        if (Type == kLunoVarIndex && other.Type == kLunoVarInt) {
            return Int != other.Int;
        }
        return 0;
    }
    int operator>=(const cLunoVar& other) const
    {
        if (other.Type == Type) {
            return Int >= other.Int;
        }
        if (Type == kLunoVarFloat && other.Type == kLunoVarInt) {
            return Float >= static_cast<float>(other.Int);
        }
        if (Type == kLunoVarInt && other.Type == kLunoVarFloat) {
            return Int >= static_cast<int>(other.Float);
        }
        if (Type == kLunoVarIndex && other.Type == kLunoVarInt) {
            return Index >= other.Index;
        }
        return 0;
    }
    int operator>(const cLunoVar& other) const
    {
        if (other.Type == Type) {
            return Int > other.Int;
        }
        if (Type == kLunoVarFloat && other.Type == kLunoVarInt) {
            return Float > static_cast<float>(other.Int);
        }
        if (Type == kLunoVarInt && other.Type == kLunoVarFloat) {
            return Int > static_cast<int>(other.Float);
        }
        if (Type == kLunoVarIndex && other.Type == kLunoVarInt) {
            return Index > other.Index;
        }
        return 0;
    }
    int operator<=(const cLunoVar& other) const
    {
        if (other.Type == Type) {
            return Int <= other.Int;
        }
        if (Type == kLunoVarFloat && other.Type == kLunoVarInt) {
            return Float <= static_cast<float>(other.Int);
        }
        if (Type == kLunoVarInt && other.Type == kLunoVarFloat) {
            return Int <= static_cast<int>(other.Float);
        }
        if (Type == kLunoVarIndex && other.Type == kLunoVarInt) {
            return Index <= other.Index;
        }
        return 0;
    }
    int operator<(const cLunoVar& other) const
    {
        if (other.Type == Type) {
            return Int < other.Int;
        }
        if (Type == kLunoVarFloat && other.Type == kLunoVarInt) {
            return Float < static_cast<float>(other.Int);
        }
        if (Type == kLunoVarInt && other.Type == kLunoVarFloat) {
            return Int < static_cast<int>(other.Float);
        }
        if (Type == kLunoVarIndex && other.Type == kLunoVarInt) {
            return Index < other.Index;
        }
        return 0;
    }
    int operator||(const cLunoVar& other) const
    {
        if (other.Type == kLunoVarNil) {
            if (Type == kLunoVarNil) {
                return 0;
            }
            return Int != 0;
        }
        if (Type == kLunoVarNil) {
            return 0;
        }
        return Int != 0 || other.Int != 0;
    }
    int operator&&(const cLunoVar& other) const
    {
        if (other.Type == kLunoVarNil) {
            return 0;
        }
        if (Type == kLunoVarNil) {
            return 0;
        }
        return Int != 0 && other.Int != 0;
    }
    cLunoVar operator!() const
    {
        if (Type == kLunoVarNil) {
            return gLunoNil;
        }
        if (Type == kLunoVarInt) {
            return cLunoVar(Int == 0);
        }
        if (Type == kLunoVarFloat) {
            return cLunoVar(Float == 0.0f);
        }
        return gLunoNil;
    }
    cLunoVar operator-() const
    {
        if (Type == kLunoVarNil) {
            return gLunoNil;
        }
        if (Type == kLunoVarInt) {
            return cLunoVar(-Int);
        }
        if (Type == kLunoVarFloat) {
            return cLunoVar(-Float);
        }
        return gLunoNil;
    }
    cLunoVar operator-(const cLunoVar& other) const
    {
        if (other.Type == Type) {
            if (Type == kLunoVarFloat) {
                return cLunoVar(Type, Float - other.Float);
            }
            if (Type == kLunoVarInt) {
                return cLunoVar(Type, Int - other.Int);
            }
            return gLunoNil;
        }
        if (Type == kLunoVarFloat && other.Type == kLunoVarInt) {
            return cLunoVar(Type, Float - static_cast<float>(other.Int));
        }
        if (Type == kLunoVarInt && other.Type == kLunoVarFloat) {
            return cLunoVar(Type, Int - static_cast<int>(other.Float));
        }
        return gLunoNil;
    }
    cLunoVar operator*(const cLunoVar& other) const
    {
        if (other.Type == Type) {
            if (Type == kLunoVarFloat) {
                return cLunoVar(Type, Float * other.Float);
            }
            if (Type == kLunoVarInt) {
                return cLunoVar(Type, Int * other.Int);
            }
            return gLunoNil;
        }
        if (Type == kLunoVarFloat && other.Type == kLunoVarInt) {
            return cLunoVar(Type, Float * static_cast<float>(other.Int));
        }
        if (Type == kLunoVarInt && other.Type == kLunoVarFloat) {
            return cLunoVar(Type, Int * static_cast<int>(other.Float));
        }
        return gLunoNil;
    }
    cLunoVar operator/(const cLunoVar& other) const
    {
        if (other.Type == Type) {
            if (Type == kLunoVarFloat) {
                return cLunoVar(Type, Float / other.Float);
            }
            if (Type == kLunoVarInt) {
                return cLunoVar(Type, Int / other.Int);
            }
            return gLunoNil;
        }
        if (Type == kLunoVarFloat && other.Type == kLunoVarInt) {
            return cLunoVar(Type, Float / static_cast<float>(other.Int));
        }
        if (Type == kLunoVarInt && other.Type == kLunoVarFloat) {
            return cLunoVar(Type, Int / static_cast<int>(other.Float));
        }
        return gLunoNil;
    }
    // Power isn't implemented for any types; both paths return nil.
    cLunoVar operator^(const cLunoVar& other) const
    {
        if (other.Type == Type) {
            return gLunoNil;
        }
        return gLunoNil;
    }
    const cLunoVar& operator+=(const cLunoVar& other) { return *this = *this + other; }

    // A value of type table is a cLunoTable stored in place (a class with a constructor can't be a union member).
    /* 0x0 */ union {
        int Int;
        float Float;
        unsigned int Index;
        cLunoTableData* TableData;
    };
    /* 0x4 */ int Unknown4;
    /* 0x8 */ eLunoVarType Type;
};

// One argument of a script call: its position in the callee's argument struct and its value (PSP layout). Size 0x10.
class cLunoCArg {
public:
    /* 0x0 */ int Index;
    /* 0x4 */ cLunoVar Arg;

    // Copies the value to data, converting an int to a float where type asks for one (the PSP's cLunoVar::getData).
    void getData(char* data, eLunoVarType type) const
    {
        if (Arg.Type != type && type == kLunoVarFloat) {
            *reinterpret_cast<float*>(data) = static_cast<float>(Arg.Int);
        } else {
            *reinterpret_cast<int*>(data) = Arg.Int;
        }
    }
};

// One key/value pair of a table, chained in its hash bucket. Size 0x20 (the PSP's has no vtable pointer).
class cLunoTableEntry {
public:
    cLunoTableEntry() { Next = 0; }
    cLunoTableEntry(const cLunoVar& index, const cLunoVar& value)
    {
        Index = index;
        Value = value;
        Next = 0;
    }
    virtual ~cLunoTableEntry();

    const cLunoVar& getIndex() const { return Index; }
    cLunoTableEntry* getNext() const { return Next; }
    bool isNil() const { return Value.isNil(); }
    void setIndex(const cLunoVar& index) { Index = index; }
    void setValue(const cLunoVar& value) { Value = value; }
    void setNext(cLunoTableEntry* next) { Next = next; }

    /* 0x00 */ cLunoVar Index;
    /* 0x0C */ cLunoVar Value;
    /* 0x18 */ cLunoTableEntry* Next;
    // vtable pointer at 0x1C
};

} // namespace luno

} // namespace ssx::online::ssx3::game

#endif /* LUNO_LUNOTABLE_H */
