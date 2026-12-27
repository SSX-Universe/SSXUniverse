// Copied from SSX (2000)'s decomp (sound/soundbox.cpp, sound/activeaudio.cpp): changed only to run in SSX Online
// (// ONLINE:).
#include "common.h"
#include "sound/bxaudio.h"
#include "sound/soundbox.h"

#include <math.h>
#include <string.h>

namespace ssx::online::ssx1::game {

static int isPointInBox(const tBoxVolume* volume, const float* point);
static int isPointInCylinder(const tBoxVolume* volume, const float* point);
static int isPointInSphere(const tBoxVolume* volume, const float* point);
static float getDistanceToCentre(const tBoxVolume* volume, const float* point);

// Whether the point is inside the volume.
int isPointInVolume(const tBoxVolume* volume, const float* point)
{
    switch (volume->Type) {
    case kBoxVolume_Box:
        return isPointInBox(volume, point);
    case kBoxVolume_Sphere:
        return isPointInSphere(volume, point);
    case kBoxVolume_Cylinder:
        return isPointInCylinder(volume, point);
    }
    return 0;
}

// The three shapes.
static int isPointInBox(const tBoxVolume* volume, const float* point)
{
    const float* min = volume->Min;
    const float* max = volume->Max;
    if (point[0] < min[0] || max[0] < point[0]) {
        return 0;
    }
    if (point[1] < min[1] || max[1] < point[1]) {
        return 0;
    }
    if (point[2] < min[2] || max[2] < point[2]) {
        return 0;
    }
    return 1;
}

// The cylinder stands upright.
static int isPointInCylinder(const tBoxVolume* volume, const float* point)
{
    float z = point[2];
    const float* max = volume->Max;
    if (z < volume->Min[2] || max[2] < z) {
        return 0;
    }
    float d[3];
    d[0] = point[0] - volume->Centre[0];
    d[1] = point[1] - volume->Centre[1];
    d[2] = z - volume->Centre[2];
    if (volume->Radius * volume->Radius < d[0] * d[0] + d[1] * d[1]) {
        return 0;
    }
    return 1;
}

// By the distance to the centre.
static int isPointInSphere(const tBoxVolume* volume, const float* point)
{
    if (volume->Radius < getDistanceToCentre(volume, point)) {
        return 0;
    }
    return 1;
}

// How far the point is from the centre.
static float getDistanceToCentre(const tBoxVolume* volume, const float* point)
{
    struct { float X, Y, Z; } d;
    d.X = point[0] - volume->Centre[0];
    d.Y = point[1] - volume->Centre[1];
    d.Z = point[2] - volume->Centre[2];
    return sqrtf(d.X * d.X + d.Y * d.Y + d.Z * d.Z);
}

bool tSoundBoxGrid::initBoxGrid(const unsigned char* data, size_t size)
{
    tSoundBoxFile file;
    if (size < sizeof(file)) {
        return false;
    }
    memcpy(&file, data, sizeof(file));
    size_t left = size - sizeof(file);
    const unsigned char* at = data + sizeof(file);
    if (file.Width <= 0 || file.Height <= 0 || file.Width > 10000 || file.Height > 10000 / file.Width
        || left < static_cast<size_t>(file.Width) * file.Height * sizeof(tSoundBoxCell)) {
        return false;
    }
    size_t cells = static_cast<size_t>(file.Width) * file.Height;
    Cells.resize(cells);
    memcpy(Cells.data(), at, cells * sizeof(tSoundBoxCell));
    at += cells * sizeof(tSoundBoxCell);
    left -= cells * sizeof(tSoundBoxCell);
    size_t total = 0;
    for (const tSoundBoxCell& cell : Cells) {
        if (cell.Count < 0 || cell.Count > static_cast<int>(left / 4)) {
            return false;
        }
        total += cell.Count;
    }
    if (total > left / 4) {
        return false;
    }
    for (const tSoundBoxCell& cell : Cells) {
        if (cell.Count > 0 && (cell.Items < 0 || static_cast<size_t>(cell.Items) + cell.Count > total)) {
            return false;
        }
    }
    Items.resize(total);
    if (total) {
        memcpy(Items.data(), at, total * 4);
    }
    at += total * 4;
    left -= total * 4;
    Boxes.resize(left / sizeof(tSoundBox));
    if (!Boxes.empty()) {
        memcpy(Boxes.data(), at, Boxes.size() * sizeof(tSoundBox));
    }
    for (tSoundBox& box : Boxes) {
        box.Flags = 0;
    }
    Width = file.Width;
    Height = file.Height;
    return true;
}

// The cell of the course's grid under the position.
const tSoundBoxCell* findBoxCell(const tSoundBoxGrid* boxes, const float* position)
{
    float x = floorf((position[0] - boxes->OriginX) / boxes->CellSize);
    float y = floorf((position[1] - boxes->OriginY) / boxes->CellSize);
    if (!(x >= 0.0f && y >= 0.0f && x < boxes->Width && y < boxes->Height)) {
        return 0;
    }
    return &boxes->Cells[static_cast<size_t>(static_cast<int>(y) * boxes->Width + static_cast<int>(x))];
}

// ---- sound/activeaudio.cpp

// Takes a sound box over; the count for after the rider has left it is the box's, or 100.
int cActiveAudio::setTarget(tSoundBox* target)
{
    if (!target) {
        return 0;
    }
    int count = target->Ticks;
    Target = target;
    target->Flags |= kSoundBox_Active;
    TicksLeft = count;
    if (count <= 0) {
        TicksLeft = 100;
    }
    return 1;
}

// Lets the target go, fading its sound out.
void cActiveAudio::releaseTarget()
{
    tSoundBox* target = Target;
    Target = 0;
    if (target) {
        if (target->Kind == kSoundBox_Sound) {
            bool looped = target->IsLooped == 1;
            if (looped) {
                gpBXAudio->BANKMONITOR_FadeOut(Sound, 0.5f);
            }
        }
        target->Flags &= ~kSoundBox_Active;
    }
}

// A frame: the node goes away when it has no target, or its countdown ends.
bool cActiveAudio::update()
{
    return Target && ((Target->Flags & kSoundBox_RiderInside) != 0 || countDown());
}

// One tick less; whether any are left.
int cActiveAudio::countDown()
{
    if (--TicksLeft < 0) {
        TicksLeft = 0;
        return 0;
    }
    return 1;
}

// Starts the target's sound if the first rider is fast enough.
int cActiveAudio::startTargetSound(tSoundBox* target, float speed)
{
    if (speed * 0.036f >= target->MinSpeed * 0.0036f) {
        if (target->Kind == kSoundBox_Sound) {
            if (target->Bank >= 0 && target->Patch >= 0) {
                Sound = gpBXAudio->PlayEmitterSound(target);
                return Sound != -1;
            }
        }
    }
    return 0;
}

} // namespace ssx::online::ssx1::game
