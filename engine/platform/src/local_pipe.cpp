#include "ssx/platform/local_pipe.h"

#if defined(_WIN32)
#include <windows.h>
#endif

namespace ssx::platform {

#if defined(_WIN32)

namespace {

class Pipe final : public LocalPipe {
public:
  Pipe(HANDLE pipe, HANDLE done) : pipe_(pipe), done_(done) {}
  ~Pipe() override {
    CloseHandle(pipe_);
    CloseHandle(done_);
  }
  bool Write(std::span<const u8> bytes, double seconds) override {
    return All(bytes.size(), seconds, [&](size_t from, OVERLAPPED& how) { return WriteFile(pipe_, bytes.data() + from, static_cast<DWORD>(bytes.size() - from), nullptr, &how); });
  }
  bool Read(std::span<u8> bytes, double seconds) override {
    return All(bytes.size(), seconds, [&](size_t from, OVERLAPPED& how) { return ReadFile(pipe_, bytes.data() + from, static_cast<DWORD>(bytes.size() - from), nullptr, &how); });
  }
  int Waiting() override {
    DWORD there = 0;
    return PeekNamedPipe(pipe_, nullptr, 0, nullptr, &there, nullptr) ? static_cast<int>(there < 0x7FFFFFFF ? there : 0x7FFFFFFF) : -1;
  }

private:
  template <class Begin>
  bool All(size_t size, double seconds, Begin begin) {
    const ULONGLONG until = GetTickCount64() + static_cast<ULONGLONG>(seconds * 1000.0);
    for (size_t at = 0; at < size;) {
      OVERLAPPED how{};
      how.hEvent = done_;
      ResetEvent(done_);
      if (!begin(at, how) && GetLastError() != ERROR_IO_PENDING) return false;
      const ULONGLONG now = GetTickCount64();
      const bool late = WaitForSingleObject(done_, now < until ? static_cast<DWORD>(until - now) : 0) != WAIT_OBJECT_0;
      if (late) CancelIoEx(pipe_, &how);
      DWORD some = 0;
      // Waits for the end of it in any case: until then the system may still write to `how`.
      if (!GetOverlappedResult(pipe_, &how, &some, TRUE) || some == 0) return false;
      at += some;
    }
    return true;
  }

  HANDLE pipe_, done_;
};

}  // namespace

bool HasLocalPipes() { return true; }

std::unique_ptr<LocalPipe> OpenLocalPipe(const std::string& name) {
  std::wstring path = L"\\\\.\\pipe\\";
  for (const char c : name) {  // plain names only, so that none leads anywhere else
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) return nullptr;
    path += static_cast<wchar_t>(c);
  }
  // Whoever has the name can't act as this user through it.
  const HANDLE pipe = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED | SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, nullptr);
  if (pipe == INVALID_HANDLE_VALUE) return nullptr;
  const HANDLE done = CreateEventW(nullptr, TRUE, FALSE, nullptr);
  if (!done) return CloseHandle(pipe), nullptr;
  return std::make_unique<Pipe>(pipe, done);
}

#else

bool HasLocalPipes() { return false; }
std::unique_ptr<LocalPipe> OpenLocalPipe(const std::string&) { return nullptr; }

#endif

}  // namespace ssx::platform
