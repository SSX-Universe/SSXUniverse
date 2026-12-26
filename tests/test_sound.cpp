#include "ssx/audio/mixer.h"
#include "ssx/audio/stage.h"
#include "ssx/core/sound.h"
#include "ssx/games/common/ea_big.h"
#include "ssx/games/common/ea_microtalk.h"
#include "ssx/games/common/ea_sound.h"
#include "ssx/launcher/style.h"
#include "ssx/ui/context.h"
#include "test_framework.h"

#include <filesystem>
#include <fstream>
#include <limits>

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
  for (const u8 version : {u8{5}, u8{4}}) {  // SSX has the older one
    std::vector<u8> old = MakeBank();
    old[4] = version;
    common::EaSound sound;
    CHECK(common::ReadEaBankSound(old, 1, sound));
  }
  const std::vector<u8> bank = MakeBank();
  common::EaSound s;
  CHECK(!common::ReadEaBankSound(bank, 0, s) && !common::ReadEaBankSound(bank, 2, s));
  CHECK(common::ReadEaBankSound(bank, 1, s));
  CHECK(s.rate == 22050 && s.channels.size() == 1 && s.channels[0].size() == 28);
  CHECK(s.channels[0][0] == 256 && s.channels[0][1] == -256);
  CHECK(s.volume > 0.49f && s.volume < 0.52f);
  for (size_t n = 0; n < bank.size(); ++n) CHECK(!common::ReadEaBankSound(std::span(bank).first(n), 1, s));
}

SSX_TEST(MicroTalkDecodesAnything) {
  // Nothing at all: no pulses but the code for zeros, so silence.
  common::MicroTalk quiet;
  std::vector<i16> out;
  quiet.Decode(std::vector<u8>(4, 0), 500, out);
  CHECK(out.size() == 500 && std::all_of(out.begin(), out.end(), [](i16 v) { return v >= -32767 && v <= 32767; }));
  // Noise gives noise, but the same each time, and goes on from block to block.
  std::vector<u8> noise;
  for (u32 i = 0, x = 1; i < 2000; ++i) noise.push_back(static_cast<u8>((x = x * 1664525u + 1013904223u) >> 24));
  std::vector<i16> a, b;
  common::MicroTalk one, two;
  one.Decode(noise, 3000, a), two.Decode(noise, 3000, b);
  one.Decode(std::span(noise).first(1), 700, a), two.Decode(std::span(noise).first(1), 700, b);
  CHECK(a.size() == 3700 && a == b && std::any_of(a.begin(), a.end(), [](i16 v) { return v != 0; }));
}

SSX_TEST(QuietSpeechPacksSmall) {
  // A block of 2592 samples in 160 bytes, as pauses in speech have.
  std::vector<u8> d;
  PutTag(d, "SCHl");
  Put(d, 36, 4);
  const u8 tags[] = {'P', 'T', 5, 0, 6, 1, 0x65, 0xFD, 0x80, 1, 2, 0x82, 1, 1, 0x85, 2, 0x0A, 0x20, 0xA0, 1, 4, 0xFF};
  d.insert(d.end(), std::begin(tags), std::end(tags));
  d.resize(36);
  PutTag(d, "SCDl");
  Put(d, 160, 4);
  Put(d, 2592, 4);
  d.resize(36 + 160);
  PutTag(d, "SCEl");
  Put(d, 8, 4);
  size_t at = 0;
  common::EaSound out;
  std::string error;
  CHECK(common::ReadEaStream(d, at, out, &error) && out.channels.size() == 1 && out.channels[0].size() == 2592);
}

SSX_TEST(MicroTalkThreeTakesSamplesAsTheyAre) {
  // A frame of nothing but the code for zeros, marked, then two samples as they are at 5 and 6. How long the frame is
  // isn't said, so every length is tried: only the right one puts them in place, and the frame after is silent.
  bool found = false;
  for (size_t length = 1; length < 200 && !found; ++length) {
    std::vector<u8> d = {0xEE};
    d.resize(1 + length, 0);
    const u8 pcm[] = {0, 5, 0, 2, 0x12, 0x34, 0xFF, 0xFE};
    d.insert(d.end(), std::begin(pcm), std::end(pcm));
    d.resize(d.size() + 200, 0);
    common::MicroTalk talk;
    std::vector<i16> out;
    talk.DecodeMarked(d, 864, common::MicroTalk::kNoLoop, out);
    found = out.size() == 864 && out[5] == 0x1234 && out[6] == -2 && out[432 + 5] != 0x1234;
  }
  CHECK(found);
  // Damaged: too many, and past the end, are only zeros.
  common::MicroTalk talk;
  std::vector<i16> out;
  const u8 bad[] = {0xEE, 0, 0, 0x01, 0xAF, 0x7F, 0xFF};
  talk.DecodeMarked(bad, 2000, 100, out);
  CHECK(out.size() == 2000);
}

