// Copied from SSX 3 (the decomp's src/input/inputparse.cpp).
#include "common.h"
#include "input/inputparse.h"
#include "input/inputpad.h"
#include "eamath.h"
#include "outside.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

namespace ssx::online::ssx3::game {

// This unit's .sdata string literals (global char arrays in retail; decompiled code refers to some by their D_
// names, so they stay defined).
char D_004A3EF0[] = "button";
char D_004A3EF8[] = "value";
char D_004A3F00[] = "held";
char D_004A3F08[] = "pressed";
char D_004A3F10[] = "repeat";
char D_004A3F18[] = "padtype";
char D_004A3F20[] = "arg";
char D_004A3F28[] = "config";
char D_004A3F30[] = "max";
char D_004A3F38[] = "min";
char D_004A3F40[] = "pow";
char D_004A3F48[] = "atan2";
char D_004A3F50[] = "atan";
char D_004A3F58[] = "sin";
char D_004A3F60[] = "cos";
char D_004A3F68[] = "exp";
char D_004A3F70[] = "log";
char D_004A3F78[] = "floor";
char D_004A3F80[] = "ceil";
char D_004A3F88[] = "abs";
char D_004A3F90[] = "sqrt";
char D_004A3F98[] = "%f";
char D_004A3FA0[] = "%s%s";
char D_004A3FA8[] = "include";

cInputMapParser::cInputMapParser(const char* file, int length)
{
    File = file;
    FileLength = length;
    FilePointer = file;
    NumIdentifiers = 0;
    LineNumber = 1;
    IsLineStart = true;
    FileName[0] = 0;
    ErrorFlag = false;
    NumFreeRegisters = 0;
    for (int reg = 63; reg > 0; reg--) {
        FreeRegisters[NumFreeRegisters++] = reg;
    }
    FreeParseNodes = ParseNodes;
    for (int i = 1; i < 2048; i++) {
        ParseNodes[i - 1].Next = &ParseNodes[i];
    }
    ParseNodes[2047].Next = 0;
    parseFile();
}

// Builds "file(line): message" and flags the parse as failed. The text isn't printed in retail.
void cInputMapParser::error(const char* format, ...)
{
    char message[1024];
    va_list args;

    va_start(args, format);
    int length = sprintf(message, "%s(%d): ", FileName, LineNumber);
    vsprintf(message + length, format, args);
    va_end(args);
    ErrorFlag = true;
}

// Error recovery: skips to the end of the current statement.
void cInputMapParser::skipPastSemicolon()
{
    while (CurrentToken != kTokenSemicolon && CurrentToken != kTokenEOF) {
        readToken();
    }
    readToken();
}

cInputMapParser::tParseNode* cInputMapParser::newParseNode()
{
    tParseNode* node = FreeParseNodes;
    FreeParseNodes = node->Next;
    memset(node, 0, sizeof(tParseNode));
    return node;
}

// Returns a node and its children to the free list.
void cInputMapParser::freeParseNode(tParseNode* node)
{
    if (!node) {
        return;
    }

    switch (node->Type) {
    case kNodeNull:
    case kNodeReference:
    case kNodeButton:
    case kNodeConfig:
    case kNodeConstant:
    case kNodePow:    // binary, but their children are not freed
    case kNodeAtan2:
        break;
    case kNodeNeg:
    case kNodeNot:
    case kNodeAtan:
    case kNodeSin:
    case kNodeCos:
    case kNodeExp:
    case kNodeLog:
    case kNodeFloor:
    case kNodeCeil:
    case kNodeAbs:
    case kNodeSqrt:
    case kNodeMinRadian:
        freeParseNode(node->Child[0]);
        break;
    case kNodeOr:
    case kNodeAnd:
    case kNodeGR:
    case kNodeGE:
    case kNodeLS:
    case kNodeLE:
    case kNodeEQ:
    case kNodeNE:
    case kNodeAdd:
    case kNodeSub:
    case kNodeMul:
    case kNodeDiv:
    case kNodeMax:
    case kNodeMin:
        freeParseNode(node->Child[0]);
        freeParseNode(node->Child[1]);
        break;
    case kNodeSelection:
        freeParseNode(node->Child[0]);
        freeParseNode(node->Child[1]);
        freeParseNode(node->Child[2]);
        break;
    }

    node->Next = FreeParseNodes;
    FreeParseNodes = node;
}

// Parses "button<number>"; returns the button number, or -1.
int cInputMapParser::lookupButtonName(const char* name)
{
    if (strncasecmp(name, "button", 6) != 0) {
        return -1;
    }

    const char* p = name + 6;
    if (isDigit(*p)) {
        int button = *p++ - '0';
        while (isDigit(*p)) {
            button = button * 10 + (*p++ - '0');
        }
        if (!isAlpha(*p) && *p != '_' && button < 924) {
            return button;
        }
    }
    return -1;
}

// Returns kButtonModifier_Num for an unknown name.
eButtonModifiers cInputMapParser::lookupModifierName(const char* name)
{
    if (!strcasecmp(name, "value")) {
        return kButtonModifier_Value;
    }
    if (!strcasecmp(name, "held")) {
        return kButtonModifier_Held;
    }
    if (!strcasecmp(name, "pressed")) {
        return kButtonModifier_Pressed;
    }
    if (!strcasecmp(name, "released")) {
        return kButtonModifier_Released;
    }
    if (!strcasecmp(name, "repeat")) {
        return kButtonModifier_Repeat;
    }
    return kButtonModifier_Num;
}

// Config registers: "padtype" (0), "arg1".."arg7" (1-8) and "config0".."config22" (9-31).
// Returns -1 for anything else.
int cInputMapParser::lookupConfigName(const char* name)
{
    if (!strcasecmp(name, "padtype")) {
        return 0;
    }

    if (!strncasecmp(name, "arg", 3)) {
        const char* p = name + 3;
        if (isDigit(*p)) {
            int arg = *p++ - '0';
            while (isDigit(*p)) {
                arg = arg * 10 + (*p++ - '0');
            }
            if (!isAlpha(*p) && *p != '_' && arg < 8) {
                return arg + 1;
            }
        }
    }

    if (strncasecmp(name, "config", 6) != 0) {
        return -1;
    }

    const char* p = name + 6;
    if (isDigit(*p)) {
        int config = *p++ - '0';
        while (isDigit(*p)) {
            config = config * 10 + (*p++ - '0');
        }
        if (!isAlpha(*p) && *p != '_' && config < 23) {
            return config + 9;
        }
    }
    return -1;
}

cInputMapParser::tIdentifier* cInputMapParser::lookupIdentifierName(const char* name)
{
    for (int i = 0; i < NumIdentifiers; i++) {
        if (!strcasecmp(name, Identifiers[i].Name)) {
            return &Identifiers[i];
        }
    }
    return 0;
}

int cInputMapParser::configToRegister(int config)
{
    return config + 0x40;
}

// Each button has a register per modifier.
int cInputMapParser::buttonToRegister(int button, int modifier)
{
    return button * 6 + modifier + 0x60;
}

// Reads the next token into CurrentToken, TokenText and (for constants) TokenValue. Skips white space,
// // comments and the "# line "file"" tags written by cInputPreProcessor.
void cInputMapParser::readToken()
{
    int c;

    do {
        c = getChar(0);
        if (c == '\n') {
            readChar();
            LineNumber++;
            IsLineStart = true;
        } else if (c == '#' && IsLineStart) {
            readChar();
            while (isSpace(getChar(0)) && getChar(0) != -1 && getChar(0) != '\n') {
                readChar();
            }
            if (!isDigit(getChar(0))) {
                error("malformed pre-processor line");
                while (getChar(0) != '\n' && getChar(0) != -1) {
                    readChar();
                }
            } else {
                LineNumber = 0;
                while (isDigit(getChar(0))) {
                    LineNumber = LineNumber * 10 + (getChar(0) - '0');
                    readChar();
                }
                while (isSpace(getChar(0)) && getChar(0) != -1 && getChar(0) != '\n') {
                    readChar();
                }
                if (getChar(0) != '"') {
                    error("malformed pre-processor line");
                    while (getChar(0) != '\n' && getChar(0) != -1) {
                        readChar();
                    }
                    c = ' ';
                } else {
                    readChar();
                    char* name = FileName;
                    while (true) {
                        if (getChar(0) == '\n' || getChar(0) == -1) {
                            error("malformed pre-processor line");
                            readChar();
                            break;
                        }
                        if (getChar(0) == '"') {
                            readChar();
                            break;
                        }
                        if (name - FileName < 127) {
                            *name++ = getChar(0);
                        }
                        readChar();
                    }
                    *name = '\0';

                    while (isSpace(getChar(0)) && getChar(0) != -1 && getChar(0) != '\n') {
                        readChar();
                    }
                    if (getChar(0) != '\n') {
                        error("malformed pre-processor line");
                        while (isSpace(getChar(0)) && getChar(0) != -1 && getChar(0) != '\n') {
                            readChar();
                        }
                    } else {
                        readChar();
                    }
                    c = getChar(0);
                }
            }
        } else if (c == '/' && getChar(1) == '/') {
            readChar();
            readChar();
            while (getChar(0) != '\n' && getChar(0) != -1) {
                readChar();
            }
            IsLineStart = false;
            c = ' ';
        } else if (isSpace(c)) {
            readChar();
        }
    } while (isSpace(c));

    IsLineStart = false;
    char* text = TokenText;
    c = getChar(0);
    *text++ = c;

    if (c == -1) {
        readChar();
        *text = '\0';
        CurrentToken = kTokenEOF;
    } else if (c == '!') {
        readChar();
        c = getChar(0);
        if (c == '=') {
            *text++ = c;
            readChar();
            *text = '\0';
            CurrentToken = kTokenNE;
        } else {
            *text = '\0';
            CurrentToken = kTokenNot;
        }
    } else if (c == '+') {
        readChar();
        c = getChar(0);
        if (c == '+') {
            *text++ = c;
            readChar();
            *text = '\0';
            error("Operator '++' not defined.");
            CurrentToken = kTokenError;
        } else {
            *text = '\0';
            CurrentToken = kTokenPlus;
        }
    } else if (c == '-') {
        readChar();
        c = getChar(0);
        if (c == '+') {  // original bug: probably meant '-', so "-+" is reported as '++'
            *text++ = c;
            readChar();
            *text = '\0';
            error("Operator '++' not defined.");
            CurrentToken = kTokenError;
        } else {
            *text = '\0';
            CurrentToken = kTokenMinus;
        }
    } else if (c == '.') {
        readChar();
        *text = '\0';
        CurrentToken = kTokenPeriod;
    } else if (c == '*') {
        readChar();
        *text = '\0';
        CurrentToken = kTokenMul;
    } else if (c == '/') {
        readChar();
        *text = '\0';
        CurrentToken = kTokenDiv;
    } else if (c == '=') {
        readChar();
        c = getChar(0);
        if (c == '=') {
            *text++ = c;
            readChar();
            *text = '\0';
            CurrentToken = kTokenEQ;
        } else {
            *text = '\0';
            CurrentToken = kTokenAssign;
        }
    } else if (c == '<') {
        readChar();
        c = getChar(0);
        if (c == '=') {
            *text++ = c;
            readChar();
            *text = '\0';
            CurrentToken = kTokenLE;
        } else {
            *text = '\0';
            CurrentToken = kTokenLS;
        }
    } else if (c == '>') {
        readChar();
        c = getChar(0);
        if (c == '=') {
            *text++ = c;
            readChar();
            *text = '\0';
            CurrentToken = kTokenGE;
        } else {
            *text = '\0';
            CurrentToken = kTokenGR;
        }
    } else if (c == '&' && getChar(1) == '&') {
        readChar();
        *text++ = getChar(0);
        readChar();
        *text = '\0';
        CurrentToken = kTokenAnd;
    } else if (c == '|' && getChar(1) == '|') {
        readChar();
        *text++ = getChar(0);
        readChar();
        *text = '\0';
        CurrentToken = kTokenOr;
    } else if (c == '(') {
        readChar();
        *text = '\0';
        CurrentToken = kTokenOpenBracket;
    } else if (c == ')') {
        readChar();
        *text = '\0';
        CurrentToken = kTokenCloseBracket;
    } else if (c == ',') {
        readChar();
        *text = '\0';
        CurrentToken = kTokenComma;
    } else if (c == '?') {
        readChar();
        *text = '\0';
        CurrentToken = kTokenQuestion;
    } else if (c == ';') {
        readChar();
        *text = '\0';
        CurrentToken = kTokenSemicolon;
    } else if (c == ':') {
        readChar();
        *text = '\0';
        CurrentToken = kTokenColon;
    } else if (isAlpha(c)) {
        readChar();
        while (true) {
            c = getChar(0);
            if (!isAlpha(c) && !isDigit(c) && c != '_') {
                break;
            }
            if (text - TokenText >= 63) {
                *text = '\0';
                error("Identifer exceeds 64 characters.");
                CurrentToken = kTokenError;
            }
            *text++ = c;
            readChar();
        }
        *text = '\0';

        if (!strcasecmp(TokenText, "max")) {
            CurrentToken = kTokenMax;
        } else if (!strcasecmp(TokenText, "min")) {
            CurrentToken = kTokenMin;
        } else if (!strcasecmp(TokenText, "pow")) {
            CurrentToken = kTokenPow;
        } else if (!strcasecmp(TokenText, "atan2")) {
            CurrentToken = kTokenAtan2;
        } else if (!strcasecmp(TokenText, "atan")) {
            CurrentToken = kTokenAtan;
        } else if (!strcasecmp(TokenText, "sin")) {
            CurrentToken = kTokenSin;
        } else if (!strcasecmp(TokenText, "cos")) {
            CurrentToken = kTokenCos;
        } else if (!strcasecmp(TokenText, "exp")) {
            CurrentToken = kTokenExp;
        } else if (!strcasecmp(TokenText, "log")) {
            CurrentToken = kTokenLog;
        } else if (!strcasecmp(TokenText, "floor")) {
            CurrentToken = kTokenFloor;
        } else if (!strcasecmp(TokenText, "ceil")) {
            CurrentToken = kTokenCeil;
        } else if (!strcasecmp(TokenText, "abs")) {
            CurrentToken = kTokenAbs;
        } else if (!strcasecmp(TokenText, "sqrt")) {
            CurrentToken = kTokenSqrt;
        } else if (!strcasecmp(TokenText, "minradian")) {
            CurrentToken = kTokenMinRadian;
        } else {
            CurrentToken = kTokenIdent;
        }
    } else if (c == '+' || c == '-' || isDigit(c)) {
        readChar();
        while (true) {
            c = getChar(0);
            if (!isDigit(c)) {
                break;
            }
            if (text - TokenText >= 63) {
                *text = '\0';
                error("Constant exceeds 64 characters.");
                CurrentToken = kTokenError;
            }
            *text++ = c;
            readChar();
        }

        if (c == '.' || c == 'E' || c == 'e') {
            if (c == '.') {
                do {
                    if (text - TokenText >= 63) {
                        *text = '\0';
                        error("Constant exceeds 64 characters.");
                        CurrentToken = kTokenError;
                    }
                    *text++ = c;
                    readChar();
                    c = getChar(0);
                } while (isDigit(c));
            }
            if (c == 'E' || c == 'e') {
                if (text - TokenText >= 63) {
                    *text = '\0';
                    error("Constant exceeds 64 characters.");
                    CurrentToken = kTokenError;
                }
                *text++ = c;
                readChar();
                c = getChar(0);
                if (c == '-' || c == '+') {
                    if (text - TokenText >= 63) {
                        *text = '\0';
                        error("Constant exceeds 64 characters.");
                        CurrentToken = kTokenError;
                    }
                    *text++ = c;
                    readChar();
                    c = getChar(0);
                }
                if (!isDigit(c)) {
                    *text = '\0';
                    error("Malformed floating point constant.");
                    CurrentToken = kTokenError;
                }
                do {
                    if (text - TokenText >= 63) {
                        *text = '\0';
                        error("Constant exceeds 64 characters.");
                        CurrentToken = kTokenError;
                    }
                    *text++ = c;
                    readChar();
                    c = getChar(0);
                } while (isDigit(c));
            }
        }
        if (c == 'f') {
            readChar();
            c = getChar(0);
        }
        *text = '\0';
        sscanf(TokenText, "%f", &TokenValue);
        CurrentToken = kTokenConstant;
    } else {
        error("Unexpected character in input '%c'", c);
        *text = '\0';
        readChar();
        CurrentToken = kTokenError;
    }
}

void cInputMapParser::parseFile()
{
    readToken();
    while (CurrentToken != kTokenEOF) {
        parseStatement();
    }
}

// statement := identifier "=" expression ";"
// Defines a new named expression. On an error the rest of the statement is skipped.
void cInputMapParser::parseStatement()
{
    if (CurrentToken != kTokenIdent) {
        error("Expected identifier in statement.");
        skipPastSemicolon();
        return;
    }
    if (lookupButtonName(TokenText) >= 0) {
        error("Button name used as identifier '%s'", TokenText);
        skipPastSemicolon();
        return;
    }
    if (lookupConfigName(TokenText) >= 0) {
        error("Config name used as identifier '%s'", TokenText);
        skipPastSemicolon();
        return;
    }
    if (lookupIdentifierName(TokenText)) {
        error("Duplicate identifier name '%s'", TokenText);
        skipPastSemicolon();
        return;
    }

    tIdentifier* identifier = &Identifiers[NumIdentifiers];
    CurrentIdentifier = identifier;
    strcpy(identifier->Name, TokenText);
    readToken();

    if (CurrentToken != kTokenAssign) {
        error("Expected '=' in statement.");
        skipPastSemicolon();
        return;
    }
    readToken();

    if (!(identifier->Expression = parseExpression())) {
        skipPastSemicolon();
        return;
    }
    if (CurrentToken != kTokenSemicolon) {
        error("Expected ';' to end statement.");
        skipPastSemicolon();
        return;
    }
    readToken();
    NumIdentifiers++;
}

// expression := or-expression [ "?" expression ":" expression ]
// A constant condition selects one branch at parse time.
cInputMapParser::tParseNode* cInputMapParser::parseExpression()
{
    tParseNode* condition = parseOr();
    if (!condition) {
        return 0;
    }
    if (CurrentToken != kTokenQuestion) {
        return condition;
    }

    readToken();
    tParseNode* ifTrue = parseExpression();
    if (!ifTrue) {
        freeParseNode(condition);
        return 0;
    }

    if (CurrentToken != kTokenColon) {
        error("Expected ':' in expression\n");
        freeParseNode(condition);
        freeParseNode(ifTrue);
        return 0;
    }

    readToken();
    tParseNode* ifFalse = parseExpression();
    if (!ifFalse) {
        freeParseNode(condition);
        freeParseNode(ifTrue);
        return 0;
    }

    if (condition->Type == kNodeConstant) {
        if (condition->Value != 0.0f) {
            freeParseNode(ifFalse);
            return ifTrue;
        }
        freeParseNode(ifTrue);
        return ifFalse;
    }

    tParseNode* node = newParseNode();
    node->Type = kNodeSelection;
    node->Child[0] = condition;
    node->Child[1] = ifTrue;
    node->Child[2] = ifFalse;
    return node;
}

// or-expression := and-expression { "||" and-expression }
// Constant operands are folded: a true constant makes the result 1, a false one drops out.
cInputMapParser::tParseNode* cInputMapParser::parseOr()
{
    tParseNode* left = parseAnd();
    if (!left) {
        return 0;
    }

    bool alwaysTrue = false;
    if (left->Type == kNodeConstant && left->Value != 0.0f) {
        alwaysTrue = true;
    }

    while (CurrentToken == kTokenOr) {
        readToken();
        tParseNode* right = parseAnd();
        if (!right) {
            freeParseNode(left);
            return 0;
        }

        if (alwaysTrue) {
            left->Value = 1.0f;
            freeParseNode(right);
        } else if (right->Type == kNodeConstant) {
            if (right->Value != 0.0f) {
                right->Value = 1.0f;
                freeParseNode(left);
                left = right;
                alwaysTrue = true;
            } else {
                freeParseNode(right);
            }
        } else if (left->Type == kNodeConstant) {
            freeParseNode(left);
            left = right;
        } else {
            tParseNode* node = newParseNode();
            node->Child[0] = left;
            node->Child[1] = right;
            node->Type = kNodeOr;
            left = node;
        }
    }
    return left;
}

// and-expression := compare-expression { "&&" compare-expression }
// Constant operands are folded: a false constant makes the result 0, a true one drops out.
cInputMapParser::tParseNode* cInputMapParser::parseAnd()
{
    tParseNode* left = parseCompare();
    if (!left) {
        return 0;
    }

    bool alwaysFalse = false;
    if (left->Type == kNodeConstant && left->Value == 0.0f) {
        alwaysFalse = true;
    }

    while (CurrentToken == kTokenAnd) {
        readToken();
        tParseNode* right = parseCompare();
        if (!right) {
            freeParseNode(left);
            return 0;
        }

        if (alwaysFalse) {
            freeParseNode(right);
        } else if (right->Type == kNodeConstant) {
            if (right->Value == 0.0f) {
                freeParseNode(left);
                left = right;
                alwaysFalse = true;
            } else {
                freeParseNode(right);
                if (left->Type == kNodeConstant) {
                    left->Value = 1.0f;
                }
            }
        } else if (left->Type == kNodeConstant) {
            freeParseNode(left);
            left = right;
        } else {
            tParseNode* node = newParseNode();
            node->Child[0] = left;
            node->Child[1] = right;
            node->Type = kNodeAnd;
            left = node;
        }
    }
    return left;
}

// compare-expression := sum-expression { ("<" | "<=" | ">=" | ">" | "==" | "!=") sum-expression }
// Comparing two constants gives the constant 1 or 0.
cInputMapParser::tParseNode* cInputMapParser::parseCompare()
{
    tParseNode* left = parseSum();
    if (!left) {
        return 0;
    }

    for (;;) {
        int op;
        switch (CurrentToken) {
        case kTokenLS:
            op = kNodeLS;
            break;
        case kTokenLE:
            op = kNodeLE;
            break;
        case kTokenGE:
            op = kNodeGE;
            break;
        case kTokenGR:
            op = kNodeGR;
            break;
        case kTokenEQ:
            op = kNodeEQ;
            break;
        case kTokenNE:
            op = kNodeNE;
            break;
        default:
            return left;
        }

        readToken();
        tParseNode* right = parseSum();
        if (!right) {
            freeParseNode(left);
            return 0;
        }

        if (left->Type == kNodeConstant && right->Type == kNodeConstant) {
            switch (op) {
            case kNodeLS:
                left->Value = (left->Value < right->Value) ? 1.0f : 0.0f;
                break;
            case kNodeLE:
                left->Value = (left->Value <= right->Value) ? 1.0f : 0.0f;
                break;
            case kNodeGE:
                left->Value = (left->Value >= right->Value) ? 1.0f : 0.0f;
                break;
            case kNodeGR:
                left->Value = (left->Value > right->Value) ? 1.0f : 0.0f;
                break;
            case kNodeEQ:
                left->Value = (left->Value == right->Value) ? 1.0f : 0.0f;
                break;
            case kNodeNE:
                left->Value = (left->Value != right->Value) ? 1.0f : 0.0f;
                break;
            }
            freeParseNode(right);
        } else {
            tParseNode* node = newParseNode();
            node->Child[0] = left;
            node->Type = op;
            node->Child[1] = right;
            left = node;
        }
    }
}

// sum-expression := product-expression { ("+" | "-") product-expression }
// Constants are collected into one running constant node.
cInputMapParser::tParseNode* cInputMapParser::parseSum()
{
    tParseNode* left = parseProduct();
    if (!left) {
        return 0;
    }

    int op;
    tParseNode* constant = (left->Type == kNodeConstant) ? left : 0;

    for (;;) {
        switch (CurrentToken) {
        case kTokenPlus:
            op = kNodeAdd;
            break;
        case kTokenMinus:
            op = kNodeSub;
            break;
        default:
            return left;
        }

        readToken();
        tParseNode* right = parseProduct();
        if (!right) {
            freeParseNode(left);
            return 0;
        }

        if (right->Type == kNodeConstant) {
            if (constant) {
                switch (op) {
                case kNodeAdd:
                    constant->Value += right->Value;
                    break;
                case kNodeSub:
                    constant->Value -= right->Value;
                    break;
                }
                freeParseNode(right);
            } else {
                // The first constant becomes the running constant; "x - c" is stored as "x + -c".
                constant = right;
                if (op == kNodeSub) {
                    right->Value = -right->Value;
                }
                tParseNode* node = newParseNode();
                node->Child[0] = left;
                node->Type = kNodeAdd;
                node->Child[1] = right;
                left = node;
            }
        } else {
            tParseNode* node = newParseNode();
            node->Child[0] = left;
            node->Type = op;
            node->Child[1] = right;
            left = node;
        }
    }
}

// product-expression := term { ("*" | "/") term }
// Constants are collected into one running constant node.
cInputMapParser::tParseNode* cInputMapParser::parseProduct()
{
    tParseNode* left = parseTerm();
    if (!left) {
        return 0;
    }

    int op;
    tParseNode* constant = (left->Type == kNodeConstant) ? left : 0;

    for (;;) {
        switch (CurrentToken) {
        case kTokenMul:
            op = kNodeMul;
            break;
        case kTokenDiv:
            op = kNodeDiv;
            break;
        default:
            return left;
        }

        readToken();
        tParseNode* right = parseTerm();
        if (!right) {
            freeParseNode(left);
            return 0;
        }

        if (right->Type == kNodeConstant) {
            if (constant) {
                switch (op) {
                case kNodeMul:
                    constant->Value *= right->Value;
                    break;
                case kNodeDiv:
                    constant->Value /= right->Value;
                    break;
                }
                freeParseNode(right);
            } else {
                // The first constant becomes the running constant; "x / c" is stored as "x * (1 / c)".
                constant = right;
                if (op == kNodeDiv) {
                    right->Value = 1.0f / right->Value;
                }
                tParseNode* node = newParseNode();
                node->Child[0] = left;
                node->Type = kNodeMul;
                node->Child[1] = right;
                left = node;
            }
        } else {
            tParseNode* node = newParseNode();
            node->Child[0] = left;
            node->Type = op;
            node->Child[1] = right;
            left = node;
        }
    }
}

// term := button["." modifier] | config | identifier["." modifier] | constant
//       | ("+" | "-" | "!") term | "(" expression ")" | function "(" arguments ")"
cInputMapParser::tParseNode* cInputMapParser::parseTerm()
{
    tParseNode* node;

    // The unary plus loops back to the token switch (retail's control flow).
again:
    switch (CurrentToken) {
    case kTokenIdent: {
        const char* name = TokenText;

        int button = lookupButtonName(name);
        if (button >= 0) {
            readToken();
            int modifier = kButtonModifier_Default;
            if (CurrentToken == kTokenPeriod) {
                readToken();
                if (CurrentToken != kTokenIdent) {
                    error("Expected modifier after button.");
                    return 0;
                }
                modifier = lookupModifierName(name);
                if (modifier == kButtonModifier_Num) {
                    error("Illegal modifier on button: %s.", name);
                    return 0;
                }
                readToken();
            }
            node = newParseNode();
            node->Type = kNodeButton;
            node->Input.Index = button;
            node->Input.Modifier = modifier;
            return node;
        }

        int config = lookupConfigName(name);
        if (config >= 0) {
            readToken();
            node = newParseNode();
            node->Type = kNodeConfig;
            node->Input.Index = config;
            return node;
        }

        tIdentifier* identifier = lookupIdentifierName(name);
        if (identifier) {
            readToken();
            if (identifier == CurrentIdentifier) {
                error("Recursive identifier definition.");
                return 0;
            }

            int modifier = kButtonModifier_Default;
            if (CurrentToken == kTokenPeriod) {
                readToken();
                if (CurrentToken != kTokenIdent) {
                    error("Expected modifier after button.");
                    return 0;
                }
                modifier = lookupModifierName(name);
                if (modifier == kButtonModifier_Num) {
                    error("Illegal modifier on reference: %s.", name);
                    return 0;
                }
                readToken();
            }

            // A reference to a constant is replaced by a copy of the constant.
            int type = identifier->Expression->Type;
            if (type == kNodeConstant) {
                node = newParseNode();
                node->Type = type;
                node->Value = identifier->Expression->Value;
                return node;
            }
            node = newParseNode();
            node->Type = kNodeReference;
            node->Ref.Identifier = identifier;
            node->Ref.Modifier = modifier;
            return node;
        }
        error("Unexpected identifier: '%s'", name);
        return 0;
    }

    case kTokenConstant: {
        node = newParseNode();
        node->Type = kNodeConstant;
        node->Value = TokenValue;
        readToken();
        return node;
    }

    case kTokenPlus:
        readToken();
        goto again;

    case kTokenMinus: {
        readToken();
        tParseNode* term = parseTerm();
        if (!term) {
            return 0;
        }
        if (term->Type == kNodeConstant) {
            term->Value = -term->Value;
            return term;
        }
        node = newParseNode();
        node->Type = kNodeNeg;
        node->Child[0] = term;
        return node;
    }

    case kTokenNot: {
        readToken();
        tParseNode* term = parseTerm();
        if (!term) {
            return 0;
        }
        if (term->Type == kNodeConstant) {
            term->Value = (term->Value == 0.0f) ? 1.0f : 0.0f;
            return term;
        }
        node = newParseNode();
        node->Type = kNodeNot;
        node->Child[0] = term;
        return node;
    }

    case kTokenOpenBracket: {
        readToken();
        node = parseExpression();
        if (CurrentToken != kTokenCloseBracket) {
            error("Expected ')' in expression");
            freeParseNode(node);
            return 0;
        }
        readToken();
        return node;
    }

    case kTokenMax:
        readToken();
        return parseBinaryFunc(kNodeMax);
    case kTokenMin:
        readToken();
        return parseBinaryFunc(kNodeMin);
    case kTokenPow:
        readToken();
        return parseBinaryFunc(kNodePow);
    case kTokenAtan2:
        readToken();
        return parseBinaryFunc(kNodeAtan2);
    case kTokenAtan:
        readToken();
        return parseUnaryFunc(kNodeAtan);
    case kTokenSin:
        readToken();
        return parseUnaryFunc(kNodeSin);
    case kTokenCos:
        readToken();
        return parseUnaryFunc(kNodeCos);
    case kTokenExp:
        readToken();
        return parseUnaryFunc(kNodeExp);
    case kTokenLog:
        readToken();
        return parseUnaryFunc(kNodeLog);
    case kTokenFloor:
        readToken();
        return parseUnaryFunc(kNodeFloor);
    case kTokenCeil:
        readToken();
        return parseUnaryFunc(kNodeCeil);
    case kTokenAbs:
        readToken();
        return parseUnaryFunc(kNodeAbs);
    case kTokenSqrt:
        readToken();
        return parseUnaryFunc(kNodeSqrt);
    case kTokenMinRadian:
        readToken();
        return parseUnaryFunc(kNodeMinRadian);

    default:
        error("Expected term in expression");
        return 0;
    }
}

// binary-function := name "(" expression "," expression ")"   (the name has already been read)
// Constant arguments are evaluated at parse time; min and max use the g++ <? and >? operators.
cInputMapParser::tParseNode* cInputMapParser::parseBinaryFunc(eNodeType type)
{
    if (CurrentToken != kTokenOpenBracket) {
        error("Expected '(' in expression");
        return 0;
    }
    readToken();

    tParseNode* a = parseExpression();
    if (!a) {
        return 0;
    }
    if (CurrentToken != kTokenComma) {
        error("Expected ',' in expression");
        freeParseNode(a);
        return 0;
    }
    readToken();

    tParseNode* b = parseExpression();
    if (!b) {
        return 0;
    }
    if (CurrentToken != kTokenCloseBracket) {
        error("Expected ')' in expression");
        freeParseNode(a);
        freeParseNode(b);
        return 0;
    }
    readToken();

    if (a->Type == kNodeConstant && b->Type == kNodeConstant) {
        switch (type) {
        case kNodeMin:
            a->Value = ps2_min(b->Value, a->Value);
            break;
        case kNodeMax:
            a->Value = ps2_max(b->Value, a->Value);
            break;
        case kNodePow:
            a->Value = EA::Math::fPow(a->Value, b->Value);
            break;
        case kNodeAtan2:
            a->Value = EA::Math::fATan2(a->Value, b->Value);
            break;
        }
        freeParseNode(b);
        return a;
    }

    tParseNode* node = newParseNode();
    node->Type = type;
    node->Child[0] = a;
    node->Child[1] = b;
    return node;
}

// unary-function := name "(" expression ")"   (the name has already been read)
// A constant argument is evaluated at parse time.
cInputMapParser::tParseNode* cInputMapParser::parseUnaryFunc(eNodeType type)
{
    if (CurrentToken != kTokenOpenBracket) {
        error("Expected '(' in expression");
        return 0;
    }
    readToken();

    tParseNode* arg = parseExpression();
    if (!arg) {
        return 0;
    }
    if (CurrentToken != kTokenCloseBracket) {
        error("Expected ')' in expression");
        freeParseNode(arg);
        return 0;
    }
    readToken();

    if (arg->Type == kNodeConstant) {
        switch (type) {
        case kNodeAtan:
            arg->Value = EA::Math::fATan(arg->Value);
            break;
        case kNodeSin:
            arg->Value = EA::Math::fSin(arg->Value);
            break;
        case kNodeCos:
            arg->Value = EA::Math::fCos(arg->Value);
            break;
        case kNodeExp:
            arg->Value = EA::Math::fExp(arg->Value);
            break;
        case kNodeLog:
            arg->Value = EA::Math::fLog(arg->Value);
            break;
        case kNodeFloor:
            arg->Value = EA::Math::fFloor(arg->Value);
            break;
        case kNodeCeil:
            arg->Value = EA::Math::fCeil(arg->Value);
            break;
        case kNodeAbs:
            arg->Value = EA::Math::fAbs(arg->Value);
            break;
        case kNodeSqrt:
            arg->Value = EA::Math::fSqrt(arg->Value);
            break;
        case kNodeMinRadian:
            arg->Value = minradian(arg->Value);
            break;
        }
        return arg;
    }

    tParseNode* node = newParseNode();
    node->Type = type;
    node->Child[0] = arg;
    return node;
}

// Compiles the named expression into op codes, ending with kInputOpCodeEnd.
// Returns the number of op codes written, or -1 on an error.
int cInputMapParser::compileStatement(const char* name, tInputOpCode* code, int maxCodes, eButtonModifiers modifier)
{
    tIdentifier* identifier = lookupIdentifierName(name);
    if (!identifier) {
        error("unknown identifier '%s'\n", name);
        return -1;
    }

    int reg = 0;
    int count = compileParseNode(identifier->Expression, reg, code, maxCodes, modifier);
    maxCodes -= count;
    code += count;

    if (maxCodes <= 0) {
        error("opcode buffer overflow");
        return -1;
    }

    code->Base.opcode = kInputOpCodeEnd;
    code->Base.pad = 0;
    return count + 1;
}

// Compiles one expression node into op codes. The value ends up in reg: if reg is -1 on entry, a button or
// config node just sets reg to its own register and writes nothing. Returns the number of op codes, or -1.
int cInputMapParser::compileParseNode(tParseNode* node, int& reg, tInputOpCode* code, int maxCodes,
                                      eButtonModifiers modifier)
{
    switch (node->Type) {
    case kNodeConstant:
        getOutputRegister(reg);
        if (reg < 0) {
            error("failed to allocate temporary register");
            return -1;
        }
        if (maxCodes < 2) {
            error("opcode buffer overflow");
            return -1;
        }
        code[0].Load.opcode = kInputOpCodeLoad;
        code[0].Load.dest = reg;
        code[0].Load.pad = 0;
        code[1].Float.value = node->Value;
        return 2;

    case kNodeReference:
        if (node->Ref.Modifier != kButtonModifier_Default) {
            modifier = (eButtonModifiers)node->Ref.Modifier;
        }
        return compileParseNode(node->Ref.Identifier->Expression, reg, code, maxCodes, modifier);

    case kNodeButton: {
        int input = buttonToRegister(node->Input.Index,
                                     node->Input.Modifier == kButtonModifier_Default ? modifier : node->Input.Modifier);
        if (reg == -1) {
            reg = input;
            return 0;
        }
        if (maxCodes <= 0) {
            error("opcode buffer overflow");
            return -1;
        }
        code->Unary.opcode = kInputOpCodeMove;
        code->Unary.dest = reg;
        code->Unary.operand = input;
        code->Unary.pad = 0;
        return 1;
    }

    case kNodeConfig:
        if (reg == -1) {
            reg = configToRegister(node->Input.Index);
            return 0;
        }
        if (maxCodes <= 0) {
            error("opcode buffer overflow");
            return -1;
        }
        code->Unary.opcode = kInputOpCodeMove;
        code->Unary.dest = reg;
        code->Unary.operand = configToRegister(node->Input.Index);
        code->Unary.pad = 0;
        return 1;

    case kNodeSelection: {
        // condition ? a : b  ->  cond; BranchFalse cond, +A; a; Branch +B; b
        int condition = -1;
        int countCond = compileParseNode(node->Child[0], condition, code, maxCodes, modifier);
        if (countCond < 0) {
            return -1;
        }
        code += countCond;
        maxCodes -= countCond;
        if (maxCodes <= 0) {
            error("opcode buffer overflow");
            return -1;
        }
        code->Branch.opcode = kInputOpCodeBranchFalse;
        code->Branch.operand = condition;
        freeOutputRegister(condition);
        maxCodes--;

        int countTrue = compileParseNode(node->Child[1], reg, code + 1, maxCodes, modifier);
        if (countTrue < 0) {
            return -1;
        }
        if (countTrue + 1 > 0xFFFF) {
            error("branch offset overflow");
            return -1;
        }
        code->Branch.offset = countTrue + 1;
        code += countTrue + 1;
        maxCodes -= countTrue;
        if (maxCodes <= 0) {
            error("opcode buffer overflow");
            return -1;
        }
        code->Branch.opcode = kInputOpCodeBranch;
        code->Branch.operand = 0;

        int countFalse = compileParseNode(node->Child[2], reg, code + 1, maxCodes - 1, modifier);
        if (countFalse < 0) {
            return -1;
        }
        if (countFalse > 0xFFFF) {
            error("branch offset overflow");
            return -1;
        }
        code->Branch.offset = countFalse;
        return countCond + countTrue + countFalse + 2;
    }

    case kNodeOr:    return compileBinaryNode(node, reg, code, maxCodes, kInputOpCodeOr, modifier);
    case kNodeAnd:   return compileBinaryNode(node, reg, code, maxCodes, kInputOpCodeAnd, modifier);
    case kNodeGR:    return compileBinaryNode(node, reg, code, maxCodes, kInputOpCodeGR, modifier);
    case kNodeGE:    return compileBinaryNode(node, reg, code, maxCodes, kInputOpCodeGE, modifier);
    case kNodeLS:    return compileBinaryNode(node, reg, code, maxCodes, kInputOpCodeLS, modifier);
    case kNodeLE:    return compileBinaryNode(node, reg, code, maxCodes, kInputOpCodeLE, modifier);
    case kNodeEQ:    return compileBinaryNode(node, reg, code, maxCodes, kInputOpCodeEQ, modifier);
    case kNodeNE:    return compileBinaryNode(node, reg, code, maxCodes, kInputOpCodeNE, modifier);
    case kNodeAdd:   return compileBinaryNode(node, reg, code, maxCodes, kInputOpCodeAdd, modifier);
    case kNodeSub:   return compileBinaryNode(node, reg, code, maxCodes, kInputOpCodeSub, modifier);
    case kNodeMul:   return compileBinaryNode(node, reg, code, maxCodes, kInputOpCodeMul, modifier);
    case kNodeDiv:   return compileBinaryNode(node, reg, code, maxCodes, kInputOpCodeDiv, modifier);
    case kNodeMax:   return compileBinaryNode(node, reg, code, maxCodes, kInputOpCodeMax, modifier);
    case kNodeMin:   return compileBinaryNode(node, reg, code, maxCodes, kInputOpCodeMin, modifier);
    case kNodePow:   return compileBinaryNode(node, reg, code, maxCodes, kInputOpCodePow, modifier);
    case kNodeAtan2: return compileBinaryNode(node, reg, code, maxCodes, kInputOpCodeAtan2, modifier);

    case kNodeAtan:      return compileUnaryNode(node, reg, code, maxCodes, kInputOpCodeAtan, modifier);
    case kNodeSin:       return compileUnaryNode(node, reg, code, maxCodes, kInputOpCodeSin, modifier);
    case kNodeCos:       return compileUnaryNode(node, reg, code, maxCodes, kInputOpCodeCos, modifier);
    case kNodeExp:       return compileUnaryNode(node, reg, code, maxCodes, kInputOpCodeExp, modifier);
    case kNodeLog:       return compileUnaryNode(node, reg, code, maxCodes, kInputOpCodeLog, modifier);
    case kNodeFloor:     return compileUnaryNode(node, reg, code, maxCodes, kInputOpCodeFloor, modifier);
    case kNodeCeil:      return compileUnaryNode(node, reg, code, maxCodes, kInputOpCodeCeil, modifier);
    case kNodeAbs:       return compileUnaryNode(node, reg, code, maxCodes, kInputOpCodeAbs, modifier);
    case kNodeSqrt:      return compileUnaryNode(node, reg, code, maxCodes, kInputOpCodeSqrt, modifier);
    case kNodeMinRadian: return compileUnaryNode(node, reg, code, maxCodes, kInputOpCodeMinRadian, modifier);
    case kNodeNeg:       return compileUnaryNode(node, reg, code, maxCodes, kInputOpCodeNeg, modifier);
    case kNodeNot:       return compileUnaryNode(node, reg, code, maxCodes, kInputOpCodeNot, modifier);
    }
    return -1;
}

// Compiles node's two operands, then one op code: reg = op(operand1, operand2).
// Returns the number of op codes, or -1.
int cInputMapParser::compileBinaryNode(tParseNode* node, int& reg, tInputOpCode* code, int maxCodes, eInputOpCodes op,
                                       eButtonModifiers modifier)
{
    int operand1 = -1;
    int count1 = compileParseNode(node->Child[0], operand1, code, maxCodes, modifier);
    if (count1 < 0) {
        return -1;
    }
    code += count1;
    maxCodes -= count1;

    int operand2 = -1;
    int count2 = compileParseNode(node->Child[1], operand2, code, maxCodes, modifier);
    if (count2 < 0) {
        return -1;
    }
    code += count2;
    maxCodes -= count2;

    freeOutputRegister(operand2);
    freeOutputRegister(operand1);
    getOutputRegister(reg);
    if (reg < 0) {
        error("failed to allocate temporary register");
        return -1;
    }
    if (maxCodes <= 0) {
        error("opcode buffer overflow");
        return -1;
    }

    code->Binary.opcode = op;
    code->Binary.dest = reg;
    code->Binary.operand1 = operand1;
    code->Binary.operand2 = operand2;
    return count1 + count2 + 1;
}

// Compiles node's operand, then one op code: reg = op(operand). Returns the number of op codes, or -1.
int cInputMapParser::compileUnaryNode(tParseNode* node, int& reg, tInputOpCode* code, int maxCodes, eInputOpCodes op,
                                      eButtonModifiers modifier)
{
    int operand = -1;
    int count = compileParseNode(node->Child[0], operand, code, maxCodes, modifier);
    if (count < 0) {
        return -1;
    }
    code += count;
    maxCodes -= count;

    freeOutputRegister(operand);
    getOutputRegister(reg);
    if (reg < 0) {
        error("failed to allocate temporary register");
        return -1;
    }
    if (maxCodes <= 0) {
        error("opcode buffer overflow");
        return -1;
    }

    code->Unary.opcode = op;
    code->Unary.dest = reg;
    code->Unary.operand = operand;
    code->Unary.pad = 0;
    return count + 1;
}

cInputExec::cInputExec()
{
    DefaultButtonModifier = kButtonModifier_Value;
}

float cInputExec::getRegister(int reg)
{
    if (reg >= 0 && reg < 64) {
        return Temp[reg];
    }
    if (reg >= 64 && reg < 96) {
        return getConfig(reg - 64);
    }

    int button = reg - 96;
    if (button >= 0 && button < 924) {
        return getButton(button / 6, (eButtonModifiers)(button % 6));
    }
    return 0.0f;
}

float& cInputExec::getTempReg(int reg)
{
    return Temp[reg];
}

float cInputExec::getButton(int button, eButtonModifiers modifier)
{
    switch (modifier) {
    case kButtonModifier_Value:
        return Pad->getButtonValue(button);
    case kButtonModifier_Held:
        return Pad->isButtonHeld(button);
    case kButtonModifier_Pressed:
        return Pad->isButtonPressed(button);
    case kButtonModifier_Released:
        return Pad->isButtonReleased(button);
    case kButtonModifier_Repeat:
        return Pad->isButtonRepeated(button);
    case kButtonModifier_Default:
        return getButton(button, DefaultButtonModifier);
    }
    return 0.0f;
}

// Config register 0 is always 0.
float cInputExec::getConfig(int config)
{
    if (config == 0) {
        return 0.0f;
    }
    return Config[config];
}

// Runs compiled op codes against pad until kInputOpCodeEnd. The result is left in temporary register 0.
float cInputExec::execute(cInputPad* pad, tInputOpCode* code)
{
    int pc = 0;
    bool done = false;
    Pad = pad;

    while (!done) {
        tInputOpCode* op = &code[pc++];
        switch (op->Base.opcode) {
        case kInputOpCodeLoad:
            getTempReg(op->Load.dest) = code[pc++].Float.value;
            break;
        case kInputOpCodeMove:
            getTempReg(op->Unary.dest) = getRegister(op->Unary.operand);
            break;
        case kInputOpCodeBranchFalse:
            if (getRegister(op->Branch.operand) != 0.0f) {
                break;
            }
            // fall through
        case kInputOpCodeBranch:
            pc += op->Branch.offset;
            break;
        case kInputOpCodeOr:
            getTempReg(op->Binary.dest) =
                getRegister(op->Binary.operand1) != 0.0f || getRegister(op->Binary.operand2) != 0.0f;
            break;
        case kInputOpCodeAnd:
            getTempReg(op->Binary.dest) =
                getRegister(op->Binary.operand1) != 0.0f && getRegister(op->Binary.operand2) != 0.0f;
            break;
        case kInputOpCodeGR:
            getTempReg(op->Binary.dest) = getRegister(op->Binary.operand1) > getRegister(op->Binary.operand2);
            break;
        case kInputOpCodeGE:
            getTempReg(op->Binary.dest) = getRegister(op->Binary.operand1) >= getRegister(op->Binary.operand2);
            break;
        case kInputOpCodeLS:
            getTempReg(op->Binary.dest) = getRegister(op->Binary.operand1) < getRegister(op->Binary.operand2);
            break;
        case kInputOpCodeLE:
            getTempReg(op->Binary.dest) = getRegister(op->Binary.operand1) <= getRegister(op->Binary.operand2);
            break;
        case kInputOpCodeEQ:
            getTempReg(op->Binary.dest) = getRegister(op->Binary.operand1) == getRegister(op->Binary.operand2);
            break;
        case kInputOpCodeNE:
            getTempReg(op->Binary.dest) = getRegister(op->Binary.operand1) != getRegister(op->Binary.operand2);
            break;
        case kInputOpCodeAdd:
            getTempReg(op->Binary.dest) = getRegister(op->Binary.operand1) + getRegister(op->Binary.operand2);
            break;
        case kInputOpCodeSub:
            getTempReg(op->Binary.dest) = getRegister(op->Binary.operand1) - getRegister(op->Binary.operand2);
            break;
        case kInputOpCodeMul:
            getTempReg(op->Binary.dest) = getRegister(op->Binary.operand1) * getRegister(op->Binary.operand2);
            break;
        case kInputOpCodeDiv:
            getTempReg(op->Binary.dest) = getRegister(op->Binary.operand1) / getRegister(op->Binary.operand2);
            break;
        case kInputOpCodeMax:
            getTempReg(op->Binary.dest) = getRegister(op->Binary.operand1) > getRegister(op->Binary.operand2)
                                              ? getRegister(op->Binary.operand1)
                                              : getRegister(op->Binary.operand2);
            break;
        case kInputOpCodeMin:
            getTempReg(op->Binary.dest) = getRegister(op->Binary.operand1) < getRegister(op->Binary.operand2)
                                              ? getRegister(op->Binary.operand1)
                                              : getRegister(op->Binary.operand2);
            break;
        case kInputOpCodePow:
            getTempReg(op->Binary.dest) =
                EA::Math::fPow(getRegister(op->Binary.operand1), getRegister(op->Binary.operand2));
            break;
        case kInputOpCodeAtan2:
            getTempReg(op->Binary.dest) =
                EA::Math::fATan2(getRegister(op->Binary.operand1), getRegister(op->Binary.operand2));
            break;
        case kInputOpCodeAtan:
            getTempReg(op->Unary.dest) = EA::Math::fATan(getRegister(op->Unary.operand));
            break;
        case kInputOpCodeSin:
            getTempReg(op->Unary.dest) = EA::Math::fSin(getRegister(op->Unary.operand));
            break;
        case kInputOpCodeCos:
            getTempReg(op->Unary.dest) = EA::Math::fCos(getRegister(op->Unary.operand));
            break;
        case kInputOpCodeExp:
            getTempReg(op->Unary.dest) = EA::Math::fExp(getRegister(op->Unary.operand));
            break;
        case kInputOpCodeLog:
            getTempReg(op->Unary.dest) = EA::Math::fLog(getRegister(op->Unary.operand));
            break;
        case kInputOpCodeFloor:
            getTempReg(op->Unary.dest) = EA::Math::fFloor(getRegister(op->Unary.operand));
            break;
        case kInputOpCodeCeil:
            getTempReg(op->Unary.dest) = EA::Math::fCeil(getRegister(op->Unary.operand));
            break;
        case kInputOpCodeAbs:
            getTempReg(op->Unary.dest) = EA::Math::fAbs(getRegister(op->Unary.operand));
            break;
        case kInputOpCodeSqrt:
            getTempReg(op->Unary.dest) = EA::Math::fSqrt(getRegister(op->Unary.operand));
            break;
        case kInputOpCodeMinRadian:
            getTempReg(op->Unary.dest) = minradian(getRegister(op->Unary.operand));
            break;
        case kInputOpCodeNeg:
            getTempReg(op->Unary.dest) = -getRegister(op->Unary.operand);
            break;
        case kInputOpCodeNot:
            getTempReg(op->Unary.dest) = getRegister(op->Unary.operand) == 0.0f;
            break;
        case kInputOpCodeEnd:
            done = true;
            break;
        }
    }
    return getRegister(0);
}

// The preprocessor's own character classes (the PSP build has them as isspace(int) and isalpha(int) in this
// file; renamed here because they clash with the C library's). A newline isn't white space here: it ends a line.
static inline bool ppIsSpace(int c)
{
    bool space = false;
    if (c == ' ' || c == '\t' || c == '\r') {
        space = true;
    }
    return space;
}

static inline bool ppIsAlpha(int c)
{
    bool alpha = false;
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
        alpha = true;
    }
    return alpha;
}

