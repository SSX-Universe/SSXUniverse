// Copied from SSX 3 (the decomp's src/object/skybox.h).
#ifndef OBJECT_SKYBOX_H
#define OBJECT_SKYBOX_H

#include "common.h"
#include "object/objnode.h"

namespace ssx::online::ssx3::game {

struct tInstanceRecord;

// A section's sky dome. Size 0x18.
class cSkyBox : public cObjNode {
public:
    cSkyBox();
    virtual ~cSkyBox();
    void setSection(int sectionId);
    void reset();
    void render();
    int getSection() const { return m_iSectionID; }

    /* 0x10 */ int m_iSectionID;
    /* 0x14 */ tInstanceRecord* m_pInstanceSky;
};

} // namespace ssx::online::ssx3::game

#endif /* OBJECT_SKYBOX_H */
