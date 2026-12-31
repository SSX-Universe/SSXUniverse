#include "game_files.h"

#include <string.h>

#include <algorithm>
#include <iterator>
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
    m_open.clear();
    m_files.clear();
    m_folders.clear();
    m_sources.clear();
    m_pictures.clear();
    m_outfits.clear();
    m_boards.clear();
    m_courses.clear();
    m_course = -1;
    const std::filesystem::path root = std::filesystem::u8path(folder);
    std::error_code ec;
    std::filesystem::recursive_directory_iterator it(root, ec), end;
    while (!ec && it != end) {
        if (it->is_regular_file(ec)) {
            auto file = std::make_unique<GameFile>();
            file->path = it->path();
            file->size = (uint32_t)it->file_size(ec);
            std::string key = normalise(it->path().lexically_relative(root).generic_u8string().c_str());
            m_files[key] = std::move(file);
        } else if (it->is_directory(ec)) {
            m_folders.insert(normalise(it->path().lexically_relative(root).generic_u8string().c_str()));
        }
        if (!ec) it.increment(ec);
    }
    if (ec || m_files.empty()) {
        PORT_LOGE("game files: cannot read %s", folder.c_str());
        m_files.clear();
        return false;
    }
    place();
    PORT_LOGI("game files: %s, %zu files", folder.c_str(), m_files.size());
    return true;
}

bool GameFiles::add_mods(const std::string& list)
{
    std::string text;
    if (FILE* f = open_stream(std::filesystem::u8path(list))) {
        char part[4096];
        for (size_t got; (got = fread(part, 1, sizeof(part), f)) > 0;) text.append(part, got);
        fclose(f);
    }
    ModList mods;
    if (!read_mod_list(text, mods)) {
        PORT_LOGE("game files: the list of the mods can't be read: %s", list.c_str());
        return false;
    }
    for (const ModFile& m : mods.files) {
        auto file = std::make_unique<GameFile>();
        file->size = (uint32_t)m.size;
        for (const ModPiece& p : m.pieces) {
            std::unique_ptr<GameFile>& source = m_sources[p.path];
            if (!source) {
                source = std::make_unique<GameFile>();
                source->path = std::filesystem::u8path(p.path);
                std::error_code ec;
                source->size = (uint32_t)std::filesystem::file_size(source->path, ec);
            }
            file->pieces.push_back({ p.at, p.size, p.offset, source.get() });
        }
        m_files[normalise(m.path.c_str())] = std::move(file);
    }
    m_pictures = std::move(mods.pictures);
    m_outfits = std::move(mods.outfits);
    m_boards = std::move(mods.boards);
    m_courses = std::move(mods.courses);
    place();
    PORT_LOGI("game files: mods change %zu files and %zu pictures, and bring %zu outfits, %zu boards and %zu courses", mods.files.size(), m_pictures.size(),
              m_outfits.size(), m_boards.size(), m_courses.size());
    return true;
}

// Gives each file its sector.
void GameFiles::place()
{
    std::vector<std::string> keys;
    for (const auto& entry : m_files) keys.push_back(entry.first);
    // The folder's own order differs between file systems; the sectors shouldn't.
    std::sort(keys.begin(), keys.end());
    uint32_t sector = 0;
    for (const std::string& key : keys) {
        GameFile& file = *m_files[key];
        file.sector = sector;
        sector += (file.size + SECTOR - 1) / SECTOR;
    }
}

void GameFiles::close_streams()
{
    for (auto* files : { &m_files, &m_sources })
    for (auto& entry : *files) {
        GameFile& file = *entry.second;
        std::lock_guard<std::mutex> lock(file.lock);
        if (!file.stream) continue;
        fclose(file.stream);
        file.stream = nullptr;
        std::lock_guard<std::mutex> open_lock(m_open_lock);
        m_open.remove(&file);
    }
}

size_t GameFiles::open_streams()
{
    std::lock_guard<std::mutex> lock(m_open_lock);
    return m_open.size();
}

// Puts a file whose stream was just used (its lock is held) at the front of the open ones, and closes the last ones when there
// are too many. Those being read by another thread are passed over: the next read closes them.
void GameFiles::note_read(GameFile& file)
{
    std::lock_guard<std::mutex> lock(m_open_lock);
    if (!m_open.empty() && m_open.front() == &file) return;
    m_open.remove(&file);
    m_open.push_front(&file);
    for (auto it = m_open.end(); m_open.size() > kMaxOpen && it != std::next(m_open.begin());) {
        --it;
        GameFile& old = **it;
        std::unique_lock<std::mutex> old_lock(old.lock, std::try_to_lock);
        if (!old_lock.owns_lock()) continue;
        fclose(old.stream);
        old.stream = nullptr;
        it = m_open.erase(it);
    }
}

GameFile* GameFiles::find(const char* path) const
{
    std::string key = normalise(path);
    const int course = m_course;
    if (course >= 0) {
        const ModCourse& ridden = m_courses[(size_t)course];
        if (key == ridden.archive) key = ridden.file;
        for (const auto& [game, own] : ridden.swaps) {
            if (key != game) continue;
            key = own;
            break;
        }
    }
    auto it = m_files.find(key);
    return it == m_files.end() ? nullptr : it->second.get();
}

std::string GameFiles::find_archive(const char* path) const
{
    static const char kExtension[] = ".big";
    std::string key = normalise(path);
    const size_t extension = sizeof(kExtension) - 1;
    if (key.size() <= extension || key.compare(key.size() - extension, extension, kExtension) != 0) return std::string();
    key.resize(key.size() - extension);
    return m_folders.count(key) ? key : std::string();
}

GameFile* GameFiles::find_member(const std::string& archive, const char* member) const
{
    // A path with a device or from the top is no name of a member, as it wasn't in the archive's own table.
    if (archive.empty() || *member == 0 || *member == '/' || *member == '\\' || strchr(member, ':')) return nullptr;
    auto it = m_files.find(archive + "/" + normalise(member));
    return it == m_files.end() ? nullptr : it->second.get();
}

size_t GameFiles::read(GameFile& file, uint64_t offset, void* dst, size_t size)
{
    if (offset >= file.size) return 0;
    if (size > file.size - offset) size = (size_t)(file.size - offset);
    if (file.pieces.empty()) return read_stream(file, offset, dst, size);
    memset(dst, 0, size); // between the pieces
    for (const GameFilePiece& p : file.pieces) {
        const uint64_t from = std::max(offset, p.at), to = std::min(offset + size, p.at + p.size);
        if (from >= to) continue;
        const size_t part = (size_t)(to - from);
        if (read_stream(*p.from, p.offset + (from - p.at), (char*)dst + (from - offset), part) != part) return 0;
    }
    return size;
}

size_t GameFiles::read_stream(GameFile& file, uint64_t offset, void* dst, size_t size)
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
    note_read(file);
    if (fseeko(file.stream, (long long)offset, SEEK_SET) != 0) return 0;
    return fread(dst, 1, size, file.stream);
}

GameFiles& game_files()
{
    static GameFiles files;
    return files;
}

} // namespace port
