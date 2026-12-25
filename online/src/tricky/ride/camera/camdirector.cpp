// Copied from SSX Tricky's decomp (camera/camdirector.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "outside.h"
#include "camera/camera.h"
#include "camera/camfile.h"
#include "camera/camdirector.h"
#include "ai/boarder.h"
#include "ai/boarderhandler.h"

namespace ssx::online::tricky::ride {
CamDirector::CamDirector(const char* name)
{
    Data = static_cast<tCamDirectorData*>(find(name, kCamFile_DirectorScript));
}
} // namespace ssx::online::tricky::ride
