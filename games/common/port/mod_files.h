// The mods of a game as its port sees them: the list that BuildModOverlay wrote (ssx/games/common/mod_overlay.h). Of its own
// accord it needs nothing but the standard library, as both the launcher's side and the games' ports, which are other
// compilers' and have their own, use it.
//
//   ssxmods 1
//   file <size> <path, lower case>             a file that is changed or new, made of the pieces after it
//   piece <at> <size> <offset> <path>          `size` bytes of another file from `offset`, that are its bytes from `at`
//   picture <id> <width> <height> <path>       a PNG in place of the texture with its mark
#pragma once

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <vector>

namespace port {

struct ModPiece {
    uint64_t at = 0, size = 0, offset = 0;
    std::string path; // UTF-8
};

struct ModFile {
    uint64_t size = 0;
    std::string path;
    std::vector<ModPiece> pieces;
};

struct ModPicture {
    uint32_t width = 0, height = 0;
    std::string path;
};

struct ModList {
    std::vector<ModFile> files;
    std::vector<ModPicture> pictures; // by id, from 1
};

inline bool read_mod_list(const std::string& text, ModList& out)
{
    out = ModList();
    size_t at = text.find('\n');
    if (at == std::string::npos || text.compare(0, at, "ssxmods 1") != 0) return false;
    while (++at < text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        const std::string line = text.substr(at, end - at);
        at = end;
        const size_t space = line.find(' ');
        if (space == std::string::npos) continue;
        const std::string kind = line.substr(0, space);
        const int numbers = kind == "file" ? 1 : kind == "piece" || kind == "picture" ? 3 : 0;
        const char* p = line.c_str() + space;
        uint64_t n[3] = {};
        for (int i = 0; i < numbers; i++) {
            char* stop = nullptr;
            n[i] = strtoull(p, &stop, 10);
            if (stop == p || *stop != ' ') return false;
            p = stop;
        }
        if (numbers == 0) continue;
        const std::string path = p + 1;
        if (kind == "file") {
            out.files.push_back({ n[0], path, {} });
        } else if (kind == "piece") {
            if (out.files.empty()) return false;
            out.files.back().pieces.push_back({ n[0], n[1], n[2], path });
        } else {
            if (n[0] != out.pictures.size() + 1) return false;
            out.pictures.push_back({ (uint32_t)n[1], (uint32_t)n[2], path });
        }
    }
    return true;
}

// The mark in a texture's first 16 bytes: letters that no picture has by chance, the id and the id again the other way round.
inline void write_picture_mark(uint8_t* bytes, uint32_t id)
{
    memcpy(bytes, "\xA7SXm\x0Fod\x5C", 8);
    for (int i = 0; i < 4; i++) {
        bytes[8 + i] = (uint8_t)(id >> (8 * i));
        bytes[12 + i] = (uint8_t)(~id >> (8 * i));
    }
}

inline uint32_t read_picture_mark(const uint8_t* bytes)
{
    if (memcmp(bytes, "\xA7SXm\x0Fod\x5C", 8) != 0) return 0;
    uint32_t id = 0, other = 0;
    for (int i = 0; i < 4; i++) {
        id |= (uint32_t)bytes[8 + i] << (8 * i);
        other |= (uint32_t)bytes[12 + i] << (8 * i);
    }
    return id == ~other ? id : 0;
}

// A mod's picture as the texture that the game asked for. Of a texture of texWidth x texHeight the game's picture fills only
// width x height, from the top left corner, and what is beyond repeats its edge; this one does the same at its own size.
// `load` reads it (mod_picture). The console's alpha goes to 128: `out` has that. False when it can't be read.
template <typename Load, typename Pixels>
bool make_mod_texture(const ModPicture& picture, Load load, int width, int height, int texWidth, int texHeight, Pixels& out,
                      int& outWidth, int& outHeight)
{
    constexpr int kLongest = 8192; // of a texture on the oldest machines that can run this
    if (width <= 0 || height <= 0) return false;
    const int w = (int)picture.width, h = (int)picture.height;
    Pixels own((size_t)w * h * 4);
    if (!load(picture.path.c_str(), picture.width, picture.height, own.data())) return false;
    for (size_t i = 3; i < own.size(); i += 4) own[i] = (uint8_t)((own[i] * 128 + 127) / 255);
    outWidth = (int)((int64_t)texWidth * w / width);
    outHeight = (int)((int64_t)texHeight * h / height);
    if (outWidth < 1 || outHeight < 1 || outWidth > kLongest || outHeight > kLongest) return false;
    if (outWidth == w && outHeight == h) {
        out = static_cast<Pixels&&>(own);
        return true;
    }
    out.resize((size_t)outWidth * outHeight * 4);
    for (int y = 0; y < outHeight; y++) {
        const uint8_t* from = own.data() + (size_t)(y < h ? y : h - 1) * w * 4;
        uint8_t* to = out.data() + (size_t)y * outWidth * 4;
        for (int x = 0; x < outWidth; x++) memcpy(to + x * 4, from + (x < w ? x : w - 1) * 4, 4);
    }
    return true;
}

} // namespace port
