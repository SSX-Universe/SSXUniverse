#pragma once

// SSX 3's songs. A song is cut into pieces of a second or so, with a map (.mpf) of which piece may follow which: how
// well a rider does picks the way through it, and what happens in a race sends it somewhere else, always at the end of a
// piece. Ported from the decomp: the maps from its music library (lib/path/pathinit.cpp, pathnode.cpp and
// pathaction.cpp), the list of songs from sound/musicsys.cpp.
//
// Beside a song goes a second track, of drum loops that take over from it in long jumps (events 7 and 8). They are short
// sounds, a beat each, that begin with the song's beats.
#include "ssx/audio/stage.h"

#include <array>
#include <condition_variable>
#include <deque>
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
  std::string map, pieces, loops;  // its files in the archive; the last may be left out
  bool ducks = true;               // gives way to its loops in a long jump
  int dj = -1;                     // its number for the DJ to say what it is (SEDVALUE); -1 for one he doesn't know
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
  static constexpr int kStops = -2;  // the loops' track
  int Event(int event, int piece, int going, int track = 0);  // `piece` is the track's
  // How a piece is counted: into beats, so many to a bar.
  struct Beats {
    int count = 1, perBar = 1;
  };
  Beats Count(int piece) const;
  u32 LoopSound(int piece) const;  // the first of a loop's sounds in the song's bank, one for each of its beats
  u64 Offset(int piece) const;  // in the song's pieces

private:
  static constexpr u64 kUnit = 128;  // bytes
  struct Branch {
    i8 low = 0, high = 0;
    i16 to = 0;
  };
  struct Node {
    i16 sample = 0;  // from 1 for a piece; 0 and less for what only decides where to go on
    u8 loops = 0, kind = 0, routes = 0, bars = 0, beats = 0;
    std::vector<Branch> branches;
    u32 offset = 0;
  };
  struct Action {
    u8 what = 0, tracks = 0;  // a bit for each it is for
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
  bool ReadyLoops();  // from here on events reach them; false while they can't be played yet
  // 0 to 1. The loops' is that of those that begin from now on.
  void SetVolume(float song);
  void SetLoopVolume(float loops);
  void Pause(bool paused);
  void SetGoing(int going);  // 0 to 127

private:
  static constexpr int kRate = 32000;
  void Work();
  // A beat of a loop: stereo, at the song's rate, as loud as 16-bit samples like all that streams give.
  using Clip = std::vector<float>;
  std::vector<std::shared_ptr<const Clip>> ReadLoops(std::span<const u8> bank) const;
  void PlayLoops(float* out, size_t frames);
  void Beat(int beat, int perBar);

  const std::string filesDir_;
  const SongEntry song_;
  std::mutex lock_;
  std::condition_variable more_, ready_;
  std::vector<float> frames_;  // stereo, yet to be played
  size_t at_ = 0;
  std::deque<int> events_;  // one after another, as going back from one only works once it was gone to
  int going_ = 0;
  float volume_ = 0.0f, was_ = 0.0f;  // the song's, and what the last frame had
  // Where in all that was played `at_` is, and which pieces are there: their first frame, how many, and their beats.
  struct Piece {
    u64 from = 0;
    size_t frames = 0;
    SongMap::Beats beats;
  };
  std::deque<Piece> pieces_;
  u64 played_ = 0, added_ = 0;
  // The loops: their own way through the song's map, and the beats that sound.
  SongMap loopMap_;
  std::vector<std::shared_ptr<const Clip>> clips_;
  struct Sounding {
    std::shared_ptr<const Clip> clip;
    size_t at = 0;
    float volume = 0.0f;
    int ends = -1;  // frames until it is gone, once it is told to stop
  };
  std::vector<Sounding> sounding_;
  float loopVolume_ = 0.0f;
  int loop_ = -1, part_ = 0;  // where they are, and which beat of it is next, from 1; 0 for the one that suits the song's
  bool loopsReady_ = false;
  bool paused_ = false, over_ = false, stop_ = false;
  std::thread worker_;
};

}  // namespace ssx::online::ssx3
