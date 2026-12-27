// The devices under the port's realcore file system (see filesys_native.h), and the native replacement of
// realcore/file/ps2/cdvd.c (CDVD_*), which the build leaves out.
//
// The PS2 code scanned the disc's ISO 9660 directories into a hashed file table at start-up (CDVD_init), and read
// files through the CD library with a reader thread woken by the drive's callback. Here the disc is the folder its files
// were unpacked into when the game was installed, already indexed by port::game_files(): CDVD_findfile looks a path up
// there and gives it an entry number from a table filled as files are first looked up, and reads are plain file reads.
// There is no drive, so nothing ever fails and needs recovering, and the tray never opens.
//
// Host files ("host0:" paths, and writes to disc paths) are ordinary files under port::save_directory():
//   host0:<path>             -> <save>/host/<path>
//   disc path opened to write -> <save>/cd/<path>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <filesystem>
#include <system_error>

#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "../core/log.h"
#include "../core/open_file.h"
#include "../vfs/game_files.h"
#include "filesys.h"
#include "filesys_native.h"
#include "port_game.h"

// --- data the excluded units defined ----------------------------------------------------------------------

// The disc file system's settings (cdvd.c's .data; C linkage from filesys.h). Natively only NameLength is used
// (the length CDVD_getentry copies); the root directory and media mode don't apply.
tCdOptions cdoptions = { (char*)"", 0x100, 0, 0 };

// Set by ps2main.cpp's disc tray task when the tray had been opened (network/gamecomm.h). There is no tray,
// so it stays 0.
int gDiscTrayOpened = 0;

void clearDiscTrayOpened()
{
    gDiscTrayOpened = 0;
}

namespace {

// --- disc entries ------------------------------------------------------------------------------------------

struct CdFile {
    port::GameFile* file;
    std::string name; // the path as CDVD_findfile built it ("/DATA/FE/FE.BIG")
};

std::mutex g_cd_lock;
std::vector<CdFile> g_cd_files;                  // entry number - 1 -> file
std::unordered_map<std::string, int> g_cd_index; // normalised path -> entry number
std::vector<std::string> g_cd_folders;           // handle number - 1 -> an archive's folder (GameFiles::find_archive)

// The entry number of a file, given one when it is first met. key is its normalised path.
int cd_number(const std::string& key, port::GameFile* file, const char* name)
{
    std::lock_guard<std::mutex> lock(g_cd_lock);
    auto it = g_cd_index.find(key);
    if (it != g_cd_index.end()) return it->second;
    g_cd_files.push_back(CdFile{ file, name });
    int index = (int)g_cd_files.size();
    g_cd_index.emplace(key, index);
    return index;
}

int folder_number(const std::string& folder)
{
    std::lock_guard<std::mutex> lock(g_cd_lock);
    for (size_t i = 0; i < g_cd_folders.size(); i++) {
        if (g_cd_folders[i] == folder) return (int)i + 1;
    }
    g_cd_folders.push_back(folder);
    return (int)g_cd_folders.size();
}

bool cd_entry(int index, CdFile* out)
{
    std::lock_guard<std::mutex> lock(g_cd_lock);
    if (index < 1 || index > (int)g_cd_files.size()) return false;
    *out = g_cd_files[index - 1];
    return true;
}

// --- host files --------------------------------------------------------------------------------------------

constexpr int kMaxHostFiles = 64;
std::mutex g_host_lock;
FILE* g_host_files[kMaxHostFiles];

FILE* host_file(int fh)
{
    int slot = (fh & 0xFFFFFF) - 1;
    if (slot < 0 || slot >= kMaxHostFiles) return nullptr;
    return g_host_files[slot];
}

// A relative path that stays inside the save directory: '\' becomes '/', device prefixes, leading '/' and '~',
// empty and "." components are dropped. Returns "" for a path with a ".." component.
std::string sanitise(const char* path)
{
    std::string out;
    std::string part;
    const char* colon = strrchr(path, ':');
    if (colon) path = colon + 1;
    for (const char* p = path;; p++) {
        char c = *p;
        if (c == '\\' || c == '/' || c == 0) {
            if (part == "..") return std::string();
            if (!part.empty() && part != "." && part != "~") {
                if (!out.empty()) out.push_back('/');
                out += part;
            }
            part.clear();
            if (c == 0) break;
        } else {
            part.push_back(c);
        }
    }
    return out;
}

void make_dir(const std::string& dir)
{
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::u8path(dir), ec);
}

// Creates the directories above the file at full (whose first `keep` characters are the save directory, which is only there once
// something was written).
void make_parent_dirs(const std::string& full, size_t keep)
{
    for (size_t i = keep; i < full.size(); i++) {
        if (full[i] == '/') make_dir(full.substr(0, i));
    }
}

