// Game module loading and address space (ssx/platform/module.h), and process control (ssx/platform/process.h).
#include "ssx/platform/module.h"
#include "ssx/platform/process.h"

#include "ssx/core/log.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>

#if defined(_WIN32)
#include <windows.h>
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
  // Never unloaded: a module's threads and memory outlive any point where unloading would be safe.
  void* Find(const char* name) override { return reinterpret_cast<void*>(GetProcAddress(module_, name)); }

private:
  HMODULE module_;
};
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
  (void)size;
  return nullptr;
#endif
}

bool CommitAddressSpace(void* address, u64 size) {
#if defined(_WIN32)
  return VirtualAlloc(address, size, MEM_COMMIT, PAGE_READWRITE) != nullptr;
#else
  (void)address;
  (void)size;
  return false;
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
  (void)path;
  return nullptr;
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

std::string GetExecutablePath() {
#if defined(_WIN32)
  wchar_t buffer[32768];
  const DWORD n = GetModuleFileNameW(nullptr, buffer, static_cast<DWORD>(std::size(buffer)));
  if (n == 0 || n >= std::size(buffer)) return {};
  return Narrow(buffer);
#else
  return {};
#endif
}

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
#else
  (void)executable;
  (void)args;
  return false;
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
