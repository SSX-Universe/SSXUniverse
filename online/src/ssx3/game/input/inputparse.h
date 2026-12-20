// Copied from SSX 3 (the decomp's src/input/inputparse.h).
#ifndef INPUT_INPUTPARSE_H
#define INPUT_INPUTPARSE_H

#include "common.h"

namespace ssx::online::ssx3::game {

// One word of compiled input-map code. Opcodes are eInputOpCodes; registers are 6- or 10-bit indices.
struct tInputOpCodeBase {
    unsigned int opcode : 6;
    unsigned int pad : 26;
};
struct tInputOpCodeUnary {
    unsigned int opcode : 6;
    unsigned int dest : 6;
    unsigned int operand : 10;
    unsigned int pad : 10;
};
struct tInputOpCodeBinary {
    unsigned int opcode : 6;
    unsigned int dest : 6;
    unsigned int operand1 : 10;
    unsigned int operand2 : 10;
};
struct tInputOpCodeBranch {
    unsigned int opcode : 6;
    unsigned int operand : 10;
    unsigned int offset : 16;
};
struct tInputOpCodeLoad {
    unsigned int opcode : 6;
    unsigned int dest : 6;
    unsigned int pad : 20;
};
struct tInputOpCodeFloat {
    float value;  // constant following a load
};
union tInputOpCode {
    tInputOpCodeBase Base;
    tInputOpCodeUnary Unary;
    tInputOpCodeBinary Binary;
    tInputOpCodeBranch Branch;
    tInputOpCodeLoad Load;
    tInputOpCodeFloat Float;
};

enum eInputOpCodes {
    kInputOpCodeLoad = 0,         // dest = the float in the next word
    kInputOpCodeMove = 1,         // dest = operand
    kInputOpCodeBranchFalse = 2,  // skip offset words if operand is zero
    kInputOpCodeBranch = 3,       // skip offset words
    kInputOpCodeOr = 4,
    kInputOpCodeAnd = 5,
    kInputOpCodeGR = 6,
    kInputOpCodeGE = 7,
    kInputOpCodeLS = 8,
    kInputOpCodeLE = 9,
    kInputOpCodeEQ = 10,
    kInputOpCodeNE = 11,
    kInputOpCodeAdd = 12,
    kInputOpCodeSub = 13,
    kInputOpCodeMul = 14,
    kInputOpCodeDiv = 15,
    kInputOpCodeMax = 16,
    kInputOpCodeMin = 17,
    kInputOpCodePow = 18,
    kInputOpCodeAtan2 = 19,
    kInputOpCodeAtan = 20,
    kInputOpCodeSin = 21,
    kInputOpCodeCos = 22,
    kInputOpCodeExp = 23,
    kInputOpCodeLog = 24,
    kInputOpCodeFloor = 25,
    kInputOpCodeCeil = 26,
    kInputOpCodeAbs = 27,
    kInputOpCodeSqrt = 28,
    kInputOpCodeMinRadian = 29,
    kInputOpCodeNeg = 30,
    kInputOpCodeNot = 31,
    kInputOpCodeEnd = 32,
};

// How a button is read: its analogue value, held, just pressed, just released or auto-repeat.
enum eButtonModifiers {
    kButtonModifier_Value = 0,
    kButtonModifier_Held = 1,
    kButtonModifier_Pressed = 2,
    kButtonModifier_Released = 3,
    kButtonModifier_Repeat = 4,
    kButtonModifier_Default = 5,
    kButtonModifier_Num = 6,
};

// Compiles the text input-map files (button/axis expressions assigned to input states) into op codes.
// Layout from the SSX On Tour (PSP) debug info. bool is 4 bytes on PS2 (1 on PSP), so from ErrorFlag
// on every member is 4 bytes further on than in the PSP build.
class cInputMapParser {
public:
    enum eToken {
        kTokenEOF = 0,
        kTokenError = 1,
        kTokenIdent = 2,
        kTokenAssign = 3,
        kTokenPeriod = 4,
        kTokenSemicolon = 5,
        kTokenQuestion = 6,
        kTokenColon = 7,
        kTokenComma = 8,
        kTokenOpenBracket = 9,
        kTokenCloseBracket = 10,
        kTokenConstant = 11,
        kTokenOr = 12,
        kTokenAnd = 13,
        kTokenGR = 14,
        kTokenGE = 15,
        kTokenLS = 16,
        kTokenLE = 17,
        kTokenEQ = 18,
        kTokenNE = 19,
        kTokenPlus = 20,
        kTokenMinus = 21,
        kTokenMul = 22,
        kTokenDiv = 23,
        kTokenNot = 24,
        kTokenMax = 25,
        kTokenMin = 26,
        kTokenPow = 27,
        kTokenAtan2 = 28,
        kTokenAtan = 29,
        kTokenSin = 30,
        kTokenCos = 31,
        kTokenExp = 32,
        kTokenLog = 33,
        kTokenFloor = 34,
        kTokenCeil = 35,
        kTokenAbs = 36,
        kTokenSqrt = 37,
        kTokenMinRadian = 38,
    };

