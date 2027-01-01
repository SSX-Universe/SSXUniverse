#include "ssx/platform/system_info.h"

#include "ssx/core/log.h"
#include "ssx/core/types.h"

#include <SDL3/SDL.h>

#include <csignal>
#include <cstdlib>
#include <exception>
#include <format>
#include <utility>

#if defined(_WIN32)
#include <windows.h>
// After windows.h, which it needs.
#include <psapi.h>
#elif defined(__linux__) && !defined(__ANDROID__)
#include <dlfcn.h>
#include <execinfo.h>
#include <signal.h>
#include <unistd.h>
#endif

namespace ssx::platform {
namespace {

std::string (*g_begins)() = nullptr;
// Only for the first of what goes wrong: an error that nobody handled ends in a signal as well.
const std::string& CrashBegins() {
  static std::string message;
  if (const auto begins = std::exchange(g_begins, nullptr)) message = begins();
  return message;
}

#if defined(_WIN32)

std::string Utf8(const wchar_t* text) {
  const int size = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
  if (size <= 1) return {};
  std::string out(static_cast<size_t>(size), '\0');
  WideCharToMultiByte(CP_UTF8, 0, text, -1, out.data(), size, nullptr, nullptr);
  out.resize(static_cast<size_t>(size) - 1);
  return out;
}

std::wstring Wide(const std::string& text) {
  std::wstring out(static_cast<size_t>(MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0)), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, out.data(), static_cast<int>(out.size()));
  return out;
}

std::string RegistryText(HKEY root, const std::wstring& key, const wchar_t* value) {
  wchar_t text[256] = {};
  DWORD size = sizeof(text) - sizeof(wchar_t);
  return RegGetValueW(root, key.c_str(), value, RRF_RT_REG_SZ, nullptr, text, &size) == ERROR_SUCCESS ? Utf8(text) : std::string();
}

void DescribeWindows(std::vector<std::string>& out) {
  const std::wstring version = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
  std::string system = RegistryText(HKEY_LOCAL_MACHINE, version, L"ProductName");
  const std::string build = RegistryText(HKEY_LOCAL_MACHINE, version, L"CurrentBuildNumber");
  if (system.starts_with("Windows 10") && std::atoi(build.c_str()) >= 22000) system.replace(0, 10, "Windows 11");  // which still calls itself 10 there
  out.push_back(std::format("{} {}, build {}", system, RegistryText(HKEY_LOCAL_MACHINE, version, L"DisplayVersion"), build));
  if (UnderWine()) out.push_back("Running under Wine or Proton");
  out.push_back("Processor: " + RegistryText(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", L"ProcessorNameString"));
  MEMORYSTATUSEX memory{};
  memory.dwLength = sizeof(memory);
  if (GlobalMemoryStatusEx(&memory)) out.push_back(std::format("Memory: {} MB free of {} MB", memory.ullAvailPhys >> 20, memory.ullTotalPhys >> 20));
  // The display adapters' class, where each installed one has a key of its own, also those that are switched off.
  const std::wstring adapters = L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}";
  for (int i = 0; i < 16; ++i) {
    const std::wstring key = adapters + std::format(L"\\{:04}", i);
    const std::string name = RegistryText(HKEY_LOCAL_MACHINE, key, L"DriverDesc");
    if (!name.empty()) out.push_back(std::format("Graphics card: {}, driver {} of {}", name, RegistryText(HKEY_LOCAL_MACHINE, key, L"DriverVersion"), RegistryText(HKEY_LOCAL_MACHINE, key, L"DriverDate")));
  }
  for (const wchar_t* name : {L"d3d12.dll", L"dxgi.dll", L"vulkan-1.dll"}) {
    const HMODULE library = LoadLibraryExW(name, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    out.push_back(std::format("{}: {}", Utf8(name), library ? "there" : std::format("missing (error {})", GetLastError())));
    if (library) FreeLibrary(library);
  }
}

// "SSX Universe.exe+0x1234", which the build's symbols turn into a function.
std::string PlaceOf(const void* address) {
  HMODULE module = nullptr;
  if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, static_cast<const wchar_t*>(address), &module)) {
    return std::format("{}", address);
  }
  wchar_t path[MAX_PATH] = {};
  GetModuleFileNameW(module, path, MAX_PATH);
  const std::string name = Utf8(path);
  return std::format("{}+0x{:X}", name.substr(name.find_last_of('\\') + 1), reinterpret_cast<uintptr_t>(address) - reinterpret_cast<uintptr_t>(module));
}

LPTOP_LEVEL_EXCEPTION_FILTER g_before = nullptr;

LONG WINAPI OnCrash(EXCEPTION_POINTERS* info) {
  static LONG busy = 0;
  if (InterlockedExchange(&busy, 1) == 0) {
    const std::string& message = CrashBegins();
    const EXCEPTION_RECORD& what = *info->ExceptionRecord;
    std::string about = std::format("Crashed: exception 0x{:08X} at {}", what.ExceptionCode, PlaceOf(what.ExceptionAddress));
    if (what.ExceptionCode == EXCEPTION_ACCESS_VIOLATION && what.NumberParameters >= 2) {
      about += std::format(", {} address 0x{:X}", what.ExceptionInformation[0] == 0 ? "reading" : what.ExceptionInformation[0] == 1 ? "writing" : "running", what.ExceptionInformation[1]);
    }
    log::WriteFromCrash(about);
#if defined(_M_X64)
    CONTEXT at = *info->ContextRecord;
    for (int depth = 0; depth < 40 && at.Rip != 0; ++depth) {
      log::WriteFromCrash("  " + PlaceOf(reinterpret_cast<const void*>(at.Rip)));
      DWORD64 base = 0;
      if (RUNTIME_FUNCTION* function = RtlLookupFunctionEntry(at.Rip, &base, nullptr)) {
        void* data = nullptr;
        DWORD64 frame = 0;
        RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, at.Rip, function, &at, &data, &frame, nullptr);
      } else {  // one that calls nothing, or a jump to nowhere: what called it is on top of the stack
        if (IsBadReadPtr(reinterpret_cast<const void*>(at.Rsp), 8)) break;
        at.Rip = *reinterpret_cast<const DWORD64*>(at.Rsp);
        at.Rsp += 8;
      }
    }
#endif
    if (!message.empty()) MessageBoxW(nullptr, Wide(std::format("{}\n\n{}", message, about)).c_str(), L"SSX Universe crashed", MB_OK | MB_ICONERROR | MB_SETFOREGROUND);
  }
  return g_before ? g_before(info) : EXCEPTION_CONTINUE_SEARCH;
}

