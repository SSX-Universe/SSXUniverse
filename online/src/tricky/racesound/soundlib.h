#pragma once

// The sound library that the copies in this folder play on (soundworld.h has its functions), over the online engine's stage.
// Only one is in use at a time: whoever calls into the copies puts theirs into `Now` first.
#include "ssx/audio/stage.h"
#include "ssx/core/types.h"

#include <memory>
#include <string>

namespace ssx::online::tricky::sound {

class SoundLibrary {
public:
  explicit SoundLibrary(std::string filesDir);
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

}  // namespace ssx::online::tricky::sound
