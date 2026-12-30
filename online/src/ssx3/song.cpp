#include "song.h"

#include "bytes.h"
#include "ssx/core/log.h"
#include "ssx/games/common/ea_archive.h"
#include "ssx/games/common/ea_sound.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <utility>

namespace ssx::online::ssx3 {
namespace {

bool Same(std::string_view a, std::string_view b) {
  return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) { return std::toupper(static_cast<unsigned char>(x)) == std::toupper(static_cast<unsigned char>(y)); });
}
std::string_view Trimmed(std::string_view s) {
  const size_t from = s.find_first_not_of(" \t\r\""), to = s.find_last_not_of(" \t\r\"");
  return from == std::string_view::npos ? std::string_view{} : s.substr(from, to - from + 1);
}

// Two sides out of however many channels there are: the songs have two, some of the menus' six.
void Fold(const games::common::EaSound& sound, std::vector<float>& out) {
  const size_t channels = sound.channels.size(), frames = channels > 0 ? sound.channels[0].size() : 0;
  for (size_t i = 0; i < frames; ++i) {
    for (size_t side = 0; side < 2; ++side) {
      float v = sound.channels[channels >= 2 ? (channels >= 6 && side == 1 ? 2 : side) : 0][i];
      if (channels >= 6) v += sound.channels[side == 1 ? 4 : 3][i] + sound.channels[1][i] * 0.7071f;
      out.push_back(v);
    }
  }
}

}  // namespace

std::vector<SongEntry> ReadSongs(std::string_view text) {
  std::vector<SongEntry> songs;
  SongEntry song;
  bool plays = false;
  const auto end = [&] {
    if (plays && !song.map.empty() && !song.pieces.empty()) songs.push_back(std::move(song));
    song = {};
    plays = false;
  };
  while (!text.empty()) {
    const size_t next = std::min(text.find('\n'), text.size());
    std::string_view line = Trimmed(text.substr(0, next));
    text.remove_prefix(std::min(next + 1, text.size()));
    if (line.empty() || line[0] == '#') continue;
    if (line[0] == '[') {
      end();
      continue;
    }
    const size_t is = line.find('=');
    if (is == std::string_view::npos) continue;
    const std::string_view key = Trimmed(line.substr(0, is));
    const std::string value(Trimmed(line.substr(is + 1)));
    const int number = std::atoi(value.c_str());
    if (Same(key, "ADDTOFE")) plays = number != 0;
    else if (Same(key, "TITLE")) song.title = value;
    else if (Same(key, "ARTIST")) song.artist = value;
    else if (Same(key, "ALBUM")) song.album = value;
    else if (Same(key, "PATHDATA")) song.map = value;
    else if (Same(key, "MUSDATA")) song.pieces = value;
    else if (Same(key, "LOOPDATA")) song.loops = value;
    else if (Same(key, "SEDVALUE")) song.dj = (number >= 0 && number < 32) || (number >= 100 && number < 132) || number == 999 ? number : -1;  // two sets of bits
    else if (Same(key, "DUCKTOLOOPS")) song.ducks = number != 0;
    else if (Same(key, "PATHLEVEL")) song.level = static_cast<float>(std::clamp(number, 0, 127)) * 0.01f;
    else if (Same(key, "CATEGORY")) song.kinds.push_back(number);
    else if (Same(key, "SONGBIG")) song.secondArchive = number == 2;
  }
  end();
  return songs;
}

