// libmc (Sony's memory card library) for the game's memory card code, util/bxps2memcard.cpp, which stays as it
// is: memory card port 0 is a folder, <memory card directory>/mc0/ (shared with the console's other games, as a real
// card was), and its files are ordinary files there. Port 1 has
// no card.
//
// libmc's calls start a request and sceMcSync (func_0040A360) later reports its result. Here each request runs at
// once; its result waits for the next sync, which reports it as finished.
#include <stdio.h>
#include <string.h>
#include <time.h>

#include <filesystem>
#include <mutex>
#include <string>
#include <system_error>
#include <vector>

#include "../core/log.h"
#include "../core/open_file.h"
#include "libmc.h"
#include "port_game.h"

namespace fs = std::filesystem;

namespace {

// libmc's results.
constexpr int MC_NO_CARD = -10;
constexpr int MC_NOT_FOUND = -4;
constexpr int MC_EXISTS = -4; // sceMcMkdir's "already there"
constexpr int MC_NO_SPACE = -2;
constexpr int MC_BAD_FD = -5;

// sceMcTblGetDir (64 bytes).
struct McDateTime {
    unsigned char resv;
    unsigned char sec;
    unsigned char min;
    unsigned char hour;
    unsigned char day;
    unsigned char month;
    unsigned short year;
};
struct McDirEntry {
    McDateTime created;
    McDateTime modified;
    unsigned int size;
    unsigned short attr;
    unsigned short resv1;
    unsigned int resv2;
    unsigned int pdaAplNo;
    char name[32];
};
static_assert(sizeof(McDirEntry) == 64, "sceMcTblGetDir is 64 bytes");

// sceMcTblGetDir attribute bits.
constexpr unsigned short MC_ATTR_READABLE = 0x0001;
constexpr unsigned short MC_ATTR_WRITEABLE = 0x0002;
constexpr unsigned short MC_ATTR_EXECUTABLE = 0x0004;
constexpr unsigned short MC_ATTR_SUBDIR = 0x0020;
constexpr unsigned short MC_ATTR_CLOSED = 0x0080;
constexpr unsigned short MC_ATTR_EXISTS = 0x8000;
constexpr unsigned short MC_ATTR_FILE = 0x0010;

// sceMcOpen modes.
constexpr int MC_RDONLY = 1;
constexpr int MC_WRONLY = 2;
constexpr int MC_CREAT = 0x200;

// An 8 MB card's free space, in kilobyte clusters.
constexpr int MC_FREE_CLUSTERS = 8000;

std::mutex g_lock;
bool g_pending = false;
int g_result = 0;
bool g_card_seen = false;

struct McFile {
    FILE* fp = nullptr;
};
std::vector<McFile> g_files(32);

fs::path card_root()
{
    fs::path root = fs::u8path(port::memory_card_directory()) / "mc0";
    std::error_code ec;
    fs::create_directories(root, ec);
    return root;
}

// A card path ("/BASLUS-20772SSX3/file" or relative) under the card's folder.
fs::path card_path(const char* name)
{
    std::string n = name ? name : "";
    while (!n.empty() && (n[0] == '/' || n[0] == '\\')) {
        n.erase(0, 1);
    }
    return card_root() / fs::u8path(n);
}

int finish(int result)
{
    std::lock_guard<std::mutex> guard(g_lock);
    g_pending = true;
    g_result = result;
    return 0;
}

bool card_present(int port, int slot)
{
    return port == 0 && slot == 0;
}

McDateTime date_of(fs::file_time_type t)
{
    McDateTime d{};
    // file_time_type's clock isn't system_clock before C++20; use "now" offset by the difference.
    auto sys = std::chrono::system_clock::now() + (t - fs::file_time_type::clock::now());
    time_t tt = std::chrono::system_clock::to_time_t(std::chrono::time_point_cast<std::chrono::system_clock::duration>(sys));
    struct tm tmv;
#ifdef _WIN32
    gmtime_s(&tmv, &tt);
#else
    gmtime_r(&tt, &tmv);
#endif
    d.sec = (unsigned char)tmv.tm_sec;
    d.min = (unsigned char)tmv.tm_min;
    d.hour = (unsigned char)tmv.tm_hour;
    d.day = (unsigned char)tmv.tm_mday;
    d.month = (unsigned char)(tmv.tm_mon + 1);
    d.year = (unsigned short)(tmv.tm_year + 1900);
    return d;
}

bool wildcard(const char* pattern, const char* text)
{
    if (*pattern == 0) {
        return *text == 0;
    }
    if (*pattern == '*') {
        return wildcard(pattern + 1, text) || (*text && wildcard(pattern, text + 1));
    }
    if (*text && (*pattern == '?' || *pattern == *text)) {
        return wildcard(pattern + 1, text + 1);
    }
    return false;
}

void fill_entry(McDirEntry* e, const char* name, const fs::path& path)
{
    memset(e, 0, sizeof(*e));
    std::error_code ec;
    bool dir = fs::is_directory(path, ec);
    auto t = fs::last_write_time(path, ec);
    e->created = e->modified = ec ? McDateTime{} : date_of(t);
    e->size = dir ? 0 : (unsigned int)fs::file_size(path, ec);
    e->attr = MC_ATTR_READABLE | MC_ATTR_WRITEABLE | MC_ATTR_EXECUTABLE | MC_ATTR_CLOSED | MC_ATTR_EXISTS
              | (dir ? MC_ATTR_SUBDIR : MC_ATTR_FILE);
    strncpy(e->name, name, sizeof(e->name) - 1);
}

McFile* file(int fd)
{
    return fd >= 0 && fd < (int)g_files.size() && g_files[fd].fp ? &g_files[fd] : nullptr;
}

} // namespace

