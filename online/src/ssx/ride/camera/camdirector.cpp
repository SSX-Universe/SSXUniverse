// Copied from SSX (2000)'s decomp (camera/camdirector.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "camera/camdirector.h"
#include "outside.h"

namespace ssx::online::ssx1::ride {
// SSX Tricky's CamDirector. Descriptive file name (the real one isn't known).
CamDirector::CamDirector(const char* name, void** file, void** fallback)
{
    Data = static_cast<tCamDirectorData*>(find(name, file, fallback, kCamRecord_Director));
}

// No C++: this file's copy of ~cOfflineObject, whose name another address has, so the compiled one can't be paired with it.
// compiled as: _$_14cOfflineObject

} // namespace ssx::online::ssx1::ride
