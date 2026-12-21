#pragma once

// The files of SSX 3's world as its own loader (game/world/, game/main/sectionman) asks for them: by name, as members of
// the install's DATA/WORLDS/BAM.BIG ("|data/worlds/bam.sdb"), through the game's file calls (FILE_load, STREAM_queuefile,
// ASYNCFILE_load and the rest, outside.h). The game read them from the disc a little at a time; here they are read at once,
// on the thread that asks.
//
// The copies trust what they read. So the index (bam.sdb) is checked when the world is opened, before anything of theirs
// sees it, and what is streamed in is unpacked only into the room there is for it. What the game reads beside the world
// (its effect textures, DATA/TEXTURES/*.SSH) is read from the install's files, and a shape file is only handed over once
// its container reads.
#include "ssx/core/types.h"
#include "ssx/games/common/ea_big.h"
#include "ssx/platform/file.h"

#include <string>
#include <string_view>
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

  // What the game's calls do (outside.h says what each is for).
  char* Load(std::string_view name, bool unpack);
  int Queue(std::string_view name, u32 offset, u32 endTag);
  void Cancel() { streaming_ = false; }
  u8* Next();
  bool Ended() const { return !streaming_ || ended_; }
  int LoadLater(std::string_view name);
  bool Release(int handle, void** data, int* size);
  // A file of the install beside the archive (its DATA folder), for what the game reads that isn't in it.
  bool ReadLoose(std::string_view name, std::vector<u8>& out) const;

private:
  const games::common::BigMember* Find(std::string_view name) const;
  bool Read(const games::common::BigMember& member, std::vector<u8>& out);

  platform::FileReader file_;
  std::string filesDir_;  // the install's files, which hold DATA/WORLDS/BAM.BIG
  std::vector<games::common::BigMember> members_;
  bool open_ = false;
  // The stream (one, as the game's world needs): a member, and where in it the next block is.
  u64 at_ = 0, end_ = 0;
  u32 endTag_ = 0;
  bool streaming_ = false, ended_ = false;
  std::vector<u8> block_;
  // What was asked for to be loaded later, which is there already.
  struct Later {
    char* data = nullptr;
    int size = 0;
  };
  std::unordered_map<int, Later> later_;
  int nextHandle_ = 1;
};

}  // namespace ssx::online::ssx3
