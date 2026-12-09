#include "ssx/games/ssx3/options.h"

namespace ssx::games::ssx3 {

const std::vector<Option>& Options() {
  static const std::vector<Option> kOptions = {
      // Go straight to the front end, past the publisher and studio videos.
      {"skip_intros", "Skip intro videos", false},
      // The developers' debug menu left in the game.
      {"debug_menu", "Enable debug menu", false},
  };
  return kOptions;
}

}  // namespace ssx::games::ssx3
