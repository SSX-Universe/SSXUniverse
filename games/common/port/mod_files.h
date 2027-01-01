// The mods of a game as its port sees them: the list that BuildModOverlay wrote (ssx/games/common/mod_overlay.h). Of its own
// accord it needs nothing but the standard library, as both the launcher's side and the games' ports, which are other
// compilers' and have their own, use it.
//
//   ssxmods 1
//   file <size> <path, lower case>             a file that is changed or new, made of the pieces after it
//   piece <at> <size> <offset> <path>          `size` bytes of another file from `offset`, that are its bytes from `at`
//   picture <id> <width> <height> <path>       a PNG in place of the texture with its mark; no path: the texture stays, for its maps
//   bump <id> <width> <height> <path>          of the picture before it: its normal map
//   gloss <id> <width> <height> <path>         and how much and in which colour it shines
//   dim <id> <number> <number> -               the picture is to be drawn at that part of its brightness, the one over the other
//   own <id> <number> <number> -               of one without a path: the 16 bytes that its mark went over, as two big-endian numbers
//   numbered <number> <id> 0 <archive>         such a picture for a texture that the game streams out of an archive, by the
//                                              number the game has for it; the port puts the mark into it as it arrives
//   outfit <character>\t<id>\t<name>           one that the game is to list beside its own
//   wears <part>\t<path>                       of the outfit before it: the file in place of the character's <part> ("suit")
//   item <character>\t<piece>\t<id>\t<name>   another version of one of the game's pieces of clothing, by its number
//   has <what>\t<value>                        of the item before it, where it differs from that piece: "paint", the PNG to lay
//                                              over its texture, and "icon", the one for the lists. A port leaves out what it
//                                              doesn't know, so that there can be more of these
//   board <type>\t<id>\t<name>\t<path>        a board of one of the game's types, by its number, and its texture's file (where
//                                              pieces are items, the PNG to lay over the texture, and
//                                              then \t and the PNG for the lists, or nothing)
//   course <archive>\t<file>\t<screen>\t<banner>\t<id>\t<name>\t<about>
//                                              a course of a mod's own: while it is ridden, <file> is read in place of the
//                                              archive of the game's course that it is made from. A square and a wide picture
//                                              of it by their ids, or 0; the mod's id and name, and a line about it (none: what
//                                              the game says of its own)
//   swap <path>\t<file>                        while the course before it is ridden, <file> is read for <path> too
//   detail <what>\t<value>                     of the course before it, where it differs from the game's: "location", "difficulty",
//                                              "drop" and "length" as texts, "marker" (across and down the map, 0 to 1) or
//                                              "marker_of" (as the course with that archive), "void" (red, green and blue to 255),
//                                              "showoff_time" (hundredths of a second), "showoff_medals" (gold, silver, bronze)
#pragma once

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <utility>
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
    std::string path; // none: the game's own stays
    std::string bump, gloss; // its maps, or none
    float brightness = 1.0f; // what it is multiplied by as it is drawn
    uint8_t own[16] = {}; // without a path: what the game's has in place of the mark
};

struct ModNumbered {
    uint32_t number = 0, id = 0;
    std::string archive;
};

struct ModOutfit {
    std::string character; // as in the names of the game's files
    std::string id, name;
    std::vector<std::pair<std::string, std::string>> wears; // a part and its file
};

struct ModBoard {
    int type = 0; // the game's number for it: 0 BX, 1 Freestyle, 2 Alpine in the two games that have them, a shape in SSX 3
    std::string id, name, file, icon;
};

struct ModItem {
    std::string character;
    int piece = 0;
    std::string id, name;
    std::vector<std::pair<std::string, std::string>> has;
    // What it has of its own, or null for what the game's piece has.
    const char* own(const char* what) const
    {
        for (const auto& [key, value] : has) {
            if (key == what) return value.c_str();
        }
        return nullptr;
    }
};

struct ModCourse {
    std::string archive, file, id, name, about;
    uint32_t screen = 0, banner = 0;
    std::vector<std::pair<std::string, std::string>> swaps, details;
    // One of its details, or null for what the game's course has.
    const char* own(const char* what) const
    {
        for (const auto& [key, value] : details) {
            if (key == what) return value.c_str();
        }
        return nullptr;
    }
};

