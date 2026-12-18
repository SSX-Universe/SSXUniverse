#include "iso9660.h"

#include <string.h>
#include <vector>

#include "../core/log.h"

#ifdef _WIN32
#define fseeko _fseeki64
#define ftello _ftelli64
typedef long long off_t_port;
#else
typedef off_t off_t_port;
#endif

namespace port {

namespace {
constexpr uint32_t SECTOR = 2048;

uint32_t le32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }
} // namespace

IsoImage::~IsoImage()
{
    if (m_file) fclose(m_file);
}

std::string IsoImage::normalise(const char* path)
{
    // Drop a device prefix ("cdrom0:", "host0:"), unify separators, strip the version suffix, lower-case.
    const char* colon = strchr(path, ':');
    if (colon) path = colon + 1;
    std::string out;
    for (const char* p = path; *p; p++) {
        char c = *p;
        if (c == ';') break;
        if (c == '\\') c = '/';
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        if (c == '/' && (out.empty() || out.back() == '/')) continue;
        out.push_back(c);
    }
    while (!out.empty() && out.back() == '/') out.pop_back();
    if (!out.empty() && out.back() == '.') out.pop_back(); // "FILE." for names without an extension
    return out;
}

bool IsoImage::open(const char* path)
{
    m_file = fopen(path, "rb");
    if (!m_file) {
        PORT_LOGE("iso: cannot open %s", path);
        return false;
    }
    fseeko(m_file, 0, SEEK_END);
    m_image_size = (uint64_t)ftello(m_file);

    // The primary volume descriptor is in sector 16.
    uint8_t pvd[SECTOR];
    if (!read_sectors(16, 1, pvd) || pvd[0] != 1 || memcmp(pvd + 1, "CD001", 5) != 0) {
        PORT_LOGE("iso: %s is not an ISO 9660 image", path);
        fclose(m_file);
        m_file = nullptr;
        return false;
    }
    const uint8_t* root = pvd + 156;
    if (!index_dir(le32(root + 2), le32(root + 10), "", 0)) {
        PORT_LOGE("iso: could not read the directory tree of %s", path);
        return false;
    }
    PORT_LOGI("iso: %s, %zu entries", path, m_entries.size());
    return true;
}

bool IsoImage::index_dir(uint32_t lba, uint32_t size, const std::string& prefix, int depth)
{
    if (depth > 16) return false;
    std::vector<uint8_t> buf((size + SECTOR - 1) / SECTOR * SECTOR);
    if (!read_sectors(lba, (uint32_t)(buf.size() / SECTOR), buf.data())) return false;

    for (size_t pos = 0; pos < size;) {
        uint8_t len = buf[pos];
        if (len == 0) {
            // Records never cross a sector boundary: skip to the next sector.
            pos = (pos / SECTOR + 1) * SECTOR;
            continue;
        }
        const uint8_t* rec = &buf[pos];
        uint8_t name_len = rec[32];
        const char* name = (const char*)rec + 33;
        bool dot = name_len == 1 && (name[0] == 0 || name[0] == 1);
        if (!dot) {
            IsoEntry e;
            e.lba = le32(rec + 2);
            e.size = le32(rec + 10);
            e.is_dir = (rec[25] & 2) != 0;
            std::string raw(name, name_len);
            std::string full = normalise((prefix + "/" + raw).c_str());
            m_entries[full] = e;
            if (e.is_dir && !index_dir(e.lba, e.size, full, depth + 1)) return false;
        }
        pos += len;
    }
    return true;
}

bool IsoImage::find(const char* path, IsoEntry& out) const
{
    auto it = m_entries.find(normalise(path));
    if (it == m_entries.end()) return false;
    out = it->second;
    return true;
}

bool IsoImage::read_sectors(uint32_t lba, uint32_t count, void* dst)
{
    uint64_t offset = (uint64_t)lba * SECTOR;
    uint64_t bytes = (uint64_t)count * SECTOR;
    if (offset + bytes > m_image_size) return false;
    std::lock_guard<std::mutex> lock(m_lock);
    fseeko(m_file, (off_t_port)offset, SEEK_SET);
    return fread(dst, 1, bytes, m_file) == bytes;
}

size_t IsoImage::read(const IsoEntry& entry, uint64_t offset, void* dst, size_t size)
{
    if (offset >= entry.size) return 0;
    if (offset + size > entry.size) size = (size_t)(entry.size - offset);
    std::lock_guard<std::mutex> lock(m_lock);
    fseeko(m_file, (off_t_port)((uint64_t)entry.lba * SECTOR + offset), SEEK_SET);
    return fread(dst, 1, size, m_file);
}

IsoImage& disc()
{
    static IsoImage image;
    return image;
}

} // namespace port