// A failed assertion, or an error that nobody handled, which has been logged: abort() goes past OnCrash.
void OnAbort(int) {
  const std::string& message = CrashBegins();
  log::WriteFromCrash("Ended by abort()");
  if (!message.empty()) MessageBoxW(nullptr, Wide(message).c_str(), L"SSX Universe crashed", MB_OK | MB_ICONERROR | MB_SETFOREGROUND);
}

#elif defined(__linux__) && !defined(__ANDROID__)

// "SSX Universe+0x1234", which the build's symbols turn into a function.
std::string PlaceOf(void* address) {
  Dl_info module{};
  if (dladdr(address, &module) == 0 || !module.dli_fname) return std::format("{}", address);
  const std::string name = module.dli_fname;
  return std::format("{}+0x{:X}", name.substr(name.find_last_of('/') + 1), reinterpret_cast<uintptr_t>(address) - reinterpret_cast<uintptr_t>(module.dli_fbase));
}

void OnCrash(int signal, siginfo_t* info, void*) {
  // Handled once (SA_RESETHAND): after this the signal ends the program as it would have, and what goes wrong in here too.
  alarm(10);  // ends it as well if this waits for something that the crash left locked
  CrashBegins();
  log::WriteFromCrash(std::format("Crashed: signal {} ({}), address 0x{:X}", signal, sigabbrev_np(signal) ? sigabbrev_np(signal) : "?", reinterpret_cast<uintptr_t>(info->si_addr)));
  void* calls[40];
  const int count = backtrace(calls, 40);
  for (int i = 0; i < count; ++i) log::WriteFromCrash("  " + PlaceOf(calls[i]));
  raise(signal);
}

