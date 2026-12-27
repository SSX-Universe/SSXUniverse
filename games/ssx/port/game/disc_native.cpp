// The port's disc file layer, as SSX Tricky's port has it: the native counterpart of util/discfilesys.cpp (left out of
// the build), which walked the disc's ISO 9660 directories into a table and read files by sector. Here the files are
// the install's own (vfs/game_files.h), found by path and read at once. The game's file system above it
// (realcore/file/ps2/filesys.cpp and filedev.cpp) stays as it is, as SSX 3's port keeps the game's own file code
// above its file layer.
//
// A thread of its own reads the data, as the PS2's drive did while the game went on: a rider's words or the next piece of a
// song come from the disk in the middle of a race, which a slow disk would otherwise hold up. The file system hears that it
// is there from port_disc_checkread, the synchronous task it polls, and starts one read at a time.
#include <string.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "../core/log.h"
#include "../core/threads.h"
#include "../vfs/game_files.h"
#include "util/discfilesys.h"

namespace {

void (*g_callback)(int success) = nullptr;

// The read port_disc_checkread is still to report: 0 none, 1 done, -1 failed.
std::atomic<int> g_finished{0};

// The read under way, for the reader's thread.
struct Request {
    port::GameFile* file = nullptr; // none: there is no read
    void* data = nullptr;
    int offset = 0, length = 0;
};
std::mutex g_request_lock;
std::condition_variable g_request_changed;
Request g_request;
bool g_reader = false; // its thread is there

void read_requests()
{
    std::unique_lock<std::mutex> guard(g_request_lock);
    for (;;) {
        port::wait_or_leave(g_request_changed, guard, [] { return g_request.file != nullptr; });
        const Request r = g_request;
        guard.unlock();
        const bool ok = port::game_files().read(*r.file, (uint64_t)r.offset, r.data, (size_t)r.length) == (size_t)r.length;
        if (!ok) PORT_LOGE("could not read %d bytes at %d of %s", r.length, r.offset, r.file->path.u8string().c_str());
        guard.lock();
        g_request.file = nullptr;
        g_finished = ok ? 1 : -1;
        g_request_changed.notify_all();
    }
}

// Entries handed out by findDiscFileIndex, numbered from 1 as the game's table was. Grows as files are found.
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

extern "C" int port_disc_checkread(void);
extern "C" void SYNCTASK_add(int (*func)(void), int interval, int delay);

// Returns the number of files there are (the PS2's table size), or 0 without them.
int initDiscFileSystem(int, int, tDiscFile* files, void (*callback)(int success))
{
    (void)files;
    g_callback = callback;
    g_finished = 0;
    SYNCTASK_add(port_disc_checkread, 0, 0);
    {
        std::lock_guard<std::mutex> guard(g_entries_lock);
        g_entries.clear();
        g_entry_of.clear();
    }
    return port::game_files().is_open() ? 1 : 0;
}

// Looks a path up and gives its entry number, from 1. Returns 1 when found, else 0 (and entry 0).
int findDiscFileIndex(const char* name, int, int* index)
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

// Has size bytes at offset of a file read (no further than its end); port_disc_checkread tells the file system when they are
// there. Returns the number of bytes the read gives.
int startDiscFileRead(int file, char* data, int offset, int size)
{
    port::GameFile* f = entry(file);
    if (!f || offset < 0) {
        g_finished = -1;
        return 0;
    }
    int length = (int)f->size - offset < size ? (int)f->size - offset : size;
    if (length <= 0) {
        g_finished = 1;
        return 0;
    }
    std::unique_lock<std::mutex> guard(g_request_lock);
    if (!g_reader) {
        g_reader = true;
        port::start_thread(read_requests).detach();
    }
    port::wait_or_leave(g_request_changed, guard, [] { return g_request.file == nullptr; }); // there is never one
    g_request.file = f;
    g_request.data = data;
    g_request.offset = offset;
    g_request.length = length;
    g_request_changed.notify_all();
    return length;
}

// An entry's size, and its path if name is given. index is from 1.
int getDiscFileInfo(int index, char* name, int* size)
{
    port::GameFile* f = entry(index);
    int bytes = f ? (int)f->size : 0;
    if (name) {
        std::string path = f ? f->path.generic_u8string() : std::string();
        strncpy(name, path.c_str(), 0x40);
    }
    if (size) *size = bytes;
    return bytes;
}

// The synchronous task: tells the file system a read has finished.
extern "C" int port_disc_checkread(void)
{
    int finished = g_finished.exchange(0);
    if (finished != 0 && g_callback) g_callback(finished > 0 ? 1 : 0);
    return 0;
}

// For who does nothing but wait for a file: waits a moment for the read under way and tells the file system of its end at
// once, which then starts the next piece. The synchronous tasks run only once a tick of the game's timer, which was no
// longer than the PS2's drive took for a piece; here that wait was nearly all of the time a big file took.
extern "C" void port_disc_wait(void)
{
    {
        std::unique_lock<std::mutex> guard(g_request_lock);
        g_request_changed.wait_for(guard, std::chrono::milliseconds(1), [] { return g_request.file == nullptr; });
    }
    port_disc_checkread();
}
