#include "ssx/games/tricky/options.h"

namespace ssx::games::tricky {

const std::vector<Option>& Options() {
  static const char* const kQuality = "Quality of Life";
  static const std::vector<Option> kOptions = {
      // Start at the title screen, past EA's logo and the introduction. Read as the front end starts.
      {"skip_intros", "Skip intro videos", false, {}, "", kQuality},
  };
  return kOptions;
}

}  // namespace ssx::games::tricky
