#include "iso_builder.h"
#include "ssx/core/sha1.h"
#include "ssx/install/console_disc.h"
#include "ssx/install/xbox_image.h"
#include "ssx/install/identify.h"
#include "ssx/install/install_job.h"
#include "ssx/install/library.h"
#include "ssx/install/prepare.h"
#include "ssx/launcher/install_controller.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"
#include "ssx/vfs/iso9660.h"
#include "test_framework.h"

#include <filesystem>
#include <fstream>
#include <random>
#include <thread>

using namespace ssx;
using namespace ssx::test;

namespace {

// A scratch folder under the system temp directory, removed afterwards.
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
  std::string Str(const std::string& rel = {}) const { return (rel.empty() ? path : path / rel).string(); }
};

void WriteBytes(const std::string& path, const std::vector<u8>& bytes) {
  std::ofstream f(path, std::ios::binary);
  f.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

std::vector<u8> ReadBytes(const std::string& path) {
  std::vector<u8> out;
  platform::ReadFile(path, out);
  return out;
}

std::vector<TestFile> SampleDisc() {
  std::vector<u8> big(5000);
  for (size_t i = 0; i < big.size(); ++i) big[i] = static_cast<u8>(i * 7);
  return {
      {"", "SYSTEM.CNF", Bytes("BOOT2 = cdrom0:\\SLUS_999.99;1\r\nVER = 1.00\r\nVMODE = NTSC\r\n")},
      {"", "SLUS_999.99", Bytes("not a real executable")},
      {"DATA", "LEVEL.BIN", big},
      {"DATA", "EMPTY.DAT", {}},
  };
}

class TestImporter final : public install::GameImporter {
public:
  TestImporter() {
    install::KnownVersion v;
    v.versionId = "test-ntsc";
    v.label = "Test \xC2\xB7 NTSC";
    v.bootSerial = "SLUS_999.99";
    v.volumeId = "TESTDISC";
    versions_.push_back(v);
  }
  const char* GameId() const override { return id; }
  const char* GameName() const override { return "Test Game"; }
  const std::vector<install::KnownVersion>& Versions() const override { return versions_; }
  int ImporterVersion() const override { return version; }
  int UnpackVersion() const override { return unpackVersion; }
  bool Unpack(install::ImportContext& ctx) const override {
    return install::ExtractFiles(ctx) && (changes.empty() || platform::WriteFile(platform::JoinPath(ctx.outputDir, "SYSTEM.CNF"), changes));
  }

  const char* id = "testgame";
  int version = 1, unpackVersion = 1;
  std::string changes;  // what it makes of a file once that is unpacked
  std::vector<install::KnownVersion> versions_;
};

install::InstallRequest MakeInstall(const TestImporter& importer, const TempDir& dir, const std::string& source) {
  install::InstallRequest r;
  r.kind = install::JobKind::Install;
  r.importer = &importer;
  r.version = importer.Versions()[0];
  r.libraryRoot = dir.Str("library");
  r.sourcePath = source;
  r.sourceName = "test.iso";
  return r;
}

}  // namespace

