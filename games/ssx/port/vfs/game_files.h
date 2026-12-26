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

#include <filesystem>
#include <list>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace port {

struct GameFile {
    std::filesystem::path path;
    uint32_t size = 0;   // bytes
    uint32_t sector = 0; // where the file would start on a disc holding the files in path order (2048-byte sectors)
    std::mutex lock;     // guards stream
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

    static std::string normalise(const char* path);

private:
    void note_read(GameFile& file);

    std::unordered_map<std::string, std::unique_ptr<GameFile>> m_files; // normalised path -> file
    std::unordered_set<std::string> m_folders;                          // normalised paths

    std::mutex m_open_lock; // taken after a file's own lock
    std::list<GameFile*> m_open; // the files with a stream, the last one read first
};

// The files the game runs from, opened at start-up.
GameFiles& game_files();

} // namespace port
