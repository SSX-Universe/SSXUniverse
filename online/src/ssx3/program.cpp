#include "program.h"

#include "ssx/games/common/ps2_skin.h"

namespace ssx::online::ssx3 {

size_t InProgram(const Bytes& d, u32 address, size_t size) { return games::common::OffsetInProgram(d.From(0), address, size); }

}  // namespace ssx::online::ssx3
