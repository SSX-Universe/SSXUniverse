// A race as SSX (2000): what is sent of its riders in a party, and its sounds and voices, on small files made up here.
#include "ai/boarderstate.h"
#include "ai/riderscore.h"
#include "outside.h"
#include "party_wire.h"
#include "show.h"
#include "ssx/audio/stage.h"
#include "ssx/online/content.h"
#include "ssx/online/sounds.h"
#include "ssx/online/ssx/content.h"
#include "ssx/online/ssx/style.h"
#include "test_framework.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <vector>

using namespace ssx;
using namespace ssx::online;

namespace {

struct File {
  std::vector<u8> bytes;
  explicit File(size_t size) : bytes(size) {}
};

File Archive(const std::vector<std::pair<std::string, File>>& members) {
  size_t at = 16;
  for (const auto& [name, data] : members) at += 9 + name.size();
  File f(at);
  const auto put = [&](size_t to, size_t v) {
    for (size_t i = 0; i < 4; ++i) f.bytes[to + i] = static_cast<u8>(v >> (24 - 8 * i));
  };
  std::memcpy(f.bytes.data(), "BIGF", 4);
  put(8, members.size()), put(12, at);
  size_t entry = 16;
  for (const auto& [name, data] : members) {
    put(entry, f.bytes.size()), put(entry + 4, data.bytes.size());
    std::memcpy(f.bytes.data() + entry + 8, name.data(), name.size());
    entry += 9 + name.size();
    f.bytes.insert(f.bytes.end(), data.bytes.begin(), data.bytes.end());
  }
  return f;
}

File TextFile(std::string_view text) {
  File f(text.size());
  std::copy(text.begin(), text.end(), f.bytes.begin());
  return f;
}

struct Install {
  std::filesystem::path dir = std::filesystem::temp_directory_path() / ("ssx_online_ssx_race_" + std::to_string(std::random_device{}()));
  Install() = default;
  Install(const Install&) = delete;
  Install& operator=(const Install&) = delete;
  ~Install() {
    std::error_code ignored;
    std::filesystem::remove_all(dir, ignored);
  }
  void Write(const char* name, const File& f) const {
    std::filesystem::create_directories((dir / name).parent_path());
    std::ofstream(dir / name, std::ios::binary).write(reinterpret_cast<const char*>(f.bytes.data()), static_cast<std::streamsize>(f.bytes.size()));
  }
  // Everything the sounds ask for, with nonsense in it after what says which kind of file it is.
  void WriteSounds(u32 seed) const {
    std::mt19937 random(seed);
    const auto noise = [&](std::string_view first, size_t size) {
      File f(size);
      for (u8& b : f.bytes) b = static_cast<u8>(seed % 2 ? random() : random() % 4 == 0);
      std::copy(first.begin(), first.end(), f.bytes.begin());
      return f;
    };
    const std::string longName(seed > 3 ? 900 : 3, 'n');
    Write("DATA/CONFIG/BANKS.INF", TextFile("[GLOBAL]\nBASEPATH = \"|data\\audio\\\"\n[SNOWDREAM]\nMAIN = \"main.bnk\"\nBANK = \"" + longName + "\"\nSWAP = \"swap.bnk\"\nCROWD = \"swap.bnk\"\n"));
    Write("DATA/CONFIG/MUSIC.INF", TextFile("[GLOBAL]\nBASEPATH = \"|data\\audio\\\"\n[Song]\nPATHDATA = \"song.mpf\"\nMUSDATA = \"song.mus\"\nLOOPDATA = \"main.bnk\"\nBPM = 0\nDELAYCOUNT = 90\n"));
    Write("DATA/CONFIG/MUSICMAP.INF", TextFile("[SNOWDREAM]\nSONG = \"Song\"\n"));
    Write("DATA/CONFIG/INTROMUS.INF", TextFile("[SNOWDREAM]\nSONG = \"intro.big\"\n"));
    Write("DATA/CONFIG/SNOW.INF", TextFile("[PACK]\n[GLIDE]\nLoad Dig\nDiv 0\nAdd\nAdd\nStore Volume\n[ICE]\n[GLIDE]\n"));
    Write("DATA/CONFIG/SPEECH.INF", TextFile("[AMATEUR]\nBASEPATH = \"|data\\speech\\mc\\\"\nBANK = \"go\"\n[CHARSPCH]\nBASEPATH = \"|data\\speech\\mc\\\"\nBANK = \"go\"\n[SNOWDREAM]\nBASEPATH = \"|data\\speech\\mc\\\"\nBANK = \"" + longName + "\"\n"));
    File song = noise("", 12 + 3 * 28 + 6 + 12);  // three pieces, two keys and three rows: enough of a graph to be let in when it isn't all noise
    if (seed % 2 == 0) song.bytes[5] = 0, song.bytes[6] = 3, song.bytes[7] = 2, song.bytes[11] = 3;
    Write("DATA/AUDIO/AUDIO.BIG", Archive({{"data\\audio\\main.bnk", noise(std::string_view("BNKl\x04\x00\x80\x00", 8), 3000)}, {"data\\audio\\swap.bnk", noise("BNKl", 40)}}));
    Write("DATA/AUDIO/MUSIC.BIG", Archive({{"data\\audio\\song.mpf", song}, {"data\\audio\\song.mus", noise("SCHl", 4000)}, {"data\\audio\\intro.big", noise("BIGF", seed * 60)}}));
    Write("DATA/SPEECH/SPEECH.BIG", Archive({{"data\\speech\\mc\\eventdat\\event.dat", noise("", 700)}, {"data\\speech\\mc\\go.hdr", noise("", 300)}, {"data\\speech\\mc\\go.dat", noise("SCHl", 2000)}}));
  }
};

}  // namespace