SSX_TEST(EaBankPatchesKeepAllTheyAreMadeOf) {
  std::vector<u8> d;
  PutTag(d, "BNKl");
  Put(d, 5, 2);
  Put(d, 1, 2);
  for (int i = 0; i < 3; ++i) Put(d, 0, 4);
  Put(d, 4, 4);
  // Plain bytes that go round, to the left, which last a second and fade for two; then the same samples higher, with a
  // pitch that moves.
  const u8 tags[] = {'P', 'T', 5, 0, 0x0C, 1, 0, 0x09, 1, 2, 0x19, 1, 0x80 - 0x23, 0x1C, 1, 127, 0xFD, 0x85, 1, 8, 0x86, 1, 2, 0x87, 1, 5, 0x88, 1, 0x78, 0xA0, 1, 9,
                     0xFE, 0x20, 1, 0x40, 0x21, 1, 2, 0x22, 1, 50, 0x85, 1, 8, 0x88, 1, 0x78, 0xA0, 1, 9, 0xFF};
  const size_t from = d.size();
  d.insert(d.end(), std::begin(tags), std::end(tags));
  d.resize(0x78);
  for (int i = 0; i < 8; ++i) d.push_back(static_cast<u8>(i - 4));
  const size_t envelope = d.size();
  Put(d, 100, 4), Put(d, 127, 4), Put(d, 200, 4), Put(d, 0, 4);
  const size_t vibrato = d.size();
  d.push_back(0), d.push_back(127);
  // Tables are as far on as they say from that number itself.
  d[from + 12] = static_cast<u8>(envelope - (from + 12));
  d[from + 35] = static_cast<u8>(vibrato - (from + 35));
  common::EaPatch p;
  std::string why;
  CHECK(common::ReadEaBankPatch(d, 0, p, &why));
  CHECK_EQ(p.layers.size(), size_t{2});
  if (p.layers.size() != 2) return;
  const common::EaLayer &a = p.layers[0], &b = p.layers[1];
  CHECK(a.sound.channels[0].size() == 8 && a.sound.channels[0][0] == -1024 && a.sound.channels[0][7] == 768);
  CHECK(a.loops && a.loopFrom == 2 && a.loopTo == 6 && a.pan == -1.0f && !b.loops && b.pan == 0.0f);
  CHECK(a.envelope.size() == 2 && a.envelope[0].seconds == 1.0f && a.envelope[0].volume == 1.0f && a.envelope[1].seconds == 2.0f && a.envelope[1].volume == 0.0f);
  CHECK(b.vibrato.size() == 2 && b.vibrato[0] == -50.0f && b.vibrato[1] > 49.0f && a.vibrato.empty());
  for (size_t n = 0; n < d.size(); ++n) (void)common::ReadEaBankPatch(std::span(d).first(n), 0, p);
}

