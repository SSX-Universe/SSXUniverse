// Game module loading and address space (ssx/platform/module.h), and process control (ssx/platform/process.h).
#include "ssx/platform/module.h"
#include "ssx/platform/process.h"

#include "ssx/core/log.h"

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <iterator>
#include <string_view>
#include <thread>

#if defined(_WIN32)
#include <windows.h>
#include <psapi.h>
#include <shellapi.h>
#else
#include <dlfcn.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <spawn.h>
#include <unistd.h>

#include <map>
#include <mutex>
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

std::string Narrow(const wchar_t* wide) {
  const int n = WideCharToMultiByte(CP_UTF8, 0, wide, -1, nullptr, 0, nullptr, nullptr);
  if (n <= 1) return {};
  std::string out(static_cast<size_t>(n - 1), '\0');
  WideCharToMultiByte(CP_UTF8, 0, wide, -1, out.data(), n, nullptr, nullptr);
  return out;
}

// Quotes one argument for CreateProcessW's command line (the rules CommandLineToArgvW reads back).
std::wstring QuoteArgument(const std::wstring& arg) {
  if (!arg.empty() && arg.find_first_of(L" \t\"") == std::wstring::npos) return arg;
  std::wstring out = L"\"";
  size_t backslashes = 0;
  for (wchar_t c : arg) {
    if (c == L'\\') {
      ++backslashes;
    } else if (c == L'"') {
      out.append(backslashes * 2 + 1, L'\\');
      out.push_back(c);
      backslashes = 0;
    } else {
      out.append(backslashes, L'\\');
      out.push_back(c);
      backslashes = 0;
    }
  }
  out.append(backslashes * 2, L'\\');
  out.push_back(L'"');
  return out;
}

class WinLibrary final : public DynamicLibrary {
public:
  explicit WinLibrary(HMODULE module) : module_(module) {}
  void* Find(const char* name) override { return reinterpret_cast<void*>(GetProcAddress(module_, name)); }

  bool Unload(double timeoutSeconds) override {
    if (!module_) return true;
    // Each thread started inside the library holds it too, until it has ended.
    const void* inside = reinterpret_cast<const void*>(module_);
    FreeLibrary(module_);
    module_ = nullptr;
    const ULONGLONG end = GetTickCount64() + static_cast<ULONGLONG>(timeoutSeconds * 1000.0);
    for (;;) {
      HMODULE still = nullptr;
      if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                              static_cast<LPCWSTR>(inside), &still)) {
        return true;
      }
      if (GetTickCount64() >= end) return false;
      Sleep(1);
    }
  }

private:
  HMODULE module_;
};
#else
class PosixLibrary final : public DynamicLibrary {
public:
  explicit PosixLibrary(void* library) : library_(library) {}
  void* Find(const char* name) override { return dlsym(library_, name); }
  // The host only unloads a module once all of its threads have ended.
  bool Unload(double) override {
    if (library_) dlclose(library_);
    library_ = nullptr;
    return true;
  }

private:
  void* library_;
};

// munmap needs the size of what was reserved.
std::mutex g_reservedMutex;
std::map<void*, size_t> g_reserved;
#endif

}  // namespace

void RaiseThreadPriority() {
#if defined(_WIN32)
  SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
#endif
  // Elsewhere raising a thread's priority takes privileges; ordinary priority is kept.
}