SSX_TEST(SsxRidersAreToldOfElsewhere) {
  using namespace ssx1;
  WordSender sender;
  WordReceiver receiver;
  RiderState state;
  RiderWord word{.motion = 5, .finished = true, .punches = true, .trickBoost = true, .spins = true, .boosts = 2, .brakes = -1, .surface = 3, .slip = 1.0f, .dig = -300.0f, .lean = 0.5f, .landSpeed = 900.0f, .sinceTouch = 1.0f};
  word.display.boost = 0.5f, word.display.fakie = true, word.display.trick = "BS 540 Indy";
  word.display.events[3] = {.type = ride::kHFX_TrickName, .value = -1200, .lasts = 2.0f, .since = 0.5f};
  sender.Step(word, state);
  CHECK(state.heard.size() <= RiderState::kMostHeard && state.display.size() <= RiderState::kMostDisplay);
  (void)receiver.Step(state, 1.0f / 60.0f);
  // One step is lost, and what was heard in it comes with the next. What isn't for others stays here.
  word.calls = {{ride::kHeard_Patch, 7, 0.5f}, {ride::kHeard_SayCheckpoint, 0, 0.0f}};
  sender.Step(word, state);
  word.calls = {{ride::kHeard_Wall, -1, 0.0f}};
  sender.Step(word, state);
  RiderWord got = receiver.Step(state, 1.0f / 60.0f);
  CHECK(got.motion == 5 && got.finished && got.punches && !got.waits && got.surface == 3);
  CHECK(std::abs(got.slip - 1.0f) < 0.001f && std::abs(got.dig + 300.0f) < 1.0f && std::abs(got.lean - 0.5f) < 0.001f && std::abs(got.landSpeed - 900.0f) < 1.0f);
  CHECK(got.trickBoost && got.spins && got.boosts == 2 && got.brakes == -1);
  CHECK((got.calls == std::vector<RiderWord::Call>{{ride::kHeard_Patch, 7, 0.5f}, {ride::kHeard_Wall, -1, 0.0f}}));
  CHECK(got.shows && std::abs(got.display.boost - 0.5f) < 0.01f && got.display.fakie && got.display.trick == word.display.trick);
  CHECK(got.display.events[3].type == ride::kHFX_TrickName && got.display.events[3].value == -1200);
  CHECK(receiver.Step(state, 1.0f / 60.0f).calls.empty());  // the same again
  for (int i = 0; i < 100; ++i) got = receiver.Step(state, 1.0f / 60.0f);
  CHECK(got.display.events[3].type == ride::kHFX_None);  // over by itself

  // The most there can be of it still fits.
  word.display.trick.assign(200, 'x');
  for (auto& e : word.display.events) e = {.type = ride::kHFX_Combo, .value = 1 << 26, .lasts = 90.0f, .since = 1.0f};
  word.calls.assign(300, {ride::kHeard_Patch, 1, 1.0f});
  sender.Step(word, state);
  CHECK(state.heard.size() <= RiderState::kMostHeard && state.display.size() <= RiderState::kMostDisplay);
  got = receiver.Step(state, 0.0f);
  CHECK(!got.calls.empty() && got.display.events[9].type == ride::kHFX_Combo && got.display.trick.size() < 64);

  const std::vector<u8> punch = PackPunch({400.0f, {0, 1, 0}});
  CHECK(ReadPunch(punch) && ReadPunch(punch)->impulse == 400.0f && ReadPunch(punch)->way.y == 1.0f);
  CHECK(!ReadPunch(PackPunch({std::nanf(""), {0, 1, 0}})) && !ReadPunch(PackPunch({-5.0f, {0, 1, 0}})) && !ReadPunch(PackPunch({5.0f, {}})) && ReadPunch(PackPunch({1e30f, {1, 0, 0}}))->impulse < 5000.0f);
  CHECK(!ReadPunch({}));

  // Anything at all may come from elsewhere.
  std::mt19937 random(5);
  const RiderState good = state;
  for (int i = 0; i < 20000; ++i) {
    state = good;
    state.doing = random();
    for (std::vector<u8>* of : {&state.heard, &state.display}) {
      for (int k = static_cast<int>(random() % 4); k > 0; --k) (*of)[random() % of->size()] = static_cast<u8>(random());
      if (random() % 4 == 0) of->resize(random() % 300, static_cast<u8>(random()));
    }
    const RiderWord& any = receiver.Step(state, 1.0f / 60.0f);
    CHECK(any.motion >= 0 && any.motion <= 6 && any.surface >= 0 && any.surface < ride::eST_Num && any.display.trick.size() < 64);
    CHECK(std::isfinite(any.dig) && std::isfinite(any.landSpeed));
    for (const auto& c : any.calls) CHECK(c.what >= 0 && c.what < ride::kHeard_Num && std::isfinite(c.amount));
    for (const auto& e : any.display.events) CHECK(e.type == 0 || (e.type > 0 && e.type <= ride::kHFX_Combo && e.lasts != 0.0f));
  }
}

