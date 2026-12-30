#pragma once

#include "ssx/host/host_api.h"
#include "ssx/platform/event.h"

#include <array>
#include <string>
#include <utility>
#include <vector>

namespace ssx::app {

// Controller state for a running game, built from the window's events: gamepads are players in the order they
// connected, and the keyboard is player 0 beside the first of them. Also notices the player asking to leave the game
// (Back and Start held together for a second).
class PadTracker {
public:
  void OnEvent(const platform::Event& event);
  void Update(float dt);

  // What the keyboard's keys, and the mouse's buttons and wheel, stand for: each a key and an input of a controller, by name: south, east, west, north, back,
  // start, left_shoulder, right_shoulder, left_trigger, right_trigger, up, down, left, right (the d-pad), and left_stick
  // and right_stick with _up, _down, _left or _right after them. Other names do nothing.
  void SetKeys(std::vector<std::pair<platform::Key, std::string>> keys) { bindings_ = std::move(keys); }

  // What of player `player`'s controller plays each input of a game's: pairs of the two. An input that isn't
  // named is played by itself. The controls on a touch screen show what they are, so they aren't changed.
  void SetPadBindings(int player, std::vector<std::pair<platform::PadInput, platform::PadInput>> played);

  // How much of their way controllers' sticks count for, 1 for as they are. Not the touch screen's, nor keys, which are all or nothing.
  void SetStickSensitivity(float sensitivity) { sensitivity_ = sensitivity; }

  // The gamepad of player `player`, or 0 when they have none.
  u32 GamepadOf(int player) const { return player >= 0 && static_cast<size_t>(player) < pads_.size() ? pads_[static_cast<size_t>(player)].id : 0; }

  // Player `player`'s controls; false when nobody is there.
  bool State(int player, SsxPadState& out) const;
  // All controllers at once and the keyboard, for somebody who plays with whichever is at hand: with player 1's buttons and
  // keys. Of a stick pushed on two of them, the one that is further out counts.
  SsxPadState Together() const;
  // Whether a button, a key or a button of the mouse that was pressed plays this input for player 1.
  bool Plays(const platform::Event& pressed, platform::PadInput input) const;
  bool LeaveRequested() const { return leave_; }

private:
  struct Pad {
    u32 id = 0;
    SsxPadState state{};
  };
  Pad* Find(u32 id);
  // The wheel has no way of being held: a notch is a short press of its own.
  struct Wheel {
    float turned = 0.0f;  // notches still to be played
    float left = 0.0f;    // of the press, or of the pause after it (seconds)
    bool down = false;
  };
  void Turn(Wheel& wheel, platform::Key key, float dt);
  void AddKeyboard(SsxPadState& state) const;
  SsxPadState Sticks(SsxPadState pad) const;
  static SsxPadState Bound(const SsxPadState& pad, const std::vector<std::pair<platform::PadInput, platform::PadInput>>& played);

  std::vector<Pad> pads_;
  std::array<bool, static_cast<size_t>(platform::Key::Count)> keys_{};
  Wheel wheelUp_, wheelDown_;
  std::vector<std::pair<platform::Key, std::string>> bindings_;
  std::array<std::vector<std::pair<platform::PadInput, platform::PadInput>>, 2> played_;  // of players 1 and 2; none while all are played by themselves
  float sensitivity_ = 1.0f;
  float comboHeld_ = 0.0f;
  bool leave_ = false;
};

}  // namespace ssx::app
