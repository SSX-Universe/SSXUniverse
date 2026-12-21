// Copied from SSX 3 (the decomp's src/render/detailsystem.h).
#ifndef RENDER_DETAILSYSTEM_H
#define RENDER_DETAILSYSTEM_H

// Inline methods have out-of-line copies in src/inline units (#pragma implementation).

#include "common.h"
#include "render/visualeffect.h"

namespace ssx::online::ssx3::game {

struct tPatchRecord;

// The sparkling detail system, a visual effect. Only the settings used by decompiled code are declared (PSP names).
class cDetailSystem : public cVisualEffect {
public:
    cDetailSystem();
    // Virtual order from the retail vtable _vt$13cDetailSystem (0x00493000).
    virtual ~cDetailSystem() {}
    virtual void update();
    virtual void addPatch(const tPatchRecord* patch) {} // empty on the PS2

    // Static accessors, in member order (their out-of-line copies are in src/inline units).
    static int& Enable() { return m_Enable; }
    static float& SpinScale() { return m_SpinScale; } // named after the member like its siblings
    static float& PS2SparkleCount() { return m_PS2SparkleCount; } // named after the member like its siblings
    static float& PS2SparkleSize() { return m_PS2SparkleSize; } // named after the member like its siblings
    static float& PS2MinSparkleSize() { return m_PS2MinSparkleSize; } // named after the member like its siblings
    static float& PS2MaxSparkleSize() { return m_PS2MaxSparkleSize; } // named after the member like its siblings
    static float& XBoxNumSparkles() { return m_XBoxNumSparkles; } // named after the member like its siblings
    static float& XBoxSize() { return m_XBoxSize; } // named after the member like its siblings
    static float& XBoxMinSize() { return m_XBoxMinSize; } // named after the member like its siblings
    static float& XBoxMaxSize() { return m_XBoxMaxSize; } // named after the member like its siblings
    static int m_Enable;
    static float m_SpinScale;
    static float m_PS2SparkleCount;
    static float m_PS2SparkleSize;
    static float m_PS2MinSparkleSize;
    static float m_PS2MaxSparkleSize;
    static float m_XBoxNumSparkles;
    static float m_XBoxSize;
    static float m_XBoxMinSize;
    static float m_XBoxMaxSize;
};

} // namespace ssx::online::ssx3::game

#endif /* RENDER_DETAILSYSTEM_H */
