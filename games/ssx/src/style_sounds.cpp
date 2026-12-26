#include "style_sounds.h"

#include "ssx/core/log.h"
#include "ssx/core/sound.h"
#include "ssx/games/common/ea_big.h"
#include "ssx/games/common/ea_sound.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <format>
#include <string_view>
#include <vector>

namespace ssx::games::ssx {
namespace {

// Part of a file in one of the disc's archives, without reading the rest (the music's is 450 MB).
bool ReadArchived(install::ImportContext& ctx, const char* archive, const char* name, u64 offset, size_t size, std::vector<u8>& bytes) {
  const vfs::IsoEntry* entry = ctx.image.Find(archive);
  if (!entry) return false;
  std::vector<u8> head(std::min<size_t>(entry->size, 64u << 10));
  std::vector<common::BigMember> members;
  if (!ctx.image.ReadFileRange(*entry, 0, head.data(), head.size()) || !common::ReadBigArchive(head, members, nullptr, entry->size)) return false;
  const common::BigMember* member = common::FindBigMember(members, name);
  if (!member || offset > member->size) return false;
  bytes.resize(std::min<u64>(size, member->size - offset));
  return ctx.image.ReadFileRange(*entry, member->offset + offset, bytes.data(), bytes.size());
}

bool WriteSound(const std::string& dir, const char* name, const common::EaSound& sound) {
  if (sound.channels.empty() || sound.channels.size() > 2) return false;
  Sound out{sound.rate, static_cast<int>(sound.channels.size()), {}};
  out.samples.reserve(sound.channels[0].size() * sound.channels.size());
  for (size_t i = 0; i < sound.channels[0].size(); ++i) {
    for (const std::vector<i16>& c : sound.channels) out.samples.push_back(c[i]);
  }
  const std::vector<u8> wav = EncodeWav(out);
  return platform::WriteFile(platform::JoinPath(dir, name), std::string_view(reinterpret_cast<const char*>(wav.data()), wav.size()));
}

// The menus' music, zlhb.mus on the NTSC-U disc, is a graph of pieces of about 4 seconds: the menus' MUSIC_Event(1), for
// the first menu, starts at the fifth of them, and that one to the twelfth play over and over (zlhb.mpf has both, and
// where each piece starts).
constexpr size_t kMusicFrom = 829332, kMusicTo = 2495640;
constexpr int kPieces = 8;

bool WriteMusic(install::ImportContext& ctx, const std::string& dir) {
  std::vector<u8> bytes;
  if (!ReadArchived(ctx, "DATA/AUDIO/MUSIC.BIG", "data\\audio\\zlhb.mus", kMusicFrom, kMusicTo - kMusicFrom, bytes)) return false;
  common::EaSound song;
  size_t at = 0;
  for (int i = 0; i < kPieces; ++i) {
    if (ctx.cancel || !common::ReadEaStream(bytes, at, song)) return false;
  }
  return WriteSound(dir, "music.wav", song);
}

// The front end's sounds (cBXAudio::PlayFrontEndSelect, PlayFrontEndForward and PlayFrontEndBack in the decomp's
// sound/bxaudio.cpp; it has one for both ways).
struct MenuSound {
  u32 index;  // in zbxfe.bnk
  const char* file;
  std::vector<const char*> cues;
};

}  // namespace

std::string ExtractStyleSounds(install::ImportContext& ctx, const std::string& dir) {
  std::string lines;
  std::vector<u8> bank;
  if (ReadArchived(ctx, "DATA/AUDIO/AUDIO.BIG", "data\\audio\\zbxfe.bnk", 0, 4u << 20, bank)) {
    for (const MenuSound& m :
         {MenuSound{0x14, "move.wav", {"move", "change"}}, MenuSound{0x20, "accept.wav", {"accept", "back"}}}) {
      common::EaSound sound;
      if (!common::ReadEaBankSound(bank, m.index, sound) || !WriteSound(dir, m.file, sound)) continue;
      for (const char* cue : m.cues) lines += std::format("  <sound for=\"{}\" file=\"{}\" gain=\"{:.2f}\"/>\n", cue, m.file, sound.volume * 0.8f);
    }
  }
  if (lines.empty()) log::Warn("SSX: launcher style: no menu sounds");
  // The game plays it at 65% (PATHLEVEL in DATA/CONFIG/MUSIC.INF).
  if (WriteMusic(ctx, dir)) lines += "  <music file=\"music.wav\" gain=\"0.45\"/>\n";
  else log::Warn("SSX: launcher style: no menu music");
  return lines;
}

}  // namespace ssx::games::ssx
