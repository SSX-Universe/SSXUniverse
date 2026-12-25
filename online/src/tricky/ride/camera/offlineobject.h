// Copied from SSX Tricky's decomp (camera/offlineobject.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE_CAMERA_OFFLINEOBJECT_H
#define RIDE_CAMERA_OFFLINEOBJECT_H

#include "riding.h"

namespace ssx::online::tricky::ride {
// What the camera code reads from the camera files.
class cOfflineObject {
public:
    virtual ~cOfflineObject() {}
    // Descriptive name: finds a record by name in the first of the three camera files that has it.
    void* find(const char* name, int kind);
    // Descriptive name: finds a record by name and node in the three camera files, or by its name alone.
    void* findOfNode(const char* name, const char* suffix, int kind);
};

} // namespace ssx::online::tricky::ride

#endif /* RIDE_CAMERA_OFFLINEOBJECT_H */
