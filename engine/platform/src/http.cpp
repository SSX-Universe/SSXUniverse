// Fetching over https (ssx/platform/http.h) and checking signatures (ssx/platform/signature.h), both by the system.
#include "ssx/platform/http.h"
#include "ssx/platform/signature.h"

#include <cstring>
#include <format>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#include <bcrypt.h>
#include <winhttp.h>
#endif

namespace ssx::platform {

#if defined(_WIN32)
namespace {

struct Handle {  // of WinHTTP
  HINTERNET h = nullptr;
  ~Handle() {
    if (h) WinHttpCloseHandle(h);
  }
};

std::wstring Wide(const std::string& s) {
  const int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), static_cast<int>(s.size()), nullptr, 0);
  std::wstring w(static_cast<size_t>(n > 0 ? n : 0), L'\0');
  if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
  return w;
}

}  // namespace

bool HttpGet(const std::string& url, const HttpRules& rules, const std::function<bool(const void*, size_t)>& take, std::string& error) {
  const auto failed = [&](const char* what) {
    error = std::format("{} (error {})", what, GetLastError());
    return false;
  };
  const auto stopped = [&] { return rules.stop && *rules.stop; };
  const std::wstring wide = Wide(url);
  URL_COMPONENTS parts{};
  parts.dwStructSize = sizeof(parts);
  parts.dwSchemeLength = parts.dwHostNameLength = parts.dwUserNameLength = parts.dwUrlPathLength = parts.dwExtraInfoLength = static_cast<DWORD>(-1);
  if (wide.empty() || !WinHttpCrackUrl(wide.c_str(), 0, 0, &parts) || parts.dwUserNameLength > 0) return error = "The address is wrong", false;
  const std::wstring host(parts.lpszHostName, parts.dwHostNameLength);
  const std::wstring path = std::wstring(parts.lpszUrlPath, parts.dwUrlPathLength) + std::wstring(parts.lpszExtraInfo, parts.dwExtraInfoLength);
  const bool secure = parts.nScheme == INTERNET_SCHEME_HTTPS;
  if (!secure && !(rules.thisMachine && host == L"127.0.0.1")) return error = "The address isn't https", false;

  Handle session{WinHttpOpen(L"SSX Universe", secure ? WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY : WINHTTP_ACCESS_TYPE_NO_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0)};
  if (!session.h) return failed("No connection");
  WinHttpSetTimeouts(session.h, 10000, 10000, 15000, 15000);
  Handle connection{WinHttpConnect(session.h, host.c_str(), parts.nPort, 0)};
  if (!connection.h) return failed("No connection");
  Handle request{WinHttpOpenRequest(connection.h, L"GET", path.empty() ? L"/" : path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, secure ? WINHTTP_FLAG_SECURE : 0)};
  if (!request.h) return failed("No connection");
  DWORD off = WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION | (secure ? 0u : static_cast<DWORD>(WINHTTP_DISABLE_REDIRECTS));
  WinHttpSetOption(request.h, WINHTTP_OPTION_DISABLE_FEATURE, &off, sizeof(off));
  DWORD redirects = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
  WinHttpSetOption(request.h, WINHTTP_OPTION_REDIRECT_POLICY, &redirects, sizeof(redirects));
  if (!WinHttpSendRequest(request.h, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) || !WinHttpReceiveResponse(request.h, nullptr)) return failed("No answer");
  DWORD status = 0, size = sizeof(status);
  WinHttpQueryHeaders(request.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX);
  if (status != 200) return error = std::format("The server answered {}", status), false;

  std::vector<u8> piece(64 * 1024);
  for (u64 total = 0;;) {
    if (stopped()) return error = "Stopped", false;
    DWORD got = 0;
    if (!WinHttpReadData(request.h, piece.data(), static_cast<DWORD>(piece.size()), &got)) return failed("The connection broke off");
    if (got == 0) break;
    total += got;
    if (total > rules.most) return error = "It is bigger than it should be", false;
    if (!take(piece.data(), got)) return error = "It couldn't be written", false;
  }
  return true;
}

bool VerifyP256(std::span<const u8> key, std::span<const u8> digest, std::span<const u8> signature) {
  if (key.size() != 65 || key[0] != 4 || digest.size() != 32 || signature.size() != 64) return false;
  struct {
    BCRYPT_ECCKEY_BLOB head;
    u8 xy[64];
  } blob;
  static_assert(sizeof(blob) == sizeof(BCRYPT_ECCKEY_BLOB) + 64);
  blob.head = {BCRYPT_ECDSA_PUBLIC_P256_MAGIC, 32};
  std::memcpy(blob.xy, key.data() + 1, 64);
  BCRYPT_ALG_HANDLE algorithm = nullptr;
  BCRYPT_KEY_HANDLE handle = nullptr;
  bool good = false;
  if (BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_ECDSA_P256_ALGORITHM, nullptr, 0))) {
    if (BCRYPT_SUCCESS(BCryptImportKeyPair(algorithm, nullptr, BCRYPT_ECCPUBLIC_BLOB, &handle, reinterpret_cast<PUCHAR>(&blob), sizeof(blob), 0))) {
      good = BCRYPT_SUCCESS(BCryptVerifySignature(handle, nullptr, const_cast<PUCHAR>(digest.data()), 32, const_cast<PUCHAR>(signature.data()), 64, 0));
      BCryptDestroyKey(handle);
    }
    BCryptCloseAlgorithmProvider(algorithm, 0);
  }
  return good;
}

#else

bool HttpGet(const std::string&, const HttpRules&, const std::function<bool(const void*, size_t)>&, std::string& error) {
  error = "Not on this system yet";
  return false;
}

bool VerifyP256(std::span<const u8>, std::span<const u8>, std::span<const u8>) { return false; }

#endif

}  // namespace ssx::platform