void* ReserveAddressSpace(u64 size) {
#if defined(_WIN32)
  return VirtualAlloc(nullptr, size, MEM_RESERVE, PAGE_NOACCESS);
#else
  void* const address = mmap(nullptr, static_cast<size_t>(size), PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
  if (address == MAP_FAILED) return nullptr;
  const std::lock_guard lock(g_reservedMutex);
  g_reserved[address] = static_cast<size_t>(size);
  return address;
#endif
}

bool CommitAddressSpace(void* address, u64 size) {
#if defined(_WIN32)
  return VirtualAlloc(address, size, MEM_COMMIT, PAGE_READWRITE) != nullptr;
#else
  // Whole pages, whose size differs between machines (16 KB on newer phones).
  const uintptr_t page = static_cast<uintptr_t>(sysconf(_SC_PAGESIZE));
  const uintptr_t from = reinterpret_cast<uintptr_t>(address) / page * page;
  const uintptr_t to = (reinterpret_cast<uintptr_t>(address) + static_cast<uintptr_t>(size) + page - 1) / page * page;
  return mprotect(reinterpret_cast<void*>(from), to - from, PROT_READ | PROT_WRITE) == 0;
#endif
}

void ReleaseAddressSpace(void* address) {
#if defined(_WIN32)
  VirtualFree(address, 0, MEM_RELEASE);
#else
  const std::lock_guard lock(g_reservedMutex);
  if (const auto it = g_reserved.find(address); it != g_reserved.end()) {
    munmap(it->first, it->second);
    g_reserved.erase(it);
  }
#endif
}

std::unique_ptr<DynamicLibrary> LoadDynamicLibrary(const std::string& path) {
#if defined(_WIN32)
  HMODULE module = LoadLibraryExW(Widen(path).c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
  if (!module) {
    log::Error("Could not load {} (error {})", path, GetLastError());
    return nullptr;
  }
  return std::make_unique<WinLibrary>(module);
#else
#if defined(__ANDROID__)
  // The package's libraries are not files in a folder: the system finds them by name alone.
  const std::string name = path.substr(path.find_last_of('/') + 1);
#else
  const std::string& name = path;
#endif
  void* const library = dlopen(name.c_str(), RTLD_NOW | RTLD_LOCAL);
  if (!library) {
    const char* const why = dlerror();
    log::Error("Could not load {} ({})", path, why ? why : "no reason given");
    return nullptr;
  }
  return std::make_unique<PosixLibrary>(library);
#endif
}

std::string DynamicLibraryFileName(const std::string& name) {
#if defined(_WIN32)
  return name + ".dll";
#elif defined(__APPLE__)
  return "lib" + name + ".dylib";
#else
  return "lib" + name + ".so";
#endif
}

std::string GetAppImagePath() {
#if defined(__linux__) && !defined(__ANDROID__)
  // Whatever an AppImage starts inherits these two, so they only count where this program lies in what it opened.
  const char* const image = std::getenv("APPIMAGE");
  const char* const opened = std::getenv("APPDIR");
  if (!image || !opened || *image != '/' || *opened != '/') return {};
  char buffer[4096];
  const ssize_t n = readlink("/proc/self/exe", buffer, sizeof(buffer));
  const std::string inside = std::string(opened) + "/";
  return n > 0 && std::string_view(buffer, static_cast<size_t>(n)).starts_with(inside) ? std::string(image) : std::string();
#else
  return {};
#endif
}

std::string GetExecutablePath() {
#if defined(_WIN32)
  wchar_t buffer[32768];
  const DWORD n = GetModuleFileNameW(nullptr, buffer, static_cast<DWORD>(std::size(buffer)));
  if (n == 0 || n >= std::size(buffer)) return {};
  return Narrow(buffer);
#elif defined(__linux__) && !defined(__ANDROID__)
  if (std::string image = GetAppImagePath(); !image.empty()) return image;
  char buffer[4096];
  const ssize_t n = readlink("/proc/self/exe", buffer, sizeof(buffer));
  return n > 0 && n < static_cast<ssize_t>(sizeof(buffer)) ? std::string(buffer, static_cast<size_t>(n)) : std::string();
#else
  return {};
#endif
}

std::vector<std::string> CommandLineArguments(int argc, char** argv) {
#if defined(_WIN32)
  (void)argc;
  (void)argv;
  std::vector<std::string> out;
  int count = 0;
  wchar_t** const wide = CommandLineToArgvW(GetCommandLineW(), &count);
  for (int i = 1; wide && i < count; ++i) out.push_back(Narrow(wide[i]));
  LocalFree(wide);
  return out;
#else
  return std::vector<std::string>(argv + std::min(argc, 1), argv + argc);
#endif
}

void UseConsole(bool open) {
#if defined(_WIN32)
  const auto goesSomewhere = [](DWORD which) {
    const HANDLE h = GetStdHandle(which);
    return h && h != INVALID_HANDLE_VALUE && GetFileType(h) != FILE_TYPE_UNKNOWN;
  };
  const bool out = goesSomewhere(STD_OUTPUT_HANDLE), err = goesSomewhere(STD_ERROR_HANDLE);
  if (out && err) return;
  if (!AttachConsole(ATTACH_PARENT_PROCESS) && (!open || out || err || !AllocConsole())) return;
  FILE* file = nullptr;
  if (!out) freopen_s(&file, "CONOUT$", "w", stdout);
  if (!err) freopen_s(&file, "CONOUT$", "w", stderr);
#else
  (void)open;
#endif
}

namespace {
std::atomic<bool> g_stopAsked{false};  // a signal has nowhere else to say it
#if defined(_WIN32)
BOOL WINAPI OnConsole(DWORD what) {
  g_stopAsked = true;
  if (what != CTRL_C_EVENT && what != CTRL_BREAK_EVENT) Sleep(3000);  // the program ends as soon as this returns
  return TRUE;
}
#else
void OnSignal(int) { g_stopAsked = true; }
#endif
}  // namespace

void WatchForStop() {
#if defined(_WIN32)
  AttachConsole(ATTACH_PARENT_PROCESS);  // also when what is printed goes to a file: Ctrl+C only reaches who is there
  SetConsoleCtrlHandler(OnConsole, TRUE);
#else
  std::signal(SIGINT, OnSignal);
  std::signal(SIGTERM, OnSignal);
#endif
}

bool StopAsked() { return g_stopAsked; }

void OpenConsoleToAsk() {
#if defined(_WIN32)
  const HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
  const DWORD type = in && in != INVALID_HANDLE_VALUE ? GetFileType(in) : FILE_TYPE_UNKNOWN;
  if (type == FILE_TYPE_DISK || type == FILE_TYPE_PIPE) return;
  FreeConsole();
  if (!AllocConsole()) return;
  SetConsoleOutputCP(CP_UTF8);
  FILE* file = nullptr;
  freopen_s(&file, "CONOUT$", "w", stdout);
  freopen_s(&file, "CONOUT$", "w", stderr);
  SetStdHandle(STD_INPUT_HANDLE, CreateFileW(L"CONIN$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr));
#endif
}

bool ReadConsoleLine(std::string& line) {
  line.clear();
#if defined(_WIN32)
  const HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
  if (DWORD mode = 0; GetConsoleMode(in, &mode)) {  // typed there: its bytes would not be UTF-8
    std::wstring wide;
    wchar_t c = 0;
    DWORD got = 0;
    while (ReadConsoleW(in, &c, 1, &got, nullptr) && got == 1) {
      if (c == L'\n') {
        if (!wide.empty() && wide.back() == L'\r') wide.pop_back();
        line = Narrow(wide.c_str());
        return true;
      }
      wide += c;
    }
    return false;
  }
  char c = 0;
  DWORD got = 0;
  bool any = false;
  while (ReadFile(in, &c, 1, &got, nullptr) && got == 1) {
    any = true;
    if (c == '\n') break;
    line += c;
  }
#else
  bool any = false;
  for (int c; (c = std::getchar()) != EOF;) {
    any = true;
    if (c == '\n') break;
    line += static_cast<char>(c);
  }
#endif
  if (!line.empty() && line.back() == '\r') line.pop_back();
  return any;
}

#if defined(__linux__) && !defined(__ANDROID__)
namespace {
// 0 or less if it doesn't start. It gets none of our open files, and nothing that says which AppImage we came from.
pid_t Spawn(const std::string& executable, const std::vector<std::string>& args) {
  std::vector<char*> argv{const_cast<char*>(executable.c_str())};
  for (const std::string& a : args) argv.push_back(const_cast<char*>(a.c_str()));
  argv.push_back(nullptr);
  std::vector<char*> env;
  for (char** e = environ; *e; ++e) {
    const std::string_view text(*e);
    if (!text.starts_with("APPIMAGE=") && !text.starts_with("APPDIR=") && !text.starts_with("ARGV0=") && !text.starts_with("OWD=")) env.push_back(*e);
  }
  // Where it had to be unpacked to start, as there is no FUSE, the next one has to be as well.
  const char* const opened = std::getenv("APPDIR");
  char unpack[] = "APPIMAGE_EXTRACT_AND_RUN=1";
  if (!GetAppImagePath().empty() && std::string_view(opened).find("/appimage_extracted_") != std::string_view::npos) env.push_back(unpack);
  env.push_back(nullptr);
  posix_spawn_file_actions_t files;
  posix_spawn_file_actions_init(&files);
  posix_spawn_file_actions_addclosefrom_np(&files, 3);
  pid_t child = 0;
  const int error = posix_spawn(&child, executable.c_str(), &files, nullptr, argv.data(), env.data());
  posix_spawn_file_actions_destroy(&files);
  if (error == 0) return child;
  log::Error("Could not start {} ({})", executable, std::strerror(error));
  return 0;
}
}  // namespace
#endif

bool StartProcess(const std::string& executable, const std::vector<std::string>& args) {
#if defined(_WIN32)
  const std::wstring exe = Widen(executable);
  std::wstring commandLine = QuoteArgument(exe);
  for (const std::string& a : args) commandLine += L" " + QuoteArgument(Widen(a));
  STARTUPINFOW si{};
  si.cb = sizeof(si);
  PROCESS_INFORMATION pi{};
  if (!CreateProcessW(exe.c_str(), commandLine.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
    log::Error("Could not start {} (error {})", executable, GetLastError());
    return false;
  }
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  return true;
#elif defined(__linux__) && !defined(__ANDROID__)
  return Spawn(executable, args) > 0;
#else
  (void)executable;
  (void)args;
  return false;
#endif
}

std::optional<int> RunProcess(const std::string& executable, const std::vector<std::string>& args, double seconds) {
#if defined(_WIN32)
  const std::wstring exe = Widen(executable);
  std::wstring commandLine = QuoteArgument(exe);
  for (const std::string& a : args) commandLine += L" " + QuoteArgument(Widen(a));
  STARTUPINFOW si{};
  si.cb = sizeof(si);
  PROCESS_INFORMATION pi{};
  if (!CreateProcessW(exe.c_str(), commandLine.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
    log::Error("Could not start {} (error {})", executable, GetLastError());
    return std::nullopt;
  }
  DWORD code = 0;
  const bool ended = WaitForSingleObject(pi.hProcess, static_cast<DWORD>(seconds * 1000.0)) == WAIT_OBJECT_0 && GetExitCodeProcess(pi.hProcess, &code);
  if (!ended) {
    TerminateProcess(pi.hProcess, 1);
    WaitForSingleObject(pi.hProcess, 5000);
  }
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  return ended ? std::optional<int>(static_cast<int>(code)) : std::nullopt;
#elif defined(__linux__) && !defined(__ANDROID__)
  const pid_t child = Spawn(executable, args);
  if (child <= 0) return std::nullopt;
  const auto end = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
  int status = 0;
  for (;;) {
    const pid_t ended = waitpid(child, &status, WNOHANG);
    if (ended == child) return WIFEXITED(status) ? std::optional<int>(WEXITSTATUS(status)) : std::nullopt;
    if (ended < 0 && errno != EINTR) return std::nullopt;
    if (std::chrono::steady_clock::now() >= end) break;
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  kill(child, SIGKILL);
  waitpid(child, &status, 0);
  return std::nullopt;
#else
  (void)executable, (void)args, (void)seconds;
  return std::nullopt;
#endif
}

int CountProcesses(const std::string& executable) {
#if defined(_WIN32)
  const std::wstring wanted = Widen(executable);
  std::vector<DWORD> ids(1024);
  DWORD bytes = 0;
  while (K32EnumProcesses(ids.data(), static_cast<DWORD>(ids.size() * sizeof(DWORD)), &bytes) && bytes == ids.size() * sizeof(DWORD)) ids.resize(ids.size() * 2);
  int count = 0;
  for (size_t i = 0; i < bytes / sizeof(DWORD); ++i) {
    const HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, ids[i]);
    if (!process) continue;
    wchar_t path[32768];
    DWORD length = static_cast<DWORD>(std::size(path));
    if (QueryFullProcessImageNameW(process, 0, path, &length) && CompareStringOrdinal(path, static_cast<int>(length), wanted.c_str(), static_cast<int>(wanted.size()), TRUE) == CSTR_EQUAL) ++count;
    CloseHandle(process);
  }
  return count;
#elif defined(__linux__) && !defined(__ANDROID__)
  // Of an AppImage that is its runtime, of which each one that is open has one process.
  std::error_code ec;
  const std::filesystem::path wanted = std::filesystem::canonical(executable, ec);
  if (ec) return 0;
  int count = 0;
  for (auto it = std::filesystem::directory_iterator("/proc", ec); !ec && it != std::filesystem::directory_iterator(); it.increment(ec)) {
    const std::string name = it->path().filename().string();
    if (name.find_first_not_of("0123456789") != std::string::npos) continue;
    std::error_code notOurs;  // another user's
    if (std::filesystem::read_symlink(it->path() / "exe", notOurs) == wanted && !notOurs) ++count;
  }
  return count;
#else
  (void)executable;
  return 0;
#endif
}

u32 ProcessId() {
#if defined(_WIN32)
  return GetCurrentProcessId();
#else
  return static_cast<u32>(getpid());
#endif
}

void TerminateProcessNow(int code) {
  std::fflush(stdout);
  std::fflush(stderr);
#if defined(_WIN32)
  TerminateProcess(GetCurrentProcess(), static_cast<UINT>(code));
#endif
  std::_Exit(code);
}

}  // namespace ssx::platform
