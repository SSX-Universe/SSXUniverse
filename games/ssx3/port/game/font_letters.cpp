#include "game/font_letters.h"

#include "../../../common/port/font_letters.h"
#include "core/sys_alloc.h"
#include "port_game.h"
#include "render/font.h"
#include "render/graphicsman.h"

namespace port {

int add_letters(const char* name, const char* sheet, int width, int height, const tGlyph* glyphs, int numGlyphs, void** data)
{
    constexpr int kPalette = 256 * 4;
    const int large = width * kLetterScale * height * kLetterScale;
    unsigned char* palette = static_cast<unsigned char*>(sys_calloc(1, kPalette + large));
    *data = palette;
    if (!palette) return -1;
    for (int i = 0; i < 256; i++) {
        // White, as solid as the index says. The GS finds an 8-bit index's colour with bits 3 and 4 swapped.
        unsigned char* colour = palette + ((i & 0xE7) | ((i & 0x08) << 1) | ((i & 0x10) >> 1)) * 4;
        colour[0] = colour[1] = colour[2] = 0x80;
        colour[3] = static_cast<unsigned char>((i * 128 + 127) / 255);
    }
    unsigned char* pixels = palette + kPalette;
    enlarge_letters(pixels, width, height, glyphs, numGlyphs, [&](int x, int y) {
        const int at = y * width + x;
        const unsigned char two = static_cast<unsigned char>(sheet[at / 2]);
        return ((at & 1) ? two >> 4 : two & 0xF) / 15.0f;
    });
    // Not copied, as the copy would take room in the game's own heap.
    return cGraphicsMan::TheGraphicsMan->AddTexture(reinterpret_cast<const char*>(pixels), name, width * kLetterScale,
                                                    height * kLetterScale, 0, GM_TEXEL_INDEX8, GM_CLUT_ARGB8888,
                                                    reinterpret_cast<const char*>(palette), GM_TEXTYPE_DYNAMIC, false, -1);
}

void remove_letters(int texture, void* data)
{
    if (texture >= 0) cGraphicsMan::TheGraphicsMan->RemoveTexture(texture);
    sys_free(data);
}

int letters_texture(int original, int sharp)
{
    return sharp >= 0 && option_on("sharpen_fonts", true) ? sharp : original;
}

} // namespace port