void WatchSignals() {
  void* first[1];
  backtrace(first, 1);  // loads what it needs now, not in a crash
  static char stack[1 << 16];  // a crash from too deep a stack has none of its own left
  stack_t own{};
  own.ss_sp = stack, own.ss_size = sizeof(stack);
  sigaltstack(&own, nullptr);
  struct sigaction action {};
  action.sa_sigaction = OnCrash;
  action.sa_flags = SA_SIGINFO | SA_ONSTACK | SA_RESETHAND;
  for (const int signal : {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT}) sigaction(signal, &action, nullptr);
}

#endif

}  // namespace

bool UnderWine() {
#if defined(_WIN32)
  const HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");  // which says so there
  return ntdll && GetProcAddress(ntdll, "wine_get_version");
#else
  return false;
#endif
}

std::vector<std::string> DescribeSystem() {
  std::vector<std::string> out;
#if defined(_WIN32)
  DescribeWindows(out);
#else
  out.push_back(SDL_GetPlatform());
#endif
  const int sdl = SDL_GetVersion();
  out.push_back(std::format("{} processor threads, AVX2 {}; SDL {}.{}.{}", SDL_GetNumLogicalCPUCores(), SDL_HasAVX2() ? "yes" : "no", SDL_VERSIONNUM_MAJOR(sdl), SDL_VERSIONNUM_MINOR(sdl),
                            SDL_VERSIONNUM_MICRO(sdl)));
  return out;
}

void LogCrashes(std::string (*begins)()) {
  g_begins = begins;
#if defined(_WIN32)
  g_before = SetUnhandledExceptionFilter(OnCrash);
  std::signal(SIGABRT, OnAbort);
#elif defined(__linux__) && !defined(__ANDROID__)
  WatchSignals();
#endif
  std::set_terminate([] {
    CrashBegins();
    std::string why = "std::terminate";
    if (const std::exception_ptr thrown = std::current_exception()) {
      try {
        std::rethrow_exception(thrown);
      } catch (const std::exception& e) {
        why = e.what();
      } catch (...) {
        why = "an exception of another kind";
      }
    }
    log::WriteFromCrash("Ended by an error nobody handled: " + why);
    std::abort();
  });
}

bool OpenLink(const std::string& link) {
  if (SDL_OpenURL(link.c_str())) return true;
  log::Error("{} can't be opened: {}", link, SDL_GetError());
  return false;
}

bool CopyText(const std::string& text) {
  if (SDL_SetClipboardText(text.c_str())) return true;
  log::Error("Nothing can be copied: {}", SDL_GetError());
  return false;
}

bool OpenFolder(const std::string& path) {
#if defined(_WIN32)
  return OpenLink(path);  // the shell takes a path as it is
#else
  std::string link = "file://";
  for (const char c : path) {
    const auto b = static_cast<unsigned char>(c);
    const bool plain = (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || (b >= '0' && b <= '9') || b == '/' || b == '-' || b == '_' || b == '.' || b == '~';
    link += plain ? std::string(1, c) : std::format("%{:02X}", b);
  }
  return OpenLink(link);
#endif
}

unsigned long long UsedMemory() {
#if defined(_WIN32)
  PROCESS_MEMORY_COUNTERS_EX memory{};
  memory.cb = sizeof(memory);
  if (K32GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory), sizeof(memory))) return memory.PrivateUsage;
#endif
  return 0;
}

unsigned long long GraphicsMemory(const std::string& card) {
#if defined(_WIN32)
  // Where DescribeWindows finds the cards' names.
  const std::wstring adapters = L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}";
  for (int i = 0; i < 16; ++i) {
    const std::wstring key = adapters + std::format(L"\\{:04}", i);
    if (RegistryText(HKEY_LOCAL_MACHINE, key, L"DriverDesc") != card) continue;
    unsigned long long memory = 0;
    DWORD size = sizeof(memory);
    if (RegGetValueW(HKEY_LOCAL_MACHINE, key.c_str(), L"HardwareInformation.qwMemorySize", RRF_RT_REG_QWORD, nullptr, &memory, &size) == ERROR_SUCCESS) return memory;
  }
#endif
  (void)card;
  return 0;
}

bool CanOpenFolders() {
#if defined(__ANDROID__)
  return false;
#else
  return true;
#endif
}

void ShowErrorBox(const std::string& title, const std::string& text) { SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title.c_str(), text.c_str(), nullptr); }

}  // namespace ssx::platform
