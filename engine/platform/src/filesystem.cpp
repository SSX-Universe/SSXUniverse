#include "ssx/platform/filesystem.h"
#include "ssx/platform/file.h"
#include "ssx/platform/process.h"

#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_stdinc.h>

#include <filesystem>
#include <fstream>

namespace ssx::platform {

std::string GetBasePath() {
  const char* base = SDL_GetBasePath();
  return base ? std::string(base) : std::string("./");
}

std::string JoinPath(std::string_view a, std::string_view b) {
  std::string out(a);
  if (!out.empty() && out.back() != '/' && out.back() != '\\') out.push_back('/');
  out.append(b);
  return out;
}

bool MakeExecutable(const std::string& path) {
#if defined(_WIN32)
  (void)path;
  return true;
#else
  using std::filesystem::perms;
  std::error_code ec;
  std::filesystem::permissions(std::filesystem::path(reinterpret_cast<const char8_t*>(path.c_str())), perms::owner_exec | perms::group_exec | perms::others_exec, std::filesystem::perm_options::add, ec);
  return !ec;
#endif
}

bool ReadFile(const std::string& path, std::vector<u8>& out) {
  out.clear();
  const std::filesystem::path fsPath(reinterpret_cast<const char8_t*>(path.c_str()));
  // Linux opens a folder as well, and says that it is as large as a file can be.
  std::error_code ec;
  if (std::filesystem::is_directory(fsPath, ec)) return false;
  std::ifstream file(fsPath, std::ios::binary | std::ios::ate);
  if (!file) return false;
  const std::streamsize size = file.tellg();
  if (size < 0) return false;
  file.seekg(0, std::ios::beg);
  out.resize(static_cast<size_t>(size));
  if (size > 0 && !file.read(reinterpret_cast<char*>(out.data()), size)) {
    out.clear();
    return false;
  }
  return true;
}

namespace {
// `marked` has the portable.ini, and the data is in `base`: two folders only for an AppImage.
std::string LeftByRecompLauncher(const std::string& marked, const std::string& base) {
  const auto toPath = [](const std::string& s) { return std::filesystem::path(reinterpret_cast<const char8_t*>(s.c_str())); };
  std::error_code ec;
  if (!std::filesystem::is_directory(toPath(JoinPath(base, "recompdata")), ec)) return {};
  const bool ours = std::filesystem::is_regular_file(toPath(JoinPath(marked, "portable.ini")), ec) && std::filesystem::is_directory(toPath(JoinPath(base, "Data")), ec);
  return ours ? std::string() : JoinPath(base, "recompdata") + "/";
}

std::string PortableData(const std::string& marked, const std::string& base) {
  const auto toPath = [](const std::string& s) { return std::filesystem::path(reinterpret_cast<const char8_t*>(s.c_str())); };
  if (std::string left = LeftByRecompLauncher(marked, base); !left.empty()) return left;
  std::error_code ec;
  if (!std::filesystem::is_regular_file(toPath(JoinPath(marked, "portable.ini")), ec)) return {};
  // No falling back to the user's folders if this can't be made: portable means nothing is left there.
  const std::string data = JoinPath(base, "Data") + "/";
  std::filesystem::create_directories(toPath(data), ec);
  return data;
}
}  // namespace

std::string PortableDataPath(const std::string& base) { return PortableData(base, base); }

bool StartedByRecompLauncher() {
  const char* const started = SDL_getenv("RECOMPLAUNCHER");
  return started && std::string_view(started) == "1";
}

std::string RecompLauncherDataPath() {
  const char* const given = StartedByRecompLauncher() ? SDL_getenv("RECOMPLAUNCHER_DATA") : nullptr;
  if (!given || !*given) {
    const std::string image = GetAppImagePath();
    return LeftByRecompLauncher(GetBasePath(), image.empty() ? GetBasePath() : image.substr(0, image.rfind('/')));
  }
  const std::string data = JoinPath(given, "");
  std::error_code ec;
  std::filesystem::create_directories(std::filesystem::path(reinterpret_cast<const char8_t*>(data.c_str())), ec);
  return data;
}

std::string GetCachePath() {
  const std::string given = RecompLauncherDataPath();
  return given.empty() ? GetLocalDataPath() : JoinPath(given, "cache/");
}

std::string PortableDataPath() {
  if (std::string given = RecompLauncherDataPath(); !given.empty()) return given;
  const std::string image = GetAppImagePath();
  return image.empty() ? PortableDataPath(GetBasePath()) : PortableData(GetBasePath(), image.substr(0, image.rfind('/')));
}

std::string GetUserDataPath() {
  if (std::string portable = PortableDataPath(); !portable.empty()) return portable;
  // %APPDATA%\SSX Universe\Launcher\ on Windows; the platform's equivalent elsewhere. A dev build has a name of its own.
  char* pref = SDL_GetPrefPath(SSX_DATA_NAME, "Launcher");
  if (!pref) return {};
  std::string out(pref);
  SDL_free(pref);
  return out;
}

bool WriteFile(const std::string& path, std::string_view data) {
  const std::filesystem::path target(reinterpret_cast<const char8_t*>(path.c_str()));
  std::filesystem::path temp = target;
  temp += ".tmp";
  {
    std::ofstream file(temp, std::ios::binary | std::ios::trunc);
    if (!file) return false;
    file.write(data.data(), static_cast<std::streamsize>(data.size()));
    if (!file) return false;
  }
  std::error_code ec;
  std::filesystem::rename(temp, target, ec);  // replaces an existing file on all supported platforms
  if (ec) {
    std::filesystem::remove(temp, ec);
    return false;
  }
  return true;
}

}  // namespace ssx::platform
