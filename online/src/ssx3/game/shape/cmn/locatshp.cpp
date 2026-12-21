// Copied from SSX 3 (the decomp's src/shape/cmn/locatshp.cpp).
#include "common.h"
#include "shape.h"
#include "outside.h"
#include <string.h>

namespace ssx::online::ssx3::game {

// Compares the long name of each image, or its 4-character name when it has none.
SHAPE* SHAPE_locatez(void* file, const char* name)
{
    int count = INLINESHAPE_count(file);
    for (int i = 0; i < count; i++) {
        char shortName[8];
        char* imageName = SHAPE_longname(static_cast<SHAPE*>(INLINESHAPE_pointer(file, i)));
        if (imageName == 0) {
            shortName[4] = 0;
            SHAPE_name(file, i, shortName);
            imageName = shortName;
        }
        if (strcmp(imageName, name) == 0) {
            return static_cast<SHAPE*>(INLINESHAPE_pointer(file, i));
        }
    }
    return 0;
}
SHAPE* SHAPE_locate(void* file, const char* name)
{
    return SHAPE_locatez(file, name);
}

} // namespace ssx::online::ssx3::game