SSX_TEST(SsxSoundsTakeNoHarmFromFiles) {
  using ssx1::ride::eHeard;
  const Install install;
  const auto style = ssx1::MakeOnlineStyle(install.dir.string());
  std::string why;
  CHECK(!style->LoadSounds("ssx/course/snow", "ssx/rider/mac", nullptr, &why) && !why.empty());
  for (u32 seed = 1; seed <= 6; ++seed) {
    std::mt19937 random(seed);
    install.WriteSounds(seed);
    audio::Stage stage(8000);  // outlives them
    const auto sounds = style->LoadSounds(seed == 5 ? "ssx3/course/ARA1" : "ssx/course/snow", "ssx/rider/mac", nullptr, &why);
    CHECK(sounds != nullptr);
    if (!sounds) continue;
    sounds->Begin(stage);
    RiderState me, other;
    const CameraView ear{.position = {0, 0, 5}};
    std::vector<const RiderState*> others(seed > 4 ? 40 : 5, &other);
    others.back() = nullptr;
    std::vector<i16> out(400);
    for (int step = 0; step < 900; ++step) {
      auto show = std::make_shared<ssx1::RideShow>();
      if (step >= 100 && step % 3 == 0) {
        show->tricks.resize(1);
        for (int i = 0; i < 4; ++i) {
          show->heard.push_back({static_cast<eHeard>((step / 3 + i * 17) % (ssx1::ride::kHeard_Num + 1)), static_cast<int>(random() % 8) - 1, static_cast<float>(random() % 200),
                                 static_cast<int>(random() % 300) - 1, static_cast<int>(random() % 7) - 1, static_cast<int>(random() % 3) - 1});
        }
      }
      show->sounding.motion = static_cast<int>(random() % 7), show->surface = static_cast<int>(random() % 40) - 1;
      show->sounding.rider = static_cast<int>(random() % 12), show->sounding.speaker = static_cast<int>(random() % 12), show->sounding.airTotal = 3.0f;
      me.details = show;
      if (step % 2 == 0) other.details = show;
      std::optional<SoundMoment::Watched> watched;  // once through they look at the others
      if (step > 450) watched = SoundMoment::Watched{.other = static_cast<size_t>(step / 60) % (others.size() + 1), .rides = step % 120 < 90, .standing = step % 9};
      sounds->Step({.rider = me, .ear = ear, .starts = seed != 2, .clock = step / 60.0 - 3.0, .step = 1.0f / 60.0f, .event = seed == 3 ? EventKind::Slopestyle : EventKind::Race, .others = others, .watched = watched}, stage);
      if (step % 50 == 0) sounds->Play(static_cast<i32>(step / 50) - 1, stage), sounds->Pause(step % 100 == 0, stage);
      stage.Render(out.data(), 133);
      if (step == 700) sounds->Begin(stage);  // again
    }
  }
}

