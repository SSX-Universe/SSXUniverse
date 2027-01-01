#include "ssx/platform/secret.h"

#if defined(_WIN32)
#include <windows.h>
#include <bcrypt.h>
#include <dpapi.h>
#else
#include <cstdio>
#endif
#if defined(__linux__) && !defined(__ANDROID__)
#include "ssx/core/log.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/hmac.h>

#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <string>
#include <system_error>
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

#else

bool SecretBytes(std::span<u8> out) {
  std::FILE* const f = std::fopen("/dev/urandom", "rb");
  if (!f) return false;
  const bool whole = std::fread(out.data(), 1, out.size(), f) == out.size();
  std::fclose(f);
  return whole;
}

#if defined(__linux__) && !defined(__ANDROID__)
// Linux has no DPAPI, and the desktops' keyrings aren't there in every session (a handheld's game mode) and may ask for a
// password. So there is a key in a file that only this user may read, made at the first need. What protects with it is made of
// that key and the machine's own number, so that a copy of the home folder alone doesn't open anything on another machine. The
// number is no secret on this one.
namespace {

constexpr std::array<u8, 4> kMark{'S', 'S', 'X', '1'};  // what is kept: this, the nonce, the tag, and as many bytes as went in
constexpr size_t kNonce = 12, kTag = 16, kHead = kMark.size() + kNonce + kTag;
constexpr size_t kMost = 1024 * 1024;

struct Key {
  std::array<u8, 32> bytes{};
  Key() = default;
  Key(const Key&) = delete;
  Key& operator=(const Key&) = delete;
  ~Key() { OPENSSL_cleanse(bytes.data(), bytes.size()); }
};

struct File {
  int handle = -1;
  ~File() {
    if (handle >= 0) close(handle);
  }
};

struct Freed {
  void operator()(EVP_CIPHER_CTX* h) const { EVP_CIPHER_CTX_free(h); }
};
using Cipher = std::unique_ptr<EVP_CIPHER_CTX, Freed>;

// In the user's own data and never in a portable copy's, which may be on a stick that knows no users.
std::string KeyFolder() {
  if (const std::string given = RecompLauncherDataPath(); !given.empty()) return given + "Key";  // nothing may be left elsewhere
  if (const char* xdg = std::getenv("XDG_DATA_HOME"); xdg && *xdg) return std::string(xdg) + "/" SSX_DATA_NAME_UNIX;
  if (const char* home = std::getenv("HOME"); home && *home) return std::string(home) + "/.local/share/" SSX_DATA_NAME_UNIX;
  return {};
}

enum class Found { Key, None, Unusable, Error };

// Unusable: it is somebody else's, others may read it, or it isn't a key.
Found ReadKey(const std::string& path, Key& out) {
  const File file{open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK)};
  if (file.handle < 0) return errno == ENOENT ? Found::None : errno == EACCES || errno == ELOOP ? Found::Unusable : Found::Error;
  struct stat about {};
  if (fstat(file.handle, &about) != 0) return Found::Error;
  if (!S_ISREG(about.st_mode) || about.st_uid != geteuid() || (about.st_mode & 077) != 0 || about.st_size != static_cast<off_t>(out.bytes.size())) return Found::Unusable;
  return read(file.handle, out.bytes.data(), out.bytes.size()) == static_cast<ssize_t>(out.bytes.size()) ? Found::Key : Found::Error;
}

// Gets the key that is there, or else makes one: whole or not at all. One that can't be used is replaced and not mended, as
// others may have read it; what it kept is lost, which is a sign-in.
bool MakeKey(const std::string& folder, const std::string& path, Key& out) {
  const auto failed = [&](const char* what) { return log::Warn("Nothing can be kept safely: {} ({}: {})", path, what, std::generic_category().message(errno)), false; };
  if (!CreateDirectories(folder)) return failed("its folder");
  const File only{open((path + ".lock").c_str(), O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600)};
  if (only.handle < 0 || flock(only.handle, LOCK_EX) != 0) return failed("its lock");  // a second SSX Universe may be doing the same
  const Found found = ReadKey(path, out);
  if (found == Found::Key) return true;
  if (found == Found::Error) return failed("reading it");
  if (found == Found::Unusable) log::Warn("{} could be read by others or isn't a key: a new one is made", path);
  Key fresh;
  std::string beside = path + ".XXXXXX";
  if (!SecretBytes(fresh.bytes)) return failed("random numbers");
  const File file{mkostemp(beside.data(), O_CLOEXEC)};  // for this user alone from the start
  if (file.handle < 0) return failed("making it");
  if (write(file.handle, fresh.bytes.data(), fresh.bytes.size()) != static_cast<ssize_t>(fresh.bytes.size()) || fsync(file.handle) != 0 || rename(beside.c_str(), path.c_str()) != 0) {
    failed("writing it");
    unlink(beside.c_str());
    return false;
  }
  return ReadKey(path, out) == Found::Key || failed("a disk that knows no users");
}