// Preprocesses fileName (and everything it includes) into one buffer. Returns a copy of the output and
// stores its length in *size.
char* cInputPreProcessor::loadFileSize(const char* fileName, const char* text, int length, int* size)
{
    char path[128];
    char name[32];

    OutputTop = 0;
    Text = text;
    TextLen = length;
    OutputLen = 0x800;
    OutputBuf = new char[0x800];

    const char* slash = strrchr(fileName, '/');
    if (slash) {
        slash++;
        int pathLength = slash - fileName;
        strncpy(path, fileName, pathLength);
        path[pathLength] = '\0';
        strcpy(name, slash);
    } else {
        path[0] = '\0';
        strcpy(name, fileName);
    }
    readFile(path, name);

    char* data = new char[OutputTop];
    memcpy(data, OutputBuf, OutputTop);
    delete[] OutputBuf;
    *size = OutputTop;
    return data;
}

void cInputPreProcessor::readFile(const char* path, const char* name)
{
    char fileName[160];
    tInputSource source;

    sprintf(fileName, "%s%s", path, name);
    source.DataLen = Text ? TextLen : 0; // ONLINE: the file is read outside
    char* data = new char[source.DataLen + 1];
    memcpy(data, Text ? Text : "", source.DataLen);
    data[source.DataLen] = 0;
    source.Data = data;
    Text = 0; // nothing is included
    source.ReadPtr = source.Data;
    source.LineNumber = 1;
    readChar(source);
    writeTagLine(source.LineNumber, fileName);
    while (copyLine(source, path, name)) {
    }
    delete[] source.Data;
}

