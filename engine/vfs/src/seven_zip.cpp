#include "ssx/vfs/seven_zip.h"

#include "archive_names.h"

#include <array>
#include <memory>
#include <unordered_set>

namespace ssx::vfs {
namespace {

constexpr u8 kSignature[6] = {'7', 'z', 0xBC, 0xAF, 0x27, 0x1C};
constexpr u64 kStart = 32;                     // of the packed files, after the first header
constexpr u64 kMostHeader = 64 * 1024 * 1024;
constexpr u64 kMostFiles = 65535;              // as a zip has at most
constexpr u32 kMostWindow = 512 * 1024 * 1024; // how far back a match may reach; 7-Zip's own settings go to 256 MB
constexpr u32 kStored = 0, kLzma = 0x030101, kLzma2 = 0x21;

u32 Crc(std::span<const u8> bytes) {
  static const auto tables = [] {
    std::array<std::array<u32, 256>, 8> t{};
    for (u32 i = 0; i < 256; ++i) {
      u32 c = i;
      for (int k = 0; k < 8; ++k) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
      t[0][i] = c;
    }
    for (u32 i = 0; i < 256; ++i) {
      for (size_t k = 1; k < 8; ++k) t[k][i] = t[0][t[k - 1][i] & 0xFF] ^ (t[k - 1][i] >> 8);
    }
    return t;
  }();
  u32 c = 0xFFFFFFFF;
  const u8* p = bytes.data();
  size_t left = bytes.size();
  for (; left >= 8; left -= 8, p += 8) {
    c ^= p[0] | (u32{p[1]} << 8) | (u32{p[2]} << 16) | (u32{p[3]} << 24);
    c = tables[7][c & 0xFF] ^ tables[6][c >> 8 & 0xFF] ^ tables[5][c >> 16 & 0xFF] ^ tables[4][c >> 24] ^ tables[3][p[4]] ^ tables[2][p[5]] ^ tables[1][p[6]] ^ tables[0][p[7]];
  }
  for (; left > 0; --left) c = tables[0][(c ^ *p++) & 0xFF] ^ (c >> 8);
  return ~c;
}

// A stretch of a file, byte by byte. Past its end come zeros and `ended`.
class Input {
public:
  Input(platform::FileReader& file, u64 at, u64 size) : file_(file), at_(at), left_(size), buffer_(256 * 1024) {}
  u8 Next() {
    if (from_ == to_ && !Fill()) return 0;
    return buffer_[from_++];
  }
  bool ended = false;  // more was asked for than there is, or it can't be read

private:
  bool Fill() {
    const size_t count = static_cast<size_t>(std::min<u64>(left_, buffer_.size()));
    if (count == 0 || !file_.ReadAt(at_, buffer_.data(), count)) return ended = true, false;
    at_ += count, left_ -= count, from_ = 0, to_ = count;
    return true;
  }
  platform::FileReader& file_;
  u64 at_, left_;
  std::vector<u8> buffer_;
  size_t from_ = 0, to_ = 0;
};

// What is unpacked, as far back as matches may reach; it is handed on whenever the window is full.
class Window {
public:
  Window(u32 size, const std::function<bool(std::span<const u8>)>& out) : bytes_(std::max(size, 4096u)), out_(out) {}
  void Put(u8 b) {
    bytes_[at_++] = b;
    ++total_;
    if (at_ == bytes_.size()) Flush(), at_ = given_ = 0;
  }
  bool Copy(u32 distance, u32 length) {  // from so far back, 0 being the last byte
    if (distance >= total_ - from_ || distance >= bytes_.size()) return false;
    size_t source = at_ > distance ? at_ - distance - 1 : at_ + bytes_.size() - distance - 1;
    while (length-- > 0) {
      Put(bytes_[source]);
      if (++source == bytes_.size()) source = 0;
    }
    return true;
  }
  u8 Back(u32 distance) const { return bytes_[at_ > distance ? at_ - distance - 1 : at_ + bytes_.size() - distance - 1]; }
  bool Reaches(u32 distance) const { return distance < total_ - from_ && distance < bytes_.size(); }
  void Forget() { from_ = total_; }
  void Flush() {
    if (at_ > given_ && !stopped_) stopped_ = !out_({bytes_.data() + given_, at_ - given_});
    given_ = at_;
  }
  u64 Total() const { return total_; }
  bool Stopped() const { return stopped_; }

private:
  std::vector<u8> bytes_;
  const std::function<bool(std::span<const u8>)>& out_;
  size_t at_ = 0, given_ = 0;
  u64 total_ = 0, from_ = 0;
  bool stopped_ = false;
};

// LZMA: a coder of single bits, each with how likely it is to be 0, and what the bits mean.
class Lzma {
public:
  Lzma(Input& in, Window& out) : in_(in), out_(out) { literal_.resize(0x300 << 4); }

