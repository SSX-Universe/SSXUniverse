// What goes to the other machines in a party of one of this machine's riders (RiderState::doing, heard and display), and what is
// taken from it there. All of it is checked: it comes from elsewhere.
#pragma once

#include "rider_word.h"
#include "ssx/core/types.h"
#include "ssx/online/style.h"

#include <deque>
#include <optional>
#include <vector>

namespace ssx::online::tricky {

class WordSender {
public:
  // A step of the rider, into what is sent of them.
  void Step(const RiderWord& word, RiderState& state);
  // Goes on with the numbers of the machine that had them before, by which the others know what is new.
  void GoOn(u16 next) { next_ = next; }

private:
  static constexpr int kSaidFor = 18;  // steps: word goes out every three, so that several may get lost
  struct Said {
    RiderWord::Call call;
    int age = 0;
  };
  std::deque<Said> said_;
  u16 next_ = 0;  // the number of the next call
};

class WordReceiver {
public:
  // What came with `state`, once for each step of `seconds`. What makes no sense changes nothing, and until a new display comes
  // what is on the last one goes on by itself.
  const RiderWord& Step(const RiderState& state, float seconds);
  u16 Next() const { return next_; }

private:
  bool Heard(std::span<const u8> data);
  bool Display(std::span<const u8> data);
  RiderWord word_;
  std::vector<u8> last_;
  bool knows_ = false;
  u16 next_ = 0;
};

// A punch (online::Blow).
struct Punch {
  float impulse = 0.0f;
  Vec3 way;
};
std::vector<u8> PackPunch(const Punch& punch);
std::optional<Punch> ReadPunch(std::span<const u8> data);

}  // namespace ssx::online::tricky