// --- SHA-1 -------------------------------------------------------------------
SSX_TEST(Sha1MatchesPublishedVectors) {
  auto hex = [](std::string_view s) {
    Sha1 sha;
    sha.Update(s.data(), s.size());
    return Sha1::ToHex(sha.Finish());
  };
  CHECK(hex("") == "da39a3ee5e6b4b0d3255bfef95601890afd80709");
  CHECK(hex("abc") == "a9993e364706816aba3e25717850c26c9cd0d89d");
  CHECK(hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") == "84983e441c3bd26ebaae4aa1f95129e5e54670f1");

  Sha1 million;
  const std::string chunk(1000, 'a');
  for (int i = 0; i < 1000; ++i) million.Update(chunk.data(), chunk.size());
  CHECK(Sha1::ToHex(million.Finish()) == "34aa973cd4c4daa4f61eeb2bdbad27316534016f");
}

SSX_TEST(Sha1GivesTheSameResultForAnyChunking) {
  std::vector<u8> data(10007);
  for (size_t i = 0; i < data.size(); ++i) data[i] = static_cast<u8>(i * 31 + 7);
  Sha1 whole;
  whole.Update(data.data(), data.size());
  const auto expected = whole.Finish();
  Sha1 pieces;
  size_t pos = 0, step = 1;
  while (pos < data.size()) {
    const size_t n = std::min(step, data.size() - pos);
    pieces.Update(data.data() + pos, n);
    pos += n;
    step = step * 3 % 97 + 1;
  }
  CHECK(pieces.Finish() == expected);
}

// --- ISO 9660 ----------------------------------------------------------------
SSX_TEST(IsoReaderListsAndReadsFiles) {
  TempDir dir;
  const std::string iso = dir.Str("disc.iso");
  WriteBytes(iso, BuildIso("TESTDISC", SampleDisc()));

  vfs::IsoImage image;
  std::string error;
  CHECK(image.Open(iso, &error));
  CHECK(image.SystemId() == "PLAYSTATION");
  CHECK(image.VolumeId() == "TESTDISC");
  CHECK(image.Find("DATA") && image.Find("DATA")->isDirectory);
  const vfs::IsoEntry* level = image.Find("/data/level.bin;1");
  CHECK(level != nullptr);
  if (level) {
    std::vector<u8> bytes;
    CHECK(image.ReadFile(*level, bytes));
    CHECK(bytes == SampleDisc()[2].data);
  }
  CHECK(image.Find("DATA/EMPTY.DAT") != nullptr);
  CHECK(image.Find("NOPE") == nullptr);
  CHECK_EQ(image.TotalFileBytes(), 5000u + SampleDisc()[0].data.size() + SampleDisc()[1].data.size());
}

SSX_TEST(IsoReaderRejectsNonImagesAndTruncatedImages) {
  TempDir dir;
  const std::string junk = dir.Str("junk.iso");
  WriteBytes(junk, std::vector<u8>(64 * 2048, 0xAB));
  vfs::IsoImage image;
  std::string error;
  CHECK(!image.Open(junk, &error));
  CHECK(!error.empty());

  // Cut the image off in the middle of the big file: must fail cleanly, not read past the end.
  auto bytes = BuildIso("TESTDISC", SampleDisc());
  bytes.resize(bytes.size() - 4096);
  const std::string cut = dir.Str("cut.iso");
  WriteBytes(cut, bytes);
  CHECK(!image.Open(cut, &error));

  CHECK(!image.Open(dir.Str("missing.iso"), &error));
}

// --- Identification ----------------------------------------------------------
SSX_TEST(SystemCnfBootSerialParsing) {
  CHECK(install::ParseSystemCnfBootSerial("BOOT2 = cdrom0:\\SLUS_207.72;1\r\nVER = 1.00\r\n") == "SLUS_207.72");
  CHECK(install::ParseSystemCnfBootSerial("BOOT2=cdrom0:\\slus_207.72;1") == "SLUS_207.72");
  CHECK(install::ParseSystemCnfBootSerial("BOOT = cdrom:\\SCUS_944.26;1") == "SCUS_944.26");
  CHECK(install::ParseSystemCnfBootSerial("VMODE = NTSC\n").empty());
  CHECK(install::ParseSystemCnfBootSerial("").empty());
}

SSX_TEST(IdentifyFindsTheImporterAndVersion) {
  TempDir dir;
  const std::string iso = dir.Str("disc.iso");
  WriteBytes(iso, BuildIso("TESTDISC", SampleDisc()));
  TestImporter importer;
  const auto r = install::IdentifyFile(iso, {&importer});
  CHECK(r.status == install::IdentifyStatus::Supported);
  CHECK(r.importer == &importer);
  CHECK(r.version && r.version->versionId == "test-ntsc");
  CHECK(r.disc.bootSerial == "SLUS_999.99");
}

SSX_TEST(IdentifyRejectsOtherDiscsAndWrongVolumes) {
  TempDir dir;
  TestImporter importer;
  auto files = SampleDisc();
  files[0].data = Bytes("BOOT2 = cdrom0:\\SLES_123.45;1\n");
  WriteBytes(dir.Str("other.iso"), BuildIso("TESTDISC", files));
  CHECK(install::IdentifyFile(dir.Str("other.iso"), {&importer}).status == install::IdentifyStatus::UnknownDisc);

  WriteBytes(dir.Str("relabelled.iso"), BuildIso("SOMETHING", SampleDisc()));
  CHECK(install::IdentifyFile(dir.Str("relabelled.iso"), {&importer}).status == install::IdentifyStatus::UnknownDisc);

  WriteBytes(dir.Str("notiso.bin"), std::vector<u8>(100, 1));
  CHECK(install::IdentifyFile(dir.Str("notiso.bin"), {&importer}).status == install::IdentifyStatus::NotADiscImage);
}

SSX_TEST(CdImagesInstallAsPlainOnes) {
  TempDir dir;
  const auto iso = BuildIso("TESTDISC", SampleDisc());
  TestImporter importer;
  std::string error;
  for (const auto& [mode, size] : {std::pair<u8, size_t>{1, 2352}, {2, 2352}, {2, 2448}}) {
    WriteBytes(dir.Str("raw.bin"), RawSectors(iso, mode, size));
    vfs::DiscReader disc;
    CHECK(disc.Open(dir.Str("raw.bin")) && disc.IsRaw() && disc.Size() == iso.size());
    std::vector<u8> part(5000);
    CHECK(disc.ReadAt(2000, part.data(), part.size()) && std::equal(part.begin(), part.end(), iso.begin() + 2000));
    CHECK(!disc.ReadAt(iso.size() - 10, part.data(), 11));
  }

  // By its sheet, with music behind the data.
  auto raw = RawSectors(iso);
  raw.resize(raw.size() + 2352 * 3, 0x55);
  WriteBytes(dir.Str("My Disc.bin"), raw);
  WriteBytes(dir.Str("sheet.cue"), Bytes("FILE \"C:\\old\\my disc.BIN\" BINARY\r\n  TRACK 01 MODE2/2352\r\n    INDEX 01 00:00:00\r\n"));
  const std::string cue = dir.Str("sheet.cue");
  CHECK(install::IdentifyFile(cue, {&importer}).status == install::IdentifyStatus::Supported);
  install::InstallJob job(MakeInstall(importer, dir, cue));
  job.RunNow();
  CHECK(job.Status().stage == install::JobStage::Done);
  const auto paths = install::InstallPaths::For(dir.Str("library"), "testgame", "test-ntsc");
  const auto kept = ReadBytes(paths.image);
  CHECK(kept.size() >= iso.size() && std::equal(iso.begin(), iso.end(), kept.begin()));
  CHECK(ReadBytes(platform::JoinPath(paths.files, "DATA/LEVEL.BIN")) == SampleDisc()[2].data);

  // A sheet without its image, one renamed, and an image that ends too early.
  WriteBytes(dir.Str("lost.cue"), Bytes("FILE gone.bin BINARY\n"));
  vfs::IsoImage image;
  CHECK(!image.Open(dir.Str("lost.cue"), &error) && error.find(".bin") != std::string::npos);
  WriteBytes(dir.Str("lost.bin"), RawSectors(iso));
  CHECK(image.Open(dir.Str("lost.cue"), &error));
  auto cut = RawSectors(iso);
  cut.resize(cut.size() - 2352 * 2);
  WriteBytes(dir.Str("cut.bin"), cut);
  CHECK(!image.Open(dir.Str("cut.bin"), &error));
}

// Without a window, for RecompLauncher.
SSX_TEST(GamesArePreparedOnce) {
  TempDir dir;
  WriteBytes(dir.Str("disc.iso"), BuildIso("TESTDISC", SampleDisc()));
  WriteBytes(dir.Str("other.iso"), BuildIso("OTHER", SampleDisc()));
  TestImporter importer;
  const std::string library = dir.Str("library"), ready = platform::JoinPath(library, install::kPreparedFile);
  std::vector<std::string> said;
  const auto prepare = [&](const std::vector<install::PrepareDisc>& discs) {
    said.clear();
    return install::Prepare(library, {&importer}, discs, [&](const std::string& line) { said.push_back(line); });
  };
  CHECK(prepare({}) == 1 && prepare({{"any", dir.Str("library")}}) == 1 && !platform::PathExists(ready));  // nothing to play
  CHECK(prepare({{"testgame", dir.Str("other.iso")}}) == 1 && said[1].starts_with("wrong-input testgame ") && !platform::PathExists(ready));
  CHECK(prepare({{"testgame", dir.Str("disc.iso")}}) == 0 && said.back().starts_with("progress 1 ") && platform::PathExists(ready));
  const auto paths = install::InstallPaths::For(library, "testgame", "test-ntsc");
  CHECK(platform::PathExists(paths.manifest));
  CHECK(prepare({{"testgame", dir.Str("disc.iso")}}) == 0 && said.size() == 2 && said[1] == "progress 1 Already built");

  // A disc of whichever game, also beside the same one under its name.
  CHECK(prepare({{"any", dir.Str("other.iso")}}) == 1 && said[1].starts_with("wrong-input any "));
  CHECK(prepare({{"any", dir.Str("disc.iso")}}) == 0 && said.back() == "progress 1 Already built");
  // The library in place of a disc, and the player's image linked where the file is: it must come through whole.
  const auto before = ReadBytes(dir.Str("disc.iso"));
  platform::RemovePath(ready);
  std::filesystem::create_hard_link(dir.Str("disc.iso"), ready);
  CHECK(prepare({{"testgame", paths.root}}) == 0 && said.back() == "progress 1 Already built");
  platform::RemovePath(ready);
  std::filesystem::create_hard_link(dir.Str("disc.iso"), ready);
  CHECK(prepare({{"any", library}}) == 0 && ReadBytes(ready).size() < 100 && ReadBytes(dir.Str("disc.iso")) == before);
  // The same where the install's record belongs, of a game that isn't there.
  platform::RemovePath(paths.manifest);
  std::filesystem::create_hard_link(dir.Str("disc.iso"), paths.manifest);
  CHECK(prepare({{"testgame", dir.Str("disc.iso")}}) == 0 && ReadBytes(paths.manifest).size() < 1000 && ReadBytes(dir.Str("disc.iso")) == before);
  platform::RemovePath(paths.manifest);
  CHECK(prepare({{"testgame", paths.root}}) == 1);
  CHECK(prepare({{"testgame", dir.Str("disc.iso")}, {"any", dir.Str("disc.iso")}}) == 0 && platform::PathExists(paths.manifest));

  // A newer importer, and the player's image is gone.
  importer.version = 2, importer.changes = "new";
  CHECK(prepare({}) == 0 && ReadBytes(platform::JoinPath(paths.files, "SYSTEM.CNF")) == Bytes("new"));
  // The kept one was cleared as well: what there is can still be played.
  platform::RemovePath(paths.image);
  importer.version = 3;
  CHECK(prepare({}) == 0 && said.back() == "progress 1 Already built" && platform::PathExists(paths.manifest));
  // One that was stopped partway has no record, so it is made again.
  platform::RemovePath(paths.manifest);
  CHECK(prepare({{"testgame", dir.Str("disc.iso")}}) == 0 && platform::PathExists(paths.image) && platform::PathExists(paths.manifest));
}

// --- Install pipeline --------------------------------------------------------
SSX_TEST(InstallCopiesThenUnpacksThenRecords) {
  TempDir dir;
  const auto isoBytes = BuildIso("TESTDISC", SampleDisc());
  const std::string iso = dir.Str("source.iso");
  WriteBytes(iso, isoBytes);

  TestImporter importer;
  install::InstallJob job(MakeInstall(importer, dir, iso));
  job.RunNow();
  CHECK(job.Status().stage == install::JobStage::Done);

  const auto paths = install::InstallPaths::For(dir.Str("library"), "testgame", "test-ntsc");
  CHECK(ReadBytes(paths.image) == isoBytes);  // the kept working copy
  CHECK(!platform::PathExists(paths.imagePart));
  CHECK(!platform::PathExists(paths.filesPart));
  CHECK(ReadBytes(platform::JoinPath(paths.files, "DATA/LEVEL.BIN")) == SampleDisc()[2].data);
  CHECK(platform::PathExists(platform::JoinPath(paths.files, "DATA/EMPTY.DAT")));
  CHECK(ReadBytes(iso) == isoBytes);  // the source is only read

  Sha1 sha;
  sha.Update(isoBytes.data(), isoBytes.size());
  const auto result = job.Result();
  CHECK(result.has_value());
  if (result) {
    CHECK(result->imageSha1 == Sha1::ToHex(sha.Finish()));
    CHECK_EQ(result->importerVersion, 1);
    CHECK(!result->knownGoodDump);
  }

  install::Library library(dir.Str("library"));
  library.Scan({&importer});
  CHECK(library.Find("testgame") != nullptr);
}

SSX_TEST(KnownHashMarksTheDumpAsGood) {
  TempDir dir;
  const auto isoBytes = BuildIso("TESTDISC", SampleDisc());
  WriteBytes(dir.Str("source.iso"), isoBytes);
  Sha1 sha;
  sha.Update(isoBytes.data(), isoBytes.size());
  TestImporter importer;
  importer.versions_[0].sha1 = {Sha1::ToHex(sha.Finish())};
  install::InstallJob job(MakeInstall(importer, dir, dir.Str("source.iso")));
  job.RunNow();
  CHECK(job.Result() && job.Result()->knownGoodDump);
}

SSX_TEST(RebuildUsesTheKeptImageWithoutTheSource) {
  TempDir dir;
  WriteBytes(dir.Str("source.iso"), BuildIso("TESTDISC", SampleDisc()));
  TestImporter importer;
  {
    install::InstallJob job(MakeInstall(importer, dir, dir.Str("source.iso")));
    job.RunNow();
  }
  std::filesystem::remove(dir.path / "source.iso");  // the disc is gone
  const auto paths = install::InstallPaths::For(dir.Str("library"), "testgame", "test-ntsc");
  std::filesystem::remove(std::filesystem::path(paths.files) / "DATA" / "LEVEL.BIN");  // damage the install

  importer.version = 2;
  install::InstallRequest rebuild;
  rebuild.kind = install::JobKind::Rebuild;
  rebuild.importer = &importer;
  rebuild.version = importer.Versions()[0];
  rebuild.libraryRoot = dir.Str("library");
  install::InstallJob job(rebuild);
  job.RunNow();
  CHECK(job.Status().stage == install::JobStage::Done);
  CHECK(ReadBytes(platform::JoinPath(paths.files, "DATA/LEVEL.BIN")) == SampleDisc()[2].data);
  CHECK(job.Result() && job.Result()->importerVersion == 2);
  CHECK(job.Result() && job.Result()->sourceName == "test.iso");
}

SSX_TEST(RebuildKeepsFilesThatAreTheSame) {
  TempDir dir;
  WriteBytes(dir.Str("source.iso"), BuildIso("TESTDISC", SampleDisc()));
  TestImporter importer;
  importer.changes = "first";
  {
    install::InstallJob job(MakeInstall(importer, dir, dir.Str("source.iso")));
    job.RunNow();
    CHECK(job.Status().stage == install::JobStage::Done);
  }
  const auto paths = install::InstallPaths::For(dir.Str("library"), "testgame", "test-ntsc");
  const std::string level = platform::JoinPath(paths.files, "DATA/LEVEL.BIN"), boot = platform::JoinPath(paths.files, "SLUS_999.99");
  // Times of long ago show which files were written again.
  const auto age = [&](const std::string& path) { std::filesystem::last_write_time(path, std::filesystem::last_write_time(path) - std::chrono::hours(1)); };
  const auto rebuild = [&] {
    install::InstallRequest r = MakeInstall(importer, dir, {});
    r.kind = install::JobKind::Rebuild;
    install::InstallJob job(r);
    job.RunNow();
    CHECK(job.Status().stage == install::JobStage::Done);
    CHECK(ReadBytes(level) == SampleDisc()[2].data);
    CHECK(ReadBytes(boot) == SampleDisc()[1].data);
  };

  const auto levelBefore = platform::StampOf(level);
  WriteBytes(boot, Bytes("changed by the player"));
  age(boot);  // it is as long as it was, and may have been written in the same moment
  importer.changes = "second";
  rebuild();
  CHECK(platform::StampOf(level) == levelBefore);
  CHECK(ReadBytes(platform::JoinPath(paths.files, "SYSTEM.CNF")) == Bytes("second"));
  importer.changes.clear();  // what the importer changed before comes from the disc again
  rebuild();
  CHECK(ReadBytes(platform::JoinPath(paths.files, "SYSTEM.CNF")) == SampleDisc()[0].data);
  CHECK(platform::StampOf(level) == levelBefore);

  // Unpacked in another way, all of it is; so it is with a list that makes no sense.
  importer.unpackVersion = 2;
  rebuild();
  CHECK(platform::StampOf(level) != levelBefore);
  WriteBytes(paths.unpacked, Bytes("SSX Universe unpacked files 1\n-1 x\n\n99999999999999999999 1 ../../a"));
  age(level);
  const auto aged = platform::StampOf(level);
  rebuild();
  CHECK(platform::StampOf(level) != aged);
}

SSX_TEST(GamesWaitForTheirTurnToBeRebuilt) {
  TempDir dir;
  WriteBytes(dir.Str("source.iso"), BuildIso("TESTDISC", SampleDisc()));
  TestImporter games[3];
  const char* ids[] = {"one", "two", "three"};
  for (int i = 0; i < 3; ++i) {
    games[i].id = ids[i];
    install::InstallJob job(MakeInstall(games[i], dir, dir.Str("source.iso")));
    job.RunNow();
    if (i < 2) games[i].version = 2;
  }
  launcher::InstallController installs(dir.Str("library"), {&games[0], &games[1], &games[2]});
  installs.Start(false);
  std::vector<launcher::GameEntry> entries(3);
  for (int i = 0; i < 3; ++i) entries[i].id = ids[i];
  CHECK(installs.Working("one") && installs.Working("two") && !installs.Working("three"));
  for (int tries = 0; tries < 2000; ++tries) {
    const bool waits = installs.Working("two") && installs.BusyGameId() == "one" && !installs.CurrentStatus().Finished();
    installs.Update(entries);
    if (waits && installs.BusyGameId() == "one") CHECK(entries[1].state == launcher::InstallState::Queued);
    CHECK(entries[2].state == launcher::InstallState::Installed);
    if (!installs.Busy()) break;
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  for (int i = 0; i < 3; ++i) {
    CHECK(!installs.Working(ids[i]));
    CHECK(entries[i].state == launcher::InstallState::Installed);
  }
  CHECK_EQ(installs.InstalledVersion("two")->importerVersion, 2);
  // The files before are deleted once the games can be played, those of a launcher that was closed too soon as well.
  const std::string root = install::InstallPaths::For(dir.Str("library"), "one", "test-ntsc").root;
  const auto left = [&] { return std::ranges::count_if(platform::ListDirectory(root), [](const auto& e) { return e.name.find("old") != std::string::npos; }); };
  for (int tries = 0; tries < 2000 && left() > 0; ++tries) std::this_thread::sleep_for(std::chrono::milliseconds(5));
  CHECK_EQ(left(), 0);
  platform::CreateDirectories(platform::JoinPath(root, "files.old/DATA"));
  install::RemoveLeftovers(dir.Str("library"), {&games[0]}, std::atomic<bool>(true));  // told to stop
  CHECK_EQ(left(), 1);
  install::RemoveLeftovers(dir.Str("library"), {&games[0]}, std::atomic<bool>(false));
  CHECK_EQ(left(), 0);
  CHECK(platform::PathExists(platform::JoinPath(root, "files")));
}

// The game may be running in another copy of the launcher. Windows then doesn't let go of its files; others do.
SSX_TEST(RebuildWhileAFileIsInUseLosesNothing) {
  TempDir dir;
  WriteBytes(dir.Str("source.iso"), BuildIso("TESTDISC", SampleDisc()));
  TestImporter importer;
  {
    install::InstallJob job(MakeInstall(importer, dir, dir.Str("source.iso")));
    job.RunNow();
  }
  const auto paths = install::InstallPaths::For(dir.Str("library"), "testgame", "test-ntsc");
  size_t before = 0;
  for (const auto& e : std::filesystem::recursive_directory_iterator(paths.files)) before += e.is_regular_file() ? 1 : 0;
  importer.version = 2;
  install::InstallRequest rebuild;
  rebuild.kind = install::JobKind::Rebuild;
  rebuild.importer = &importer;
  rebuild.version = importer.Versions()[0];
  rebuild.libraryRoot = dir.Str("library");
  const auto check = [&] {
    size_t now = 0;
    for (const auto& e : std::filesystem::recursive_directory_iterator(paths.files)) now += e.is_regular_file() ? 1 : 0;
    CHECK_EQ(now, before);
    CHECK(ReadBytes(platform::JoinPath(paths.files, "DATA/LEVEL.BIN")) == SampleDisc()[2].data);
    CHECK(platform::PathExists(paths.manifest));
    CHECK(!platform::PathExists(paths.filesPart));
    CHECK(!platform::PathExists(paths.files + ".old"));
  };
  {
    std::ifstream playing(std::filesystem::path(paths.files) / "DATA" / "LEVEL.BIN", std::ios::binary);
    CHECK(playing.good());
    install::InstallJob job(rebuild);
    job.RunNow();
    check();
  }
  install::InstallJob job(rebuild);  // and once it is closed
  job.RunNow();
  CHECK(job.Status().stage == install::JobStage::Done);
  check();
}

SSX_TEST(FailedInstallLeavesNoPartialFilesOrRecord) {
  TempDir dir;
  TestImporter importer;
  install::InstallJob job(MakeInstall(importer, dir, dir.Str("missing.iso")));
  job.RunNow();
  CHECK(job.Status().stage == install::JobStage::Failed);
  CHECK(!job.Status().message.empty());
  const auto paths = install::InstallPaths::For(dir.Str("library"), "testgame", "test-ntsc");
  CHECK(!platform::PathExists(paths.manifest));
  CHECK(!platform::PathExists(paths.imagePart));
}

SSX_TEST(CancelledInstallStopsAndCleansUp) {
  TempDir dir;
  WriteBytes(dir.Str("source.iso"), BuildIso("TESTDISC", SampleDisc()));
  TestImporter importer;
  install::InstallJob job(MakeInstall(importer, dir, dir.Str("source.iso")));
  job.Cancel();  // cancelled before it starts copying
  job.RunNow();
  CHECK(job.Status().stage == install::JobStage::Cancelled);
  const auto paths = install::InstallPaths::For(dir.Str("library"), "testgame", "test-ntsc");
  CHECK(!platform::PathExists(paths.manifest));
  CHECK(!platform::PathExists(paths.imagePart));
}

SSX_TEST(ExtractRefusesUnsafeNames) {
  TempDir dir;
  auto files = SampleDisc();
  files.push_back({"", "C:EVIL", Bytes("x")});
  WriteBytes(dir.Str("bad.iso"), BuildIso("TESTDISC", files));
  vfs::IsoImage image;
  CHECK(image.Open(dir.Str("bad.iso")));
  std::atomic<bool> cancel{false};
  install::ImportContext ctx{image, dir.Str("out"), cancel, {}, {}};
  CHECK(!install::ExtractFiles(ctx));
  CHECK(!ctx.error.empty());
}

SSX_TEST(ManifestRoundTrips) {
  install::Manifest m;
  m.gameId = "ssx3";
  m.versionId = "ps2-ntsc-u";
  m.bootSerial = "SLUS_207.72";
  m.sourceName = "SSX 3 (NTSC).iso";
  m.imageSha1 = "0123456789abcdef0123456789abcdef01234567";
  m.imageSize = 3005415424ull;
  m.importerVersion = 3;
  m.knownGoodDump = true;
  const auto back = install::ParseManifest(install::SerializeManifest(m));
  CHECK(back.has_value() && *back == m);
  CHECK(!install::ParseManifest("game = \n").has_value());
}

SSX_TEST(RemoveInstallDeletesTheInstallButNotTheSource) {
  TempDir dir;
  const auto isoBytes = BuildIso("TESTDISC", SampleDisc());
  const std::string iso = dir.Str("source.iso");
  WriteBytes(iso, isoBytes);
  TestImporter importer;
  install::InstallJob job(MakeInstall(importer, dir, iso));
  job.RunNow();
  CHECK(job.Status().stage == install::JobStage::Done);

  install::Library library(dir.Str("library"));
  library.Scan({&importer});
  const auto versions = library.FindAll("testgame");
  CHECK_EQ(versions.size(), 1u);
  std::string error;
  CHECK(install::RemoveInstall(dir.Str("library"), versions[0], error));
  CHECK(error.empty());

  const auto paths = install::InstallPaths::For(dir.Str("library"), "testgame", "test-ntsc");
  CHECK(!platform::PathExists(paths.root));
  CHECK(!platform::PathExists(dir.Str("library/testgame")));  // the empty game folder goes too
  CHECK(platform::PathExists(dir.Str("library")));             // the library itself stays
  CHECK(ReadBytes(iso) == isoBytes);                           // the original is untouched
  library.Scan({&importer});
  CHECK(library.Find("testgame") == nullptr);
}

SSX_TEST(DiscsOfOtherConsolesSayWhatTheyAre) {
  TempDir dir;
  const std::string path = dir.Str("disc.iso");
  const auto put = [](std::vector<u8>& to, size_t at, std::string_view text, size_t step = 1) {
    for (size_t i = 0; i < text.size(); ++i) to[at + i * step] = static_cast<u8>(text[i]);
  };
  const auto word = [](std::vector<u8>& to, size_t at, u32 v) {
    for (size_t i = 0; i < 4; ++i) to[at + i] = static_cast<u8>(v >> (8 * i));
  };

  std::vector<u8> cube(4096);
  put(cube, 0, "GTSE99");
  put(cube, 0x20, "Test Game");
  word(cube, 0x1C, 0x3D9F33C2);  // C2339F3D, the other way round
  WriteBytes(path, cube);
  auto disc = install::ReadConsoleDisc(path);
  CHECK(disc && disc->console == install::Console::GameCube && disc->id == "GTSE99 v0" && disc->title == "Test Game");

  // The folder at the top has another file first, with the program after it.
  constexpr size_t kSector = 2048, kFolder = 33 * kSector, kProgram = 34 * kSector;
  std::vector<u8> box(36 * kSector);
  put(box, 32 * kSector, "MICROSOFT*XBOX*MEDIA");
  word(box, 32 * kSector + 0x14, 33);
  word(box, 32 * kSector + 0x18, 2048);
  box[kFolder + 2] = 8;  // what comes after it, in fours
  box[kFolder + 13] = 5;
  put(box, kFolder + 14, "a.big");
  word(box, kFolder + 32 + 4, 34);
  word(box, kFolder + 32 + 8, 2048);
  box[kFolder + 32 + 13] = 11;
  put(box, kFolder + 32 + 14, "Default.xbe");
  put(box, kProgram, "XBEH");
  word(box, kProgram + 0x104, 0x10000);
  word(box, kProgram + 0x118, 0x10200);
  word(box, kProgram + 0x200 + 8, 0x54530007);
  put(box, kProgram + 0x200 + 0x0C, "Test Game", 2);
  WriteBytes(path, box);
  disc = install::ReadConsoleDisc(path);
  CHECK(disc && disc->console == install::Console::Xbox && disc->id == "TS-007" && disc->title == "Test Game");
  {
    install::XboxImage files;
    std::vector<u8> program;
    CHECK(files.Open(path) && files.Files().size() == 2 && files.Find("A.BIG") && files.Find("default.xbe") && files.Read(*files.Find("default.xbe"), program) && program.size() == 2048 && program[0] == 'X');
  }

  // A damaged one is still one, without its name, and never read past its end.
  box[kFolder + 2] = 0xFE, box[kFolder + 3] = 0xFF;
  WriteBytes(path, box);
  disc = install::ReadConsoleDisc(path);
  CHECK(disc && disc->title.empty());
  box[kFolder + 2] = 8, box[kFolder + 3] = 0;
  word(box, kProgram + 0x118, 0xFFFFFFF0);
  WriteBytes(path, box);
  disc = install::ReadConsoleDisc(path);
  CHECK(disc && disc->title.empty());
  WriteBytes(path, Bytes("no disc at all"));
  CHECK(!install::ReadConsoleDisc(path));
}