  bool SetProperties(u8 b) {
    if (b >= 9 * 5 * 5) return false;
    lc_ = b % 9, lp_ = b / 9 % 5, pb_ = b / 45;
    if (lc_ + lp_ > 12) return false;
    literal_.resize(size_t{0x300} << (lc_ + lp_));
    return true;
  }
  void ResetState() {
    const auto even = [](auto& all) { std::fill(std::begin(all), std::end(all), kEven); };
    even(literal_), even(match_), even(rep_), even(repG0_), even(repG1_), even(repG2_), even(rep0Long_), even(slot_), even(special_), even(align_);
    for (Length* l : {&length_, &repLength_}) l->choice[0] = l->choice[1] = kEven, even(l->low), even(l->middle), even(l->high);
    state_ = 0;
    reps_[0] = reps_[1] = reps_[2] = reps_[3] = 0;
  }
  bool StartRange() {
    range_ = 0xFFFFFFFF, code_ = 0;
    const u8 first = in_.Next();
    for (int i = 0; i < 4; ++i) code_ = (code_ << 8) | in_.Next();
    return first == 0 && !in_.ended;
  }
  // So many bytes more. False if it is damaged.
  bool Decode(u64 count) {
    const u64 end = out_.Total() + count;
    while (out_.Total() < end) {
      if (in_.ended || out_.Stopped()) return false;
      const u32 place = static_cast<u32>(out_.Total()) & ((1u << pb_) - 1);
      if (Bit(match_[state_ * 16 + place]) == 0) {
        Literal();
        continue;
      }
      u32 length;
      if (Bit(rep_[state_]) == 0) {
        reps_[3] = reps_[2], reps_[2] = reps_[1], reps_[1] = reps_[0];
        length = TakeLength(length_, place);
        state_ = state_ < 7 ? 7 : 10;
        reps_[0] = Distance(length);
        if (reps_[0] == 0xFFFFFFFF) return false;  // the mark of an end, which has no place before it
      } else {
        if (Bit(repG0_[state_]) == 0) {
          if (Bit(rep0Long_[state_ * 16 + place]) == 0) {
            state_ = state_ < 7 ? 9 : 11;
            if (!out_.Copy(reps_[0], 1)) return false;
            continue;
          }
        } else if (Bit(repG1_[state_]) == 0) {
          std::swap(reps_[0], reps_[1]);
        } else {
          const bool last = Bit(repG2_[state_]) != 0;
          const u32 distance = reps_[last ? 3 : 2];
          if (last) reps_[3] = reps_[2];
          reps_[2] = reps_[1], reps_[1] = reps_[0], reps_[0] = distance;
        }
        length = TakeLength(repLength_, place);
        state_ = state_ < 7 ? 8 : 11;
      }
      if (length > end - out_.Total() || !out_.Copy(reps_[0], length)) return false;
    }
    if (range_ < kTop) range_ <<= 8, code_ = (code_ << 8) | in_.Next();
    return !in_.ended;
  }

private:
  using Chance = u16;
  static constexpr Chance kEven = 1024;
  static constexpr u32 kTop = 1u << 24;
  struct Length {
    Chance choice[2], low[16 * 8], middle[16 * 8], high[256];
  };