// PATH_addmapfile: the head, where each node is (in words), the nodes, where each event is, the events, the routes'
// starts, the routes, each track's first, and the pieces.
bool SongMap::Load(std::vector<u8> data, std::string* error) {
  *this = {};
  const auto fail = [&] {
    nodes_.clear();
    events_.clear();
    routes_.clear();
    if (error) *error = "a damaged song map";
    return false;
  };
  const Bytes d(data);
  const size_t count = d.U16(0x12), events = d.U8(0xF), routes = d.U8(0x10), tracks = d.U8(0xD);
  if (data.size() < 0x20 || d.U32(0) != 0x50464478 || d.U8(4) != 4 || count == 0 || events == 0) return fail();
  const auto inside = [&](size_t at, size_t size) { return at <= data.size() && size <= data.size() - at; };
  const auto up = [](size_t at) { return (at + 3) & ~size_t{3}; };
  size_t at = 0x20;
  if (!inside(at, count * 2)) return fail();
  size_t end = 0;
  for (size_t i = 0; i < count; ++i) {
    const size_t node = size_t{d.U16(at + i * 2)} * 4;
    if (!inside(node, 16)) return fail();
    const u32 timing = d.U32(node + 4);
    const size_t branches = timing >> 12 & 31;
    if (!inside(node + 16, branches * 4)) return fail();
    Node n;
    n.sample = static_cast<i16>(d.U16(node));
    n.loops = static_cast<u8>(d.U32(node) >> 28);
    n.kind = static_cast<u8>(timing >> 17 & 7);
    n.routes = static_cast<u8>(timing & 0xFF);
    n.bars = static_cast<u8>(timing >> 20 & 15);
    n.beats = static_cast<u8>(timing >> 24 & 15);
    for (size_t b = 0; b < branches; ++b) {
      n.branches.push_back({static_cast<i8>(d.U8(node + 16 + b * 4)), static_cast<i8>(d.U8(node + 17 + b * 4)), static_cast<i16>(d.U16(node + 18 + b * 4))});
    }
    nodes_.push_back(std::move(n));
    end = node + 16 + branches * 4;
  }
  at = up(end);
  if (!inside(at, events * 2)) return fail();
  for (size_t i = 0; i < events; ++i) {
    const size_t event = size_t{d.U16(at + i * 2)} * 4;
    if (!inside(event, 16)) return fail();
    const size_t actions = d.U16(event + 14) & 0x3F;
    if (!inside(event + 16, actions * 16)) return fail();
    std::vector<Action> list;
    for (size_t a = 0; a < actions; ++a) {
      const size_t action = event + 16 + a * 16;
      if (const u8 for_ = static_cast<u8>(d.U32(action) & 3); for_ != 0) list.push_back({d.U8(action + 9), for_, d.U32(action + 12)});  // the song itself is the first track
    }
    events_.push_back(std::move(list));
    end = event + 16 + actions * 16;
  }
  at = up(end);
  if (!inside(at, (routes + 1) * 4)) return fail();
  for (size_t i = 0; i < routes; ++i) {
    const size_t from = size_t{d.U32(at + i * 4)} * 4, to = size_t{d.U32(at + i * 4 + 4)} * 4;
    if (to < from || !inside(from, to - from)) return fail();
    auto& route = routes_.emplace_back();
    for (size_t p = from; p + 4 <= to; p += 4) route.emplace_back(static_cast<i16>(d.U16(p + 2)), static_cast<u16>(d.U16(p)));
  }
  const size_t pieces = size_t{d.U32(at + routes * 4)} * 4 + (tracks + 1) * 4;
  for (Node& n : nodes_) {
    if (n.sample <= 0) continue;
    const size_t piece = pieces + static_cast<size_t>(n.sample - 1) * 8;
    if (!inside(piece, 8)) return fail();
    n.offset = d.U32(piece);
  }
  return true;
}

u64 SongMap::Offset(int piece) const { return Is(piece) ? nodes_[static_cast<size_t>(piece)].offset * kUnit : 0; }
u32 SongMap::LoopSound(int piece) const { return Is(piece) ? nodes_[static_cast<size_t>(piece)].offset & 0xFFFF : 0; }
SongMap::Beats SongMap::Count(int piece) const {
  if (!Is(piece)) return {};
  const Node& n = nodes_[static_cast<size_t>(piece)];
  return {std::max(1, n.bars * n.beats), std::max<int>(1, n.beats)};
}

// PATHI_routenode: some nodes send a track to other places than those that are named.
int SongMap::Routed(int from, int to) const {
  if (!Is(from)) return to;
  const size_t list = nodes_[static_cast<size_t>(from)].routes;
  if (list == 0 || list > routes_.size()) return to;
  for (const auto& [named, meant] : routes_[list - 1]) {
    if (to == named) to = meant;
  }
  return to;
}

// PATHI_nextnode: the first branch that takes this, or the one that comes closest. A node that loops counts down.
int SongMap::Next(int node, int going) {
  const Node& n = nodes_[static_cast<size_t>(node)];
  if (looping_ == node) {
    going = loopsLeft_;
    if (n.loops > 0 && --loopsLeft_ < 0) looping_ = -1;
  }
  int best = -1, off = 0x7F + 1;
  for (const Branch& b : n.branches) {
    if (going >= b.low && going <= b.high) return b.to;
    const int near = std::min(std::abs(b.low - going), std::abs(b.high - going));
    if (near < off) off = near, best = b.to;
  }
  return best;
}

