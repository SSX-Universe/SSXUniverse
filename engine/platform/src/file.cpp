#include "ssx/platform/file.h"

#include "ssx/core/log.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>

#if defined(__ANDROID__)
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_system.h>
#endif
#if defined(_WIN32)
#include <windows.h>
#include <winioctl.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace ssx::platform {
namespace {

#if defined(_WIN32)
std::wstring Widen(const std::string& utf8) {
  if (utf8.empty()) return {};
  const int n = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
  std::wstring out(static_cast<size_t>(n), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), out.data(), n);
  return out;
}

// Not by way of char8_t, which throws where a name isn't UTF-8: names come from the games' files too, and those can be damaged.
std::filesystem::path ToPath(const std::string& utf8) { return std::filesystem::path(Widen(utf8).c_str()); }

std::string Narrow(const wchar_t* wide) {
  const int n = WideCharToMultiByte(CP_UTF8, 0, wide, -1, nullptr, 0, nullptr, nullptr);
  if (n <= 1) return {};
  std::string out(static_cast<size_t>(n - 1), '\0');
  WideCharToMultiByte(CP_UTF8, 0, wide, -1, out.data(), n, nullptr, nullptr);
  return out;
}
#else
std::filesystem::path ToPath(const std::string& utf8) { return std::filesystem::path(reinterpret_cast<const char8_t*>(utf8.c_str())); }
#endif

}  // namespace

// ---------------------------------------------------------------------------
// FileReader
// ---------------------------------------------------------------------------
#if defined(_WIN32)
struct FileReader::Impl {
  HANDLE handle = INVALID_HANDLE_VALUE;
  u32 sectorSize = 1;  // > 1 for raw devices, which need aligned reads
};
#elif defined(__ANDROID__)
struct FileReader::Impl {
  SDL_IOStream* stream = nullptr;
};
#else
struct FileReader::Impl {
  std::ifstream stream;
};
#endif

FileReader::FileReader() : impl_(std::make_unique<Impl>()) {}
FileReader::~FileReader() { Close(); }