// Copies one line to the output, handling a # command or a comment at its start.
// Returns false at the end of the source.
bool cInputPreProcessor::copyLine(tInputSource& source, const char* path, const char* name)
{
    while (ppIsSpace(CurrentChar)) {
        writeChar(CurrentChar);
        readChar(source);
        if (CurrentChar < 0) {
            return false;
        }
    }

    int c = CurrentChar;
    if (c == '#') {
        readChar(source);
        readCmdLine(source, path, name);
        return CurrentChar >= 0;
    }

    if (c == '/') {
        readChar(source);
        if (CurrentChar == '/') {
            skipCppComment(source, path, name);
            return CurrentChar >= 0;
        }
        if (CurrentChar == '*') {
            readChar(source);
            skipCComment(source, path, name);
            return CurrentChar >= 0;
        }
        writeChar('/');
    }

    while (CurrentChar >= 0) {
        writeChar(CurrentChar);
        if (CurrentChar == '\n') {
            source.LineNumber++;
            readChar(source);
            break;
        }
        readChar(source);
    }
    return CurrentChar >= 0;
}

void cInputPreProcessor::writeString(const char* string)
{
    while (*string) {
        writeChar(*string++);
    }
}

void cInputPreProcessor::writeChar(char c)
{
    if (OutputTop == OutputLen) {
        // Grow by half, or by at least 1KB.
        int newLength = OutputTop + 0x400;
        if (newLength < OutputTop * 3 / 2) {
            newLength = OutputTop * 3 / 2;
        }
        char* newBuf = new char[newLength];
        memcpy(newBuf, OutputBuf, OutputLen);
        delete[] OutputBuf;
        OutputBuf = newBuf;
        OutputLen = newLength;
    }
    OutputBuf[OutputTop++] = c;
}