// The other two ways banks keep their samples: EA-XA, without the samples before that a stream's blocks have, and MicroTalk in
// stereo, of which a quiet sound takes much less than a bit for each sample.
SSX_TEST(EaBankSoundsOfEveryKind) {
  const auto bank = [](std::initializer_list<u8> tags, size_t bytes, u8 value) {
    std::vector<u8> d;
    PutTag(d, "BNKl");
    Put(d, 5, 2);
    Put(d, 1, 2);
    for (int i = 0; i < 3; ++i) Put(d, 0, 4);
    Put(d, 4, 4);
    d.insert(d.end(), tags);
    d.resize(0x50);
    d.resize(0x50 + bytes, value);
    return d;
  };
  common::EaPatch p;
  // 30 samples in two groups; the loop's end is the sound's.
  std::vector<u8> d = bank({'P', 'T', 5, 0, 0xFD, 0x80, 1, 2, 0x85, 1, 30, 0xA0, 1, 10, 0x86, 1, 0, 0x87, 1, 30, 0x88, 1, 0x50, 0xFF}, 30, 0x12);
  d[0x50] = d[0x50 + 15] = 0x08;
  CHECK(common::ReadEaBankPatch(d, 0, p));
  CHECK_EQ(p.layers.size(), size_t{1});
  if (p.layers.size() != 1) return;
  const common::EaLayer& xa = p.layers[0];
  CHECK_EQ(xa.sound.channels[0].size(), size_t{30});
  CHECK(xa.sound.channels[0][0] == 16 && xa.sound.channels[0][1] == 32 && xa.sound.channels[0][28] == 16);
  CHECK(xa.loops && xa.loopFrom == 0 && xa.loopTo == 30);
  d.pop_back();
  CHECK(!common::ReadEaBankPatch(d, 0, p));
  // 4320 samples a side out of 100 bytes.
  d = bank({'P', 'T', 5, 0, 0xFD, 0x80, 1, 3, 0x82, 1, 2, 0x85, 2, 0x10, 0xE0, 0xA0, 1, 4, 0x88, 1, 0x50, 0x89, 1, 0x60, 0xFF}, 100, 0);
  CHECK(common::ReadEaBankPatch(d, 0, p));
  CHECK(p.layers.size() == 1 && p.layers[0].sound.channels.size() == 2 && p.layers[0].sound.channels[0].size() == 4320 && p.layers[0].sound.channels[1].size() == 4320);
  for (size_t n = 0; n < d.size(); ++n) (void)common::ReadEaBankPatch(std::span(d).first(n), 0, p);
}

// Played as an instrument (by MIDI): which keys and velocities each layer is for, how far it bends and how long its release is.
SSX_TEST(EaBankLayersSayWhichNotesTheyPlay) {
  std::vector<u8> d;
  PutTag(d, "BNKl");
  Put(d, 5, 2);
  Put(d, 1, 2);
  for (int i = 0; i < 3; ++i) Put(d, 0, 4);
  Put(d, 4, 4);
  // Keys up to 59, let go over the second point of its envelope; then keys from 60, played hard, bending two semitones.
  const u8 tags[] = {'P', 'T', 5, 0, 0x03, 1, 0, 0x04, 1, 59, 0x08, 1, 1, 0x09, 1, 2, 0x19, 1, 0, 0xFD, 0x85, 1, 8, 0x88, 1, 0x78, 0xA0, 1, 9,
                     0xFE, 0x03, 1, 60, 0x01, 1, 64, 0x0A, 1, 2, 0x85, 1, 8, 0x88, 1, 0x78, 0xA0, 1, 9, 0xFF};
  const size_t from = d.size();
  d.insert(d.end(), std::begin(tags), std::end(tags));
  d.resize(0x78);
  for (int i = 0; i < 8; ++i) d.push_back(static_cast<u8>(i));
  const size_t envelope = d.size();
  Put(d, 100, 4), Put(d, 127, 4), Put(d, 200, 4), Put(d, 0, 4);
  d[from + 18] = static_cast<u8>(envelope - (from + 18));
  common::EaPatch p;
  CHECK(common::ReadEaBankPatch(d, 0, p));
  CHECK_EQ(p.layers.size(), size_t{2});
  if (p.layers.size() != 2) return;
  const common::EaLayer &a = p.layers[0], &b = p.layers[1];
  CHECK(a.keyMin == 0 && a.keyMax == 59 && a.velocityMin == 0 && a.velocityMax == 127 && a.bendCents == 0.0f && a.releaseSeconds == 2.0f);
  CHECK(b.keyMin == 60 && b.keyMax == 127 && b.velocityMin == 64 && b.bendCents == 200.0f && b.releaseSeconds < 0.0f);
}

