// Copied from SSX 3 (the decomp's src/fe/radarriderinfo.h).
#ifndef FE_RADARRIDERINFO_H
#define FE_RADARRIDERINFO_H

#include "common.h"

namespace ssx::online::ssx3::game {

// One rider's entry in the HUD radar table gRadarRiderInfo[6] (July 17 linkonce name tRadarRiderInfo::Reset):
// where the rider is along the course. Size 0x18; the big static initialiser func_002127E8 resets the array.
// Member names are descriptive (the real ones aren't known).
struct tRadarRiderInfo {
    tRadarRiderInfo() { Reset(); } // retail's array constructor loop (func_002127E8) calls the out-of-line Reset
    void Reset();

    /* 0x00 */ int NeedsReset;      // 1 until the rider's progress has been placed on the course
    /* 0x04 */ int PathNode;        // the course path node the rider is at
    /* 0x08 */ float Distance;      // the distance along the course
    /* 0x0C */ float LateralPos;    // the sideways position across the path node
    /* 0x10 */ float RelLateral;    // the smoothed sideways offset from the viewer
    /* 0x14 */ int RelLateralValid; // set once RelLateral is valid
};

// The radar's course data (mpRadarHeader; the type's real name isn't known). numRadarPathNodes and mpRadarHeader are
// the July 17 asserts' names ("mpRadarHeader->numRadarPathNodes > 1" in loadRadarCourse, which reads it at 0 there too).
struct tRadarCourse {
    /* 0x00 */ int numRadarPathNodes;
    /* 0x04 */ char Unknown04[0x4];
    /* 0x08 */ int NumMarkers;   // the number of course markers (gpRadarMarkers)
    /* 0x0C */ char Unknown0C[0x4];
    /* 0x10 */ float CourseLength;
};

// One path node of the radar's course (gpRadarSegments; the real name isn't known). Size 0x14.
struct tRadarPathNode {
    /* 0x00 */ float AxisX;
    /* 0x04 */ float AxisY;
    /* 0x08 */ float OriginX;
    /* 0x0C */ float OriginY;
    /* 0x10 */ float Distance; // the distance along the course
};

// A course marker on the radar (gpRadarMarkers; the real name isn't known).
struct tRadarMarker {
    /* 0x0 */ int Kind;       // its icon is gRadarIcons[5 + Kind]
    /* 0x4 */ float Distance; // the distance along the course
};

class cTextureElement;

// A tracker icon of the table gRadarIcons[11] (built by func_002127E8; the real name isn't known): layout looks the
// elements up from the hash names.
struct tHUDIcon {
    /* 0x0 */ unsigned int Hash;
    /* 0x4 */ float Width;
    /* 0x8 */ float Height;
    /* 0xC */ cTextureElement* Element;
};

// Out-of-line copies in inline/radarriderinfo_21CB70 (#pragma implementation).

inline void tRadarRiderInfo::Reset()
{
    NeedsReset = 1;
    PathNode = 0;
    Distance = 0;
    LateralPos = 0;
    RelLateral = 0;
    RelLateralValid = 0;
}

} // namespace ssx::online::ssx3::game

#endif /* FE_RADARRIDERINFO_H */