// PATHI_enternode: on through what only decides, to a piece.
int SongMap::Enter(int from, int to, int going) {
  int node = Routed(from, to);
  for (size_t steps = 0; Is(node) && steps <= nodes_.size(); ++steps) {
    const Node& n = nodes_[static_cast<size_t>(node)];
    if (n.sample > 0) return node;
    int by = going;
    if (n.sample == -2 || (n.sample == 0 && n.kind == 1)) {  // any of them: the game goes by its clock
      turns_ = turns_ * 1664525u + 1013904223u;
      by = static_cast<int>(turns_ >> 24 & 0x7F);
    } else if (n.sample == -1 && n.loops > 0 && looping_ != node) {
      looping_ = node;
      loopsLeft_ = n.loops;
    }
    node = Routed(from, Next(node, by));
  }
  return -1;
}

int SongMap::After(int piece, int going) {
  if (!Is(piece)) return -1;
  const int next = Next(piece, going);
  return next < 0 ? -1 : Enter(piece, next, going);
}

// PATHI_serviceaction: those that branch, and those that remember where the song was to go back to.
int SongMap::Event(int event, int piece, int going, int track) {
  constexpr u8 kBranch = 4, kKeep = 10;
  constexpr i16 kWhereItIs = -0x21;
  int next = -1;
  if (event < 0 || static_cast<size_t>(event) >= events_.size()) return -1;
  for (const Action& a : events_[static_cast<size_t>(event)]) {
    const i16 low = static_cast<i16>(a.value & 0xFFFF);
    const i8 part = static_cast<i8>(a.value >> 16 & 0xFF);
    if ((a.tracks >> track & 1) == 0) continue;
    if (track != 0 && a.what == kBranch && (a.value >> 24 & 1) != 0) {
      next = kStops;
      continue;
    }
    if (a.what == kKeep && part >= 0 && part < 16) {
      kept_[static_cast<size_t>(part)] = low == kWhereItIs ? static_cast<i16>(next >= 0 ? next : piece) : low;
    } else if (a.what == kBranch && part < 0) {
      const int to = low >= -0x1F && low < -0xF ? kept_[static_cast<size_t>(-low & 0xF)] : low;
      if (Is(to)) next = Enter(piece, to, going);
    }
  }
  return next;
}

Song::Song(std::string filesDir, SongEntry song) : filesDir_(std::move(filesDir)), song_(std::move(song)), worker_([this] { Work(); }) {}

Song::~Song() {
  {
    std::lock_guard<std::mutex> guard(lock_);
    stop_ = true;
  }
  more_.notify_all();
  ready_.notify_all();
  worker_.join();
}

void Song::Pause(bool paused) {
  std::lock_guard<std::mutex> guard(lock_);
  paused_ = paused;
}
void Song::Happens(int event) {
  {
    std::lock_guard<std::mutex> guard(lock_);
    constexpr size_t kMost = 16;  // as the game's library has it
    if (events_.size() < kMost) events_.push_back(event);
    if (loopsReady_) {
      const int loop = loopMap_.Event(event, loop_, going_, 1);
      if (loop != -1) loop_ = loop == SongMap::kStops ? -1 : loop, part_ = 0;
      if (loop == SongMap::kStops) {
        for (Sounding& s : sounding_) s.ends = kRate / 200;
      }
    }
  }
  log::Debug("SSX 3: the music is told {}", event);
  more_.notify_one();
}
bool Song::ReadyLoops() {
  std::lock_guard<std::mutex> guard(lock_);
  return loopsReady_ = !clips_.empty();
}
void Song::SetVolume(float song) {
  std::lock_guard<std::mutex> guard(lock_);
  volume_ = song;
}
void Song::SetLoopVolume(float loops) {
  std::lock_guard<std::mutex> guard(lock_);
  loopVolume_ = std::clamp(loops, 0.0f, 1.0f);
}
void Song::SetGoing(int going) {
  std::lock_guard<std::mutex> guard(lock_);
  going_ = std::clamp(going, 0, 127);
}

