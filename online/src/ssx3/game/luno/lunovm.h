// Copied from SSX 3 (the decomp's src/luno/lunovm.h).
#ifndef LUNO_LUNOVM_H
#define LUNO_LUNOVM_H

#include "common.h"

namespace ssx::online::ssx3::game {

namespace luno {

class cLunoFunc;
class cLunoTable;
class cLunoVar;

// The script interpreter. Names from the PSP build. Size 0x4.
class cLunoVM {
public:
    cLunoVM();
    ~cLunoVM() {} // inline and empty (its place in callers' frames)
    void run(const cLunoFunc& func, const cLunoTable& table, cLunoVar& result);
    void run(const cLunoFunc& func, const cLunoTable& table, const cLunoVar& arg, cLunoVar& result);
    void execute(const cLunoFunc& func, cLunoVar& result);

    /* 0x0 */ cLunoVar* Registers;
};

} // namespace luno

} // namespace ssx::online::ssx3::game

#endif /* LUNO_LUNOVM_H */