struct ModList {
    std::vector<ModFile> files;
    std::vector<ModPicture> pictures; // by id, from 1
    std::vector<ModNumbered> numbered;
    std::vector<ModOutfit> outfits;
    std::vector<ModItem> items;
    std::vector<ModBoard> boards;
    std::vector<ModCourse> courses;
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
        if (kind == "board" || kind == "item" || kind == "has" || kind == "course" || kind == "swap" || kind == "detail") {
            std::vector<std::string> parts(1);
            for (const char c : line.substr(space + 1)) {
                if (c == '\t') parts.emplace_back();
                else parts.back() += c;
            }
            if (kind == "course") {
                if (parts.size() != 7) return false;
                const uint32_t screen = (uint32_t)strtoul(parts[2].c_str(), nullptr, 10), banner = (uint32_t)strtoul(parts[3].c_str(), nullptr, 10);
                if (screen > out.pictures.size() || banner > out.pictures.size()) return false;
                out.courses.push_back({ parts[0], parts[1], parts[4], parts[5], parts[6], screen, banner, {}, {} });
                continue;
            }
            if (kind == "swap" || kind == "detail") {
                if (parts.size() != 2 || out.courses.empty()) return false;
                (kind == "swap" ? out.courses.back().swaps : out.courses.back().details).emplace_back(parts[0], parts[1]);
                continue;
            }
            if (kind == "has") {
                if (parts.size() != 2 || out.items.empty()) return false;
                out.items.back().has.emplace_back(parts[0], parts[1]);
                continue;
            }
            if (kind == "item") {
                if (parts.size() != 4 || parts[1].empty() || parts[1].size() > 5 || parts[1].find_first_not_of("0123456789") != std::string::npos) return false;
                out.items.push_back({ parts[0], atoi(parts[1].c_str()), parts[2], parts[3], {} });
                continue;
            }
            if (parts.size() < 4 || parts.size() > 5 || parts[0].empty() || parts[0].size() > 2 || parts[0].find_first_not_of("0123456789") != std::string::npos) return false;
            out.boards.push_back({ atoi(parts[0].c_str()), parts[1], parts[2], parts[3], parts.size() > 4 ? parts[4] : std::string() });
            continue;
        }
        if (kind == "outfit" || kind == "wears") {
            const std::string rest = line.substr(space + 1);
            const size_t tab = rest.find('\t'), second = tab == std::string::npos ? tab : rest.find('\t', tab + 1);
            if (tab == std::string::npos) return false;
            if (kind == "outfit") {
                if (second == std::string::npos) return false;
                out.outfits.push_back({ rest.substr(0, tab), rest.substr(tab + 1, second - tab - 1), rest.substr(second + 1), {} });
            } else {
                if (out.outfits.empty()) return false;
                out.outfits.back().wears.push_back({ rest.substr(0, tab), rest.substr(tab + 1) });
            }
            continue;
        }
        const int numbers = kind == "file" ? 1 : kind == "piece" || kind == "picture" || kind == "numbered" || kind == "bump" || kind == "gloss" || kind == "own" || kind == "dim" ? 3 : 0;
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
        } else if (kind == "numbered") {
            if (n[0] > 0xFFFFFFFF || n[1] == 0 || n[1] > out.pictures.size()) return false;
            out.numbered.push_back({ (uint32_t)n[0], (uint32_t)n[1], path });
        } else if (kind != "picture") {
            if (n[0] == 0 || n[0] != out.pictures.size()) return false;
            ModPicture& of = out.pictures.back();
            if (kind == "own") {
                for (int i = 0; i < 16; i++) of.own[i] = (uint8_t)(n[1 + i / 8] >> (56 - i % 8 * 8));
            } else if (kind == "dim") {
                if (n[1] == 0 || n[2] == 0) return false;
                of.brightness = (float)n[1] / (float)n[2];
            } else {
                (kind == "bump" ? of.bump : of.gloss) = path;
            }
        } else {
            if (n[0] != out.pictures.size() + 1) return false;
            out.pictures.push_back({ (uint32_t)n[1], (uint32_t)n[2], path, {}, {}, 1.0f, {} });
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

// Has the host show a mod's picture in place of a texture that goes to it (SsxGfxTextureCommand). The game's own picture may
// fill only a part of its texture, from the top left. What is solid is 128 on the console.
template <typename Command>
void set_mod_picture(Command& upload, const ModPicture& picture, float across = 1.0f, float down = 1.0f)
{
    upload.picture = picture.path.empty() ? nullptr : picture.path.c_str();
    upload.bump = picture.bump.empty() ? nullptr : picture.bump.c_str();
    upload.gloss = picture.gloss.empty() ? nullptr : picture.gloss.c_str();
    upload.picture_across = across;
    upload.picture_down = down;
    upload.picture_alpha = 128.0f / 255.0f;
    upload.picture_brightness = picture.brightness;
}

// The game's own pixels as they were, while a texture whose picture stays is read (ModPicture::own).
class UnmarkedPixels {
public:
    UnmarkedPixels(const void* pixels, const ModPicture* picture)
        : m_at(picture && picture->path.empty() ? const_cast<uint8_t*>(static_cast<const uint8_t*>(pixels)) : nullptr)
    {
        if (!m_at) return;
        memcpy(m_mark, m_at, sizeof(m_mark));
        memcpy(m_at, picture->own, sizeof(m_mark));
    }
    ~UnmarkedPixels()
    {
        if (m_at) memcpy(m_at, m_mark, sizeof(m_mark));
    }
    UnmarkedPixels(const UnmarkedPixels&) = delete;
    UnmarkedPixels& operator=(const UnmarkedPixels&) = delete;

private:
    uint8_t* m_at;
    uint8_t m_mark[16];
};

} // namespace port