#if defined(_WIN32)
bool FileReader::Open(const std::string& path) {
  Close();
  impl_->handle = CreateFileW(Widen(path).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                              FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
  if (impl_->handle == INVALID_HANDLE_VALUE) return false;
  LARGE_INTEGER size{};
  if (!GetFileSizeEx(impl_->handle, &size)) {
    Close();
    return false;
  }
  size_ = static_cast<u64>(size.QuadPart);
  impl_->sectorSize = 1;
  return true;
}

void FileReader::Close() {
  if (impl_ && impl_->handle != INVALID_HANDLE_VALUE) CloseHandle(impl_->handle);
  if (impl_) impl_->handle = INVALID_HANDLE_VALUE;
  size_ = 0;
}

bool FileReader::IsOpen() const { return impl_->handle != INVALID_HANDLE_VALUE; }

namespace {
bool ReadExact(HANDLE h, u64 offset, void* dst, size_t size) {
  u8* out = static_cast<u8*>(dst);
  while (size > 0) {
    OVERLAPPED ov{};
    ov.Offset = static_cast<DWORD>(offset);
    ov.OffsetHigh = static_cast<DWORD>(offset >> 32);
    const DWORD chunk = static_cast<DWORD>(std::min<size_t>(size, 64u << 20));
    DWORD got = 0;
    if (!ReadFile(h, out, chunk, &got, &ov) || got == 0) return false;
    out += got;
    offset += got;
    size -= got;
  }
  return true;
}
}  // namespace

bool FileReader::ReadAt(u64 offset, void* dst, size_t size) {
  if (!IsOpen() || offset + size > size_) return false;
  if (size == 0) return true;
  const u64 sector = impl_->sectorSize;
  if (sector <= 1 || (offset % sector == 0 && size % sector == 0)) return ReadExact(impl_->handle, offset, dst, size);
  // Raw devices only accept whole sectors: read the covering range and copy out.
  const u64 start = offset / sector * sector;
  const u64 end = (offset + size + sector - 1) / sector * sector;
  std::vector<u8> temp(static_cast<size_t>(end - start));
  if (!ReadExact(impl_->handle, start, temp.data(), temp.size())) return false;
  std::memcpy(dst, temp.data() + (offset - start), size);
  return true;
}
#elif defined(__ANDROID__)
// Through SDL, which opens what the system's file picker gives as well: a content:// address, not a path.
bool FileReader::Open(const std::string& path) {
  Close();
  impl_->stream = SDL_IOFromFile(path.c_str(), "rb");
  if (!impl_->stream) return false;
  const Sint64 size = SDL_GetIOSize(impl_->stream);
  if (size < 0) {
    Close();
    return false;
  }
  size_ = static_cast<u64>(size);
  return true;
}

void FileReader::Close() {
  if (impl_ && impl_->stream) SDL_CloseIO(impl_->stream);
  if (impl_) impl_->stream = nullptr;
  size_ = 0;
}

bool FileReader::IsOpen() const { return impl_->stream != nullptr; }

bool FileReader::ReadAt(u64 offset, void* dst, size_t size) {
  if (!IsOpen() || offset + size > size_) return false;
  if (SDL_SeekIO(impl_->stream, static_cast<Sint64>(offset), SDL_IO_SEEK_SET) < 0) return false;
  for (size_t done = 0; done < size;) {
    const size_t got = SDL_ReadIO(impl_->stream, static_cast<u8*>(dst) + done, size - done);
    if (got == 0) return false;
    done += got;
  }
  return true;
}
#else
bool FileReader::Open(const std::string& path) {
  Close();
  // A folder opens as well here, and would say that it is as large as a file can be.
  std::error_code ec;
  if (std::filesystem::is_directory(ToPath(path), ec)) return false;
  impl_->stream.open(ToPath(path), std::ios::binary | std::ios::ate);
  if (!impl_->stream) return false;
  size_ = static_cast<u64>(impl_->stream.tellg());
  return true;
}

void FileReader::Close() {
  if (impl_ && impl_->stream.is_open()) impl_->stream.close();
  size_ = 0;
}

bool FileReader::IsOpen() const { return impl_->stream.is_open(); }

bool FileReader::ReadAt(u64 offset, void* dst, size_t size) {
  if (!IsOpen() || offset + size > size_) return false;
  impl_->stream.clear();
  impl_->stream.seekg(static_cast<std::streamoff>(offset));
  impl_->stream.read(static_cast<char*>(dst), static_cast<std::streamsize>(size));
  return static_cast<size_t>(impl_->stream.gcount()) == size;
}
#endif

// ---------------------------------------------------------------------------
// FileWriter
// ---------------------------------------------------------------------------
struct FileWriter::Impl {
  std::ofstream stream;
  bool failed = false;
};

FileWriter::FileWriter() : impl_(std::make_unique<Impl>()) {}
FileWriter::~FileWriter() {
  if (impl_->stream.is_open()) impl_->stream.close();
}

bool FileWriter::Open(const std::string& path) {
  const std::filesystem::path p = ToPath(path);
  std::error_code ec;
  if (p.has_parent_path()) std::filesystem::create_directories(p.parent_path(), ec);
  impl_->stream.open(p, std::ios::binary | std::ios::trunc);
  impl_->failed = !impl_->stream;
  return !impl_->failed;
}

bool FileWriter::Write(const void* data, size_t size) {
  if (impl_->failed) return false;
  impl_->stream.write(static_cast<const char*>(data), static_cast<std::streamsize>(size));
  if (!impl_->stream) impl_->failed = true;
  return !impl_->failed;
}

bool FileWriter::Flush() {
  if (!impl_->failed && !impl_->stream.flush()) impl_->failed = true;
  return !impl_->failed;
}

bool FileWriter::Close() {
  if (!impl_->stream.is_open()) return !impl_->failed;
  impl_->stream.flush();
  if (!impl_->stream) impl_->failed = true;
  impl_->stream.close();
  return !impl_->failed;
}

// ---------------------------------------------------------------------------
// Paths
// ---------------------------------------------------------------------------
bool PathExists(const std::string& path) {
  std::error_code ec;
  return std::filesystem::exists(ToPath(path), ec);
}

bool IsDirectory(const std::string& path) {
  std::error_code ec;
  return std::filesystem::is_directory(ToPath(path), ec);
}

bool CreateDirectories(const std::string& path) {
  std::error_code ec;
  std::filesystem::create_directories(ToPath(path), ec);
  return std::filesystem::is_directory(ToPath(path), ec);
}

std::vector<DirectoryEntry> ListDirectory(const std::string& path) {
  std::vector<DirectoryEntry> out;
  std::error_code ec;
  for (std::filesystem::directory_iterator it(ToPath(path), ec), end; !ec && it != end; it.increment(ec)) {
    DirectoryEntry e;
    const std::u8string name = it->path().filename().u8string();
    e.name.assign(name.begin(), name.end());
    std::error_code ec2;
    e.isDirectory = it->is_directory(ec2);
    if (!e.isDirectory) e.size = it->file_size(ec2);
    const auto written = it->last_write_time(ec2);
    if (!ec2) {
#if defined(_WIN32)
      const auto sys = std::chrono::clock_cast<std::chrono::system_clock>(written);
#else
      const auto sys = std::chrono::file_clock::to_sys(written);  // libc++ has no clock_cast yet
#endif
      e.modifiedUnix = std::chrono::duration_cast<std::chrono::seconds>(sys.time_since_epoch()).count();
    }
    out.push_back(std::move(e));
  }
  return out;
}

std::optional<FileStamp> StampOf(const std::string& path) {
  const std::filesystem::path p = ToPath(path);
  std::error_code ec;
  FileStamp stamp;
  if (!std::filesystem::is_regular_file(p, ec)) return std::nullopt;
  stamp.size = std::filesystem::file_size(p, ec);
  if (ec) return std::nullopt;
  stamp.time = static_cast<i64>(std::filesystem::last_write_time(p, ec).time_since_epoch().count());
  return ec ? std::nullopt : std::optional(stamp);
}

bool LinkFile(const std::string& from, const std::string& to) {
  std::error_code ec;
  std::filesystem::create_directories(ToPath(to).parent_path(), ec);
  std::filesystem::create_hard_link(ToPath(from), ToPath(to), ec);
  return !ec;
}

bool CopyPath(const std::string& from, const std::string& to) {
  std::error_code ec;
  std::filesystem::copy(ToPath(from), ToPath(to),
                        std::filesystem::copy_options::recursive | std::filesystem::copy_options::overwrite_existing, ec);
  return !ec;
}

bool RemovePath(const std::string& path) {
  std::error_code ec;
  std::filesystem::remove_all(ToPath(path), ec);
  return !std::filesystem::exists(ToPath(path), ec);
}

bool RemovePath(const std::string& path, const std::atomic<bool>& stop) {
  if (stop) return false;
  std::error_code ec;
  const bool folder = std::filesystem::is_directory(std::filesystem::symlink_status(ToPath(path), ec));
  if (folder) {
    for (const DirectoryEntry& e : ListDirectory(path)) {
      if (!RemovePath(JoinPath(path, e.name), stop) && stop) return false;
    }
  }
  std::filesystem::remove(ToPath(path), ec);
  return !std::filesystem::exists(ToPath(path), ec);
}

bool RemoveEmptyDirectory(const std::string& path) {
  std::error_code ec;
  if (!std::filesystem::is_directory(ToPath(path), ec) || !std::filesystem::is_empty(ToPath(path), ec)) return false;
  return std::filesystem::remove(ToPath(path), ec);
}

bool RenamePath(const std::string& from, const std::string& to) {
  std::error_code ec;
  std::filesystem::rename(ToPath(from), ToPath(to), ec);
  return !ec;
}

bool SyncFile(const std::string& path) {
#if defined(_WIN32)
  const HANDLE file = CreateFileW(ToPath(path).c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
  if (file == INVALID_HANDLE_VALUE) return false;
  const bool done = FlushFileBuffers(file) != 0;
  CloseHandle(file);
  return done;
#else
  const int file = open(path.c_str(), O_RDONLY | O_CLOEXEC);
  if (file < 0) return false;
  const bool done = fsync(file) == 0;
  close(file);
  return done;
#endif
}

u64 FreeDiskSpace(const std::string& path) {
  std::filesystem::path p = ToPath(path);
  std::error_code ec;
  while (!p.empty() && !std::filesystem::exists(p, ec)) {
    const auto parent = p.parent_path();
    if (parent == p) break;
    p = parent;
  }
  const auto info = std::filesystem::space(p, ec);
  return ec ? 0 : static_cast<u64>(info.available);
}

std::string FileName(const std::string& path) {
#if defined(__ANDROID__)
  // What the system's file picker gives: the path is one part of the address, with its marks written as %XX.
  if (path.starts_with("content://")) {
    std::string plain;
    for (size_t i = 0; i < path.size(); ++i) {
      const auto digit = [&](size_t at) { return at < path.size() ? std::string_view("0123456789ABCDEF").find(static_cast<char>(std::toupper(static_cast<unsigned char>(path[at])))) : std::string_view::npos; };
      const size_t high = digit(i + 1), low = digit(i + 2);
      if (path[i] == '%' && high != std::string_view::npos && low != std::string_view::npos) {
        plain.push_back(static_cast<char>(high * 16 + low));
        i += 2;
      } else {
        plain.push_back(path[i]);
      }
    }
    return plain.substr(plain.find_last_of("/:") + 1);
  }
#endif
  const auto u8name = ToPath(path).filename().u8string();
  return std::string(reinterpret_cast<const char*>(u8name.data()), u8name.size());
}

std::string GetLocalDataPath() {
  if (std::string portable = PortableDataPath(); !portable.empty()) return portable;
  std::string base;
#if defined(_WIN32)
  wchar_t buffer[MAX_PATH * 2];
  const DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", buffer, static_cast<DWORD>(std::size(buffer)));
  if (n > 0 && n < std::size(buffer)) base = Narrow(buffer) + "\\" SSX_DATA_NAME "\\";
#elif defined(__ANDROID__)
  // The app's own folder on the shared storage: big enough for games, gone with the app, and reachable from a computer.
  if (const char* external = SDL_GetAndroidExternalStoragePath()) base = std::string(external) + "/";
#else
  if (const char* xdg = std::getenv("XDG_DATA_HOME"); xdg && *xdg) {
    base = std::string(xdg) + "/" SSX_DATA_NAME_UNIX "/";
  } else if (const char* home = std::getenv("HOME"); home && *home) {
    base = std::string(home) + "/.local/share/" SSX_DATA_NAME_UNIX "/";
  }
#endif
  if (base.empty()) return {};
  CreateDirectories(base);
  return base;
}

// ---------------------------------------------------------------------------
// Optical drives
// ---------------------------------------------------------------------------
#if defined(_WIN32)
std::vector<OpticalDrive> ListOpticalDrives() {
  std::vector<OpticalDrive> out;
  const DWORD mask = GetLogicalDrives();
  for (int i = 0; i < 26; ++i) {
    if (!(mask & (1u << i))) continue;
    const wchar_t root[] = {static_cast<wchar_t>(L'A' + i), L':', L'\\', 0};
    if (GetDriveTypeW(root) != DRIVE_CDROM) continue;
    OpticalDrive d;
    d.root = std::string(1, static_cast<char>('A' + i)) + ":\\";
    d.devicePath = std::string("\\\\.\\") + static_cast<char>('A' + i) + ":";
    out.push_back(std::move(d));
  }
  return out;
}

void ProbeOpticalDrive(OpticalDrive& d) {
  d.hasMedia = false;
  d.timedOut = false;
  d.volumeLabel.clear();

  // Ask the drive whether media is ready with a cancellable request first. Some drives
  // (seen with USB burners) never answer a plain volume query, and a thread stuck in one
  // cannot be stopped, which also stops the process from exiting.
  HANDLE h = CreateFileW(Widen(d.devicePath).c_str(), 0 /* query only, no media access */,
                         FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
  if (h == INVALID_HANDLE_VALUE) return;
  OVERLAPPED ov{};
  ov.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
  DWORD bytes = 0;
  BOOL ready = DeviceIoControl(h, IOCTL_STORAGE_CHECK_VERIFY2, nullptr, 0, nullptr, 0, &bytes, &ov);
  if (!ready && GetLastError() == ERROR_IO_PENDING) {
    if (WaitForSingleObject(ov.hEvent, 2000) == WAIT_OBJECT_0) {
      ready = GetOverlappedResult(h, &ov, &bytes, FALSE);
    } else {
      CancelIoEx(h, &ov);
      d.timedOut = true;
      ready = FALSE;
    }
  }
  if (!d.timedOut) {
    CloseHandle(ov.hEvent);
  }  // on a timeout the event may still be signalled later by the driver: leak it rather than risk a use-after-free
  CloseHandle(h);
  if (!ready) return;

  // Media is ready, so the volume query is fast. No "insert a disk" dialogs either way.
  DWORD oldMode = 0;
  SetThreadErrorMode(SEM_FAILCRITICALERRORS, &oldMode);
  const std::wstring root = Widen(d.root);
  wchar_t label[MAX_PATH + 1] = {};
  d.hasMedia = GetVolumeInformationW(root.c_str(), label, MAX_PATH + 1, nullptr, nullptr, nullptr, nullptr, 0) != 0;
  d.volumeLabel = d.hasMedia ? Narrow(label) : std::string();
  SetThreadErrorMode(oldMode, nullptr);
}

bool OpenOpticalDevice(FileReader& reader, const std::string& devicePath) {
  reader.Close();
  HANDLE h = CreateFileW(Widen(devicePath).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                         OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
  if (h == INVALID_HANDLE_VALUE) {
    log::Warn("Cannot open {} for reading (error {})", devicePath, GetLastError());
    return false;
  }
  GET_LENGTH_INFORMATION length{};
  DWORD bytes = 0;
  if (!DeviceIoControl(h, IOCTL_DISK_GET_LENGTH_INFO, nullptr, 0, &length, sizeof(length), &bytes, nullptr)) {
    log::Warn("Cannot read the disc size of {} (error {})", devicePath, GetLastError());
    CloseHandle(h);
    return false;
  }
  reader.impl_->handle = h;
  reader.impl_->sectorSize = 2048;
  reader.size_ = static_cast<u64>(length.Length.QuadPart);
  return true;
}
#else
std::vector<OpticalDrive> ListOpticalDrives() { return {}; }  // TODO(Phase 2): Linux and macOS
void ProbeOpticalDrive(OpticalDrive&) {}
bool OpenOpticalDevice(FileReader&, const std::string&) { return false; }
#endif

}  // namespace ssx::platform
