#include "ssx/games/common/style_sound.h"

#include "ssx/core/sound.h"
#include "ssx/games/common/ea_big.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <string_view>

namespace ssx::games::common {

bool ReadArchived(vfs::IsoImage& image, const char* archive, const char* name, u64 offset, size_t size, std::vector<u8>& bytes) {
  const vfs::IsoEntry* entry = image.Find(archive);
  if (!entry) return false;
  std::vector<u8> head(std::min<size_t>(entry->size, 64u << 10));
  std::vector<BigMember> members;
  if (!image.ReadFileRange(*entry, 0, head.data(), head.size()) || !ReadBigArchive(head, members, nullptr, entry->size)) return false;
  const BigMember* member = FindBigMember(members, name);
  if (!member || offset > member->size) return false;
  bytes.resize(std::min<u64>(size, member->size - offset));
  return image.ReadFileRange(*entry, member->offset + offset, bytes.data(), bytes.size());
}

bool WriteWav(const std::string& path, const EaSound& sound) {
  if (sound.channels.empty() || sound.channels.size() > 2) return false;
  Sound out{sound.rate, static_cast<int>(sound.channels.size()), {}};
  out.samples.reserve(sound.channels[0].size() * sound.channels.size());
  for (size_t i = 0; i < sound.channels[0].size(); ++i) {
    for (const std::vector<i16>& c : sound.channels) out.samples.push_back(c[i]);
  }
  const std::vector<u8> wav = EncodeWav(out);
  return platform::WriteFile(path, std::string_view(reinterpret_cast<const char*>(wav.data()), wav.size()));
}

}  // namespace ssx::games::common
