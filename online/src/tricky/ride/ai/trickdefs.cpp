// Copied from SSX Tricky's decomp (ai/trickdefs.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "outside.h"
#include "ai/boardercache.h"
#include "ai/trickname.h"
#include "ai/boarderhandler.h"
#include "input/input.h"
#include "ai/animbanks.h"

namespace ssx::online::tricky::ride {
// Descriptive names, in all of this file. The tricks of the riders' trick books, which the tutorial teaches. ONLINE: read by who
// loads the files (data/tutorial/trickdef.dat).
const tTrickKeys* getTrickDef(int rider, int trick)
{
    return &gTrickKeys[rider][trick];
}

} // namespace ssx::online::tricky::ride