extern "C" {

// sceMcGetInfo: the card's type (2, a PS2 card), free space and format (1, formatted). The first call reports
// a newly inserted card (-1), later ones the same card (0).
int func_0040A498(int port, int slot, int* type, int* space, int* format)
{
    if (!card_present(port, slot)) {
        if (type) *type = 0;
        if (space) *space = 0;
        if (format) *format = 0;
        return finish(MC_NO_CARD);
    }
    if (type) *type = 2;
    if (space) *space = MC_FREE_CLUSTERS;
    if (format) *format = 1;
    int result = g_card_seen ? 0 : -1;
    g_card_seen = true;
    return finish(result);
}

// sceMcOpen: a file descriptor, or a negative error.
int func_00409D10(int port, int slot, const char* name, int mode)
{
    if (!card_present(port, slot)) {
        return finish(MC_NO_CARD);
    }
    fs::path path = card_path(name);
    std::error_code ec;
    bool exists = fs::exists(path, ec);
    if (!exists && !(mode & MC_CREAT)) {
        return finish(MC_NOT_FOUND);
    }
    const char* how = (mode & 3) == MC_RDONLY ? "rb" : (exists ? "r+b" : "w+b");
    FILE* fp = port::open_file(path.u8string(), how);
    if (!fp) {
        return finish(MC_NOT_FOUND);
    }
    for (int i = 0; i < (int)g_files.size(); i++) {
        if (!g_files[i].fp) {
            g_files[i].fp = fp;
            return finish(i);
        }
    }
    fclose(fp);
    return finish(-7); // too many open files
}

// sceMcClose.
int func_00409E70(int fd)
{
    McFile* f = file(fd);
    if (!f) {
        return finish(MC_BAD_FD);
    }
    fclose(f->fp);
    f->fp = nullptr;
    return finish(0);
}

// Closes what the game left open (it was left in the middle of a save or load).
extern "C++" void port::close_card_files()
{
    for (McFile& f : g_files) {
        if (f.fp) {
            fclose(f.fp);
            f.fp = nullptr;
        }
    }
}

// sceMcSeek: the new position.
int func_00409F28(int fd, int offset, int origin)
{
    McFile* f = file(fd);
    if (!f) {
        return finish(MC_BAD_FD);
    }
    fseek(f->fp, offset, origin == 0 ? SEEK_SET : origin == 1 ? SEEK_CUR : SEEK_END);
    return finish((int)ftell(f->fp));
}

// sceMcRead: the bytes read.
int func_0040A090(int fd, void* buffer, int size)
{
    McFile* f = file(fd);
    if (!f) {
        return finish(MC_BAD_FD);
    }
    return finish((int)fread(buffer, 1, (size_t)size, f->fp));
}

// sceMcWrite: the bytes written.
int func_0040A1A8(int fd, const void* buffer, int size)
{
    McFile* f = file(fd);
    if (!f) {
        return finish(MC_BAD_FD);
    }
    size_t n = fwrite(buffer, 1, (size_t)size, f->fp);
    return finish(n == (size_t)size ? (int)n : MC_NO_SPACE);
}

// sceMcFlush.
int func_0040AB80(int fd)
{
    McFile* f = file(fd);
    if (!f) {
        return finish(MC_BAD_FD);
    }
    fflush(f->fp);
    return finish(0);
}

// sceMcMkdir.
int func_00409E38(int port, int slot, const char* name)
{
    if (!card_present(port, slot)) {
        return finish(MC_NO_CARD);
    }
    std::error_code ec;
    fs::path path = card_path(name);
    if (fs::exists(path, ec)) {
        return finish(MC_EXISTS);
    }
    return finish(fs::create_directories(path, ec) ? 0 : MC_NOT_FOUND);
}

// sceMcDelete (a file, or an empty directory).
int func_0040AA68(int port, int slot, const char* name)
{
    if (!card_present(port, slot)) {
        return finish(MC_NO_CARD);
    }
    std::error_code ec;
    return finish(fs::remove(card_path(name), ec) ? 0 : MC_NOT_FOUND);
}

// sceMcFormat: empties the card.
int func_0040A998(int port, int slot)
{
    if (!card_present(port, slot)) {
        return finish(MC_NO_CARD);
    }
    std::error_code ec;
    fs::remove_all(card_root(), ec);
    card_root();
    return finish(0);
}

// sceMcGetDir: lists the entries matching name ("dir/*" or a file's path) into table; the result is how many.
// Like a card, a listing inside a directory starts with "." and "..".
int func_0040A688(int port, int slot, const char* name, unsigned int mode, int maxEntries, void* table)
{
    (void)mode;
    if (!card_present(port, slot)) {
        return finish(MC_NO_CARD);
    }
    std::string spec = name ? name : "";
    while (!spec.empty() && (spec[0] == '/' || spec[0] == '\\')) {
        spec.erase(0, 1);
    }
    size_t slash = spec.find_last_of("/\\");
    std::string dir = slash == std::string::npos ? "" : spec.substr(0, slash);
    std::string pattern = slash == std::string::npos ? spec : spec.substr(slash + 1);
    fs::path base = card_root() / fs::u8path(dir);
    McDirEntry* out = static_cast<McDirEntry*>(table);
    int count = 0;
    std::error_code ec;
    if (!fs::is_directory(base, ec)) {
        return finish(0);
    }
    bool wild = pattern.find_first_of("*?") != std::string::npos;
    if (wild && !dir.empty()) {
        for (const char* special : {".", ".."}) {
            if (count < maxEntries && wildcard(pattern.c_str(), special)) {
                fill_entry(&out[count++], special, base);
            }
        }
    }
    for (auto& entry : fs::directory_iterator(base, ec)) {
        std::string n = entry.path().filename().u8string();
        if (count >= maxEntries) {
            break;
        }
        if (wild ? wildcard(pattern.c_str(), n.c_str()) : n == pattern) {
            fill_entry(&out[count++], n.c_str(), entry.path());
        }
    }
    return finish(count);
}

// sceMcSync: mode 0 waits, 1 polls. Returns 1 when the last request has finished (its result in *result), -1
// when there was none. Requests finish at once here, so it never returns 0 ("still running").
int func_0040A360(int mode, int* cmd, int* result)
{
    (void)mode;
    std::lock_guard<std::mutex> guard(g_lock);
    if (!g_pending) {
        return -1;
    }
    g_pending = false;
    if (cmd) {
        *cmd = 0;
    }
    if (result) {
        *result = g_result;
    }
    return 1;
}

} // extern "C"