// Opens <save>/<folder>/<path> with FILEDEV_open's host mode (mode & 7).
bool host_open(const char* folder, const char* path, int mode, port::filesys::DeviceFile* out)
{
    const char* save = port::save_directory();
    std::string rel = sanitise(path);
    if (save == nullptr || rel.empty()) {
        PORT_LOGW("filesys: refused host path %s", path);
        return false;
    }
    std::string base = save;
    if (!base.empty() && base.back() != '/' && base.back() != '\\') base.push_back('/');
    std::string full = base + folder + "/" + rel;

    FILE* f = nullptr;
    switch (mode & 7) {
    case 1: // read
        f = port::open_file(full, "rb");
        break;
    case 0: // update an existing file
        f = port::open_file(full, "r+b");
        break;
    case 2: // update, creating it if needed
        f = port::open_file(full, "r+b");
        if (f == nullptr) {
            make_parent_dirs(full, base.size());
            f = port::open_file(full, "w+b");
        }
        break;
    case 6: // create or truncate
        make_parent_dirs(full, base.size());
        f = port::open_file(full, "w+b");
        break;
    default:
        return false;
    }
    if (f == nullptr) {
        if ((mode & 7) != 1) PORT_LOGW("filesys: cannot open %s (mode %d)", full.c_str(), mode);
        return false;
    }
    fseek(f, 0, SEEK_END);
    long length = ftell(f);

    std::lock_guard<std::mutex> lock(g_host_lock);
    for (int slot = 0; slot < kMaxHostFiles; slot++) {
        if (g_host_files[slot] == nullptr) {
            g_host_files[slot] = f;
            out->fh = (slot + 1) | (port::filesys::kDeviceHost << 24);
            out->length = length > 0 ? (int)length : 0;
            out->sector = 0;
            return true;
        }
    }
    PORT_LOGE("filesys: too many open host files");
    fclose(f);
    return false;
}

} // namespace

// --- CDVD_* (cdvd.c) ---------------------------------------------------------------------------------------

// Natively there is no file table to build: entries are numbered as CDVD_findfile first meets them. Returns 1 when
// the game's files are there (the caller only tests for 0), 0 otherwise.
unsigned int CDVD_init(unsigned int n, void* files)
{
    (void)n;
    (void)files;
    if (!port::game_files().is_open()) {
        PORT_LOGE("filesys: the game's files are not open");
        return 0;
    }
    return 1;
}

void CDVD_restore(void)
{
    std::lock_guard<std::mutex> lock(g_cd_lock);
    g_cd_files.clear();
    g_cd_index.clear();
    g_cd_folders.clear();
}

// Looks a path up on the disc: an upper-cased copy with '\' turned into '/' and one leading '/' (as the PS2
// code built it), found in the files' index. Returns 1 and the entry number (from 1) in *index, else 0.
int CDVD_findfile(const char* path, unsigned int mode, int* index)
{
    (void)mode;
    char buffer[0x100];
    int n = 0;
    buffer[n++] = '/';
    if (*path == '/') path++;
    for (; *path != 0 && n < (int)sizeof(buffer) - 1; path++) {
        char c = *path;
        buffer[n++] = c == '\\' ? '/' : (char)toupper((unsigned char)c);
    }
    buffer[n] = 0;

    port::GameFile* entry = port::game_files().find(buffer);
    if (!entry) {
        *index = 0;
        return 0;
    }
    *index = cd_number(port::GameFiles::normalise(buffer), entry, buffer);
    return 1;
}

// Copies out entry index's (from 1) name (cdoptions.NameLength bytes), size and first sector; returns the size.
int CDVD_getentry(int index, char* name, int* first, int* second)
{
    CdFile file;
    if (!cd_entry(index, &file)) {
        if (name) name[0] = 0;
        if (first) *first = 0;
        if (second) *second = 0;
        return 0;
    }
    if (name) strncpy(name, file.name.c_str(), cdoptions.NameLength);
    if (first) *first = (int)file.file->size;
    if (second) *second = (int)file.file->sector;
    return (int)file.file->size;
}

// Reads from a disc file for FILEDEV_readreq (filedev.cpp). The PS2 code started the read and finished the
// running file operation from its reader thread; here the read is done at once and the operation finished before
// returning. Only FILEDEV_readreq calls it, and the port's FILESYS doesn't go through FILEDEV_readreq (it reads
// with device_read), so this exists for that unit's sake. Returns the number of bytes the read gives.
int CDVD_readstep(int fd, void* data, int offset, int size)
{
    CdFile file;
    int length = 0;
    bool ok = false;
    if (cd_entry(fd & 0xFFFFFF, &file)) {
        int remain = (int)file.file->size - offset;
        length = remain < size ? remain : size;
        if (length < 0) length = 0;
        ok = port::game_files().read(*file.file, (uint64_t)offset, data, (size_t)length) == (size_t)length;
    }
    iFILESYS_CommandCompleteCallback(ok);
    return length;
}

