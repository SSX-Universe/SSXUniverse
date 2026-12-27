// Copied from SSX (2000)'s decomp (render/boardtrail.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE1_RENDER_BOARDTRAIL_H
#define RIDE1_RENDER_BOARDTRAIL_H

#include "riding.h"

namespace ssx::online::ssx1::ride {
struct tBoarderRenderMatrix;
struct tBoarderRenderRecord;
void drawRiderTrail(tBoarderRenderRecord* record, tBoarderRenderMatrix* newest);
} // namespace ssx::online::ssx1::ride

#endif /* RIDE1_RENDER_BOARDTRAIL_H */
