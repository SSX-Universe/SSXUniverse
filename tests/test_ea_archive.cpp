// The files of EA's archives, from the archive and from a folder in its place, and RefPack data that is damaged. Made-up files only.
#include "ssx/games/common/ea_archive.h"
#include "ssx/games/common/ea_refpack.h"
#include "test_framework.h"

#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <utility>
#include <vector>

using namespace ssx;
using games::common::EaArchive;
using games::common::RefPackCompress;
using games::common::RefPackDecompress;

namespace {

using Files = std::vector<std::pair<std::string, std::vector<u8>>>;

std::vector<u8> Bytes(std::string_view text) { return {text.begin(), text.end()}; }

std::vector<u8> Noise(size_t size, u32 seed) {
  std::mt19937 rng(seed);
  std::vector<u8> out(size);
  for (u8& b : out) b = static_cast<u8>(rng() % 5);
  return out;
}

struct TempDir {
  std::filesystem::path path;
  TempDir() {
    std::random_device rd;
    path = std::filesystem::temp_directory_path() / ("ssx_universe_test_" + std::to_string(rd()));
    std::filesystem::create_directories(path);
  }
  ~TempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
  std::string Str(const std::string& rel) const { return (path / rel).string(); }
  void Write(const std::string& rel, const std::vector<u8>& bytes) const {
    std::filesystem::create_directories((path / rel).parent_path());
    std::ofstream(path / rel, std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  }
};

void PutBe32(std::vector<u8>& d, size_t at, size_t v) {
  for (int i = 0; i < 4; ++i) d[at + static_cast<size_t>(i)] = static_cast<u8>(v >> (24 - 8 * i));
}

std::vector<u8> BuildBig(const Files& files) {
  size_t header = 16;
  for (const auto& [name, data] : files) header += 8 + name.size() + 1;
  std::vector<u8> out(header, 0);
  out[0] = 'B', out[1] = 'I', out[2] = 'G', out[3] = 'F';
  PutBe32(out, 8, files.size());
  PutBe32(out, 12, header);
  size_t at = 16;
  for (const auto& [name, data] : files) {
    PutBe32(out, at, out.size());
    PutBe32(out, at + 4, data.size());
    std::copy(name.begin(), name.end(), out.begin() + static_cast<std::ptrdiff_t>(at) + 8);
    at += 8 + name.size() + 1;
    out.insert(out.end(), data.begin(), data.end());
  }
  return out;
}

}  // namespace

SSX_TEST(EaArchivesReadTheSameFromAFolder) {
  const std::vector<u8> texture = Noise(5000, 1), song = Noise(200000, 2);
  TempDir dir;
  dir.Write("packed/DATA/MIX.BIG", BuildBig({{"Mac_TopA.ssh", RefPackCompress(texture)},
                                              {"data\\audio\\bep.mus", song},
                                              {"empty.dat", {}},
                                              {"*.bnk", {}}}));
  dir.Write("folder/DATA/MIX/Mac_TopA.ssh", texture);
  dir.Write("folder/DATA/MIX/data/audio/bep.mus", song);
  dir.Write("folder/DATA/MIX/empty.dat", {});
  dir.Write("folder/DATA/other.txt", Bytes("not in it"));

  for (const char* from : {"packed", "folder"}) {
    EaArchive archive;
    CHECK(archive.Open(dir.Str(std::string(from) + "/DATA/MIX.BIG")));
    CHECK_EQ(archive.IsFolder(), std::string(from) == "folder");
    CHECK_EQ(archive.Files().size(), 3u);
    const EaArchive::File* top = archive.Find("MAC_topa.SSH");
    const EaArchive::File* bep = archive.Find("data/audio/BEP.mus");
    const EaArchive::File* none = archive.Find("empty.dat");
    CHECK(top && bep && none);
    if (!top || !bep || !none) continue;
    CHECK(bep == archive.Find("DATA\\AUDIO\\bep.mus"));
    std::vector<u8> bytes;
    CHECK(archive.Read(*top, bytes) && bytes == texture);
    CHECK(archive.Read(*bep, bytes) && bytes == song);
    CHECK(archive.Read(*none, bytes) && bytes.empty());

    // In pieces, up to the end and not past it.
    std::vector<u8> piece(1000);
    CHECK(archive.ReadAt(*bep, 123456, piece.data(), piece.size()));
    CHECK(std::equal(piece.begin(), piece.end(), song.begin() + 123456));
    CHECK(archive.ReadAt(*bep, song.size() - 1000, piece.data(), piece.size()));
    CHECK(!archive.ReadAt(*bep, song.size() - 999, piece.data(), piece.size()));
    CHECK(!archive.ReadAt(*bep, ~u64{0} - 10, piece.data(), piece.size()));
    CHECK(archive.ReadAt(*none, 0, piece.data(), 0));
    CHECK(!archive.ReadAt(*none, 0, piece.data(), 1));

    for (const char* name : {"", "bep.mus", "*.bnk", "../other.txt", "data/../../other.txt", "/mac_topa.ssh"}) CHECK(archive.Find(name) == nullptr);
    EaArchive moved = std::move(archive);
    CHECK(moved.Find("mac_topa.ssh") && moved.Read(*moved.Find("mac_topa.ssh"), bytes) && bytes == texture);
    moved.Close();
    CHECK(!moved.IsOpen() && moved.Files().empty() && !moved.Find("mac_topa.ssh"));
  }

  // A packed file's places aren't those of the folder's.
  EaArchive archive;
  CHECK(archive.Open(dir.Str("packed/DATA/MIX.BIG")));
  u8 byte = 0;
  CHECK(!archive.ReadAt(*archive.Find("mac_topa.ssh"), 0, &byte, 1));
}

SSX_TEST(EaArchivesPreferTheFolderAndRefuseDamage) {
  TempDir dir;
  const std::vector<u8> big = BuildBig({{"a.txt", Bytes("from the archive")}, {"b.txt", Bytes("only there")}});
  dir.Write("X.BIG", big);
  dir.Write("X/a.txt", Bytes("from the folder"));
  EaArchive archive;
  std::vector<u8> bytes;
  CHECK(archive.Open(dir.Str("X.BIG")));
  CHECK(archive.IsFolder() && archive.Find("a.txt") && !archive.Find("b.txt"));
  if (archive.Find("a.txt")) CHECK(archive.Read(*archive.Find("a.txt"), bytes) && bytes == Bytes("from the folder"));

  // An archive with nothing in it, and a file called like the folder would be.
  dir.Write("EMPTY.BIG", BuildBig({}));
  CHECK(archive.Open(dir.Str("EMPTY.BIG")) && archive.Files().empty());
  std::filesystem::create_directories(dir.path / "NOTHING");
  CHECK(archive.Open(dir.Str("NOTHING.BIG")) && archive.IsFolder() && archive.Files().empty());
  dir.Write("Y.BIG", big);
  dir.Write("Y", Bytes("a file"));
  CHECK(archive.Open(dir.Str("Y.BIG")) && !archive.IsFolder() && archive.Find("b.txt"));

  std::string error;
  CHECK(!archive.Open(dir.Str("GONE.BIG"), &error) && !error.empty() && !archive.IsOpen());
  CHECK(!archive.Open(dir.Str("X"), &error));  // the folder by its own name
  dir.Write("JUNK.BIG", Bytes("this is no archive at all"));
  CHECK(!archive.Open(dir.Str("JUNK.BIG"), &error) && archive.Files().empty());

  // Cut anywhere, or with any byte of its table changed: refused, or with files that can or can't be read.
  std::mt19937 rng(3);
  for (size_t i = 0; i < 200; ++i) {
    std::vector<u8> bad = big;
    if (i < big.size()) bad.resize(i);
    else bad[rng() % 50] = static_cast<u8>(rng());
    dir.Write("BAD.BIG", bad);
    if (!archive.Open(dir.Str("BAD.BIG"))) continue;
    for (const EaArchive::File& f : archive.Files()) archive.Read(f, bytes);
    archive.Close();
  }
}

SSX_TEST(EaArchiveFoldersReadManyFiles) {
  TempDir dir;
  const int count = static_cast<int>(EaArchive::kMostOpen) * 5;
  for (int i = 0; i < count; ++i) dir.Write("MANY/" + std::to_string(i), Bytes("file " + std::to_string(i)));
  EaArchive archive;
  CHECK(archive.Open(dir.Str("MANY.BIG")));
  std::vector<u8> bytes;
  int wrong = 0;
  for (int i = 0; i < count * 4; ++i) {
    const int n = i * 7 % count;
    const EaArchive::File* f = archive.Find(std::to_string(n));
    if (!f || !archive.Read(*f, bytes) || bytes != Bytes("file " + std::to_string(n))) ++wrong;
  }
  CHECK_EQ(wrong, 0);
}

SSX_TEST(DamagedRefPackIsRefused) {
  const std::vector<u8> data = Noise(3000, 4);
  const std::vector<u8> packed = RefPackCompress(data);
  std::vector<u8> out;
  CHECK(RefPackDecompress(packed, out) && out == data);
  for (size_t size = 0; size < packed.size(); ++size) {
    if (RefPackDecompress(std::span(packed).first(size), out)) CHECK(out == data);  // only what ends it can be missing
  }
  // Changed bytes may still unpack, to something else, but never to another size than it says.
  std::mt19937 rng(5);
  for (int i = 0; i < 3000; ++i) {
    std::vector<u8> bad = packed;
    for (int k = 0; k < 3; ++k) bad[5 + rng() % (bad.size() - 5)] = static_cast<u8>(rng());
    if (RefPackDecompress(bad, out)) CHECK_EQ(out.size(), data.size());
  }
  // A size that isn't its own, a copy from before the start, and nothing after the header.
  std::vector<u8> bad = packed;
  ++bad[4];
  CHECK(!RefPackDecompress(bad, out));
  CHECK(!RefPackDecompress(std::vector<u8>{0x10, 0xFB, 0, 0, 3, 0x00, 0x00, 0xFC}, out));
  CHECK(!RefPackDecompress(std::vector<u8>{0x10, 0xFB, 0, 0, 3}, out));
  CHECK(RefPackDecompress(std::vector<u8>{0x10, 0xFB, 0, 0, 0, 0xFC}, out) && out.empty());

  // From an archive, a damaged file can't be read, and its neighbour can.
  TempDir dir;
  bad = packed;
  bad.resize(bad.size() / 2);
  dir.Write("P.BIG", BuildBig({{"bad.ssh", bad}, {"good.ssh", packed}}));
  EaArchive archive;
  CHECK(archive.Open(dir.Str("P.BIG")));
  CHECK(!archive.Read(*archive.Find("bad.ssh"), out) && out.empty());
  CHECK(archive.Read(*archive.Find("good.ssh"), out) && out == data);
}

// The name of an archive can come from a damaged file, and needn't be text at all.
SSX_TEST(EaArchivesWithNamesThatArentTextAreMissing) {
  TempDir dir;
  EaArchive archive;
  std::string error;
  for (const char* name : {"\xFF\xFE.BIG", "a\x80 b.BIG", "\xC3.BIG", "\xED\xA0\x80/c.BIG"}) {
    CHECK(!archive.Open(dir.Str("") + name, &error) && !error.empty());
    CHECK(!archive.IsOpen());
  }
}
