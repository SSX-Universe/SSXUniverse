// Copied from SSX Tricky's decomp (sound/icepick/worldsound.cpp and worldtrigger.cpp): changed only to run in SSX Online (// ONLINE:).
#include "common.h"
#include "ai/airefman.h"
#include "math/eamath.h"
#include "sound/bxaudio.h"
#include "sound/icepick/worldsound.h"
#include "sound/icepick/worldtriggermanager.h"

namespace ssx::online::tricky::game {

// Turns the file's offsets and instance keys into pointers, and gives each instance its audio.
int cWorldSound::ResolveAudioFile(char* file, cCourseRefMan& refMan)
{
    tWorldAudioFile* header = ps2_ptr_cast<tWorldAudioFile*>(file);
    if (header->m_cEndian || header->Version != 1.0f) {
        return 0;
    }
    NumInstances = header->NumInstances;
    tInstanceAudio* audio = header->Instances;
    Instances = audio;
    for (int i = 0; i < NumInstances; i++, audio++) {
        audio->Data = ps2_ptr_cast<tInstanceAudioData*>(file + ps2_ptr_cast<int>(audio->Data));
        audio->Instance = ps2_ptr_cast<tInstanceRecord*>(
            refMan.findInstanceByHash(ps2_ptr_cast<unsigned int>(audio->Instance)));
        if (audio->Instance) {
            audio->Instance->Audio = audio;
            if (audio->Data->NumVolumes > 0) { // ONLINE: AddInstanceToGrid
                tInstanceBox box;
                box.Audio = audio;
                CalcInstAudioBoundingBox(audio, box.Min, box.Max);
                Boxes.push_back(box);
            }
        }
    }
    return 1;
}

// The box around all of the instance's audio volumes, in the world.
void cWorldSound::CalcInstAudioBoundingBox(tInstanceAudio* audio, t3Vector& min, t3Vector& max)
{
    min = t3Vector(10000.0f, 10000.0f, 10000.0f);
    max = t3Vector(-10000.0f, -10000.0f, -10000.0f);

    tInstanceAudioData* data = audio->Data;
    char* cursor = data->Volumes;
    for (int i = 0; i < data->NumVolumes; i++) {
        tAudioVolume* volume = ps2_ptr_cast<tAudioVolume*>(cursor);
        t3Vector volumeMin;
        t3Vector volumeMax;
        CalcAudioVolumeBox(volume, volumeMin, volumeMax);
        if (volumeMin.Vector.X < min.Vector.X) {
            min.Vector.X = volumeMin.Vector.X;
        }
        if (volumeMin.Vector.Y < min.Vector.Y) {
            min.Vector.Y = volumeMin.Vector.Y;
        }
        if (volumeMin.Vector.Z < min.Vector.Z) {
            min.Vector.Z = volumeMin.Vector.Z;
        }
        if (volumeMax.Vector.X > max.Vector.X) {
            max.Vector.X = volumeMax.Vector.X;
        }
        if (volumeMax.Vector.Y > max.Vector.Y) {
            max.Vector.Y = volumeMax.Vector.Y;
        }
        if (volumeMax.Vector.Z > max.Vector.Z) {
            max.Vector.Z = volumeMax.Vector.Z;
        }
        SKIP_AUDIO_VOLUME(cursor, volume->m_eType)
    }

    tInstanceRecord* instance = audio->Instance;
    min.Vector.X += instance->m_fmTransform.Rows[3].Vector.X;
    min.Vector.Y += instance->m_fmTransform.Rows[3].Vector.Y;
    min.Vector.Z += instance->m_fmTransform.Rows[3].Vector.Z;
    max.Vector.X += instance->m_fmTransform.Rows[3].Vector.X;
    max.Vector.Y += instance->m_fmTransform.Rows[3].Vector.Y;
    max.Vector.Z += instance->m_fmTransform.Rows[3].Vector.Z;
}

// Descriptive name: the box around a volume's sphere, for the three types of volume that have one.
#define BOX_AROUND_SPHERE(volume, min, max) \
    min.Vector.X = volume->m_f3pos[0] - volume->m_fRadius; \
    min.Vector.Y = volume->m_f3pos[1] - volume->m_fRadius; \
    min.Vector.Z = volume->m_f3pos[2] - volume->m_fRadius; \
    max.Vector.X = volume->m_f3pos[0] + volume->m_fRadius; \
    max.Vector.Y = volume->m_f3pos[1] + volume->m_fRadius; \
    max.Vector.Z = volume->m_f3pos[2] + volume->m_fRadius;

// The box around one audio volume, relative to the instance.
void cWorldSound::CalcAudioVolumeBox(tAudioVolume* volume, t3Vector& min, t3Vector& max)
{
    switch (volume->m_eType) {
    case kAUDIO_VOLUME_SPHERE: {
        tAudioVolumeSphere* sphere = static_cast<tAudioVolumeSphere*>(volume);
        BOX_AROUND_SPHERE(sphere, min, max)
        break;
    }
    case kAUDIO_VOLUME_ELLIPSE: {
        tAudioVolumeEllipse* ellipse = static_cast<tAudioVolumeEllipse*>(volume);
        t3Vector dir;
        t3Vector side;
        t3Vector up;
        t3Vector zAxis;
        dir = t3Vector(ellipse->m_f3dir[0], ellipse->m_f3dir[1], ellipse->m_f3dir[2]);
        zAxis = t3Vector(0.0f, 0.0f, 1.0f);
        side = zAxis % dir;
        side = side * (1.0f / ~side);
        up = dir % side;
        min = t3Vector(ellipse->m_f3pos[0], ellipse->m_f3pos[1], ellipse->m_f3pos[2]);
        max = t3Vector(ellipse->m_f3pos[0], ellipse->m_f3pos[1], ellipse->m_f3pos[2]);
        min -= dir * ellipse->m_f3radius[0] + side * ellipse->m_f3radius[1] + up * ellipse->m_f3radius[2];
        max += dir * ellipse->m_f3radius[0] + side * ellipse->m_f3radius[1] + up * ellipse->m_f3radius[2];
        break;
    }
    case kAUDIO_VOLUME_CONE: {
        tAudioVolumeCone* cone = static_cast<tAudioVolumeCone*>(volume);
        BOX_AROUND_SPHERE(cone, min, max)
        break;
    }
    case kAUDIO_VOLUME_AMBIENT: {
        tAudioVolumeAmbient* ambient = static_cast<tAudioVolumeAmbient*>(volume);
        BOX_AROUND_SPHERE(ambient, min, max)
        break;
    }
    }
}

// Triggers every audio volume near the view's position: those of the instances near it.
void cWorldSound::TriggerWorldAudio(const t4Vector& position, int view)
{
    // ONLINE: by their boxes, not the grid's cell.
    for (const tInstanceBox& box : Boxes) {
        if (position.Vector.X < box.Min.Vector.X || position.Vector.X > box.Max.Vector.X ||
            position.Vector.Y < box.Min.Vector.Y || position.Vector.Y > box.Max.Vector.Y) {
            continue;
        }
        tInstanceAudio* audio = box.Audio;
        t3Vector instancePos;
        tAudioVolume* volumes[4];
        t3Vector pos;
        t3Vector delta;
        instancePos = t3Vector(audio->Instance->m_fmTransform.Rows[3].Vector.X,
                               audio->Instance->m_fmTransform.Rows[3].Vector.Y,
                               audio->Instance->m_fmTransform.Rows[3].Vector.Z);

        tInstanceAudioData* data = audio->Data;
        int numVolumes = data->NumVolumes;
        char* cursor = data->Volumes;
        for (int j = 0; j < numVolumes; j++) {
            tAudioVolume* volume = ps2_ptr_cast<tAudioVolume*>(cursor);
            volumes[j] = volume;
            SKIP_AUDIO_VOLUME(cursor, volume->m_eType)
        }

        for (int i = 0; i < numVolumes; i++) {
            float distance;
            switch (volumes[i]->m_eType) {
            case kAUDIO_VOLUME_SPHERE: {
                tAudioVolumeSphere* sphere = static_cast<tAudioVolumeSphere*>(volumes[i]);
                pos = instancePos + t3Vector(sphere->m_f3pos[0], sphere->m_f3pos[1], sphere->m_f3pos[2]);
                delta = t3Vector(position.Vector.X - pos.Vector.X, position.Vector.Y - pos.Vector.Y,
                                 position.Vector.Z - pos.Vector.Z);
                distance = EA::Math::fAbs(~delta);
                if (distance < sphere->m_fRadius) {
                    gpBXAudio->Triggers.HandleTrigger(
                        ps2_ptr_cast<int>(audio->Instance), i, view, sphere->m_eTrigger,
                        CalculateVolume(sphere->m_fDecayRate, distance / sphere->m_fRadius), true, pos);
                }
                break;
            }
            case kAUDIO_VOLUME_ELLIPSE: {
                tAudioVolumeEllipse* ellipse = static_cast<tAudioVolumeEllipse*>(volumes[i]);
                pos = instancePos + t3Vector(ellipse->m_f3pos[0], ellipse->m_f3pos[1], ellipse->m_f3pos[2]);
                delta = t3Vector(position.Vector.X - pos.Vector.X, position.Vector.Y - pos.Vector.Y,
                                 position.Vector.Z - pos.Vector.Z);
                t3Vector dir;
                t3Vector side;
                t3Vector up;
                t3Vector zAxis;
                dir = t3Vector(ellipse->m_f3dir[0], ellipse->m_f3dir[1], ellipse->m_f3dir[2]);
                zAxis = t3Vector(0.0f, 0.0f, 1.0f);
                side = zAxis % dir;
                side = side * (1.0f / ~side);
                up = dir % side;
                float along = dir.Vector.X * delta.Vector.X + dir.Vector.Y * delta.Vector.Y +
                              dir.Vector.Z * delta.Vector.Z;
                float across = side.Vector.X * delta.Vector.X + side.Vector.Y * delta.Vector.Y +
                               side.Vector.Z * delta.Vector.Z;
                float above = up.Vector.X * delta.Vector.X + up.Vector.Y * delta.Vector.Y +
                              up.Vector.Z * delta.Vector.Z;
                float alongTerm =
                    ellipse->m_f3radius[0] != 0.0f
                        ? along * along / (ellipse->m_f3radius[0] * ellipse->m_f3radius[0])
                        : 0.0f;
                float acrossTerm =
                    ellipse->m_f3radius[1] != 0.0f
                        ? across * across / (ellipse->m_f3radius[1] * ellipse->m_f3radius[1])
                        : 0.0f;
                float aboveTerm =
                    ellipse->m_f3radius[2] != 0.0f
                        ? above * above / (ellipse->m_f3radius[2] * ellipse->m_f3radius[2])
                        : 0.0f;
                distance = alongTerm + acrossTerm + aboveTerm;
                if (distance < 1.0f) {
                    gpBXAudio->Triggers.HandleTrigger(
                        ps2_ptr_cast<int>(audio->Instance), i, view, ellipse->m_eTrigger,
                        CalculateVolume(ellipse->m_fDecayRate, distance), true, pos);
                }
                break;
            }
            case kAUDIO_VOLUME_CONE: {
                tAudioVolumeCone* cone = static_cast<tAudioVolumeCone*>(volumes[i]);
                pos = instancePos + t3Vector(cone->m_f3pos[0], cone->m_f3pos[1], cone->m_f3pos[2]);
                t3Vector dir = t3Vector(position.Vector.X - pos.Vector.X, position.Vector.Y - pos.Vector.Y,
                                        position.Vector.Z - pos.Vector.Z);
                distance = EA::Math::fAbs(~dir);
                if (distance < cone->m_fRadius) {
                    dir *= 1.0f / distance;
                    t3Vector axis(cone->m_f3dir[0], cone->m_f3dir[1], cone->m_f3dir[2]);
                    float cosAngle = dir.Vector.X * axis.Vector.X + dir.Vector.Y * axis.Vector.Y +
                                     dir.Vector.Z * axis.Vector.Z;
                    if (cosAngle > cone->m_fcoscone) {
                        float volume = CalculateVolume(cone->m_fDecayRate, distance / cone->m_fRadius);
                        float coneAngle = EA::Math::fACos(cone->m_fcoscone);
                        float angle = EA::Math::fACos(cosAngle);
                        volume *= CalculateVolume(cone->m_fDropOff, angle / coneAngle);
                        gpBXAudio->Triggers.HandleTrigger(ps2_ptr_cast<int>(audio->Instance), i, view,
                                                            cone->m_eTrigger, volume, true, pos);
                    }
                }
                break;
            }
            case kAUDIO_VOLUME_AMBIENT: {
                tAudioVolumeAmbient* ambient = static_cast<tAudioVolumeAmbient*>(volumes[i]);
                pos = instancePos + t3Vector(ambient->m_f3pos[0], ambient->m_f3pos[1], ambient->m_f3pos[2]);
                t3Vector toView = t3Vector(position.Vector.X - pos.Vector.X, position.Vector.Y - pos.Vector.Y,
                                           position.Vector.Z - pos.Vector.Z);
                distance = EA::Math::fAbs(~toView);
                if (distance < ambient->m_fRadius) {
                    gpBXAudio->Triggers.HandleTrigger(ps2_ptr_cast<int>(audio->Instance), i, view,
                                                        ambient->m_eTrigger, 1.0f, false, pos);
                }
                break;
            }
            }
        }
    }
}

// Gives the triggers of an instance's (up to four) audio volumes, 0 for those it doesn't have (SSX 3's
// cWorldSound::GetAudioVolumeTriggers; worldtriggermanager.cpp passes the instance as an int).
void GetAudioVolumeTriggers(void* worldSound, int instance, int& trigger0, int& trigger1, int& trigger2, int& trigger3)
{
    tInstanceAudioData* data = ps2_ptr_cast<tInstanceRecord*>(instance)->Audio->Data;
    int numVolumes = data->NumVolumes;
    char* cursor = data->Volumes;
    tAudioVolume* volumes[4];

    for (int i = 0; i < numVolumes; i++) {
        volumes[i] = ps2_ptr_cast<tAudioVolume*>(cursor);
        SKIP_AUDIO_VOLUME(cursor, volumes[i]->m_eType)
    }

    trigger0 = 0;
    trigger1 = 0;
    trigger2 = 0;
    trigger3 = 0;

    for (int j = 0; j < numVolumes; j++) {
        int trigger = 0;
        // The first volume's type, in the original too. All four cases do the same.
        switch (volumes[0]->m_eType) {
        case kAUDIO_VOLUME_SPHERE:
            trigger = volumes[j]->m_eTrigger;
            break;
        case kAUDIO_VOLUME_ELLIPSE:
            trigger = volumes[j]->m_eTrigger;
            break;
        case kAUDIO_VOLUME_CONE:
            trigger = volumes[j]->m_eTrigger;
            break;
        case kAUDIO_VOLUME_AMBIENT:
            trigger = volumes[j]->m_eTrigger;
            break;
        }
        switch (j) {
        case 0:
            trigger0 = trigger;
            break;
        case 1:
            trigger1 = trigger;
            break;
        case 2:
            trigger2 = trigger;
            break;
        case 3:
            trigger3 = trigger;
            break;
        }
    }
}

// The volume at a distance (0 at the centre to 1 at the edge) for a falloff curve.
float cWorldSound::CalculateVolume(float curve, float distance)
{
    float volume = 0.0f; // ONLINE: for a file that asks for another curve
    switch (static_cast<int>(curve)) {
    case 0:
        volume = distance * distance;
        volume = 1.0f - volume;
        break;
    case 1:
        volume = distance / (1.5f - distance * 0.5f);
        volume = 1.0f - volume;
        break;
    case 2:
        volume = 1.0f - distance;
        break;
    case 3:
        volume = 1.0f - distance;
        volume = volume / (1.5f - volume * 0.5f);
        break;
    case 4:
        volume = 1.0f - distance;
        volume = volume * volume;
        break;
    case 5:
        if (distance <= 0.7f) {
            volume = 1.0f;
        } else {
            volume = 1.0f - distance;
            volume = volume / 0.3f;
        }
        break;
    }
    return volume;
}

} // namespace ssx::online::tricky::game
