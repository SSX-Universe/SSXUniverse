#pragma once

#include "ssx/core/image.h"
#include "ssx/core/types.h"

#include <atomic>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace ssx::launcher {

// The pictures of the mods that Download mods shows, which are downloaded from where each mod's author put them: only of those
// in view, and only while the page is open. They are kept in memory alone.
class ModPictures {
public:
  explicit ModPictures(bool thisMachine) : thisMachine_(thisMachine) {}  // also from this machine, without https (testing)
  ~ModPictures();
  ModPictures(const ModPictures&) = delete;
  ModPictures& operator=(const ModPictures&) = delete;

  enum class State { Loading, Here, Failed };
  struct Picture {
    u32 number = 0;  // another for each that is loaded
    State state = State::Loading;
    Image image;     // once it is here; whoever makes a texture of it may take it
    u64 asked = 0;   // the frame
  };
  // The picture at an address, which is asked for the first time. Good until Update. The latest asked for are loaded first.
  Picture& Of(const std::string& url);

  // Called every frame: takes over what has come, and lets go of the longest unseen once there are many.
  void Update();
  void Clear();                   // lets go of all
  std::vector<u32> TakeGone();    // the numbers of those let go of

  // A PNG as the page shows it, no larger than it needs.
  static bool Read(const std::vector<u8>& png, Image& out);

private:
  struct Wanted {
    std::string url;
    u32 number = 0;
    std::shared_ptr<std::atomic<bool>> stop;
  };
  struct Came {
    Wanted of;
    Image image;
  };
  void Work();

  const bool thisMachine_;
  // The caller's:
  std::unordered_map<std::string, Picture> pictures_;
  std::vector<u32> gone_;
  u64 frame_ = 0;
  u32 last_ = 0;
  std::shared_ptr<std::atomic<bool>> stop_ = std::make_shared<std::atomic<bool>>(false);  // of all asked for since the last Clear

  std::mutex mutex_;
  std::condition_variable wake_;
  bool quit_ = false;
  std::vector<Wanted> wanted_;
  std::vector<Came> came_;
  std::vector<std::thread> threads_;  // none before the first is asked for
};

}  // namespace ssx::launcher
