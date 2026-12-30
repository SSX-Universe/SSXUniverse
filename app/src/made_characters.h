#pragma once

#include "ssx/core/image.h"
#include "ssx/launcher/event_lobby_screen.h"

#include <string>
#include <vector>

namespace ssx::app {

// The characters that the player made (docs/plans/character-creator.md): a line of text for each, and what they look like for
// the lists, in a folder of their own.
class MadeCharacters {
public:
  struct Made {
    std::string id;      // "made/rider/<number>", which is never given to another one, as ghosts and records go by it
    std::string recipe;  // online::WriteRecipe
    std::string name;
    std::string picture;  // the file, in the folder; empty for none
  };
  explicit MadeCharacters(std::string folder);

  const std::vector<Made>& All() const { return all_; }
  const Made* Find(const std::string& id) const;
  // Adds one, or changes the one with that id; an empty id gets a new one. The id, or nothing if it can't be written.
  std::string Keep(Made made, const Image& picture);
  bool Remove(const std::string& id);
  std::vector<launcher::LobbyCharacter> ForLists() const;
  std::string PictureOf(const Made& made) const;  // the file's whole path; empty for none

private:
  bool Write() const;
  std::string folder_;
  std::vector<Made> all_;
};

}  // namespace ssx::app