    enum eNodeType {
        kNodeNull = 0,
        kNodeReference = 1,
        kNodeButton = 2,
        kNodeConfig = 3,
        kNodeConstant = 4,
        kNodeSelection = 5,
        kNodeOr = 6,
        kNodeAnd = 7,
        kNodeGR = 8,
        kNodeGE = 9,
        kNodeLS = 10,
        kNodeLE = 11,
        kNodeEQ = 12,
        kNodeNE = 13,
        kNodeAdd = 14,
        kNodeSub = 15,
        kNodeMul = 16,
        kNodeDiv = 17,
        kNodeNeg = 18,
        kNodeNot = 19,
        kNodeMax = 20,
        kNodeMin = 21,
        kNodePow = 22,
        kNodeAtan2 = 23,
        kNodeAtan = 24,
        kNodeSin = 25,
        kNodeCos = 26,
        kNodeExp = 27,
        kNodeLog = 28,
        kNodeFloor = 29,
        kNodeCeil = 30,
        kNodeAbs = 31,
        kNodeSqrt = 32,
        kNodeMinRadian = 33,
    };

    struct tIdentifier;

    // A node of a parsed expression. Size 0x10.
    struct tParseNode {
        /* 0x0 */ int Type;  // eNodeType
        union {
            /* 0x4 */ tParseNode* Child[3];
            /* 0x4 */ float Value;       // kNodeConstant
            /* 0x4 */ tParseNode* Next;  // while on the free list
            struct {
                /* 0x4 */ int Index;     // kNodeButton: button number; kNodeConfig: config register
                /* 0x8 */ int Modifier;  // kNodeButton: eButtonModifiers
            } Input;
            struct {
                /* 0x4 */ tIdentifier* Identifier;
                /* 0x8 */ int Modifier;  // eButtonModifiers applied to the referenced expression
            } Ref;  // kNodeReference
        };
    };

    // A named sub-expression defined in the file. Size 0x44.
    struct tIdentifier {
        /* 0x00 */ char Name[64];
        /* 0x40 */ tParseNode* Expression;
    };

    cInputMapParser(const char* file, int length);

    void error(const char* format, ...);
    void skipPastSemicolon();
    tParseNode* newParseNode();
    void freeParseNode(tParseNode* node);
    tIdentifier* lookupIdentifierName(const char* name);
    int configToRegister(int config);
    int buttonToRegister(int button, int modifier);
    void readToken();
    int compileStatement(const char* name, tInputOpCode* code, int maxCodes, eButtonModifiers modifier);
    int compileParseNode(tParseNode* node, int& reg, tInputOpCode* code, int maxCodes, eButtonModifiers modifier);
    int compileUnaryNode(tParseNode* node, int& reg, tInputOpCode* code, int maxCodes, eInputOpCodes op,
                         eButtonModifiers modifier);
    int compileBinaryNode(tParseNode* node, int& reg, tInputOpCode* code, int maxCodes, eInputOpCodes op,
                          eButtonModifiers modifier);

