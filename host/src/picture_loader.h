#pragma once

// Reads the pictures of the player's mods on threads of its own, so that neither the game nor the picture waits for a large
// PNG: until one is there, the game's own is shown. All of them together stay within a share of the graphics memory, however
// large they are: each may have a part of what is left, and one that is larger is halved until it fits.
//
// It takes a PNG, or one that was packed ahead (ssx/core/packed_image.h): that needs a quarter of the memory and hardly any work.
#include "ssx/core/image.h"
#include "ssx/core/types.h"
#include "ssx/platform/file_part.h"

#include <condition_variable>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_set>
#include <vector>

namespace ssx::host {

struct PictureLayer {
  std::string path;
  bool whole = false;  // LayOver's
};

struct PictureRequest {
  u64 ticket = 0;             // names it from then on
  std::string path;            // empty: `own` instead
  float across = 1, down = 1;  // the part of the texture that it covers, from the top left; the rest repeats its edge
  float alpha = 1;            // what is solid becomes this
  u32 least = 0;              // the longer side of the game's own: it never gets smaller than that for want of memory
  std::vector<PictureLayer> layers = {};  // PNGs over it
  float brightness = 1;                   // what its colours are multiplied by, before the layers
  Image own = {};                         // the game's own, with the alpha as it is to be; only the part it covers
};

struct LoadedPicture {
  u64 ticket = 0;
  u32 width = 0, height = 0;
  u32 packedLevels = 0;     // 0: RGBA, one level; otherwise BC7, so many levels one after another
  std::vector<u8> pixels;  // empty: it can't be read
  u64 Memory() const;      // what it takes of the graphics card's
};

class PictureLoader {
public:
  PictureLoader(u64 memory, bool packed);  // for all pictures together, in bytes; and whether the device takes packed ones
  ~PictureLoader();
  PictureLoader(const PictureLoader&) = delete;
  PictureLoader& operator=(const PictureLoader&) = delete;

  void Ask(PictureRequest request);
  // It isn't needed any more, whether it is there yet or not.
  void Forget(u64 ticket, u64 memory);  // what it was taken with, or 0
  // Waits until all that was asked for is read, up to so many milliseconds.
  void Wait(int milliseconds);
  // The next one that is read. False if there is none.
  bool Take(LoadedPicture& out);

  static u64 Bytes(u32 width, u32 height, bool packed = false) { return u64{width} * height * (packed ? 1 : 4) * 4 / 3; }  // with its smaller levels

private:
  void Work();
  bool Read(platform::PartReader& file, PictureRequest& request, LoadedPicture& out);

  static constexpr size_t kMostWaiting = size_t{256} << 20;  // of those read and not yet taken, in main memory

  std::mutex mutex_;
  std::condition_variable work_, done_;
  std::deque<PictureRequest> asked_;
  std::deque<LoadedPicture> read_;
  std::unordered_set<u64> busy_, dropped_;  // being read; and those of them that nobody waits for now
  size_t waiting_ = 0;                      // bytes in read_
  u64 left_ = 0;
  const bool packed_;
  bool stop_ = false;
  std::vector<std::thread> threads_;
};

inline u64 LoadedPicture::Memory() const { return PictureLoader::Bytes(width, height, packedLevels > 0); }

}  // namespace ssx::host
