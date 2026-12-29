#pragma once

#include "ssx/core/types.h"

#include <atomic>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace ssx::platform {

// Waits for one answer that a page in the player's browser sends back to this program, as a sign-in does when it is through
// (docs/adr/0012-sign-in-and-profiles.md). It listens on 127.0.0.1 only, so nothing outside this machine can reach it, and does
// nothing else: it knows no files and reads only the address that is asked for.
class BrowserAnswer {
public:
  // On a port that the system picks. Null when it can't be.
  static std::unique_ptr<BrowserAnswer> Open();
  virtual ~BrowserAnswer() = default;

  virtual u16 Port() const = 0;
  // Until `take` accepts an answer, `seconds` are over (false), or `stop` is set (false). It gets what stands behind the '?' of
  // http://127.0.0.1:<port>/?..., which may be anybody's on this machine, and returns the page (HTML) that the browser is to show,
  // or nothing if that isn't the answer: browsers ask for more than they are told to. It blocks: never on the UI thread.
  using Take = std::function<std::optional<std::string>(std::string_view query)>;
  virtual bool Wait(double seconds, const std::atomic<bool>& stop, const Take& take) = 0;
};

}  // namespace ssx::platform
