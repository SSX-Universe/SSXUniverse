// Copied from SSX Tricky's decomp (path/aipath.h): changed only to run in SSX Online (// ONLINE:).
// Descriptive file name. A header of its own, so that one file only writes the inline functions.
#ifndef PATH_AIPATH_H
#define PATH_AIPATH_H

#include "path/basepath.h"

namespace ssx::online::tricky::game {
// An AI rider's path. Size 0x40.
class cAIPath : public cPath {
public:
    virtual void populateDataWithDefaults();
    virtual void populateData(char* data, int type, int size);
    t4Vector getResetPos(float& dist) const; // SSX 3 names
    int getPathAttributes() const { return PathAttributes; }
    int getIsResetPath() const { return IsResetPath; }

    /* 0x38 */ int PathAttributes;
    /* 0x3C */ int IsResetPath;
};

// Whether a rider can be reset at the distance: not where an event of the path forbids it (SSX 3's
// cAIPath::isResetPermitted).
bool isResetPermitted(cAIPath* path, float dist);

} // namespace ssx::online::tricky::game

#endif /* PATH_AIPATH_H */
