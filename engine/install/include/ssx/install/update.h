#pragma once

#include "ssx/core/types.h"

#include <array>
#include <atomic>
#include <compare>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Updates of SSX Universe itself (docs/adr/0011-self-update.md): what a release says about itself, whether to believe it, and
// putting its files in the place of ours. Never games' files.
namespace ssx::install {

struct Version {
  int major = 0, minor = 0, patch = 0;
  auto operator<=>(const Version&) const = default;
};
std::optional<Version> ParseVersion(std::string_view text);  // "0.2.0": three numbers and nothing else

struct UpdateFile {
  std::string path;  // in the program's folder, with '/'
  u64 size = 0;
  std::string sha256;  // 64 small hex letters
};

// What update.json says, for one platform.
struct UpdateInfo {
  std::string version;
  Version number;
  std::string date;
  std::string notes;                                // lines of plain text
  std::vector<std::pair<std::string, int>> importers;  // by game: those whose number went up have their installs made anew
  std::string url;                                  // of the zip, or of the one file itself (OneFile)
  u64 size = 0;
  std::string sha256;
  std::vector<UpdateFile> files;
  // The download isn't a zip but the only file there is, as an AppImage is.
  bool OneFile() const { return files.size() == 1 && files[0].sha256 == sha256 && files[0].size == size; }
};

inline constexpr size_t kMostUpdateText = 256 * 1024;   // of update.json
inline constexpr u64 kMostUpdateSize = 1024ull << 20;   // of its files together, and of the zip
inline constexpr size_t kMostNotes = 4000;

using UpdateKey = std::array<u8, 65>;                        // a public key: 04, x, y
std::optional<UpdateKey> ParseUpdateKey(std::string_view hex);  // spaces and line ends around it are let through

// Whether `signature` (update.json.sig: 64 bytes in base64) is one of these keys' for exactly these bytes of update.json. Ask
// this before anything looks into them.
bool SignedUpdate(std::string_view json, std::string_view signature, std::span<const UpdateKey> keys);

// Whether an update may write there: a plain relative path that stays in the folder, and nothing of the player's.
bool UpdatePath(std::string_view path);

// Reads update.json. False, with what is wrong with it, for anything that isn't whole or isn't for this platform and channel.
bool ReadUpdate(std::string_view json, std::string_view platform, std::string_view channel, UpdateInfo& out, std::string& error);

// The folder that an update is prepared in, inside the program's own so that files only have to be renamed.
std::string UpdateFolder(const std::string& programFolder);
// Unpacks the listed files of a zip into <UpdateFolder>/new, each held against its size and hash, and nothing else that is in it.
// A download that is the one file (OneFile) is moved there.
bool UnpackUpdate(const std::string& zip, const UpdateInfo& info, const std::string& programFolder, const std::atomic<bool>& stop, std::string& error);
// Takes away what was prepared. Not for one that is swapped in.
void DropUpdate(const std::string& programFolder);

// Puts the unpacked files in the place of the program's, all of them or none; the old ones are kept until ConfirmUpdate. The
// program itself (`program`, its file name) comes last: until then the old one starts, and undoes what was begun.
bool SwapUpdate(const UpdateInfo& info, std::string_view from, std::string_view program, const std::string& programFolder, std::string& error);

enum class UpdateStart {
  Nothing,  // no update going on
  New,      // this is the new version's first start or so: ConfirmUpdate once it works
  Undone,   // the update didn't come through, and this is the version from before
  GoBack,   // the new version never got as far as ConfirmUpdate: the old one is back in place and is to be started instead
};
struct UpdateStarted {
  UpdateStart what = UpdateStart::Nothing;
  std::string from, to;
};
// At every start of the program, first thing: finishes or undoes what was going on. `running` is the version that runs.
UpdateStarted StartAfterUpdate(const std::string& programFolder, std::string_view running);
// The new version works: the old one goes. False if some of it can't be deleted yet; ask again later, or the next start does it.
bool ConfirmUpdate(const std::string& programFolder);

}  // namespace ssx::install