void Song::Read(float* out, int frames, bool waits) {
  const size_t wanted = static_cast<size_t>(std::max(frames, 0)) * 2;
  std::unique_lock<std::mutex> guard(lock_);
  size_t have = 0;
  if (!paused_) {
    if (waits) ready_.wait(guard, [&] { return frames_.size() - at_ >= wanted || over_ || stop_; });
    have = std::min(wanted, frames_.size() - at_);
    const float step = have > 0 ? (volume_ - was_) / static_cast<float>(have / 2) : 0.0f;  // no steps to be heard as it goes up and down
    for (size_t i = 0; i < have; ++i) out[i] = frames_[at_ + i] * (was_ + step * static_cast<float>(i / 2 + 1));
    was_ = volume_;
  }
  std::fill(out + have, out + wanted, 0.0f);
  PlayLoops(out, have / 2);
  at_ += have, played_ += have / 2;
  guard.unlock();
  more_.notify_one();
}

// The next `frames` of the loops, which begin where the song's beats do.
void Song::PlayLoops(float* out, size_t frames) {
  while (!pieces_.empty() && pieces_.front().from + pieces_.front().frames <= played_) pieces_.pop_front();
  if (loop_ < 0 && sounding_.empty()) return;
  size_t at = 0;
  for (const Piece& p : pieces_) {
    for (int beat = 0; beat <= p.beats.count && at < frames; ++beat) {
      const u64 begins = p.from + p.frames * static_cast<u64>(beat) / static_cast<u64>(p.beats.count);
      if (begins < played_ + at) continue;
      const size_t to = static_cast<size_t>(std::min<u64>(begins - played_, frames));
      for (Sounding& s : sounding_) {
        for (size_t i = at; i < to && s.at * 2 + 1 < s.clip->size() && s.ends != 0; ++i, ++s.at) {
          const float volume = s.ends < 0 ? s.volume : s.volume * static_cast<float>(s.ends--) / static_cast<float>(kRate / 200);
          out[i * 2] += (*s.clip)[s.at * 2] * volume;
          out[i * 2 + 1] += (*s.clip)[s.at * 2 + 1] * volume;
        }
      }
      std::erase_if(sounding_, [](const Sounding& s) { return s.ends == 0 || s.at * 2 + 1 >= s.clip->size(); });
      at = to;
      if (at < frames && beat < p.beats.count) Beat(beat, p.beats.perBar);
    }
    if (at >= frames) break;
  }
}

// PATHI_calcwaitbeat, PATHI_seeknextnode and PATHI_queuenode for a track that follows the song: a sound for every beat, the
// first of them the one for where the song is in its bar.
void Song::Beat(int beat, int perBar) {
  if (loop_ < 0) return;
  if (part_ == 0) part_ = beat % perBar + 1;
  if (part_ > loopMap_.Count(loop_).count) {
    loop_ = loopMap_.After(loop_, going_), part_ = 1;
    if (loop_ < 0) return;
  }
  const size_t clip = static_cast<size_t>(loopMap_.LoopSound(loop_)) + static_cast<size_t>(part_++) - 1;
  if (clip < clips_.size() && clips_[clip]) sounding_.push_back({.clip = clips_[clip], .volume = loopVolume_});
}

std::vector<std::shared_ptr<const Song::Clip>> Song::ReadLoops(std::span<const u8> bank) const {
  std::vector<std::shared_ptr<const Clip>> clips(bank.size() >= 8 ? size_t{bank[6]} | size_t{bank[7]} << 8 : 0);
  for (size_t i = 0; i < clips.size(); ++i) {
    games::common::EaPatch patch;
    if (!games::common::ReadEaBankPatch(bank, static_cast<u32>(i), patch)) continue;
    auto clip = std::make_shared<Clip>();
    for (const games::common::EaLayer& l : patch.layers) {
      const size_t channels = l.sound.channels.size(), have = channels > 0 ? l.sound.channels[0].size() : 0;
      if (have == 0 || l.sound.rate < 1000 || l.sound.rate > 192000) continue;
      const size_t frames = static_cast<size_t>(u64{have} * kRate / static_cast<u64>(l.sound.rate));
      if (clip->size() < frames * 2) clip->resize(frames * 2);
      for (size_t f = 0; f < frames; ++f) {
        const double from = static_cast<double>(f) * l.sound.rate / kRate;
        const size_t a = std::min(static_cast<size_t>(from), have - 1), b = std::min(a + 1, have - 1);
        const float part = static_cast<float>(from - static_cast<double>(a));
        for (size_t side = 0; side < 2; ++side) {
          const auto& samples = l.sound.channels[std::min(side, channels - 1)];
          const float v = static_cast<float>(samples[a]) + (static_cast<float>(samples[b]) - static_cast<float>(samples[a])) * part;
          const float pan = side == 0 ? std::min(1.0f, 1.0f - l.pan) : std::min(1.0f, 1.0f + l.pan);
          (*clip)[f * 2 + side] += v * l.sound.volume * pan;
        }
      }
    }
    clips[i] = std::move(clip);
  }
  return clips;
}

