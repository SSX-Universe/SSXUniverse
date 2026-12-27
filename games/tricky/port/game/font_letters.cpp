#include "game/font_letters.h"

#include "../../../common/port/font_letters.h"
#include "game/port_game.h"
#include "render/font.h"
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

LetterSheet make_sheet(const char* sheet, int width, int height, const tGlyph* glyphs, int numGlyphs, int scale,
                       const ssx_letters::LetterOutlines* outlines)
{
    LetterSheet out;
    out.scale = scale;
    out.pixels.assign((size_t)width * scale * height * scale, 0);
    enlarge_letters(reinterpret_cast<unsigned char*>(out.pixels.data()), width, height, glyphs, numGlyphs, scale,
                    [&](int x, int y) { return sheet[(size_t)y * width + x] / 15.0f; }, outlines);
    return out;
}

} // namespace

void letters_from(const char* file)
{
    g_font_file = file;
}

LetterSheet scaled_letters(const char* sheet, int width, int height, const tGlyph* glyphs, int numGlyphs)
{
    return make_sheet(sheet, width, height, glyphs, numGlyphs, kLetterScale, nullptr);
}

LetterSheet outlined_letters(const char* sheet, int width, int height, const tGlyph* glyphs, int numGlyphs)
{
    const raw_vector<unsigned char> font = read_outlines();
    if (font.empty()) return {};
    const ssx_letters::LetterOutlines outlines(font.data(), font.size());
    return make_sheet(sheet, width, height, glyphs, numGlyphs, outline_scale(width, render_scale()), &outlines);
}

int letters_texture(int original, int scaled, int outlined)
{
    return letters_sheet(option_text("fonts").c_str(), original, scaled, outlined);
}

} // namespace port