SSX_TEST(SsxVoicesTakeNoHarmFromFiles) {
  const Install install;
  const auto content = ssx1::MakeOnlineContent(install.dir.string());
  const std::vector<std::string> riders{"ssx/rider/hiro", "ssx3/rider/mac", "ssx/rider/nobody", "ssx/rider/elise"}, others{"ssx3/rider/mac"};
  std::string why;
  CHECK(!content->LoadVoices(riders, "", &why) && !why.empty());
  why.clear();
  for (u32 seed = 1; seed <= 4; ++seed) {
    std::mt19937 random(seed);
    install.WriteSounds(seed);
    CHECK(!content->LoadVoices(others, "", &why) && why.empty());  // nobody of this game's: nothing to say, and nothing wrong
    audio::Stage stage(8000);
    const auto voices = content->LoadVoices(riders, "", &why);
    CHECK(voices != nullptr);
    if (!voices) continue;
    CHECK(voices->Speaks(0) && !voices->Speaks(1) && !voices->Speaks(2) && voices->Speaks(3) && !voices->Speaks(4));
    voices->Begin(stage);
    RiderState me, other;
    const std::vector<const RiderState*> race{&other, nullptr, &other, &other, &other};  // more than were told of
    std::vector<i16> out(400);
    for (int step = 0; step < 600; ++step) {
      std::vector<Remark> remarks;
      for (int i = 0; i < 3; ++i) remarks.push_back({static_cast<Remark::Kind>(random() % 11), random() % 8, random() % 8});
      voices->Step(remarks, {.rider = me, .ear = {.position = {0, 0, 5}}, .clock = step / 60.0, .step = 1.0f / 60.0f, .others = race}, stage);
      if (step % 50 == 0) voices->Pause(step % 100 == 0, stage);
      stage.Render(out.data(), 133);
      if (step == 400) voices->Begin(stage);  // again
    }
  }
}
