// Read-only access to the game's files, unpacked from the user's own disc when the game was installed (the install's
// files/ folder, laid out like the disc).
//
// The PS2 game reads everything through the CD/DVD drive ("cdrom0:\\DATA\\...;1"). The port keeps those paths and
// serves them from that folder.
//
// An archive ("DATA/CHAR/MDLPS2.BIG") can be a folder there instead of a file: DATA/CHAR/MDLPS2, with the archive's files
// in it (docs/plans/ssx3-bigless-install.md).
#pragma once

#include <stdint.h>
#include <stdio.h>

#include <atomic>
#include <filesystem>
#include <list>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "../../../common/port/mod_files.h"

namespace port {

struct GameFile;

// Some of the bytes of a file that mods change: `size` from `at` on are those of another file from `offset`.
struct GameFilePiece {
    uint64_t at = 0, size = 0, offset = 0;
    GameFile* from = nullptr;
};

struct GameFile {
    std::filesystem::path path;
    uint32_t size = 0;   // bytes
    uint32_t sector = 0; // where the file would start on a disc holding the files in path order (2048-byte sectors)
    std::mutex lock;     // guards stream
    std::vector<GameFilePiece> pieces; // in order; without any it is the file at path
    FILE* stream = nullptr; // opened at the first read, and kept open while it is among the last ones read

    ~GameFile();
};

class GameFiles {
public:
    // How many files are kept open for the next read; past that the one left alone for longest is closed. The C library
    // stops at 512, and the port has others open too (saves, the host device's 64).
    static constexpr size_t kMaxOpen = 256;

    // Indexes every file under folder (UTF-8). Returns false if there are none.
    bool open(const std::string& folder);
    // Lays the player's mods over them, by the list that the host has (mod_list). Before anything is read.
    bool add_mods(const std::string& list);
    bool is_open() const { return !m_files.empty(); }

    // Closes the files left open by reading.
    void close_streams();
    size_t open_streams();

    // Looks up a disc path, or returns null. Accepts the game's forms: "cdrom0:\\DATA\\FE\\FE.BIG;1", "\\DATA\\..",
    // "data/fe/fe.big". Case-insensitive; the ";1" version suffix is optional. The file lives as long as this.
    GameFile* find(const char* path) const;

    // The folder an archive's files are in, for the archive's path ("data/char/mdlps2.big" gives "data/char/mdlps2"), or ""
    // when there is no such folder.
    std::string find_archive(const char* path) const;

    // Looks up a file in such a folder by its name in the archive, with either kind of slash.
    GameFile* find_member(const std::string& archive, const char* member) const;

    // Reads up to size bytes at offset. Any thread. Returns the bytes read.
    size_t read(GameFile& file, uint64_t offset, void* dst, size_t size);

    // The mods' picture that a texture shows instead of its pixels, or null.
    const ModPicture* picture_of(const void* pixels) const
    {
        const uint32_t id = m_pictures.empty() ? 0 : read_picture_mark(static_cast<const uint8_t*>(pixels));
        return id != 0 && id <= m_pictures.size() ? &m_pictures[id - 1] : nullptr;
    }

    // The outfits and boards that mods bring.
    const std::vector<ModOutfit>& outfits() const { return m_outfits; }
    const std::vector<ModBoard>& boards() const { return m_boards; }

    // The courses that mods bring, and which one is ridden (-1: one of the game's own): from then on its files are found in place
    // of the archive that it is made from and of what else it swaps. Not while one of those is read.
    const std::vector<ModCourse>& courses() const { return m_courses; }
    void ride_course(int course) { m_course = course; }
    int ridden_course() const { return m_course; }

    static std::string normalise(const char* path);

private:
    void note_read(GameFile& file);
    void place();
    size_t read_stream(GameFile& file, uint64_t offset, void* dst, size_t size);

    std::unordered_map<std::string, std::unique_ptr<GameFile>> m_files; // normalised path -> file
    std::unordered_set<std::string> m_folders;                          // normalised paths

    std::unordered_map<std::string, std::unique_ptr<GameFile>> m_sources; // what the pieces are of, by path
    std::vector<ModPicture> m_pictures;
    std::vector<ModOutfit> m_outfits;
    std::vector<ModBoard> m_boards;
    std::vector<ModCourse> m_courses;
    std::atomic<int> m_course{ -1 };

    std::mutex m_open_lock; // taken after a file's own lock
    std::list<GameFile*> m_open; // the files with a stream, the last one read first
};

// The files the game runs from, opened at start-up.
GameFiles& game_files();

} // namespace port
