#pragma once

#include "ssx/launcher/leaderboard_screen.h"
#include "ssx/online/ghost.h"

#include <optional>
#include <string>
#include <vector>

namespace ssx::app {

// The ghosts that players hand each other as files. Those of others are the .ghost files in a folder of the user data, where
// the player can put them too; this player's own go into the folder Exported in there, to be sent on by whatever way they like.
class SharedGhosts {
public:
  struct Entry {
    std::string path;
    std::string player;  // as they call themselves; may be empty
    online::Ghost run;   // without its inputs and marks
  };
  explicit SharedGhosts(std::string folder) : folder_(std::move(folder)) {}

  static bool IsGhost(const std::string& path);  // by its name
  // Looks into the folder again. Whether it holds others than before.
  bool Refresh();
  const std::vector<Entry>& All() const { return entries_; }  // the best of each event first
  // Copies a file into the folder. Nothing (with `error`) if it isn't a ghost.
  std::optional<Entry> Add(const std::string& path, std::string* error);
  // Keeps what the server sent as the ghost of a run on its leaderboard, if it is that one's: its path, or nothing with `error`.
  // The file is a stranger's: its texts are never shown, only the name and day of the row. The oldest go when there are many.
  std::string AddFrom(const launcher::LeaderboardRun& row, const std::vector<u8>& file, std::string* error);
  const std::string& Folder() const { return folder_; }
  bool Has(const std::string& path) const;
  bool Remove(const std::string& path);  // only what is in the folder
  // Writes a ghost with the player's name into Exported, in a file called `name`. Its path; empty if it can't be written.
  std::string Export(const std::string& ghost, const std::string& name, const std::string& player) const;

private:
  std::string folder_;
  std::vector<std::pair<std::string, i64>> seen_;  // the folder's files: names, with sizes and times mixed in
  std::vector<Entry> entries_;
};

}  // namespace ssx::app
