// Read-only access to the game's files, unpacked from the user's own disc when SSX 3 was installed (the install's
// files/ folder, laid out like the disc).
//
// The PS2 game reads everything through the CD/DVD drive ("cdrom0:\\DATA\\...;1"). The port keeps those paths and
// serves them from that folder.
#pragma once

#include <stdint.h>
#include <stdio.h>

#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>

namespace port {

struct GameFile {
    std::filesystem::path path;
    uint32_t size = 0;   // bytes
    uint32_t sector = 0; // where the file would start on a disc holding the files in path order (2048-byte sectors)
    std::mutex lock;     // guards stream
    FILE* stream = nullptr; // opened at the first read and kept open

    ~GameFile();
};

class GameFiles {
public:
    // Indexes every file under folder (UTF-8). Returns false if there are none.
    bool open(const std::string& folder);
    bool is_open() const { return !m_files.empty(); }

    // Closes the files left open by reading.
    void close_streams();

    // Looks up a disc path, or returns null. Accepts the game's forms: "cdrom0:\\DATA\\FE\\FE.BIG;1", "\\DATA\\..",
    // "data/fe/fe.big". Case-insensitive; the ";1" version suffix is optional. The file lives as long as this.
    GameFile* find(const char* path) const;

    // Reads up to size bytes at offset. Any thread. Returns the bytes read.
    size_t read(GameFile& file, uint64_t offset, void* dst, size_t size);

    static std::string normalise(const char* path);

private:
    std::unordered_map<std::string, std::unique_ptr<GameFile>> m_files; // normalised path -> file
};

// The files the game runs from, opened at start-up.
GameFiles& game_files();

} // namespace port
