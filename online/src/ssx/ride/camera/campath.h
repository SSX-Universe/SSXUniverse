// Copied from SSX (2000)'s decomp (camera/campath.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE1_CAMERA_CAMPATH_H
#define RIDE1_CAMERA_CAMPATH_H

#include "riding.h"

namespace ssx::online::ssx1::ride {
float hermite(float from, float to, float fromSlope, float toSlope, float amount);
} // namespace ssx::online::ssx1::ride

#endif /* RIDE1_CAMERA_CAMPATH_H */