// This machine's number, which systemd has or D-Bus. Empty without either.
std::string MachineNumber() {
  for (const char* const path : {"/etc/machine-id", "/var/lib/dbus/machine-id"}) {
    std::string number;
    if (std::ifstream file(path); std::getline(file, number) && number.size() == 32) return number;
  }
  return {};
}

bool FindKey(bool make, Key& out) {
  const std::string folder = KeyFolder(), path = folder + "/secret.key";
  std::string machine = MachineNumber();
  if (folder.empty()) return false;
  if (machine.empty()) return log::Warn("Nothing can be kept safely: this machine has no machine-id"), false;
  Key kept;
  if (make ? !MakeKey(folder, path, kept) : ReadKey(path, kept) != Found::Key) return false;
  machine.insert(0, "SSX Universe secret 1\n");
  unsigned int size = 0;
  return HMAC(EVP_sha256(), kept.bytes.data(), static_cast<int>(kept.bytes.size()), reinterpret_cast<const u8*>(machine.data()), machine.size(), out.bytes.data(), &size) && size == out.bytes.size();
}

}  // namespace

std::optional<std::vector<u8>> Protect(std::span<const u8> plain) {
  Key key;
  std::vector<u8> out(kHead + plain.size());
  u8* const nonce = out.data() + kMark.size();
  u8* const tag = nonce + kNonce;
  std::copy(kMark.begin(), kMark.end(), out.begin());
  const Cipher cipher(EVP_CIPHER_CTX_new());
  int size = 0, rest = 0;
  if (plain.size() > kMost || !cipher || !FindKey(true, key) || !SecretBytes({nonce, kNonce})) return std::nullopt;
  if (EVP_EncryptInit_ex(cipher.get(), EVP_aes_256_gcm(), nullptr, key.bytes.data(), nonce) != 1) return std::nullopt;
  if (!plain.empty() && EVP_EncryptUpdate(cipher.get(), out.data() + kHead, &size, plain.data(), static_cast<int>(plain.size())) != 1) return std::nullopt;
  if (EVP_EncryptFinal_ex(cipher.get(), out.data() + kHead + size, &rest) != 1 || EVP_CIPHER_CTX_ctrl(cipher.get(), EVP_CTRL_GCM_GET_TAG, static_cast<int>(kTag), tag) != 1) return std::nullopt;
  return out;
}

std::optional<std::vector<u8>> Unprotect(std::span<const u8> kept) {
  if (kept.size() < kHead || kept.size() > kHead + kMost || !std::equal(kMark.begin(), kMark.end(), kept.begin())) return std::nullopt;
  Key key;
  const u8* const nonce = kept.data() + kMark.size();
  std::array<u8, kTag> tag;
  std::copy_n(nonce + kNonce, kTag, tag.begin());
  const std::span<const u8> hidden = kept.subspan(kHead);
  std::vector<u8> out(hidden.size());
  const Cipher cipher(EVP_CIPHER_CTX_new());
  int size = 0, rest = 0;
  if (!cipher || !FindKey(false, key) || EVP_DecryptInit_ex(cipher.get(), EVP_aes_256_gcm(), nullptr, key.bytes.data(), nonce) != 1) return std::nullopt;
  if (!hidden.empty() && EVP_DecryptUpdate(cipher.get(), out.data(), &size, hidden.data(), static_cast<int>(hidden.size())) != 1) return std::nullopt;
  if (EVP_CIPHER_CTX_ctrl(cipher.get(), EVP_CTRL_GCM_SET_TAG, static_cast<int>(kTag), tag.data()) != 1 || EVP_DecryptFinal_ex(cipher.get(), out.data() + size, &rest) != 1) {
    OPENSSL_cleanse(out.data(), out.size());  // not ours, or changed since: nobody gets to see it
    return std::nullopt;
  }
  return out;
}
#else  // Android's Keystore is still to come (docs/android-todo.md): until then nothing secret is kept
std::optional<std::vector<u8>> Protect(std::span<const u8>) { return std::nullopt; }
std::optional<std::vector<u8>> Unprotect(std::span<const u8>) { return std::nullopt; }
#endif

#endif

}  // namespace ssx::platform
