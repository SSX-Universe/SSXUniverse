#include "ssx/audio/mixer.h"
#include "ssx/core/sound.h"
#include "ssx/games/common/ea_big.h"
#include "ssx/games/common/ea_sound.h"
#include "ssx/launcher/style.h"
#include "ssx/ui/context.h"
#include "test_framework.h"

#include <filesystem>
#include <fstream>

using namespace ssx;
using namespace ssx::games;

namespace {

void Put(std::vector<u8>& d, u32 v, int bytes) {
  for (int i = 0; i < bytes; ++i) d.push_back(static_cast<u8>(v >> (8 * i)));
}
void PutTag(std::vector<u8>& d, const char* tag) { d.insert(d.end(), tag, tag + 4); }
void Set32(std::vector<u8>& d, size_t at, u32 v) {
  for (int i = 0; i < 4; ++i) d[at + static_cast<size_t>(i)] = static_cast<u8>(v >> (8 * i));
}

// Synthetic audio in the game's formats. One piece of a stream: `frames` samples a channel with no filter, so that
// each group's are a fixed step apart from zero.
std::vector<u8> MakePiece(u8 channels, u32 frames) {
  std::vector<u8> d;
  PutTag(d, "SCHl");
  Put(d, 44, 4);
  const u8 tags[] = {'P', 'T', 5, 0, 6, 1, 0x65, 0xFD, 0x82, 1, channels, 0x84, 2, 0x7D, 0x00, 0x85, 2, static_cast<u8>(frames >> 8),
                     static_cast<u8>(frames), 0xA0, 1, 10, 0xFF};
  d.insert(d.end(), std::begin(tags), std::end(tags));
  d.resize(44);
  const size_t block = d.size();
  PutTag(d, "SCDl");
  Put(d, 0, 4);
  Put(d, frames, 4);
  const u32 groups = (frames + 27) / 28, size = 4 + groups * 15;
  for (u32 c = 0; c < channels; ++c) Put(d, c * size, 4);
  for (u32 c = 0; c < channels; ++c) {
    Put(d, 0, 4);
    for (u32 g = 0; g < groups; ++g) {
      d.push_back(0x08);                                           // no filter; a nibble is worth 16
      for (int i = 0; i < 14; ++i) d.push_back(static_cast<u8>(0x10 * (c + 1) + 0x0F));  // c + 1, then -1
    }
  }
  while (d.size() % 4) d.push_back(0);
  Set32(d, block + 4, static_cast<u32>(d.size() - block));
  PutTag(d, "SCEl");
  Put(d, 8, 4);
  d.resize((d.size() + 127) / 128 * 128);
  return d;
}

std::vector<u8> MakeBank() {
  std::vector<u8> d;
  PutTag(d, "BNKl");
  Put(d, 5, 2);
  Put(d, 2, 2);
  Put(d, 0, 4);
  Put(d, 0, 4);
  Put(d, 0, 4);
  Put(d, 0, 4);  // sound 0: none
  Put(d, 4, 4);  // sound 1: right after
  // An octave up (base key 48), half volume, 28 samples from offset 0x60.
  const u8 tags[] = {'P', 'T', 5, 0, 7, 1, 48, 0x0E, 1, 64, 0xFD, 0x82, 1, 1, 0x84, 2, 0x2B, 0x11, 0x85, 1, 28, 0x88, 1, 0x60, 0xFC, 0xFF};
  d.insert(d.end(), std::begin(tags), std::end(tags));
  d.resize(0x60);
  d.push_back(0x04);
  d.push_back(0x01);
  for (int i = 0; i < 14; ++i) d.push_back(0xF1);  // 1, then -1
  return d;
}

std::shared_ptr<const Sound> Constant(int rate, size_t frames, i16 value) {
  return std::make_shared<Sound>(Sound{rate, 1, std::vector<i16>(frames, value)});
}

}  // namespace

SSX_TEST(WavRoundTripsAndRefusesDamage) {
  const Sound sound{32000, 2, {1, -2, 32767, -32768, 0, 5}};
  const std::vector<u8> wav = EncodeWav(sound);
  Sound back;
  CHECK(DecodeWav(wav, back));
  CHECK(back.rate == 32000 && back.channels == 2 && back.samples == sound.samples && back.Frames() == 3);
  for (size_t n = 0; n < wav.size(); ++n) CHECK(!DecodeWav(std::span(wav).first(n), back));
}

SSX_TEST(EaStreamPiecesJoin) {
  std::vector<u8> data = MakePiece(2, 60);
  const size_t first = data.size();
  const std::vector<u8> second = MakePiece(2, 28);
  data.insert(data.end(), second.begin(), second.end());
  common::EaSound s;
  size_t at = 0;
  CHECK(common::ReadEaStream(data, at, s));
  CHECK_EQ(at, first);
  CHECK(common::ReadEaStream(data, at, s));
  CHECK_EQ(at, data.size());
  CHECK(s.rate == 32000 && s.channels.size() == 2 && s.channels[0].size() == 88 && s.channels[1].size() == 88);
  CHECK(s.channels[0][0] == 16 && s.channels[0][1] == -16 && s.channels[1][0] == 32 && s.channels[1][60] == 32);
  CHECK(!common::ReadEaStream(data, at, s));
  // A piece of another kind, or one cut short, adds nothing.
  const std::vector<u8> mono = MakePiece(1, 28);
  at = 0;
  CHECK(!common::ReadEaStream(mono, at, s));
  const std::vector<u8> piece = MakePiece(2, 60);
  for (size_t n = 0; n + 128 < piece.size(); ++n) {
    at = 0;
    CHECK(!common::ReadEaStream(std::span(piece).first(n), at, s) && at == 0);
  }
  CHECK_EQ(s.channels[0].size(), size_t{88});
}

