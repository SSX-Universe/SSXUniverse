// Copied from SSX Tricky's decomp (sound/icepick/worldsound.h): changed only to run in SSX Online (// ONLINE:).
#ifndef SOUND_ICEPICK_WORLDSOUND_H
#define SOUND_ICEPICK_WORLDSOUND_H

#include "common.h"
#include "math/vector.h"
#include "object/instancerecord.h"

#include <vector>

namespace ssx::online::tricky::game {

// The volume types (SSX 3's eAudioVolumeType, PSP names).
enum eAudioVolumeType {
    kAUDIO_VOLUME_SPHERE = 0,
    kAUDIO_VOLUME_ELLIPSE = 1,
    kAUDIO_VOLUME_CONE = 2,
    kAUDIO_VOLUME_AMBIENT = 3,
};

// One audio volume record. The records vary in size by type; names and layouts are SSX 3's (PSP names), and the sizes
// (0x1C, 0x30, 0x30, 0x18) are the same here.
struct tAudioVolume {
    /* 0x0 */ eAudioVolumeType m_eType;
    /* 0x4 */ int m_eTrigger;
};

struct tAudioVolumeSphere : public tAudioVolume {
    /* 0x08 */ float m_f3pos[3];
    /* 0x14 */ float m_fRadius;
    /* 0x18 */ float m_fDecayRate;
};

// Radii along m_f3dir and two axes at right angles to it.
struct tAudioVolumeEllipse : public tAudioVolume {
    /* 0x08 */ float m_f3pos[3];
    /* 0x14 */ float m_f3radius[3];
    /* 0x20 */ float m_f3dir[3];
    /* 0x2C */ float m_fDecayRate;
};

// Inside it when nearer than m_fRadius and within the cone around m_f3dir whose cosine is m_fcoscone.
struct tAudioVolumeCone : public tAudioVolume {
    /* 0x08 */ float m_f3pos[3];
    /* 0x14 */ float m_fRadius;
    /* 0x18 */ float m_f3dir[3];
    /* 0x24 */ float m_fDecayRate;
    /* 0x28 */ float m_fcoscone;
    /* 0x2C */ float m_fDropOff;
};

struct tAudioVolumeAmbient : public tAudioVolume {
    /* 0x08 */ float m_f3pos[3];
    /* 0x14 */ float m_fRadius;
};

// Descriptive name: moves cursor from a volume record of this type to the next one. Used by the three functions that go
// through an instance's records.
#define SKIP_AUDIO_VOLUME(cursor, type) \
    switch (type) { \
    case kAUDIO_VOLUME_SPHERE: \
        cursor += sizeof(tAudioVolumeSphere); \
        break; \
    case kAUDIO_VOLUME_ELLIPSE: \
        cursor += sizeof(tAudioVolumeEllipse); \
        break; \
    case kAUDIO_VOLUME_CONE: \
        cursor += sizeof(tAudioVolumeCone); \
        break; \
    case kAUDIO_VOLUME_AMBIENT: \
        cursor += sizeof(tAudioVolumeAmbient); \
        break; \
    }

// What tInstanceAudio points to (SSX 3 has a word more in front; the name is SSX 3's).
struct tInstanceAudioData {
    /* 0x0 */ int CollisionTrigger; // descriptive name: the tAudioTrigger of a collision with the instance
    /* 0x4 */ int NumVolumes;
    /* 0x8 */ char Volumes[1]; // the volume records
};

// An instance's audio. Size 8 (SSX 3's is a node of its octree; Tricky's is in a flat grid).
struct tInstanceAudio {
// PORT: a record of the course's sound file: 32-bit references (ps2/ptr32.h)
    /* 0x0 */ ps2::ptr32<tInstanceRecord> Instance;
    /* 0x4 */ ps2::ptr32<tInstanceAudioData> Data;
};

// The file's start. In the file an instance is its key and its data an offset (descriptive name).
struct tWorldAudioFile {
    /* 0x0 */ char m_cEndian; // SSX 3's name: 0 for a file this build can read
    /* 0x4 */ float Version; // must be 1.0f
    /* 0x8 */ int NumInstances;
    /* 0xC */ tInstanceAudio Instances[1];
};

// The world's audio emitters. ONLINE: the game keeps them in a grid over the course's groups, which SSX Online doesn't read
// (.ltg); here all of them are gone through, those whose box is near first.
class cWorldSound {
public:
    // ONLINE: file is a course's sound file (.adl) in the arena, which cWorldSound's own checks have been through.
    int ResolveAudioFile(char* file, class cCourseRefMan& refMan);
    void CalcInstAudioBoundingBox(tInstanceAudio* audio, t3Vector& min, t3Vector& max);
    void CalcAudioVolumeBox(tAudioVolume* volume, t3Vector& min, t3Vector& max);
    void TriggerWorldAudio(const t4Vector& position, int view);
    float CalculateVolume(float curve, float distance);

    struct tInstanceBox { // ONLINE:
        tInstanceAudio* Audio;
        t3Vector Min;
        t3Vector Max;
    };
    std::vector<tInstanceBox> Boxes;
    int NumInstances = 0;
    tInstanceAudio* Instances = 0;
};

} // namespace ssx::online::tricky::game

#endif /* SOUND_ICEPICK_WORLDSOUND_H */
