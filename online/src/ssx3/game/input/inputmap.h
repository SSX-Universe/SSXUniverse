// Copied from SSX 3 (the decomp's src/input/inputmap.h).
#ifndef INPUT_INPUTMAP_H
#define INPUT_INPUTMAP_H

#include "common.h"
#include "input/inputparse.h"

namespace ssx::online::ssx3::game {

class cInputMapParser;
class cInputPad;
union tInputOpCode;

// Maps pad input to game actions through compiled expressions. Layout from the PSP debug info. Size 0x18.
class cInputMap : public cZeroed {
public:
    bool getState(cInputPad* pad, int state); // PSP name; bool like cFEInput::isStart, which passes it on
    void init(int maxMaps);
    void loadMapFile(const char* file, int length);
    void purgeMapFile();
    void compileMap(int map, const char* code);
    float getValue(cInputPad* pad, int state);
    void purge(); // frees the map table and the op code buffer
    // getValue with a button modifier and eight config values (Config[1-8]) for the expression
    float getValue(cInputPad* pad, int state, eButtonModifiers modifier, float c1, float c2, float c3,
                        float c4, float c5, float c6, float c7, float c8);
    // getValue compared with 0.0 (unnamed; devvy: getState1).
    bool getState(cInputPad* pad, int state, eButtonModifiers modifier, float c1, float c2, float c3, float c4,
                       float c5, float c6, float c7, float c8);

    /* 0x00 */ int MaxMaps;
    /* 0x04 */ int* MapOffset; // -1 for a map with no code
    /* 0x08 */ cInputMapParser* Parser;
    /* 0x0C */ int OpCodeLen;
    /* 0x10 */ int OpCodeTop;
    /* 0x14 */ tInputOpCode* OpCodeBuf;
};

cInputMap* loadInputMap(const char* text, int length);

} // namespace ssx::online::ssx3::game

#endif /* INPUT_INPUTMAP_H */