// Writes a line marker so errors can be reported against the original file and line.
void cInputPreProcessor::writeTagLine(int line, const char* file)
{
    char text[176];

    sprintf(text, "# %d \"%s\"\n", line, file);
    writeString(text);
}

void cInputPreProcessor::readChar(tInputSource& source)
{
    if (source.ReadPtr == source.Data + source.DataLen) {
        CurrentChar = -1;
    } else {
        CurrentChar = (unsigned char)*source.ReadPtr++;
    }
}

// Skips a /* */ comment (the opening /* has been read). Newlines are kept so line numbers stay right;
// a comment within one line becomes a space.
void cInputPreProcessor::skipCComment(tInputSource& source, const char* path, const char* name)
{
    bool singleLine = true;

    for (;;) {
        if (CurrentChar == '\n') {
            source.LineNumber++;
            singleLine = false;
            writeChar(CurrentChar);
            readChar(source);
        } else if (CurrentChar == '*') {
            readChar(source);
            if (CurrentChar == '/') {
                readChar(source);
                if (singleLine) {
                    writeChar(' ');
                }
                return;
            }
        } else if (CurrentChar < 0) {
            error(source, path, name, "unexpected EOF in comment");
            return;
        } else {
            readChar(source);
        }
    }
}

// Skips a // comment up to and including the end of the line (the newline is kept).
void cInputPreProcessor::skipCppComment(tInputSource& source, const char* path, const char* name)
{
    while (true) {
        if (CurrentChar == '\n') {
            source.LineNumber++;
            writeChar(CurrentChar);
            readChar(source);
            return;
        }
        if (CurrentChar >= 0) {
            readChar(source);
        } else {
            break;
        }
    }
    error(source, path, name, "unexpected EOF in comment");
}