SSX_TEST(StagePlaysManySoundsThatCanBeChanged) {
  const auto patch = [](size_t frames, bool loops) {
    auto wave = std::make_shared<audio::Wave>(audio::Wave{.rate = 1000, .channels = {std::vector<i16>(frames, 10000)}, .loops = loops, .loopTo = frames});
    auto p = std::make_shared<audio::Patch>();
    p->layers.push_back({.wave = wave});
    return p;
  };
  audio::Stage stage(1000);
  std::vector<i16> out(2000);
  const auto render = [&](int frames) { stage.Render(out.data(), frames); };
  CHECK(stage.Play(nullptr, {}) == 0 && !stage.Plays(0));
  const auto loop = stage.Play(patch(7, true), {});
  render(1000);
  CHECK(stage.Plays(loop) && std::abs(out[1990] - 7071) < 3 && out[1990] == out[1991]);  // as loud on either side
  stage.Change(loop, 0.5f, 1.0f, 1.5707963f);
  render(30);
  CHECK(std::abs(out[50]) < 3 && std::abs(out[51] - 5000) < 3);  // to the right
  stage.SetVolumes(1, 0, 1);
  render(30);
  CHECK(out[51] == 0);
  stage.SetVolumes(1, 1, 1);
  stage.Stop(loop, 0.1f);
  render(50);
  CHECK(stage.Plays(loop) && out[91] > 1000 && out[91] < 4000);
  render(80);
  CHECK(!stage.Plays(loop) && out[151] == 0);
  // Once, later, twice as fast; another that fades by itself.
  const auto late = stage.Play(patch(200, false), {.pitch = 2.0f, .after = 0.1f});
  render(200);
  CHECK(out[180] == 0 && out[300] > 7000 && out[398] < 7100);
  render(20);
  CHECK(!stage.Plays(late));
  auto fades = patch(100, true);
  fades->layers[0].envelope = {{0.1f, 1.0f}, {0.1f, 0.0f}};
  const auto fading = stage.Play(fades, {});
  render(160);
  CHECK(out[180] > 7000 && out[310] < 5000 && out[310] > 1000);
  render(100);
  CHECK(!stage.Plays(fading) && out[190] == 0);
}

// One sound that a game has nowhere must not silence all the others.
SSX_TEST(StageHearsTheRestOfABrokenSound) {
  auto patch = std::make_shared<audio::Patch>();
  patch->layers.push_back({.wave = std::make_shared<audio::Wave>(audio::Wave{.rate = 1000, .channels = {std::vector<i16>(100, 10000)}, .loops = true, .loopTo = 100})});
  const float nan = std::numeric_limits<float>::quiet_NaN(), endless = std::numeric_limits<float>::infinity();
  audio::Stage stage(1000);
  std::vector<i16> out(400);
  (void)stage.Play(patch, {});
  (void)stage.Play(patch, {.volume = nan});
  (void)stage.Play(patch, {.pitch = endless});
  const auto turned = stage.Play(patch, {.volume = 0.0f});
  stage.Change(turned, 1.0f, 1.0f, nan);
  stage.Render(out.data(), 200);
  CHECK(std::abs(out[390] - 7071) < 3);
  stage.Change(turned, 0.5f, 1.0f, 0.0f);  // and it is heard once it is somewhere again
  stage.Render(out.data(), 200);
  CHECK(out[390] > 9000);
}

SSX_TEST(StageMusicKeepsItsOwnRate) {
  struct Ramp final : audio::Stream {
    int at = 0;
    int Rate() const override { return 500; }
    void Read(float* out, int frames, bool) override {
      for (int i = 0; i < frames; ++i, ++at) out[i * 2] = static_cast<float>(at * 10), out[i * 2 + 1] = 0.0f;
    }
  };
  audio::Stage stage(1000);
  stage.SetMusic(std::make_shared<Ramp>(), 0.5f);
  std::vector<i16> out(800);
  for (int at = 0; at < 400; at += 37) stage.Render(out.data() + at * 2, std::min(37, 400 - at));
  bool even = true;
  for (size_t i = 4; i + 2 < out.size(); i += 2) even = even && std::abs(out[i + 2] - out[i] - 2.5f) < 1.1f && out[i + 1] == 0;
  CHECK(even && out[798] > 950);
  stage.SetMusicVolume(0.0f);  // fades within a hundredth of a second
  stage.Render(out.data(), 50);
  CHECK(out[0] > 900 && out[98] == 0);
  stage.SetMusic(nullptr, 1.0f);
  stage.Render(out.data(), 50);
  CHECK(out[60] == 0);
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
  std::ofstream(dir / "style.xml") << R"(<style name="Test"><sound for="move" file="move.wav" gain="0.5"/><sound for="jump" file="move.wav"/>
<sound for="back" file="../x.wav"/><sound for="accept"/><music file="music.wav" gain="9"/></style>)";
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
