// PS2 SDK shim: libcdvd and the sifdev file calls (sceOpen/sceRead/...), served from the user's disc image.
//
// The EE game asked the IOP to read the DVD and waited for a callback. Here reads are synchronous: by the
// time sceCdRead returns the data is in the buffer, sceCdSync reports "done", and the registered callback
// runs straight away, which the game handles the same as a fast drive.
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include <mutex>
#include <string>

#include "../core/arena.h"
#include "../core/log.h"
#include "../vfs/iso9660.h"
#include "libcdvd.h"
#include "sifdev.h"

namespace {

void (*g_cd_callback)(int) = nullptr;
int g_cd_error = 0;

// Open files: the fd is an index into this table. Disc files only; writes go to the memory card shim.
struct OpenFile {
    bool used = false;
    port::IsoEntry entry;
    uint64_t pos = 0;
};
constexpr int MAX_FILES = 64;
OpenFile g_files[MAX_FILES];
std::mutex g_files_lock;

constexpr int SCECdFuncRead = 1;

} // namespace

extern "C" {

int sceCdInit(int mode)
{
    (void)mode;
    return port::disc().is_open() ? 1 : 0;
}

int sceCdMmode(int media)
{
    (void)media;
    return 1;
}

int sceCdRead(unsigned int lbn, unsigned int sectors, void* buf, sceCdRMode* mode)
{
    (void)mode;
    if (!port::disc().read_sectors(lbn, sectors, buf)) {
        g_cd_error = 0x32; // SCECdErREAD
        PORT_LOGE("sceCdRead: lbn %u x %u out of range", lbn, sectors);
        return 0;
    }
    g_cd_error = 0;
    if (g_cd_callback) g_cd_callback(SCECdFuncRead);
    return 1;
}

int sceCdSync(int mode)
{
    (void)mode;
    return 0; // nothing pending
}

int sceCdDiskReady(int mode)
{
    (void)mode;
    return 2; // SCECdComplete
}

int sceCdGetError(void) { return g_cd_error; }

int sceCdGetDiskType(void) { return 0x14; } // SCECdPS2DVD

int sceCdGetToc(unsigned char* toc)
{
    memset(toc, 0, 1024);
    return 1;
}

void* sceCdCallback(void* func)
{
    void* old = (void*)g_cd_callback;
    g_cd_callback = (void (*)(int))func;
    return old;
}

int sceCdInitEeCB(int priority, void* stack, int size)
{
    (void)priority;
    (void)stack;
    (void)size;
    return 0;
}

int sceCdPowerOff(int* result)
{
    if (result) *result = 0;
    return 1;
}

void sceCdPOffCallback(void (*callback)(int), int arg)
{
    (void)callback;
    (void)arg;
}

int sceCdTrayReq(int mode, unsigned int* traycnt)
{
    (void)mode;
    if (traycnt) *traycnt = 0; // the tray never opens
    return 1;
}

// --- sifdev file calls -------------------------------------------------------------------------------

int sceOpen(const char* path, int flags, ...)
{
    if ((flags & 3) != 1 /* SCE_RDONLY */) {
        PORT_LOGW("sceOpen(%s): only reading from the disc is supported", path);
        return -1;
    }
    port::IsoEntry entry;
    if (!port::disc().find(path, entry) || entry.is_dir) {
        PORT_LOGW("sceOpen(%s): not on the disc", path);
        return -2; // ENOENT
    }
    std::lock_guard<std::mutex> lock(g_files_lock);
    for (int fd = 0; fd < MAX_FILES; fd++) {
        if (!g_files[fd].used) {
            g_files[fd] = OpenFile{true, entry, 0};
            return fd + 3; // keep clear of 0..2
        }
    }
    return -24; // EMFILE
}

static OpenFile* file_of(int fd)
{
    fd -= 3;
    if (fd < 0 || fd >= MAX_FILES || !g_files[fd].used) return nullptr;
    return &g_files[fd];
}

int sceClose(int fd)
{
    std::lock_guard<std::mutex> lock(g_files_lock);
    OpenFile* f = file_of(fd);
    if (!f) return -9; // EBADF
    f->used = false;
    return 0;
}

int sceLseek(int fd, int offset, int whence)
{
    std::lock_guard<std::mutex> lock(g_files_lock);
    OpenFile* f = file_of(fd);
    if (!f) return -9;
    int64_t base = whence == 0 ? 0 : whence == 1 ? (int64_t)f->pos : (int64_t)f->entry.size;
    int64_t pos = base + offset;
    if (pos < 0) return -22; // EINVAL
    f->pos = (uint64_t)pos;
    return (int)pos;
}

int sceRead(int fd, void* buf, int nbyte)
{
    OpenFile copy;
    {
        std::lock_guard<std::mutex> lock(g_files_lock);
        OpenFile* f = file_of(fd);
        if (!f) return -9;
        copy = *f;
    }
    size_t got = port::disc().read(copy.entry, copy.pos, buf, (size_t)nbyte);
    std::lock_guard<std::mutex> lock(g_files_lock);
    if (OpenFile* f = file_of(fd)) f->pos += got;
    return (int)got;
}

int sceWrite(int fd, const void* buf, int nbyte)
{
    // fd 1/2 are the EE's stdout/stderr (the game's debug printf).
    if (fd == 1 || fd == 2) {
        PORT_LOGI("%.*s", nbyte, (const char*)buf);
        return nbyte;
    }
    return -30; // EROFS: the disc is read-only
}

// --- IOP modules: there is no IOP; every module "loads" and the game's RPCs are handled by port code. ---

int sceSifLoadModule(const char* filename, int args, const char* argp)
{
    (void)args;
    (void)argp;
    PORT_LOGI("IOP module %s: not needed natively", filename);
    static int next_id = 1;
    return next_id++;
}

int sceSifStopModule(int modid, int args, const char* argp, int* result)
{
    (void)modid;
    (void)args;
    (void)argp;
    if (result) *result = 0;
    return 0;
}

int sceSifUnloadModule(int modid)
{
    (void)modid;
    return 0;
}

void sceSifInitIopHeap(void) {}

int sceFsReset(void) { return 0; }

// The IOP heap held sound banks and streaming buffers; the port keeps them in the arena.
void* sceSifAllocIopHeap(int size) { return port::arena_alloc((size_t)size, 64); }

int sceSifFreeIopHeap(void* addr)
{
    port::arena_free(addr);
    return 0;
}

int sceDevctl(const char* devname, int cmd, const void* arg, unsigned int arglen, void* bufp, unsigned int buflen)
{
    (void)devname;
    (void)cmd;
    (void)arg;
    (void)arglen;
    if (bufp && buflen) memset(bufp, 0, buflen);
    return 0;
}

int sceSifSearchModuleByName(const char* name)
{
    (void)name;
    return -1; // not resident
}

} // extern "C"
