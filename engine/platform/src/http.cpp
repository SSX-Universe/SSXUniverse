// Fetching over https (ssx/platform/http.h) and checking signatures (ssx/platform/signature.h), both by the system.
#include "ssx/platform/http.h"
#include "ssx/platform/signature.h"

#include <algorithm>
#include <cstring>
#include <exception>
#include <format>
#include <memory>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#include <bcrypt.h>
#include <winhttp.h>
#elif defined(__linux__) && !defined(__ANDROID__)
#include <curl/curl.h>
#include <openssl/bn.h>
#include <openssl/core_names.h>
#include <openssl/ecdsa.h>
#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/params.h>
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

// `status`: gets the answer's, and then any is taken and no redirect followed; null: it has to be 200.
static bool Talk(const HttpAsk& ask, const HttpRules& rules, const std::function<bool(const void*, size_t)>& take, int* answered, std::string& error) {
  const std::string& url = ask.url;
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
  Handle request{WinHttpOpenRequest(connection.h, Wide(ask.method).c_str(), path.empty() ? L"/" : path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, secure ? WINHTTP_FLAG_SECURE : 0)};
  if (!request.h) return failed("No connection");
  DWORD off = WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION | (secure && !answered ? 0u : static_cast<DWORD>(WINHTTP_DISABLE_REDIRECTS));
  WinHttpSetOption(request.h, WINHTTP_OPTION_DISABLE_FEATURE, &off, sizeof(off));
  DWORD redirects = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
  WinHttpSetOption(request.h, WINHTTP_OPTION_REDIRECT_POLICY, &redirects, sizeof(redirects));
  std::wstring headers;
  if (!ask.json.empty()) headers += ask.file ? L"Content-Type: application/octet-stream\r\n" : L"Content-Type: application/json\r\n";
  if (!ask.session.empty()) {
    const auto plain = [](char c) { return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '-' || c == '_' || c == '.' || c == '~'; };
    if (!std::all_of(ask.session.begin(), ask.session.end(), plain)) return error = "The session makes no sense", false;
    headers += L"Authorization: Bearer " + Wide(ask.session) + L"\r\n";
  }
  if (!ask.build.empty()) {
    const auto plain = [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z'); };
    if (!std::all_of(ask.build.begin(), ask.build.end(), plain)) return error = "The build's key makes no sense", false;
    headers += L"X-Ssx-Build: " + Wide(ask.build) + L"\r\n";
  }
  const DWORD bodySize = static_cast<DWORD>(ask.json.size());
  if (!WinHttpSendRequest(request.h, headers.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : headers.c_str(), headers.empty() ? 0 : static_cast<DWORD>(-1), WINHTTP_NO_REQUEST_DATA, 0, bodySize, 0)) return failed("No answer");
  // In pieces, as the time allowed is for each: a large file may take a slow connection minutes.
  for (DWORD at = 0; at < bodySize;) {
    DWORD wrote = 0;
    if (stopped()) return error = "Stopped", false;
    if (!WinHttpWriteData(request.h, ask.json.data() + at, std::min<DWORD>(bodySize - at, 32 * 1024), &wrote) || wrote == 0) return failed("No answer");
    at += wrote;
  }
  if (!WinHttpReceiveResponse(request.h, nullptr)) return failed("No answer");
  DWORD status = 0, size = sizeof(status);
  WinHttpQueryHeaders(request.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX);
  if (answered) *answered = static_cast<int>(status);
  else if (status != 200) return error = std::format("The server answered {}", status), false;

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

bool HttpGet(const std::string& url, const HttpRules& rules, const std::function<bool(const void*, size_t)>& take, std::string& error) { return Talk({.url = url}, rules, take, nullptr, error); }

bool HttpTalk(const HttpAsk& ask, const HttpRules& rules, HttpAnswer& answer, std::string& error) {
  answer = {};
  return Talk(ask, rules, [&](const void* data, size_t size) { return answer.body.append(static_cast<const char*>(data), size), true; }, &answer.status, error);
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

#elif defined(__linux__) && !defined(__ANDROID__)
namespace {

struct Freed {
  void operator()(CURL* h) const { curl_easy_cleanup(h); }
  void operator()(CURLU* h) const { curl_url_cleanup(h); }
  void operator()(curl_slist* h) const { curl_slist_free_all(h); }
  void operator()(EVP_PKEY* h) const { EVP_PKEY_free(h); }
  void operator()(EVP_PKEY_CTX* h) const { EVP_PKEY_CTX_free(h); }
  void operator()(ECDSA_SIG* h) const { ECDSA_SIG_free(h); }
};
template <class T>
using Handle = std::unique_ptr<T, Freed>;

// A part of an address; empty when it has none.
std::string Part(CURLU* address, CURLUPart which) {
  char* text = nullptr;
  if (curl_url_get(address, which, &text, 0) != CURLUE_OK) return {};
  std::string out = text;
  curl_free(text);
  return out;
}

// What an answer goes through on its way to `take`.
struct Taking {
  CURL* request;
  const HttpRules& rules;
  const std::function<bool(const void*, size_t)>& take;
  bool anyStatus;
  u64 total = 0;
  std::string error = {};  // why it was stopped from here
  std::exception_ptr thrown = {};  // by `take`: curl is C, and nothing may be thrown through it
};

bool Stopped(const HttpRules& rules) { return rules.stop && *rules.stop; }

long StatusOf(CURL* request) {
  long status = 0;
  curl_easy_getinfo(request, CURLINFO_RESPONSE_CODE, &status);
  return status;
}

size_t OnPiece(char* data, size_t, size_t size, void* user) try {
  Taking& t = *static_cast<Taking*>(user);
  t.total += size;
  if (const long status = StatusOf(t.request); !t.anyStatus && status != 200) t.error = std::format("The server answered {}", status);
  else if (Stopped(t.rules)) t.error = "Stopped";
  else if (t.total > t.rules.most) t.error = "It is bigger than it should be";
  else if (!t.take(data, size)) t.error = "It couldn't be written";
  return t.error.empty() ? size : CURL_WRITEFUNC_ERROR;
} catch (...) {
  static_cast<Taking*>(user)->thrown = std::current_exception();
  return CURL_WRITEFUNC_ERROR;
}

// Called about once a second also while nothing comes.
int OnProgress(void* user, curl_off_t, curl_off_t got, curl_off_t, curl_off_t) {
  Taking& t = *static_cast<Taking*>(user);
  if (Stopped(t.rules)) t.error = "Stopped";
  else if (got > 0 && static_cast<u64>(got) > t.rules.most) t.error = "It is bigger than it should be";  // what comes with a redirect as well, which OnPiece never sees
  return t.error.empty() ? 0 : 1;
}

}  // namespace

// `status`: gets the answer's, and then any is taken and no redirect followed; null: it has to be 200.
static bool Talk(const HttpAsk& ask, const HttpRules& rules, const std::function<bool(const void*, size_t)>& take, int* answered, std::string& error) {
  static const bool ready = curl_global_init(CURL_GLOBAL_DEFAULT) == CURLE_OK;
  const Handle<CURLU> address(curl_url());
  const Handle<CURL> request(ready ? curl_easy_init() : nullptr);
  if (!address || !request) return error = "No connection", false;
  // The request gets the address as it was read here, so that the two can't make different things of it.
  if (curl_url_set(address.get(), CURLUPART_URL, ask.url.c_str(), 0) != CURLUE_OK || !Part(address.get(), CURLUPART_USER).empty() || !Part(address.get(), CURLUPART_PASSWORD).empty()) return error = "The address is wrong", false;
  const std::string scheme = Part(address.get(), CURLUPART_SCHEME);
  const bool secure = scheme == "https";
  if (!secure && !(rules.thisMachine && scheme == "http" && Part(address.get(), CURLUPART_HOST) == "127.0.0.1")) return error = "The address isn't https", false;

  Handle<curl_slist> headers;
  bool whole = true;
  const auto header = [&](const std::string& line) {
    curl_slist* const all = curl_slist_append(headers.get(), line.c_str());
    if (!all) return whole = false, void();
    (void)headers.release();
    headers.reset(all);
  };
  header("Expect:");  // curl's own, which waits for a word before a large body: not sent
  header(ask.json.empty() ? "Content-Type:" : ask.file ? "Content-Type: application/octet-stream" : "Content-Type: application/json");
  if (!ask.session.empty()) {
    const auto plain = [](char c) { return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '-' || c == '_' || c == '.' || c == '~'; };
    if (!std::all_of(ask.session.begin(), ask.session.end(), plain)) return error = "The session makes no sense", false;
    header("Authorization: Bearer " + ask.session);
  }
  if (!ask.build.empty()) {
    const auto plain = [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z'); };
    if (!std::all_of(ask.build.begin(), ask.build.end(), plain)) return error = "The build's key makes no sense", false;
    header("X-Ssx-Build: " + ask.build);
  }

  Taking taking{.request = request.get(), .rules = rules, .take = take, .anyStatus = answered != nullptr};
  const auto set = [&](CURLoption option, auto value) { whole = curl_easy_setopt(request.get(), option, value) == CURLE_OK && whole; };
  set(CURLOPT_CURLU, address.get());
  // Before libcurl 7.85 these two are only there as numbers, by names that newer headers warn about. The program is built with
  // newer headers than the system may have, so which it is shows only here.
  if (curl_version_info(CURLVERSION_NOW)->version_num >= 0x075500) {
    set(CURLOPT_PROTOCOLS_STR, secure ? "https" : "http");
    set(CURLOPT_REDIR_PROTOCOLS_STR, "https");
  } else {
    constexpr auto kProtocols = static_cast<CURLoption>(CURLOPTTYPE_LONG + 181), kRedirProtocols = static_cast<CURLoption>(CURLOPTTYPE_LONG + 182);
    set(kProtocols, static_cast<long>(secure ? CURLPROTO_HTTPS : CURLPROTO_HTTP));
    set(kRedirProtocols, static_cast<long>(CURLPROTO_HTTPS));
  }
  set(CURLOPT_FOLLOWLOCATION, secure && !answered ? 1L : 0L);
  set(CURLOPT_MAXREDIRS, 10L);
  if (!secure) set(CURLOPT_PROXY, "");
  set(CURLOPT_USERAGENT, "SSX Universe");
  set(CURLOPT_HTTPHEADER, headers.get());
  set(CURLOPT_NOSIGNAL, 1L);  // its time limits are not to use signals, which are the whole program's
  set(CURLOPT_CONNECTTIMEOUT, 10L);
  curl_easy_setopt(request.get(), CURLOPT_QUICK_EXIT, 1L);  // a name that is still being looked up doesn't hold up who stops it; from 7.87 on
  // For as long as nothing moves, not for all of it: a large file may take a slow connection minutes.
  set(CURLOPT_LOW_SPEED_LIMIT, 1L);
  set(CURLOPT_LOW_SPEED_TIME, 15L);
  if (ask.method != "GET" || !ask.json.empty()) {
    set(CURLOPT_POSTFIELDSIZE_LARGE, static_cast<curl_off_t>(ask.json.size()));
    set(CURLOPT_POSTFIELDS, ask.json.data());
    set(CURLOPT_CUSTOMREQUEST, ask.method.c_str());
  }
  set(CURLOPT_WRITEFUNCTION, &OnPiece);
  set(CURLOPT_WRITEDATA, &taking);
  set(CURLOPT_XFERINFOFUNCTION, &OnProgress);
  set(CURLOPT_XFERINFODATA, &taking);
  set(CURLOPT_NOPROGRESS, 0L);
  if (!whole) return error = "No connection", false;  // never without one of the limits above

  const CURLcode result = curl_easy_perform(request.get());
  const long status = StatusOf(request.get());
  if (taking.thrown) std::rethrow_exception(taking.thrown);
  if (!taking.error.empty()) return error = taking.error, false;
  if (result != CURLE_OK) {
    const bool noConnection = result == CURLE_COULDNT_RESOLVE_PROXY || result == CURLE_COULDNT_RESOLVE_HOST || result == CURLE_COULDNT_CONNECT;
    error = std::format("{} (error {})", noConnection ? "No connection" : status == 0 ? "No answer" : "The connection broke off", static_cast<int>(result));
    return false;
  }
  if (answered) *answered = static_cast<int>(status);
  else if (status != 200) return error = std::format("The server answered {}", status), false;  // one without a body
  return true;
}

bool HttpGet(const std::string& url, const HttpRules& rules, const std::function<bool(const void*, size_t)>& take, std::string& error) { return Talk({.url = url}, rules, take, nullptr, error); }

bool HttpTalk(const HttpAsk& ask, const HttpRules& rules, HttpAnswer& answer, std::string& error) {
  answer = {};
  return Talk(ask, rules, [&](const void* data, size_t size) { return answer.body.append(static_cast<const char*>(data), size), true; }, &answer.status, error);
}

bool VerifyP256(std::span<const u8> key, std::span<const u8> digest, std::span<const u8> signature) {
  if (key.size() != 65 || key[0] != 4 || digest.size() != 32 || signature.size() != 64) return false;
  // OpenSSL takes the two numbers of a signature as DER.
  const Handle<ECDSA_SIG> numbers(ECDSA_SIG_new());
  BIGNUM* const r = BN_bin2bn(signature.data(), 32, nullptr);
  BIGNUM* const s = BN_bin2bn(signature.data() + 32, 32, nullptr);
  if (!numbers || !r || !s || ECDSA_SIG_set0(numbers.get(), r, s) != 1) return BN_free(r), BN_free(s), false;
  u8 der[80];  // 72 at most
  u8* end = der;
  const int size = i2d_ECDSA_SIG(numbers.get(), nullptr);
  if (size <= 0 || size > static_cast<int>(sizeof(der)) || i2d_ECDSA_SIG(numbers.get(), &end) != size) return false;

  char curve[] = "prime256v1";  // P-256's other name
  OSSL_PARAM parts[] = {OSSL_PARAM_construct_utf8_string(OSSL_PKEY_PARAM_GROUP_NAME, curve, 0), OSSL_PARAM_construct_octet_string(OSSL_PKEY_PARAM_PUB_KEY, const_cast<u8*>(key.data()), key.size()), OSSL_PARAM_construct_end()};
  const Handle<EVP_PKEY_CTX> reader(EVP_PKEY_CTX_new_from_name(nullptr, "EC", nullptr));
  EVP_PKEY* read = nullptr;
  bool good = reader && EVP_PKEY_fromdata_init(reader.get()) == 1 && EVP_PKEY_fromdata(reader.get(), &read, EVP_PKEY_PUBLIC_KEY, parts) == 1;
  const Handle<EVP_PKEY> known(read);
  if (good) {
    const Handle<EVP_PKEY_CTX> check(EVP_PKEY_CTX_new_from_pkey(nullptr, known.get(), nullptr));
    good = check && EVP_PKEY_verify_init(check.get()) == 1 && EVP_PKEY_verify(check.get(), der, static_cast<size_t>(size), digest.data(), digest.size()) == 1;
  }
  ERR_clear_error();  // what it says of a wrong one stays on the thread, where curl's connections would find it
  return good;
}

#else

bool HttpGet(const std::string&, const HttpRules&, const std::function<bool(const void*, size_t)>&, std::string& error) {
  error = "Not on this system yet";
  return false;
}

bool HttpTalk(const HttpAsk&, const HttpRules&, HttpAnswer&, std::string& error) {
  error = "Not on this system yet";
  return false;
}

bool VerifyP256(std::span<const u8>, std::span<const u8>, std::span<const u8>) { return false; }

#endif

}  // namespace ssx::platform