void Song::Work() {
  constexpr size_t kAhead = static_cast<size_t>(kRate) * 2 / 2;  // half a second, as in the game, so that it soon does as it is told
  games::common::EaArchive archive;
  const auto over = [&](const char* why) {
    if (*why) log::Warn("SSX 3: the song {} stops: {}", song_.title, why);
    std::lock_guard<std::mutex> guard(lock_);
    over_ = true;
    ready_.notify_all();
  };
  const std::string path = platform::JoinPath(filesDir_, song_.secondArchive ? "DATA/AUDIO/MUSIC2.BIG" : "DATA/AUDIO/MUSIC.BIG");
  if (!archive.Open(path)) return over("its archive can't be opened");
  const games::common::EaArchive::File* map = archive.Find("data/audio/" + song_.map);
  const games::common::EaArchive::File* pieces = archive.Find("data/audio/" + song_.pieces);
  if (!map || !pieces || map->size > (1u << 20)) return over("it isn't in its archive");
  std::vector<u8> bytes;
  SongMap way;
  std::string why;
  if (!archive.Read(*map, bytes) || !way.Load(std::move(bytes), &why)) return over("its map can't be read");

  int piece = -1;
  bool loops = !song_.loops.empty();
  while (true) {
    std::deque<int> events;
    int going = 0;
    {
      std::unique_lock<std::mutex> guard(lock_);
      more_.wait(guard, [&] { return stop_ || (frames_.size() - at_ < kAhead && (piece >= 0 || !events_.empty())); });
      if (stop_) return;
      events.swap(events_);
      going = going_;
    }
    int next = -1;
    while (next < 0 && !events.empty()) next = way.Event(events.front(), piece, going), events.pop_front();
    if (!events.empty()) {  // each gets its piece
      std::lock_guard<std::mutex> guard(lock_);
      events_.insert(events_.begin(), events.begin(), events.end());
    }
    if (next < 0) next = way.After(piece, going);
    if (next < 0) return over(piece < 0 ? "it doesn't start" : "");
    piece = next;
    // A piece says itself how long it is; none is near this.
    constexpr u64 kMost = 512u << 10;
    const u64 offset = way.Offset(piece);
    if (offset >= pieces->size) return over("a piece isn't there");
    std::vector<u8> raw(static_cast<size_t>(std::min<u64>(kMost, pieces->size - offset)));
    games::common::EaSound sound;
    size_t at = 0;
    if (!archive.ReadAt(*pieces, offset, raw.data(), raw.size()) || !games::common::ReadEaStream(raw, at, sound, &why) || sound.rate != kRate) return over("a piece can't be read");
    std::vector<float> frames;
    Fold(sound, frames);
    {
      std::lock_guard<std::mutex> guard(lock_);
      frames_.erase(frames_.begin(), frames_.begin() + static_cast<std::ptrdiff_t>(at_));
      at_ = 0;
      frames_.insert(frames_.end(), frames.begin(), frames.end());
      pieces_.push_back({added_, frames.size() / 2, way.Count(piece)});
      added_ += frames.size() / 2;
      ready_.notify_all();
    }
    if (!std::exchange(loops, false)) continue;
    // Its loops, now that it plays.
    const games::common::EaArchive::File* bank = archive.Find("data/audio/" + song_.loops);
    if (!bank || bank->size > (8u << 20) || !archive.Read(*bank, bytes)) {
      log::Warn("SSX 3: the loops of {} can't be read", song_.title);
      continue;
    }
    std::vector<std::shared_ptr<const Clip>> clips = ReadLoops(bytes);
    std::lock_guard<std::mutex> guard(lock_);
    loopMap_ = way, clips_ = std::move(clips);
  }
}

}  // namespace ssx::online::ssx3