SSX_TEST(EaBankSoundsHaveTheirOwnPitchAndVolume) {
  const std::vector<u8> bank = MakeBank();
  common::EaSound s;
  CHECK(!common::ReadEaBankSound(bank, 0, s) && !common::ReadEaBankSound(bank, 2, s));
  CHECK(common::ReadEaBankSound(bank, 1, s));
  CHECK(s.rate == 22050 && s.channels.size() == 1 && s.channels[0].size() == 28);
  CHECK(s.channels[0][0] == 256 && s.channels[0][1] == -256);
  CHECK(s.volume > 0.49f && s.volume < 0.52f);
  for (size_t n = 0; n < bank.size(); ++n) CHECK(!common::ReadEaBankSound(std::span(bank).first(n), 1, s));
}

SSX_TEST(MixerLoopsMusicFadesItAndEndsSounds) {
  audio::Mixer mixer(1000);
  std::vector<i16> out(2000 * 2);
  CHECK(mixer.Idle());
  mixer.Render(out.data(), 10);
  CHECK(out[0] == 0);
  mixer.SetMusic(Constant(500, 100, 1000), 0.5f);  // shorter than what is asked for
  CHECK(mixer.Idle());
  mixer.SetMusicPlaying(true);
  CHECK(!mixer.Idle());
  mixer.Render(out.data(), 2000);
  CHECK(out[2] < 50 && out[1999 * 2] == 500 && out[1999 * 2 + 1] == 500);
  mixer.Play(Constant(1000, 20, 100), 1.0f);
  mixer.SetVolumes(0.5f, 0.1f);
  mixer.Render(out.data(), 100);
  CHECK(out[0] == 260 && out[40 * 2] == 250);
  mixer.Play(Constant(1000, 20, 30000), 1.0f);
  mixer.Play(Constant(1000, 20, 30000), 1.0f);
  mixer.SetVolumes(0.5f, 1.0f);
  mixer.Render(out.data(), 1);
  CHECK(out[0] == 32767);  // not wrapped round
  mixer.SetMusicPlaying(false);
  mixer.Render(out.data(), 1000);
  CHECK(mixer.Idle() && out[999 * 2] == 0);
}

SSX_TEST(StyleSoundsAreReadAndBadOnesSkipped) {
  const std::filesystem::path dir = std::filesystem::temp_directory_path() / "ssx_universe_style_sounds";
  std::filesystem::create_directories(dir);
  std::ofstream(dir / "style.cfg") << "name = Test\nsound = move move.wav 0.5\nsound = jump move.wav 1\nsound = back ../x.wav 1\n"
                                      "sound = accept\nmusic = music.wav 9\n";
  const launcher::StyleSounds s = launcher::ReadStyleSounds(dir.string());
  const auto& move = s.cues[static_cast<int>(ui::Cue::Move)];
  CHECK(move.file.ends_with("move.wav") && move.gain == 0.5f);
  CHECK(s.cues[static_cast<int>(ui::Cue::Back)].file.empty() && s.cues[static_cast<int>(ui::Cue::Accept)].file.empty());
  CHECK(s.music.file.ends_with("music.wav") && s.music.gain == 2.0f);
  std::filesystem::remove_all(dir);
}

SSX_TEST(UiReportsWhatThePlayerDid) {
  ui::Context ui;
  const auto frame = [&](auto&& press) {
    ui::InputFrame in;
    press(in);
    ui.BeginFrame(in, {1000, 1000}, 1.0f, 0.016f);
    ui.Interact(1, Rect(0, 0, 100, 50));
    ui.Interact(2, Rect(0, 100, 100, 50), ui::InteractFlags::CaptureHorizontal);
    ui.EndFrame();
    return ui.FrameCue();
  };
  ui.SetDefaultFocus(1);
  CHECK(frame([](ui::InputFrame&) {}) == ui::Cue::None);
  CHECK(frame([](ui::InputFrame& i) { i.navDown = true; }) == ui::Cue::Move);
  CHECK(frame([](ui::InputFrame& i) { i.navDown = true; }) == ui::Cue::None);  // nothing further down
  CHECK(frame([](ui::InputFrame& i) { i.navLeft = true; }) == ui::Cue::Change);
  CHECK(frame([](ui::InputFrame& i) { i.navAccept = true; }) == ui::Cue::Accept);
  CHECK(frame([](ui::InputFrame&) {}) == ui::Cue::None);
}
