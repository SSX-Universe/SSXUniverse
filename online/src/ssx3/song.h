#pragma once

// SSX 3's songs. A song is cut into pieces of a second or so, with a map (.mpf) of which piece may follow which: how
// well a rider does picks the way through it, and what happens in a race sends it somewhere else, always at the end of a
// piece. Ported from the decomp: the maps from its music library (lib/path/pathinit.cpp, pathnode.cpp and
// pathaction.cpp), the list of songs from sound/musicsys.cpp.
//
// Not here yet: the drum loops that take over in long jumps, a second track beside the song (event 7).
#include "ssx/audio/stage.h"

#include <array>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace ssx::online::ssx3 {

// A song in the game's list (DATA/CONFIG/MUSIC.INF).
struct SongEntry {
  std::string title, artist, album;
  std::string map, pieces;         // its files in the archive
  bool secondArchive = false;      // MUSIC2.BIG rather than MUSIC.BIG
  float level = 1.0f;
  std::vector<int> kinds;          // of event it suits (cSSXAudio::GetSongGroup)
};
// Those that play in races.
std::vector<SongEntry> ReadSongs(std::string_view text);

// The way through a song. Anything wrong with a map ends it there.
class SongMap {
public:
  bool Load(std::vector<u8> data, std::string* error);
  // What plays after `piece` (-1 for none), with `going` for how well things go, 0 to 127. -1 for nothing more.
  int After(int piece, int going);
  // What plays next because of something that happened, or -1 if the song doesn't mind it.
  int Event(int event, int piece, int going);
  u64 Offset(int piece) const;  // in the song's pieces

private:
  static constexpr u64 kUnit = 128;  // bytes
  struct Branch {
    i8 low = 0, high = 0;
    i16 to = 0;
  };
  struct Node {
    i16 sample = 0;  // from 1 for a piece; 0 and less for what only decides where to go on
    u8 loops = 0, kind = 0, routes = 0;
    std::vector<Branch> branches;
    u32 offset = 0;
  };
  struct Action {
    u8 what = 0;
    u32 value = 0;
  };
  int Enter(int from, int to, int going);
  int Next(int node, int going);
  int Routed(int from, int to) const;
  bool Is(int node) const { return node >= 0 && static_cast<size_t>(node) < nodes_.size(); }

  std::vector<Node> nodes_;
  std::vector<std::vector<Action>> events_;
  std::vector<std::vector<std::pair<i16, u16>>> routes_;
  std::array<i16, 16> kept_{};  // places to come back to
  int looping_ = -1, loopsLeft_ = 0;
  u32 turns_ = 0;
};

// A song as it plays, read by a thread of its own.
class Song final : public audio::Stream {
public:
  Song(std::string filesDir, SongEntry song);  // begins with the first thing that happens
  ~Song() override;
  int Rate() const override { return kRate; }
  void Read(float* out, int frames, bool waits) override;

  void Happens(int event);
  void Pause(bool paused);
  void SetGoing(int going);  // 0 to 127

private:
  static constexpr int kRate = 32000;
  void Work();

  const std::string filesDir_;
  const SongEntry song_;
  std::mutex lock_;
  std::condition_variable more_, ready_;
  std::vector<float> frames_;  // stereo, yet to be played
  size_t at_ = 0;
  int event_ = -1, going_ = 0;
  bool paused_ = false, over_ = false, stop_ = false;
  std::thread worker_;
};

}  // namespace ssx::online::ssx3
