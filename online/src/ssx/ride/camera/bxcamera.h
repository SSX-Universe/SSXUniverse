// Copied from SSX (2000)'s decomp (camera/bxcamera.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE1_CAMERA_BXCAMERA_H
#define RIDE1_CAMERA_BXCAMERA_H

#include "riding.h"

namespace ssx::online::ssx1::ride {
char* getSharedShot(char* camera);
float angleFromCentre(float angle, float centre); // how far one angle is from another, less than half a turn
void startFade();
} // namespace ssx::online::ssx1::ride

#endif /* RIDE1_CAMERA_BXCAMERA_H */