void cInputPreProcessor::skipToEOL(tInputSource& source)
{
    do {
        if (CurrentChar < 0) {
            return;
        }
        readChar(source);
    } while (CurrentChar != '\n');

    // Step past the newline.
    readChar(source);
    source.LineNumber++;
}

// Handles a # line (the # has been read). The only command is: #include "file", which is read in place
// relative to path, followed by a line tag to return to this file.
void cInputPreProcessor::readCmdLine(tInputSource& source, const char* path, const char* name)
{
    char command[16];
    char fileName[160];
    char returnName[160];

    while (ppIsSpace(CurrentChar)) {
        readChar(source);
    }
    if (CurrentChar <= 0) {
        error(source, path, name, "unexpected EOF in pre-processor command");
        return;
    }

    char* p = command;
    while (ppIsAlpha(CurrentChar)) {
        *p++ = CurrentChar;
        readChar(source);
        if (p - command >= 15) {
            break;
        }
    }
    *p = '\0';

    if (strcmp(command, "include") == 0) {
        while (ppIsSpace(CurrentChar)) {
            readChar(source);
        }
        if (CurrentChar != '"') {
            error(source, path, name, "illegal 'include' directive");
            skipToEOL(source);
            return;
        }
        readChar(source);

        int length = 0;
        while (CurrentChar != '"') {
            if (CurrentChar < 0 || CurrentChar == '\n') {
                error(source, path, name, "illegal 'include' directive");
                skipToEOL(source);
                return;
            }
            fileName[length++] = CurrentChar;
            readChar(source);
        }
        fileName[length] = '\0';
        readChar(source);

        while (ppIsSpace(CurrentChar)) {
            readChar(source);
        }
        if (CurrentChar >= 0 && CurrentChar != '\n') {
            error(source, path, name, "illegal 'include' directive");
            skipToEOL(source);
            return;
        }
        if (CurrentChar == '\n') {
            source.LineNumber++;
        }

        readFile(path, fileName);
        sprintf(returnName, "%s%s", path, name);
        writeTagLine(source.LineNumber, returnName);
        readChar(source);
    } else {
        error(source, path, name, "illegal pre-processor directive");
        skipToEOL(source);
    }
}

// Reports a preprocessor error; empty in the release build.
void cInputPreProcessor::error(tInputSource& source, const char* path, const char* name, const char* message)
{
}

} // namespace ssx::online::ssx3::game