// The PS2's synchronous task that recovered a failed read, and the recovery itself: a file read doesn't fail
// the way a drive does, so there is nothing to do. Both return 0 as before.
int CDVD_checkread(void)
{
    return 0;
}

int CDVD_recoverread(void)
{
    return 0;
}

// --- devices -------------------------------------------------------------------------------------------------

namespace port {
namespace filesys {

bool device_open(const char* name, int mode, DeviceFile* out)
{
    // FILEDEV_resolvename puts the host prefix and the current directory in front: leave room for both.
    char path[0x300];
    int kind = 0;
    if (strlen(name) >= 0x100) return false;
    FILEDEV_resolvename(name, path, &kind);
    if (kind == kDeviceDisc) {
        int access = mode & 7;
        if (access == 2 || access == 6) {
            return host_open("cd", path, mode, out);
        }
        const std::string folder = port::game_files().find_archive(path);
        if (!folder.empty()) {
            out->fh = folder_number(folder) | (kDeviceFolder << 24);
            out->length = 0;
            out->sector = 0;
            return true;
        }
        int index;
        if (!CDVD_findfile(path, (unsigned int)mode, &index)) return false;
        CdFile file;
        cd_entry(index, &file);
        out->fh = index | (kDeviceDisc << 24);
        out->length = (int)file.file->size;
        out->sector = (int)file.file->sector;
        return true;
    }
    if (kind == kDeviceHost) {
        size_t prefix = strlen(REAL_filedevice);
        const char* rel = strncmp(path, REAL_filedevice, prefix) == 0 ? path + prefix : path;
        return host_open("host", rel, mode, out);
    }
    return false; // refused by FILEDEV_resolvename (an unknown device prefix)
}

bool member_open(int folder, const char* member, DeviceFile* out)
{
    std::string path;
    {
        std::lock_guard<std::mutex> lock(g_cd_lock);
        const int number = folder & 0xFFFFFF;
        if (!is_folder(folder) || number < 1 || number > (int)g_cd_folders.size()) return false;
        path = g_cd_folders[number - 1];
    }
    port::GameFile* file = port::game_files().find_member(path, member);
    if (!file) return false;
    path = port::GameFiles::normalise((path + "/" + member).c_str());
    out->fh = cd_number(path, file, path.c_str()) | (kDeviceDisc << 24);
    out->length = (int)file->size;
    out->sector = (int)file->sector;
    return true;
}

void device_close(int fh)
{
    if ((fh >> 24) != kDeviceHost) return;
    std::lock_guard<std::mutex> lock(g_host_lock);
    int slot = (fh & 0xFFFFFF) - 1;
    if (slot >= 0 && slot < kMaxHostFiles && g_host_files[slot] != nullptr) {
        fclose(g_host_files[slot]);
        g_host_files[slot] = nullptr;
    }
}

int device_read(int fh, int offset, void* data, int size)
{
    if (size <= 0) return 0;
    if ((fh >> 24) == kDeviceDisc) {
        CdFile file;
        if (!cd_entry(fh & 0xFFFFFF, &file) || offset < 0) return -1;
        return (int)port::game_files().read(*file.file, (uint64_t)offset, data, (size_t)size);
    }
    if ((fh >> 24) == kDeviceHost) {
        std::lock_guard<std::mutex> lock(g_host_lock);
        FILE* f = host_file(fh);
        if (f == nullptr || fseek(f, offset, SEEK_SET) != 0) return -1;
        return (int)fread(data, 1, (size_t)size, f);
    }
    return -1;
}

int device_write(int fh, int offset, const void* data, int size)
{
    if ((fh >> 24) != kDeviceHost) {
        PORT_LOGW("filesys: write to a disc file refused");
        return -1;
    }
    if (size <= 0) return 0;
    std::lock_guard<std::mutex> lock(g_host_lock);
    FILE* f = host_file(fh);
    if (f == nullptr || fseek(f, offset, SEEK_SET) != 0) return -1;
    int written = (int)fwrite(data, 1, (size_t)size, f);
    fflush(f);
    return written;
}

void device_restore()
{
    {
        std::lock_guard<std::mutex> lock(g_host_lock);
        for (FILE*& f : g_host_files) {
            if (f != nullptr) {
                fclose(f);
                f = nullptr;
            }
        }
    }
    CDVD_restore();
}

} // namespace filesys

void close_files()
{
    filesys::device_restore();
    game_files().close_streams();
}

} // namespace port
