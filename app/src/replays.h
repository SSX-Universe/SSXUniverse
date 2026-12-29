#pragma once

#include "ssx/online/replay.h"

#include <string>
#include <vector>

namespace ssx::app {

// The replays of party races, as files in a folder of the saves. The last few stay there by themselves; those that the player
// keeps for good are in its folder Kept, and only go when they are removed.
class Replays {
public:
  static constexpr size_t kLast = 10;
  struct Entry {
    std::string path;
    bool kept = false;
    online::ReplayInfo info;
  };
  explicit Replays(std::string folder) : folder_(std::move(folder)) {}

  // Looks into the folders again. Whether they hold others than before.
  bool Refresh();
  const std::vector<Entry>& All() const { return entries_; }  // the latest first
  // A race that was just ridden; the oldest that isn't kept goes when there are more than kLast. False if it can't be written.
  bool Add(const online::Replay& replay);
  bool Keep(const std::string& path, bool on);  // for good, or among the last ones again
  bool Remove(const std::string& path);         // only what is listed

private:
  void DropOldest();
  std::string FolderOf(bool kept) const;
  std::string folder_;
  std::vector<std::string> seen_;
  std::vector<Entry> entries_;
};

}  // namespace ssx::app
