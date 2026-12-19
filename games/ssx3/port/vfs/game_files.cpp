#include "game_files.h"

#include <string.h>

#include <algorithm>
#include <system_error>
#include <vector>

#include "../core/log.h"

#ifdef _WIN32
#define fseeko _fseeki64
#endif

namespace port {

namespace {
constexpr uint32_t SECTOR = 2048;

FILE* open_stream(const std::filesystem::path& path)
{
#ifdef _WIN32
    return _wfopen(path.c_str(), L"rb");
#else
    return fopen(path.c_str(), "rb");
#endif
}
} // namespace

GameFile::~GameFile()
{
    if (stream) fclose(stream);
}

std::string GameFiles::normalise(const char* path)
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

bool GameFiles::open(const std::string& folder)
{
    m_files.clear();
    const std::filesystem::path root = std::filesystem::u8path(folder);
    std::error_code ec;
    std::filesystem::recursive_directory_iterator it(root, ec), end;
    std::vector<std::string> keys;
    while (!ec && it != end) {
        if (it->is_regular_file(ec)) {
            auto file = std::make_unique<GameFile>();
            file->path = it->path();
            file->size = (uint32_t)it->file_size(ec);
            std::string key = normalise(it->path().lexically_relative(root).generic_u8string().c_str());
            keys.push_back(key);
            m_files[key] = std::move(file);
        }
        if (!ec) it.increment(ec);
    }
    if (ec || m_files.empty()) {
        PORT_LOGE("game files: cannot read %s", folder.c_str());
        m_files.clear();
        return false;
    }
    // The folder's own order differs between file systems; the sectors shouldn't.
    std::sort(keys.begin(), keys.end());
    uint32_t sector = 0;
    for (const std::string& key : keys) {
        GameFile& file = *m_files[key];
        file.sector = sector;
        sector += (file.size + SECTOR - 1) / SECTOR;
    }
    PORT_LOGI("game files: %s, %zu files", folder.c_str(), m_files.size());
    return true;
}

void GameFiles::close_streams()
{
    for (auto& entry : m_files) {
        GameFile& file = *entry.second;
        std::lock_guard<std::mutex> lock(file.lock);
        if (file.stream) fclose(file.stream);
        file.stream = nullptr;
    }
}

GameFile* GameFiles::find(const char* path) const
{
    auto it = m_files.find(normalise(path));
    return it == m_files.end() ? nullptr : it->second.get();
}

size_t GameFiles::read(GameFile& file, uint64_t offset, void* dst, size_t size)
{
    if (offset >= file.size) return 0;
    if (size > file.size - offset) size = (size_t)(file.size - offset);
    std::lock_guard<std::mutex> lock(file.lock);
    if (!file.stream) {
        file.stream = open_stream(file.path);
        if (!file.stream) {
            PORT_LOGE("game files: cannot open %s", file.path.u8string().c_str());
            return 0;
        }
    }
    if (fseeko(file.stream, (long long)offset, SEEK_SET) != 0) return 0;
    return fread(dst, 1, size, file.stream);
}

GameFiles& game_files()
{
    static GameFiles files;
    return files;
}

} // namespace port
