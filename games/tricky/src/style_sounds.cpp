#include "style_sounds.h"

#include "ssx/core/log.h"
#include "ssx/games/common/ea_sound.h"
#include "ssx/games/common/style_sound.h"
#include "ssx/platform/filesystem.h"

#include <format>
#include <vector>

namespace ssx::games::tricky {
namespace {

// The menus' music, found by watching what the game reads of it on the NTSC-U disc: ssxmenu.mus is in pieces of 1.67
// seconds, all of one size, of which the menus play the first eight once and then these, over and over.
constexpr size_t kPieceSize = 80768;
constexpr int kFirstPiece = 8, kPieces = 16;

bool WriteMusic(install::ImportContext& ctx, const std::string& dir) {
  std::vector<u8> bytes;
  if (!common::ReadArchived(ctx.image, "DATA/AUDIO/MUSIC.BIG", "data/audio/ssxmenu.mus", kPieceSize * kFirstPiece, kPieceSize * kPieces, bytes)) return false;
  common::EaSound song;
  size_t at = 0;
  for (int i = 0; i < kPieces; ++i) {
    if (ctx.cancel || at != kPieceSize * i || !common::ReadEaStream(bytes, at, song)) return false;
  }
  return common::WriteWav(platform::JoinPath(dir, "music.wav"), song);
}

// The front end's sounds (kFrontEndSound_... in the decomp's sound/bxaudio.cpp).
struct MenuSound {
  u32 index;  // in zbxfe.bnk
  const char* file;
  std::vector<const char*> cues;
};

}  // namespace

std::string ExtractStyleSounds(install::ImportContext& ctx, const std::string& dir) {
  std::string lines;
  std::vector<u8> bank;
  if (common::ReadArchived(ctx.image, "DATA/AUDIO/AUDIO.BIG", "data/audio/zbxfe.bnk", 0, 4u << 20, bank)) {
    for (const MenuSound& m :
         {MenuSound{0x11, "move.wav", {"move", "change"}}, MenuSound{0x32, "accept.wav", {"accept"}}, MenuSound{0x30, "back.wav", {"back"}}}) {
      common::EaSound sound;
      if (!common::ReadEaBankSound(bank, m.index, sound) || !common::WriteWav(platform::JoinPath(dir, m.file), sound)) continue;
      for (const char* cue : m.cues) lines += std::format("  <sound for=\"{}\" file=\"{}\" gain=\"{:.2f}\"/>\n", cue, m.file, sound.volume * 0.8f);
    }
  }
  if (lines.empty()) log::Warn("SSX Tricky: launcher style: no menu sounds");
  // As loud as the game plays it in its menus, by recording both.
  if (WriteMusic(ctx, dir)) lines += "  <music file=\"music.wav\" gain=\"0.45\"/>\n";
  else log::Warn("SSX Tricky: launcher style: no menu music");
  return lines;
}

}  // namespace ssx::games::tricky
