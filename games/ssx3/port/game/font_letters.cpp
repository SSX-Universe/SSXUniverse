#include "game/font_letters.h"

#include "../../../common/port/font_letters.h"
#include "core/sys_alloc.h"
#include "port_game.h"
#include "render/font.h"
#include "render/graphicsman.h"
#include "vfs/game_files.h"

namespace port {
namespace {

thread_local const char* g_font_file = nullptr;

// The outlines made of that font when the game was installed, or nothing.
raw_vector<unsigned char> read_outlines()
{
    raw_vector<unsigned char> bytes;
    GameFile* file = game_files().find(outlines_path(g_font_file).c_str());
    if (!file) return bytes;
    bytes.resize(file->size);
    if (game_files().read(*file, 0, bytes.data(), bytes.size()) != bytes.size()) bytes.clear();
    return bytes;
}

int add_sheet(const char* name, const char* sheet, int width, int height, const tGlyph* glyphs, int numGlyphs, int scale,
              const ssx_letters::LetterOutlines* outlines, void** data)
{
    constexpr int kPalette = 256 * 4;
    unsigned char* palette = static_cast<unsigned char*>(sys_calloc(1, kPalette + (size_t)width * scale * height * scale));
    *data = palette;
    if (!palette) return -1;
    for (int i = 0; i < 256; i++) {
        // White, as solid as the index says. The GS finds an 8-bit index's colour with bits 3 and 4 swapped.
        unsigned char* colour = palette + ((i & 0xE7) | ((i & 0x08) << 1) | ((i & 0x10) >> 1)) * 4;
        colour[0] = colour[1] = colour[2] = 0x80;
        colour[3] = static_cast<unsigned char>((i * 128 + 127) / 255);
    }
    unsigned char* pixels = palette + kPalette;
    enlarge_letters(pixels, width, height, glyphs, numGlyphs, scale, [&](int x, int y) {
        const int at = y * width + x;
        const unsigned char two = static_cast<unsigned char>(sheet[at / 2]);
        return ((at & 1) ? two >> 4 : two & 0xF) / 15.0f;
    }, outlines);
    // Not copied, as the copy would take room in the game's own heap.
    return cGraphicsMan::TheGraphicsMan->AddTexture(reinterpret_cast<const char*>(pixels), name, width * scale, height * scale, 0,
                                                    GM_TEXEL_INDEX8, GM_CLUT_ARGB8888, reinterpret_cast<const char*>(palette),
                                                    GM_TEXTYPE_DYNAMIC, false, -1);
}

} // namespace

void letters_from(const char* file)
{
    g_font_file = file;
}

void add_letters(const char* name, const char* sheet, int width, int height, const tGlyph* glyphs, int numGlyphs, LetterSheets* out)
{
    out->scaled = add_sheet(name, sheet, width, height, glyphs, numGlyphs, kLetterScale, nullptr, &out->scaledData);
    const raw_vector<unsigned char> font = read_outlines();
    if (font.empty()) return;
    const ssx_letters::LetterOutlines outlines(font.data(), font.size());
    out->outlined = add_sheet(name, sheet, width, height, glyphs, numGlyphs, outline_scale(width, render_scale()), &outlines, &out->outlinedData);
}

void remove_letters(LetterSheets* sheets)
{
    if (sheets->scaled >= 0) cGraphicsMan::TheGraphicsMan->RemoveTexture(sheets->scaled);
    if (sheets->outlined >= 0) cGraphicsMan::TheGraphicsMan->RemoveTexture(sheets->outlined);
    sys_free(sheets->scaledData);
    sys_free(sheets->outlinedData);
    *sheets = {};
}

int letters_texture(int original, const LetterSheets& sheets)
{
    const char* fonts = option_is("fonts", "original") ? "original" : option_is("fonts", "scaled") ? "scaled" : "";
    const int scaled = sheets.scaled >= 0 ? sheets.scaled : original;
    return letters_sheet(fonts, original, scaled, sheets.outlined >= 0 ? sheets.outlined : scaled);
}

} // namespace port
