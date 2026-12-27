#pragma once

// The sound library that the games' own sound systems play on (sndlib.h has its functions), over the online engine's stage.
// Only one is in use at a time: whoever calls into the copies puts theirs into `Now` first.
#include "ssx/audio/stage.h"
#include "ssx/core/types.h"

#include <memory>
#include <string>

namespace ssx::online::ea::snd {

class SoundLibrary {
public:
  // Which game's: its name, for the log, and the archives that "|name" is looked for in, the one with the banks first.
  struct Game {
    const char* name;
    const char* archives[3];
  };
  SoundLibrary(std::string filesDir, const Game& game);
  ~SoundLibrary();
  SoundLibrary(const SoundLibrary&) = delete;
  void operator=(const SoundLibrary&) = delete;

  bool Open(std::string* error);  // the game's archives
  void Reach(audio::Stage& stage);
  // The time goes on: what happens a hundred times a second.
  void Advance(float seconds);
  // What was asked for reaches the stage.
  void Flush();
  void Silence();  // everything, at once

  static SoundLibrary* Now;
  struct Inside;
  Inside& in() { return *in_; }

private:
  std::unique_ptr<Inside> in_;
};

}  // namespace ssx::online::ea::snd
