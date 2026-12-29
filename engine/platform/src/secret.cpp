#include "ssx/platform/secret.h"

#if defined(_WIN32)
#include <windows.h>
#include <bcrypt.h>
#include <dpapi.h>
#else
#include <cstdio>
#endif

namespace ssx::platform {

#if defined(_WIN32)

bool SecretBytes(std::span<u8> out) { return BCRYPT_SUCCESS(BCryptGenRandom(nullptr, out.data(), static_cast<ULONG>(out.size()), BCRYPT_USE_SYSTEM_PREFERRED_RNG)); }

namespace {

template <class Call>
std::optional<std::vector<u8>> Through(std::span<const u8> in, Call call) {
  DATA_BLOB from{static_cast<DWORD>(in.size()), const_cast<BYTE*>(in.data())}, to{};
  if (!call(&from, &to)) return std::nullopt;
  std::vector<u8> out(to.pbData, to.pbData + to.cbData);
  SecureZeroMemory(to.pbData, to.cbData);
  LocalFree(to.pbData);
  return out;
}

}  // namespace

std::optional<std::vector<u8>> Protect(std::span<const u8> plain) {
  return Through(plain, [](DATA_BLOB* from, DATA_BLOB* to) { return CryptProtectData(from, L"SSX Universe", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, to); });
}

std::optional<std::vector<u8>> Unprotect(std::span<const u8> kept) {
  return Through(kept, [](DATA_BLOB* from, DATA_BLOB* to) { return CryptUnprotectData(from, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, to); });
}

#else  // Android's Keystore is still to come (docs/android-todo.md): until then nothing secret is kept

bool SecretBytes(std::span<u8> out) {
  std::FILE* const f = std::fopen("/dev/urandom", "rb");
  if (!f) return false;
  const bool whole = std::fread(out.data(), 1, out.size(), f) == out.size();
  std::fclose(f);
  return whole;
}
std::optional<std::vector<u8>> Protect(std::span<const u8>) { return std::nullopt; }
std::optional<std::vector<u8>> Unprotect(std::span<const u8>) { return std::nullopt; }

#endif

}  // namespace ssx::platform
