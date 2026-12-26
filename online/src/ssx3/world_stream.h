#pragma once

// The files of SSX 3's world as its own loader (game/world/, game/main/sectionman) asks for them: by name, as members of
// the install's DATA/WORLDS/BAM.BIG, or of the folder in its place ("|data/worlds/bam.sdb"), through the game's file calls (FILE_load, STREAM_queuefile,
// ASYNCFILE_load and the rest, outside.h). As the game had the disc read while it went on, a thread of its own reads what is
// streamed in, ahead of when it is asked for: a hard disk can take a tenth of a second over a read, which no step of a race
// may wait for. Only what can't go on without it waits (Hurry). FILE_load's are read at once, on the thread that asks.
//
// The copies trust what they read. So the index (bam.sdb) is checked when the world is opened, before anything of theirs
// sees it, and what is streamed in is unpacked only into the room there is for it. What the game reads beside the world
// (its effect textures, DATA/TEXTURES/*.SSH) is read from the install's files, and a shape file is only handed over once
// its container reads.
#include "ssx/core/types.h"
#include "ssx/games/common/ea_archive.h"

#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <vector>

namespace ssx::online::ssx3 {

class WorldStream {
public:
  WorldStream() = default;
  ~WorldStream();
  WorldStream(const WorldStream&) = delete;
  WorldStream& operator=(const WorldStream&) = delete;

  // Opens the archive and checks its index. Until it is closed (destroyed), it is the one the game's file calls read: only
  // one can be open at a time.
  bool Open(const std::string& bigPath, std::string* error);
  bool IsOpen() const { return open_; }
  // All of the stream (bam.ssb), when it is in memory already (WorldFile::Hold): then no race waits for the disk. Before Open.
  void Hold(std::shared_ptr<const std::vector<u8>> stream) { held_ = std::move(stream); }

  // What the game's calls do (outside.h says what each is for).
  char* Load(std::string_view name, bool unpack);
  int Queue(std::string_view name, u32 offset, u32 endTag);
  void Cancel();
  u8* Next();  // null while the next block isn't there yet, too
  bool Ended();
  // Whether whoever asks for what is streamed in waits until it has been read.
  void Hurry(bool on) { hurry_ = on; }
  int LoadLater(std::string_view name);
  bool Ready(int handle);  // whether what LoadLater was asked for has been read, or can't be
  bool Release(int handle, void** data, int* size);
  // A file of the install beside the archive (its DATA folder), for what the game reads that isn't in it.
  bool ReadLoose(std::string_view name, std::vector<u8>& out) const;

private:
  const games::common::EaArchive::File* Find(std::string_view name) const;

  games::common::EaArchive archive_;
  std::shared_ptr<const std::vector<u8>> held_;  // the stream's bytes, or null
  std::string filesDir_;  // the install's files, which hold DATA/WORLDS/BAM.BIG
  bool open_ = false;
  bool hurry_ = false;
  std::vector<u8> block_;  // the one handed out last

  // The thread that reads.
  void Work();
  bool ReadBlock(const games::common::EaArchive::File& stream, u32 endTag, std::vector<u8>& block, u64& at, bool& last);
  std::mutex reading_;  // whoever has it may use archive_, which is for one thread at a time
  std::mutex lock_;     // for all that follows; taken before nothing else
  std::condition_variable more_, done_;
  bool ends_ = false;
  // The stream (one, as the game's world needs): a member, where in it the next block to be read is, and those read ahead.
  static constexpr size_t kAhead = 32;  // blocks: the thread goes on once some have been taken
  const games::common::EaArchive::File* streamed_ = nullptr;
  u64 at_ = 0;
  u32 endTag_ = 0;
  u64 request_ = 0;                          // counts them, so that what was read for one given up is dropped
  bool streaming_ = false, readAll_ = false;  // whether there is one, and whether all of it has been read
  std::deque<std::vector<u8>> blocks_;
  // What was asked for to be loaded later.
  struct Later {
    const games::common::EaArchive::File* file = nullptr;
    std::vector<u8> bytes;
    bool ready = false;
  };
  std::unordered_map<int, Later> later_;
  std::deque<int> asked_;  // those of them still to be read
  int nextHandle_ = 1;
  std::thread worker_;  // last, as it uses the others
};

}  // namespace ssx::online::ssx3