  u32 Bit(Chance& c) {
    if (range_ < kTop) range_ <<= 8, code_ = (code_ << 8) | in_.Next();
    const u32 bound = (range_ >> 11) * c;
    if (code_ < bound) {
      range_ = bound;
      c = static_cast<Chance>(c + ((2048 - c) >> 5));
      return 0;
    }
    range_ -= bound, code_ -= bound;
    c = static_cast<Chance>(c - (c >> 5));
    return 1;
  }
  u32 Tree(Chance* c, int bits) {
    u32 at = 1;
    for (int i = 0; i < bits; ++i) at = at * 2 + Bit(c[at]);
    return at - (1u << bits);
  }
  u32 TreeBackwards(Chance* c, int bits) {
    u32 at = 1, value = 0;
    for (int i = 0; i < bits; ++i) {
      const u32 bit = Bit(c[at]);
      at = at * 2 + bit;
      value |= bit << i;
    }
    return value;
  }
  u32 Plain(int bits) {
    u32 value = 0;
    while (bits-- > 0) {
      if (range_ < kTop) range_ <<= 8, code_ = (code_ << 8) | in_.Next();
      range_ >>= 1;
      const u32 bit = code_ >= range_ ? 1 : 0;
      if (bit) code_ -= range_;
      value = value * 2 + bit;
    }
    return value;
  }
  void Literal() {
    const u32 before = out_.Reaches(0) ? out_.Back(0) : 0;
    const u32 place = static_cast<u32>(out_.Total()) & ((1u << lp_) - 1);
    Chance* const c = &literal_[size_t{0x300} * ((place << lc_) + (before >> (8 - lc_)))];
    u32 at = 1;
    if (state_ >= 7 && out_.Reaches(reps_[0])) {
      u32 like = out_.Back(reps_[0]);
      while (at < 0x100) {
        const u32 expected = like >> 7 & 1, bit = Bit(c[((1 + expected) << 8) + at]);
        like <<= 1;
        at = at * 2 + bit;
        if (bit != expected) break;
      }
    }
    while (at < 0x100) at = at * 2 + Bit(c[at]);
    out_.Put(static_cast<u8>(at));
    state_ = state_ < 4 ? 0 : state_ < 10 ? state_ - 3 : state_ - 6;
  }
  u32 TakeLength(Length& l, u32 place) {
    if (Bit(l.choice[0]) == 0) return 2 + Tree(&l.low[place * 8], 3);
    if (Bit(l.choice[1]) == 0) return 10 + Tree(&l.middle[place * 8], 3);
    return 18 + Tree(l.high, 8);
  }
  u32 Distance(u32 length) {
    const u32 slot = Tree(&slot_[std::min(length - 2, 3u) * 64], 6);
    if (slot < 4) return slot;
    const int bits = static_cast<int>(slot / 2 - 1);
    const u32 base = (2 | (slot & 1)) << bits;
    if (slot < 14) return base + TreeBackwards(&special_[base - slot], bits);
    return base + (Plain(bits - 4) << 4) + TreeBackwards(align_, 4);
  }

  Input& in_;
  Window& out_;
  u32 range_ = 0, code_ = 0, lc_ = 3, lp_ = 0, pb_ = 2, state_ = 0, reps_[4] = {};
  std::vector<Chance> literal_;
  Chance match_[12 * 16], rep_[12], repG0_[12], repG1_[12], repG2_[12], rep0Long_[12 * 16], slot_[4 * 64], special_[128], align_[16];
  Length length_, repLength_;
};

u32 WindowOf(u8 b) {  // as LZMA2 writes it
  return b > 40 ? 0 : b == 40 ? 0xFFFFFFFF : (2u | (b & 1)) << (b / 2 + 11);
}

void PutUtf8(std::string& to, u32 c) {
  if (c < 0x80) to += static_cast<char>(c);
  else if (c < 0x800) to += static_cast<char>(0xC0 | c >> 6), to += static_cast<char>(0x80 | (c & 63));
  else if (c < 0x10000) to += static_cast<char>(0xE0 | c >> 12), to += static_cast<char>(0x80 | (c >> 6 & 63)), to += static_cast<char>(0x80 | (c & 63));
  else to += static_cast<char>(0xF0 | c >> 18), to += static_cast<char>(0x80 | (c >> 12 & 63)), to += static_cast<char>(0x80 | (c >> 6 & 63)), to += static_cast<char>(0x80 | (c & 63));
}

}  // namespace

// The list of what is in it. Any step past its end makes `bad` true, and everything after comes out as 0.
class SevenZipReader::Header {
public:
  explicit Header(std::span<const u8> d) : d_(d) {}
  bool bad = false;

