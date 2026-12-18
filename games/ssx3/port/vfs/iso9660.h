// Read-only access to the files on the user's own SSX 3 disc image (an ISO 9660 .iso).
//
// The PS2 game reads everything through the CD/DVD drive ("cdrom0:\\DATA\\...;1"). The port keeps those
// paths and serves them from the disc image the user copies to the headset, so no game data is ever
// extracted, converted or shipped with the port.
#pragma once

#include <stdint.h>
#include <stdio.h>

#include <mutex>
#include <string>
#include <unordered_map>

namespace port {

struct IsoEntry {
    uint32_t lba = 0;  // first 2048-byte sector
    uint32_t size = 0; // bytes
    bool is_dir = false;
};

class IsoImage {
public:
    ~IsoImage();

    // Opens the image and indexes every file. Returns false if it is not an ISO 9660 image.
    bool open(const char* path);
    bool is_open() const { return m_file != nullptr; }

    // Looks up a disc path. Accepts the game's forms: "cdrom0:\\DATA\\FE\\FE.BIG;1", "\\DATA\\..",
    // "data/fe/fe.big". Case-insensitive; the ";1" version suffix is optional.
    bool find(const char* path, IsoEntry& out) const;

    // Reads `size` bytes at `offset` into the file. Thread-safe. Returns bytes read.
    size_t read(const IsoEntry& entry, uint64_t offset, void* dst, size_t size);

    // Reads whole 2048-byte sectors (sceCdRead). Returns false past the end of the image.
    bool read_sectors(uint32_t lba, uint32_t count, void* dst);

    static std::string normalise(const char* path);

private:
    bool index_dir(uint32_t lba, uint32_t size, const std::string& prefix, int depth);

    FILE* m_file = nullptr;
    uint64_t m_image_size = 0;
    std::mutex m_lock;
    std::unordered_map<std::string, IsoEntry> m_entries; // normalised path -> entry
};

// The disc the game runs from, opened at start-up.
IsoImage& disc();

} // namespace port
