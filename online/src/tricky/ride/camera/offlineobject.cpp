// Copied from SSX Tricky's decomp (camera/offlineobject.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "outside.h"
#include "camera/camera.h"
#include "camera/camdirector.h"
#include "camera/camregion.h"
#include "camera/camfile.h"
#include "ai/boarder.h"
#include "ai/boarderhandler.h"

namespace ssx::online::tricky::ride {
void* cOfflineObject::find(const char* name, int kind)
{
    void* data = findRecord(&(cRace::Now->Cameras.Track), name, kind);
    if (data) {
        return data;
    }
    data = findRecord(&(cRace::Now->Cameras.Common), name, kind);
    if (data) {
        return data;
    }
    return findRecord(&(cRace::Now->Cameras.Scripts), name, kind);
}

void* cOfflineObject::findOfNode(const char* name, const char* suffix, int kind)
{
    void* data = findRecordOfNode(&(cRace::Now->Cameras.Track), name, suffix, kind);
    if (data) {
        return data;
    }
    data = findRecordOfNode(&(cRace::Now->Cameras.Common), name, suffix, kind);
    if (data) {
        return data;
    }
    data = findRecordOfNode(&(cRace::Now->Cameras.Scripts), name, suffix, kind);
    if (data) {
        return data;
    }
    return find(name, kind);
}
} // namespace ssx::online::tricky::ride
