// The port's disc file layer: the native counterpart of realcore's CDVD_* (realcore/file/ps2/cdvd.cpp, left out of
// the build), which walked the disc's ISO 9660 directories into a table and read files by sector. Here the files are
// the install's own (vfs/game_files.h), found by path and read at once. The game's file system above it
// (realcore/file/ps2/filesys.cpp and filedev.cpp) stays as it is, as SSX 3's port keeps the game's own file code
// above its file layer.
//
// The data is read before CDVD_readstep returns, but the file system hears of it later, from CDVD_checkread, the
// synchronous task it polls, as on the PS2: its operations aren't made to finish inside the call that starts them.
#include <string.h>

#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "../core/log.h"
#include "../vfs/game_files.h"

// As the game's cdvd_internal.h has it.
struct tCdOptions {
    const char* Root;
    int NameLength;
    int MediaMode;
};

// The disc file system's options (cdvd.cpp's data, which bx code sets).
tCdOptions cdoptions = {"", 0x100, 0};

namespace {

void (*g_callback)(int success) = nullptr;

// The read CDVD_checkread is still to report: 0 none, 1 done, -1 failed.
std::atomic<int> g_finished{0};

// Entries handed out by CDVD_findfile, numbered from 1 as the game's table was. Grows as files are found.
std::mutex g_entries_lock;
std::vector<port::GameFile*> g_entries;
std::unordered_map<port::GameFile*, int> g_entry_of;

port::GameFile* entry(int index)
{
    std::lock_guard<std::mutex> guard(g_entries_lock);
    if (index < 1 || index > (int)g_entries.size()) return nullptr;
    return g_entries[index - 1];
}

} // namespace

extern "C" {

int CDVD_checkread(void);
void SYNCTASK_add(int (*func)(void), int interval, int delay);

// Returns the number of files there are (the PS2's table size), or 0 without them.
int CDVD_init(int count, char* files, void (*callback)(int success))
{
    (void)count;
    (void)files;
    g_callback = callback;
    g_finished = 0;
    SYNCTASK_add(CDVD_checkread, 0, 0);
    {
        std::lock_guard<std::mutex> guard(g_entries_lock);
        g_entries.clear();
        g_entry_of.clear();
    }
    return port::game_files().is_open() ? 1 : 0;
}

// Looks a path up and gives its entry number, from 1. Returns 1 when found, else 0 (and entry 0).
int CDVD_findfile(const char* name, unsigned int, int* index)
{
    port::GameFile* file = port::game_files().find(name);
    if (!file) {
        *index = 0;
        return 0;
    }
    std::lock_guard<std::mutex> guard(g_entries_lock);
    auto it = g_entry_of.find(file);
    if (it == g_entry_of.end()) {
        g_entries.push_back(file);
        it = g_entry_of.emplace(file, (int)g_entries.size()).first;
    }
    *index = it->second;
    return 1;
}

// Reads size bytes at offset of a file (no further than its end), then tells the file system the read is finished.
// Returns the number of bytes the read gives.
int CDVD_readstep(int file, void* data, int offset, int size)
{
    port::GameFile* f = entry(file);
    int length = 0;
    bool ok = false;
    if (f && offset >= 0) {
        length = (int)f->size - offset < size ? (int)f->size - offset : size;
        if (length < 0) length = 0;
        ok = port::game_files().read(*f, (uint64_t)offset, data, (size_t)length) == (size_t)length;
        if (!ok) PORT_LOGE("could not read %d bytes at %d of %s", length, offset, f->path.u8string().c_str());
    }
    g_finished = ok ? 1 : -1;
    return length;
}

// An entry's size, and its path if name is given. index is from 1.
int CDVD_getentry(int index, char* name, int* size)
{
    port::GameFile* f = entry(index);
    int bytes = f ? (int)f->size : 0;
    if (name) {
        std::string path = f ? f->path.generic_u8string() : std::string();
        strncpy(name, path.c_str(), cdoptions.NameLength);
    }
    if (size) *size = bytes;
    return bytes;
}

// The synchronous task: tells the file system a read has finished.
int CDVD_checkread(void)
{
    int finished = g_finished.exchange(0);
    if (finished != 0 && g_callback) g_callback(finished > 0 ? 1 : 0);
    return 0;
}

int CDVD_recoverread(void)
{
    return 0;
}

} // extern "C"