  u8 Byte() { return at_ < d_.size() ? d_[at_++] : (bad = true, u8{0}); }
  u32 U32() { return Byte() | (u32{Byte()} << 8) | (u32{Byte()} << 16) | (u32{Byte()} << 24); }
  u64 Number() {  // the first byte says how many follow, and has the highest bits
    const u8 first = Byte();
    u64 value = 0;
    u8 mask = 0x80;
    for (int i = 0; i < 8; ++i, mask >>= 1) {
      if ((first & mask) == 0) return value | (u64{first & (mask - 1u)} << (8 * i));
      value |= u64{Byte()} << (8 * i);
    }
    return value;
  }
  size_t Count(u64 most = kMostFiles) {
    const u64 n = Number();
    return n > most ? (bad = true, size_t{0}) : static_cast<size_t>(n);
  }
  std::span<const u8> Bytes(u64 count) {
    if (count > d_.size() - at_) return bad = true, std::span<const u8>();
    at_ += static_cast<size_t>(count);
    return d_.subspan(at_ - static_cast<size_t>(count), static_cast<size_t>(count));
  }
  std::vector<bool> Bits(size_t count) {
    std::vector<bool> out(count);
    u8 byte = 0;
    for (size_t i = 0; i < count && !bad; ++i) {
      if (i % 8 == 0) byte = Byte();
      out[i] = byte >> (7 - i % 8) & 1;
    }
    return out;
  }
  std::vector<bool> SomeOrAll(size_t count) { return Byte() != 0 ? std::vector<bool>(count, true) : Bits(count); }

