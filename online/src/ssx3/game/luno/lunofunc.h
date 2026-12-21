// Copied from SSX 3 (the decomp's src/luno/lunofunc.h).
#ifndef LUNO_LUNOFUNC_H
#define LUNO_LUNOFUNC_H

#include "common.h"

namespace ssx::online::ssx3::game {

class cBxReplayFrame;

namespace luno {

// A compiled script chunk's header (PSP layout).
struct tChunkHeader {
    /* 0x0 */ int Signature;
    /* 0x4 */ int FunctionOffset; // from the header to the function area (tLunoFunctionArea)
    /* 0x8 */ int LiteralOffset;
    /* 0xC */ int ChunkSize;
};

// One function's entry in a chunk's function area (unnamed); entry 0 starts the area. Size 0x10.
struct tLunoFunctionArea {
    /* 0x0 */ int Unknown0;
    /* 0x4 */ int Start;        // its first instruction (an index into the code after the header)
    /* 0x8 */ int NumRegisters; // the VM registers cLunoVM::run allocates
    /* 0xC */ int NumArgs;      // the size of the C-call argument stack cLunoVM::execute allocates
};

// A script function: a chunk and the function's number in it. Names from the PSP build. Size 0x8.
class cLunoFunc {
public:
    cLunoFunc()
    {
        Chunk = 0;
        FuncNum = 0;
    }
    cLunoFunc(const char* chunk, int funcNum) { init(chunk, funcNum); }
    void init(const char* chunk, int funcNum);
    const tChunkHeader* getChunk() const { return Chunk; } // PSP name
    // The chunk is saved as its offset from base.
    void writeToReplayFrame(cBxReplayFrame* frame, const char* base) const;

    /* 0x0 */ const tChunkHeader* Chunk;
    /* 0x4 */ int FuncNum;
};

} // namespace luno

} // namespace ssx::online::ssx3::game

#endif /* LUNO_LUNOFUNC_H */
