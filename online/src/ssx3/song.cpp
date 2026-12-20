#include "song.h"

#include "bytes.h"
#include "ssx/core/log.h"
#include "ssx/games/common/ea_big.h"
#include "ssx/games/common/ea_sound.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>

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
      if ((d.U32(action) & 1) != 0) list.push_back({d.U8(action + 9), d.U32(action + 12)});  // for the song itself, the first track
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
int SongMap::Event(int event, int piece, int going) {
  constexpr u8 kBranch = 4, kKeep = 10;
  constexpr i16 kWhereItIs = -0x21;
  int next = -1;
  if (event < 0 || static_cast<size_t>(event) >= events_.size()) return -1;
  for (const Action& a : events_[static_cast<size_t>(event)]) {
    const i16 low = static_cast<i16>(a.value & 0xFFFF);
    const i8 part = static_cast<i8>(a.value >> 16 & 0xFF);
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
    event_ = event;
  }
  more_.notify_one();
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
    std::copy_n(frames_.begin() + static_cast<std::ptrdiff_t>(at_), have, out);
    at_ += have;
  }
  std::fill(out + have, out + wanted, 0.0f);
  guard.unlock();
  more_.notify_one();
}

void Song::Work() {
  constexpr size_t kAhead = static_cast<size_t>(kRate) * 2 / 2;  // half a second, as in the game, so that it soon does as it is told
  platform::FileReader file;
  std::vector<games::common::BigMember> members;
  const auto over = [&](const char* why) {
    if (*why) log::Warn("SSX 3: the song {} stops: {}", song_.title, why);
    std::lock_guard<std::mutex> guard(lock_);
    over_ = true;
    ready_.notify_all();
  };
  const std::string path = platform::JoinPath(filesDir_, song_.secondArchive ? "DATA/AUDIO/MUSIC2.BIG" : "DATA/AUDIO/MUSIC.BIG");
  if (!file.Open(path)) return over("its archive can't be opened");
  std::vector<u8> bytes(static_cast<size_t>(std::min<u64>(file.Size(), 64u << 10)));
  if (!file.ReadAt(0, bytes.data(), bytes.size()) || !games::common::ReadBigArchive(bytes, members, nullptr, file.Size())) return over("its archive can't be read");
  const games::common::BigMember* map = games::common::FindBigMember(members, "data/audio/" + song_.map);
  const games::common::BigMember* pieces = games::common::FindBigMember(members, "data/audio/" + song_.pieces);
  if (!map || !pieces || map->size > (1u << 20)) return over("it isn't in its archive");
  SongMap way;
  bytes.resize(map->size);
  std::string why;
  if (!file.ReadAt(map->offset, bytes.data(), bytes.size()) || !way.Load(std::move(bytes), &why)) return over("its map can't be read");

  int piece = -1;
  while (true) {
    int event = -1, going = 0;
    {
      std::unique_lock<std::mutex> guard(lock_);
      more_.wait(guard, [&] { return stop_ || (frames_.size() - at_ < kAhead && (piece >= 0 || event_ >= 0)); });
      if (stop_) return;
      std::swap(event, event_);
      going = going_;
    }
    int next = event >= 0 ? way.Event(event, piece, going) : -1;
    if (next < 0) next = way.After(piece, going);
    if (next < 0) return over(piece < 0 ? "it doesn't start" : "");
    piece = next;
    // A piece says itself how long it is; none is near this.
    constexpr u64 kMost = 512u << 10;
    const u64 offset = way.Offset(piece);
    if (offset >= pieces->size) return over("a piece isn't there");
    std::vector<u8> raw(static_cast<size_t>(std::min(kMost, pieces->size - offset)));
    games::common::EaSound sound;
    size_t at = 0;
    if (!file.ReadAt(pieces->offset + offset, raw.data(), raw.size()) || !games::common::ReadEaStream(raw, at, sound, &why) || sound.rate != kRate) return over("a piece can't be read");
    std::vector<float> frames;
    Fold(sound, frames);
    std::lock_guard<std::mutex> guard(lock_);
    frames_.erase(frames_.begin(), frames_.begin() + static_cast<std::ptrdiff_t>(at_));
    at_ = 0;
    frames_.insert(frames_.end(), frames.begin(), frames.end());
    ready_.notify_all();
  }
}

}  // namespace ssx::online::ssx3