  // Where the packed streams are and how they are packed.
  void Streams(u64 most, std::vector<Folder>& folders, bool& unknown) {
    std::vector<u64> packed;
    u64 at = 0;
    u8 id = Byte();
    if (id == 6) {
      at = Number();
      packed.resize(Count());
      while ((id = Byte()) != 0 && !bad) {
        if (id == 9) for (u64& p : packed) p = Number();
        else if (id == 10) Digests(packed.size(), nullptr, nullptr);
        else bad = true;
      }
      id = Byte();
    }
    if (id == 7) {
      if (Byte() != 11) bad = true;
      const size_t count = Count();
      if (Byte() != 0 || count > packed.size()) bad = true;  // kept elsewhere
      for (size_t i = 0; i < count && !bad; ++i) {
        Folder f;
        if (Number() != 1) return void(unknown = bad = true);  // several methods in a row
        const u8 flags = Byte();
        if (flags & 0x10) return void(unknown = bad = true);
        for (int k = 0; k < (flags & 15); ++k) f.method = f.method << 8 | Byte();
        if (flags & 0x20) {
          const std::span<const u8> p = Bytes(Number());
          f.properties.assign(p.begin(), p.end());
        }
        if (f.method != kStored && f.method != kLzma && f.method != kLzma2) return void(unknown = bad = true);
        folders.push_back(std::move(f));
      }
      if (Byte() != 12) bad = true;
      for (Folder& f : folders) f.size = Number();
      std::vector<u32> crcs(folders.size());
      std::vector<bool> known(folders.size());
      while ((id = Byte()) != 0 && !bad) {
        if (id == 10) Digests(folders.size(), &crcs, &known);
        else bad = true;
      }
      for (size_t i = 0; i < folders.size() && !bad; ++i) {
        folders[i].at = kStart + at;
        folders[i].packed = packed[i];
        folders[i].sizes = {folders[i].size};
        folders[i].crcs = {crcs[i]};
        folders[i].known = {known[i]};
        if (at > most || packed[i] > most - at) bad = true;
        at += packed[i];
      }
      id = Byte();
    }
    if (id == 8) {
      id = Byte();
      if (id == 13) {
        size_t all = 0;
        for (Folder& f : folders) {
          f.sizes.resize(Count());
          all += f.sizes.size();
          if (all > kMostFiles) bad = true;
          if (bad) return;
        }
        id = Byte();
      }
      if (id == 9) id = 0xFF;
      for (Folder& f : folders) {
        u64 left = f.size;
        for (size_t i = 0; i < f.sizes.size(); ++i) {
          f.sizes[i] = i + 1 == f.sizes.size() ? left : id == 0xFF ? Number() : 0;
          if (f.sizes[i] > left) bad = true;
          if (bad) return;
          left -= f.sizes[i];
        }
        if (f.sizes.size() != 1 || !f.known[0]) f.crcs.assign(f.sizes.size(), 0), f.known.assign(f.sizes.size(), false);
      }
      if (id == 0xFF) id = Byte();
      while (id != 0 && !bad) {
        if (id != 10) return void(bad = true);
        size_t unknownOnes = 0;
        for (const Folder& f : folders) unknownOnes += static_cast<size_t>(std::count(f.known.begin(), f.known.end(), false));
        std::vector<u32> crcs(unknownOnes);
        std::vector<bool> known(unknownOnes);
        Digests(unknownOnes, &crcs, &known);
        size_t n = 0;
        for (Folder& f : folders) {
          for (size_t i = 0; i < f.known.size(); ++i) {
            if (!f.known[i]) f.crcs[i] = crcs[n], f.known[i] = known[n], ++n;
          }
        }
        id = Byte();
      }
      id = Byte();
    }
    if (id != 0) bad = true;
  }

private:
  void Digests(size_t count, std::vector<u32>* crcs, std::vector<bool>* known) {
    const std::vector<bool> has = SomeOrAll(count);
    for (size_t i = 0; i < count && !bad; ++i) {
      const u32 crc = has[i] ? U32() : 0;
      if (crcs) (*crcs)[i] = crc, (*known)[i] = has[i];
    }
  }
  std::span<const u8> d_;
  size_t at_ = 0;
};

bool SevenZipReader::IsOne(const std::string& path) {
  platform::FileReader file;
  u8 start[6];
  return file.Open(path) && file.Size() >= kStart && file.ReadAt(0, start, sizeof(start)) && std::memcmp(start, kSignature, sizeof(start)) == 0;
}

bool SevenZipReader::Unpack(const Folder& f, const std::function<bool(std::span<const u8>)>& out) {
  Input in(file_, f.at, f.packed);
  if (f.method == kStored) {
    if (f.packed != f.size) return false;
    Window window(1 << 20, out);
    for (u64 i = 0; i < f.size && !in.ended && !window.Stopped(); ++i) window.Put(in.Next());
    window.Flush();
    return !in.ended && !window.Stopped();
  }
  u32 size = 0;
  if (f.method == kLzma2 && f.properties.size() == 1) size = WindowOf(f.properties[0]);
  if (f.method == kLzma && f.properties.size() == 5) size = f.properties[1] | (u32{f.properties[2]} << 8) | (u32{f.properties[3]} << 16) | (u32{f.properties[4]} << 24);
  size = static_cast<u32>(std::min<u64>(size, f.size));  // no more is ever needed
  if (size > kMostWindow) return false;
  Window window(size, out);
  const auto lzma = std::make_unique<Lzma>(in, window);
  if (f.method == kLzma) {
    if (!lzma->SetProperties(f.properties[0])) return false;
    lzma->ResetState();
    const bool good = lzma->StartRange() && lzma->Decode(f.size);
    window.Flush();
    return good && !window.Stopped();
  }
  bool started = false, ready = false;  // whether there was anything to look back at, and a state to go on from
  while (!window.Stopped()) {
    const u8 control = in.Next();
    if (in.ended) return false;
    if (control == 0) break;
    if (control == 1 || control >= 0xE0) window.Forget(), started = true;
    else if (!started) return false;
    if (control < 0x80) {
      if (control > 2) return false;
      const u32 count = (u32{in.Next()} << 8 | in.Next()) + 1;
      if (count > f.size - window.Total()) return false;
      for (u32 i = 0; i < count; ++i) window.Put(in.Next());
      continue;
    }
    u32 count = (control & 31u) << 16;
    count = (count | u32{in.Next()} << 8);
    count = (count | in.Next()) + 1;
    in.Next(), in.Next();  // how long it is packed, which the bits themselves say too
    if (count > f.size - window.Total()) return false;
    if (control >= 0xC0) {
      if (!lzma->SetProperties(in.Next())) return false;
      ready = true;
    }
    if (!ready) return false;
    if (control >= 0xA0) lzma->ResetState();
    if (!lzma->StartRange() || !lzma->Decode(count)) return false;
  }
  window.Flush();
  return window.Total() == f.size && !window.Stopped() && !in.ended;
}

bool SevenZipReader::Open(const std::string& path, std::string& error) {
  entries_.clear(), folders_.clear();
  const auto fail = [&](const char* why) {
    entries_.clear(), folders_.clear();
    file_.Close();
    error = why;
    return false;
  };
  constexpr const char* kDamaged = "This .7z file is damaged, or it isn't all there.";
  constexpr const char* kUnknown = "It is packed in a way that SSX Universe can't read. Unpack it, and add the folder or a .zip of it.";
  if (!file_.Open(path)) return fail("The file can't be opened.");
  u8 start[kStart];
  if (file_.Size() < kStart || !file_.ReadAt(0, start, sizeof(start)) || std::memcmp(start, kSignature, sizeof(kSignature)) != 0) return fail("This isn't a .7z file.");
  Header first(std::span<const u8>(start).subspan(8));
  const u32 startCrc = first.U32();
  const auto u64Of = [&] {
    const u64 low = first.U32();
    return low | (u64{first.U32()} << 32);
  };
  const u64 at = u64Of(), size = u64Of();
  const u32 crc = first.U32();
  const u64 most = file_.Size() - kStart;
  if (Crc(std::span<const u8>(start).subspan(12, 20)) != startCrc || at > most || size > most - at || size > kMostHeader) return fail(kDamaged);
  std::vector<u8> bytes(static_cast<size_t>(size));
  if (bytes.empty() || !file_.ReadAt(kStart + at, bytes.data(), bytes.size()) || Crc(bytes) != crc) return fail(kDamaged);

  // The list is packed itself, mostly.
  for (int turn = 0; bytes[0] == 23; ++turn) {
    Header h(std::span<const u8>(bytes).subspan(1));
    std::vector<Folder> one;
    bool unknown = false;
    h.Streams(most, one, unknown);
    if (unknown) return fail(kUnknown);
    if (h.bad || one.size() != 1 || one[0].size == 0 || one[0].size > kMostHeader || turn > 3) return fail(kDamaged);
    std::vector<u8> list;
    if (!Unpack(one[0], [&](std::span<const u8> part) { return list.insert(list.end(), part.begin(), part.end()), true; }) || list.size() != one[0].size ||
        (one[0].known[0] && Crc(list) != one[0].crcs[0]))
      return fail(kDamaged);
    bytes = std::move(list);
  }
  Header h(bytes);
  if (h.Byte() != 1) return fail(kDamaged);
  u8 id = h.Byte();
  if (id == 2) {  // about the archive, for others
    while ((id = h.Byte()) != 0 && !h.bad) h.Bytes(h.Number());
    id = h.Byte();
  }
  if (id == 4) {
    bool unknown = false;
    h.Streams(most, folders_, unknown);
    if (unknown) return fail(kUnknown);
    id = h.Byte();
  }
  if (id != 5 || h.bad) return fail(kDamaged);
  const size_t count = h.Count();
  std::vector<std::string> names(count);
  std::vector<bool> empty(count), emptyFile;
  while ((id = h.Byte()) != 0 && !h.bad) {
    Header p(h.Bytes(h.Number()));
    if (id == 14) {
      empty = p.Bits(count);
    } else if (id == 15) {
      emptyFile = p.Bits(static_cast<size_t>(std::count(empty.begin(), empty.end(), true)));
    } else if (id == 17) {
      if (p.Byte() != 0) return fail(kDamaged);
      const auto unit = [&] {
        const u32 low = p.Byte();
        return low | u32{p.Byte()} << 8;
      };
      for (std::string& name : names) {
        for (u32 c; (c = unit()) != 0 && !p.bad;) {
          if (c >= 0xD800 && c < 0xDC00) {
            const u32 second = unit();
            if (second < 0xDC00 || second > 0xDFFF) return fail(kDamaged);
            c = 0x10000 + ((c - 0xD800) << 10) + (second - 0xDC00);
          }
          PutUtf8(name, c == '\\' ? '/' : c);
        }
      }
    }
    if (p.bad) return fail(kDamaged);
  }
  if (h.bad) return fail(kDamaged);

  size_t folder = 0, inFolder = 0, emptyOnes = 0;
  std::vector<Entry> none;
  std::unordered_set<std::string> seen;
  for (size_t i = 0; i < count; ++i) {
    Entry e{names[i], 0, 0, false};
    const bool directory = empty[i] && (emptyOnes >= emptyFile.size() || !emptyFile[emptyOnes]);
    if (empty[i]) ++emptyOnes;
    if (!SafeName(e.name) || !ValidUtf8(e.name)) return fail("There is a file in it whose name can't be used, so nothing of it is.");
    if (directory) continue;
    std::string low = e.name;
    for (char& c : low) c = c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
    if (!seen.insert(low).second) return fail("Two files in it have the same name.");
    if (empty[i]) {
      none.push_back(std::move(e));
      continue;
    }
    while (folder < folders_.size() && inFolder == folders_[folder].sizes.size()) ++folder, inFolder = 0;
    if (folder == folders_.size()) return fail(kDamaged);
    e.size = folders_[folder].sizes[inFolder], e.crc = folders_[folder].crcs[inFolder], e.hasCrc = folders_[folder].known[inFolder];
    ++inFolder;
    entries_.push_back(std::move(e));
  }
  u64 streams = 0;
  for (const Folder& f : folders_) streams += f.sizes.size();
  if (streams != entries_.size()) return fail(kDamaged);
  entries_.insert(entries_.end(), std::make_move_iterator(none.begin()), std::make_move_iterator(none.end()));
  return true;
}

bool SevenZipReader::ReadAll(const std::function<bool(const Entry&)>& wants, const std::function<bool(const Entry&, std::span<const u8>)>& with, std::string& error) {
  constexpr const char* kDamaged = "This .7z file is damaged, or it isn't all there.";
  size_t at = 0;  // of entries_
  std::vector<u8> bytes;
  bool stopped = false, damaged = false;
  for (const Folder& f : folders_) {
    const size_t end = at + f.sizes.size();
    if (std::none_of(entries_.begin() + static_cast<std::ptrdiff_t>(at), entries_.begin() + static_cast<std::ptrdiff_t>(end), wants)) {
      at = end;
      continue;
    }
    u64 left = 0;
    bool wanted = false;
    const auto begin = [&] {
      bytes.clear();
      if (at < end) left = entries_[at].size, wanted = wants(entries_[at]);
    };
    const auto finish = [&] {
      const Entry& e = entries_[at++];
      if (wanted && e.hasCrc && Crc(bytes) != e.crc) return damaged = true, false;
      if (wanted && !with(e, bytes)) return stopped = true, false;
      return begin(), true;
    };
    begin();
    const bool good = Unpack(f, [&](std::span<const u8> part) {
      while (!part.empty()) {
        if (at >= end) return false;
        const size_t take = static_cast<size_t>(std::min<u64>(left, part.size()));
        if (wanted) bytes.insert(bytes.end(), part.begin(), part.begin() + static_cast<std::ptrdiff_t>(take));
        part = part.subspan(take), left -= take;
        while (left == 0 && at < end) {
          if (!finish()) return false;
        }
      }
      return true;
    });
    if (stopped) return error = "It was stopped.", false;
    while (good && !damaged && at < end && left == 0) {
      if (!finish()) break;
    }
    if (stopped) return error = "It was stopped.", false;
    if (!good || damaged || at != end) return error = kDamaged, false;
  }
  for (; at < entries_.size(); ++at) {
    if (wants(entries_[at]) && !with(entries_[at], {})) return error = "It was stopped.", false;
  }
  return true;
}

}  // namespace ssx::vfs
