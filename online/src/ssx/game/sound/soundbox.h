// Copied from SSX (2000)'s decomp (sound/soundbox.h, sound/activeaudio.h): changed only to run in SSX Online (// ONLINE:).
#ifndef SOUND_SOUNDBOX_H
#define SOUND_SOUNDBOX_H

// The sound boxes of a course: volumes that make a sound while the first rider is in them.

#include "common.h"
#include "math/vector.h"

#include <vector>

namespace ssx::online::ssx1::game {

// The shapes a volume can have.
enum tBoxVolumeType { kBoxVolume_Box = 0, kBoxVolume_Sphere = 1, kBoxVolume_Cylinder = 2 };

struct tBoxVolume {
    /* 0x00 */ float Centre[3];
    /* 0x0C */ float Min[3];
    /* 0x18 */ float Max[3];
    /* 0x24 */ int Unknown24; // nothing reads it
    /* 0x28 */ float Radius;
    /* 0x2C */ int Unknown2C; // nothing reads it
    /* 0x30 */ int Type; // a tBoxVolumeType
};

// What a sound box does. The two others are asked for, but make no sound.
enum tSoundBoxKind { kSoundBox_Sound = 0, kSoundBox_1 = 1, kSoundBox_2 = 2 };

// Bits of tSoundBox::Flags.
enum tSoundBoxFlag {
    kSoundBox_RiderInside = 1,
    kSoundBox_Active = 2 // it has a cActiveAudio
};

// Size 0x7C. cBXAudio::PlayEmitterSound plays its sound.
struct tSoundBox {
    /* 0x00 */ tBoxVolume Volume;
    /* 0x34 */ short IsLooped; // 1: the sound goes on until it is faded out
    /* 0x36 */ short Kind; // a tSoundBoxKind
    /* 0x38 */ short Bank; // -1 for none; from 0x84 on one of the named banks
    /* 0x3A */ short Patch; // -1 for none
    /* 0x3C */ char Unknown3C[4]; // nothing reads it
    /* 0x40 */ int Flags; // tSoundBoxFlag
    /* 0x44 */ char Unknown44[0x8]; // nothing reads it
    /* 0x4C */ int Ticks; // how long it goes on after the rider has left it; 0 or less for 100
    /* 0x50 */ float VanishDistance; // how far the sound is heard, in centimetres
    /* 0x54 */ char Unknown54; // nothing reads it
    /* 0x55 */ unsigned char SoundVolume;
    /* 0x56 */ char Unknown56[2]; // nothing reads it
    /* 0x58 */ signed char IsPlaced; // 1: the sound comes from the box's centre
    /* 0x5C */ float MinSpeed; // the rider has to be this fast, in a tenth of the unit of his Speed
    /* 0x60 */ char Unknown60[0x1C]; // nothing reads it

    bool isPlaced() const { return IsPlaced == 1; }
};
static_assert(sizeof(tSoundBox) == 0x7C);

// The boxes that touch one cell of the course's grid.
struct tSoundBoxCell {
    /* 0x0 */ int Unknown0; // nothing reads it
    /* 0x4 */ int Count;
    /* 0x8 */ int Items; // ONLINE: stays the offset into the grid's Items
};

// The file (.wds): its header, the cells, the items and the boxes.
struct tSoundBoxFile {
    /* 0x00 */ char Unknown00[4]; // nothing reads it
    /* 0x04 */ float Version; // 0.01
    /* 0x08 */ float Origin[3];
    /* 0x14 */ int Unknown14;
    /* 0x18 */ int Unknown18;
    /* 0x1C */ int Width;
    /* 0x20 */ int Height;
    /* 0x24 */ char Unknown24[0x4C]; // nothing reads it
};
static_assert(sizeof(tSoundBoxFile) == 0x70);

struct tSoundBoxGrid {
    int Width = 0;
    int Height = 0;
    std::vector<tSoundBoxCell> Cells;
    std::vector<int> Items;
    std::vector<tSoundBox> Boxes;
    float OriginX = 0.0f; // ONLINE: the course's, as its header has them
    float OriginY = 0.0f;
    float CellSize = 1.0f;

    // ONLINE: with data and size for the file, and copies; false if it isn't what it should be. The lists of the original
    // courses name some boxes that aren't there: those are left out where they are used.
    bool initBoxGrid(const unsigned char* data, size_t size);
};

int isPointInVolume(const tBoxVolume* volume, const float* point);
// ONLINE: 0 beyond the grid
const tSoundBoxCell* findBoxCell(const tSoundBoxGrid* boxes, const float* position);

// sound/activeaudio: what plays the sound of a box that the rider is in, or has just left. ONLINE: not one of the object
// nodes, as those are the course's and this is one player's.
class cActiveAudio {
public:
    int setTarget(tSoundBox* target);
    void releaseTarget();
    bool update(); // ONLINE: false once it is over
    int countDown();
    int startTargetSound(tSoundBox* target, float speed);

    int Sound = -1;
    int TicksLeft = 0;
    tSoundBox* Target = 0;
};

} // namespace ssx::online::ssx1::game

#endif /* SOUND_SOUNDBOX_H */