    // Temporary registers (0-63) are recycled through FreeRegisters.
    void freeOutputRegister(int reg)
    {
        if ((unsigned int)reg < 64) {
            FreeRegisters[NumFreeRegisters++] = reg;
        }
    }
    void getOutputRegister(int& reg)
    {
        if (reg < 0 && NumFreeRegisters > 0) {
            reg = FreeRegisters[--NumFreeRegisters];
        }
    }
    void parseFile();
    void parseStatement();
    tParseNode* parseExpression();
    tParseNode* parseOr();
    tParseNode* parseAnd();
    tParseNode* parseCompare();
    tParseNode* parseSum();
    tParseNode* parseProduct();
    tParseNode* parseTerm();
    tParseNode* parseUnaryFunc(eNodeType type);
    tParseNode* parseBinaryFunc(eNodeType type);
    int lookupButtonName(const char* name);

    // The character offset places ahead of the read position, or -1 past the end of the file.
    int getChar(int offset)
    {
        if (FilePointer + offset >= File + FileLength) {
            return -1;
        }
        return (unsigned char)FilePointer[offset];
    }
    void readChar()
    {
        if (FilePointer < File + FileLength) {
            FilePointer++;
        }
    }
    bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }
    bool isDigit(char c) { return c >= '0' && c <= '9'; }
    bool isAlpha(char c)
    {
        bool alpha = false;
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
            alpha = true;
        }
        return alpha;
    }
    eButtonModifiers lookupModifierName(const char* name);
    int lookupConfigName(const char* name);

    /* 0x00000 */ const char* File;
    /* 0x00004 */ int FileLength;
    /* 0x00008 */ const char* FilePointer;
    /* 0x0000C */ char FileName[128];
    /* 0x0008C */ int LineNumber;
    /* 0x00090 */ bool IsLineStart;
    /* 0x00094 */ bool ErrorFlag;
    /* 0x00098 */ eToken CurrentToken;
    /* 0x0009C */ char TokenText[64];
    /* 0x000DC */ float TokenValue;
    /* 0x000E0 */ tParseNode* FreeParseNodes;
    /* 0x000E4 */ tParseNode ParseNodes[2048];
    /* 0x080E4 */ int NumIdentifiers;
    /* 0x080E8 */ tIdentifier Identifiers[512];
    /* 0x108E8 */ tIdentifier* CurrentIdentifier;
    /* 0x108EC */ int FreeRegisters[63];
    /* 0x109E8 */ int NumFreeRegisters;
};

// Runs the input-map files through a small C-style preprocessor (comments, #include, line tags)
// into one output buffer. Size 0x10.
class cInputPreProcessor {
public:
    // A file being read. Size 0x10.
    struct tInputSource {
        /* 0x0 */ const char* Data;
        /* 0x4 */ int DataLen;
        /* 0x8 */ const char* ReadPtr;
        /* 0xC */ int LineNumber;
    };

    char* loadFileSize(const char* fileName, const char* text, int length, int* size); // ONLINE: the text is given
    const char* Text;
    int TextLen;
    void readFile(const char* path, const char* name);
    void readChar(tInputSource& source);
    bool copyLine(tInputSource& source, const char* path, const char* name);
    void readCmdLine(tInputSource& source, const char* path, const char* name);
    void skipCppComment(tInputSource& source, const char* path, const char* name);
    void skipCComment(tInputSource& source, const char* path, const char* name);
    void skipToEOL(tInputSource& source);
    void error(tInputSource& source, const char* path, const char* name, const char* message);
    void writeString(const char* string);
    void writeChar(char c);
    void writeTagLine(int line, const char* file);

    /* 0x0 */ int OutputTop;
    /* 0x4 */ int OutputLen;
    /* 0x8 */ char* OutputBuf;
    /* 0xC */ int CurrentChar;  // last character read, or -1 at the end of the source
};

class cInputPad;

// Runs compiled input-map op codes against a pad. Size 0x188.
// Registers: 0-63 temporaries, 64-95 config values, 96 and up buttons (button * 6 + modifier).
class cInputExec {
public:
    cInputExec();
    float execute(cInputPad* pad, tInputOpCode* code);
    float getButton(int button, eButtonModifiers modifier);
    float getConfig(int config);
    float getRegister(int reg);
    float& getTempReg(int reg);

    /* 0x000 */ eButtonModifiers DefaultButtonModifier;
    /* 0x004 */ cInputPad* Pad;
    /* 0x008 */ float Temp[64];
    /* 0x108 */ float Config[32];
};

} // namespace ssx::online::ssx3::game

#endif /* INPUT_INPUTPARSE_H */
