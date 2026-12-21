// Copied from SSX 3 (the decomp's src/shape/cmn/shpsubs.cpp).
#include "common.h"
#include "shape.h"
#include "outside.h"
#include <string.h>

namespace ssx::online::ssx3::game {

// Returns the shape (image) that directory entry index of a shape file points to (the file plus its offset), or 0
// when index is not below the entry count (an unsigned compare). Hand-written assembly in the original; the C
// declaration is in shape.h.
void* SHAPE_pointer(void* file, unsigned int index)
{
    tShapeFile* shapeFile = static_cast<tShapeFile*>(file);
    if (index < static_cast<unsigned int>(shapeFile->ImageCount)) {
        return static_cast<char*>(file) + shapeFile->ShapeImages[index].Offset;
    }
    return 0;
}
// Copies the 4-character name of image index into name (4 zero bytes when index is not below the entry count, an
// unsigned compare) and returns name. name need not be aligned. Hand-written assembly in the original; the C
// declaration is in shape.h.
char* SHAPE_name(const void* file, int index, char* name)
{
    const tShapeFile* shapeFile = static_cast<const tShapeFile*>(file);
    if (static_cast<unsigned int>(index) < static_cast<unsigned int>(shapeFile->ImageCount)) {
        memcpy(name, shapeFile->ShapeImages[index].Shortname, 4);
    } else {
        memset(name, 0, 4);
    }
    return name;
}
// Finds the 0x69 block of the shape and returns its data (after the 16-byte header) when the 0x10 flag in its halfword
// at +6 is set, else 0 (unnamed). Walks the chain by the block offsets in the top 24 bits of each first word. The
// goto form is the one that matches.
void* SHAPE_findblock69(const SHAPE* shape)
{
    int* temp_4;
    int* var_5;
    int temp_2;
    int var_2;
    unsigned short var_2_2;
    void* var_6;

    var_5 = (int*)shape;
    var_6 = 0;
    if (var_5 != 0) {
        if (*(unsigned char*)var_5 == 0x69) {
            var_6 = (char*)var_5 + 0x10;
            var_2_2 = *(unsigned short*)((char*)var_5 + 6);
            goto block_10;
        } else {
        loop_5:
            var_2 = *var_5;
            temp_2 = var_2 >> 8;
            temp_4 = (temp_2 != 0) ? (int*)((char*)var_5 + temp_2) : 0;
            var_5 = temp_4;
            if (temp_4 != 0) {
                if (*(unsigned char*)temp_4 != 0x69) {
                    goto loop_5;
                }
                var_2_2 = *(unsigned short*)((char*)temp_4 + 6);
                var_6 = (char*)temp_4 + 0x10;
            block_10:
                if (!(var_2_2 & 0x10)) {
                    var_6 = 0;
                }
            }
        }
    }
    return var_6;
}

} // namespace ssx::online::ssx3::game
