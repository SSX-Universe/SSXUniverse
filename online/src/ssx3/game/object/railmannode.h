// Copied from SSX 3 (the decomp's src/object/railmannode.h).
#ifndef OBJECT_RAILMANNODE_H
#define OBJECT_RAILMANNODE_H

#include "outside.h"

namespace ssx::online::ssx3::game {

// Which of the course's rails are off. ONLINE: the course itself keeps that (cBXNash).
class cRailManNode {
public:
    static void addRail(tResourceID railRID, int enable) { SSXApp->getGame()->getNash()->enablespline(railRID, enable != 0); }
};

} // namespace ssx::online::ssx3::game

#endif
