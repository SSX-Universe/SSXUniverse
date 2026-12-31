#pragma once

#include "ssx/launcher/settings.h"
#include "ssx/platform/event.h"
#include "ssx/ui/context.h"

#include <array>
#include <unordered_map>
#include <vector>

namespace ssx::app {

enum class NavAction { Up, Down, Left, Right, Accept, Cancel, PickUp, Extra, PrevTab, NextTab };

// Turns platform events into the abstract per-frame input the UI consumes, using the
// player's control settings. A stand-in for the action-mapping layer (ROADMAP Phase 2).
class InputMapper {
public:
  void SetControls(const launcher::ControlSettings& controls) { controls_ = controls; }

  // Clears the single-frame edge flags. Call once at the start of each frame.
  void BeginFrame();
  void OnEvent(const platform::Event& event);
  // Navigation with the d-pad and the left stick, with key-repeat style timing.
  void Update(float dt);
  // Forgets what is held: for while somebody else gets the events, and with them those of letting go.
  void Release() { sticks_.clear(); }
  // Synthetic input, used for scripted screenshots and tests. Nav comes from the keyboard;
  // InjectJoin presses Start on a pretend further controller; InjectGuest presses a menu
  // button on one.
  void Inject(NavAction action);
  void InjectJoin(u32 guest = 0);  // the first pretend guest, or one after them
  void InjectGuest(NavAction action, u32 guest = 0);
  void InjectText(const std::string& text) { frame_.text += text; }  // as if typed
  void InjectKey(platform::Key key) { frame_.keyPressed = key; }
  void InjectWheel(float notches);  // + scrolls up
  void InjectMouse(Vec2 at, bool down);  // in the window's pixels
  static constexpr ui::InputSource kScriptedGuest = 100;

  // Devices that belong to one player now (splitscreen guests). Their menu presses go to
  // InputFrame::claimedNav instead of the shared nav flags.
  void SetClaimedSources(std::vector<ui::InputSource> sources) { claimed_ = std::move(sources); }

  const ui::InputFrame& Frame() const { return frame_; }
  static ui::InputSource PadSource(u32 gamepadId) { return gamepadId + 1; }

private:
  void Fire(NavAction action, ui::InputSource source, bool repeat = false);
  void PressPad(NavAction direction, ui::InputSource pad);
  // Whether it is the same press once more, from another device: Steam and the like can play keys for a controller's buttons,
  // or be a second controller beside it, and the launcher then hears of both, a moment apart.
  bool Doubled(NavAction action, ui::InputSource source);

  launcher::ControlSettings controls_;
  ui::InputFrame frame_;
  // The left stick and d-pad of each controller, so two players' never mix.
  struct Stick {
    float x = 0.0f;
    float y = 0.0f;
    int pad = -1;            // the d-pad's direction that is held, as a NavAction
    int heldDirection = -1;  // -1 none, else NavAction value
    float repeatTimer = 0.0f;
  };
  std::unordered_map<ui::InputSource, Stick> sticks_;
  // Each controller's axes that are pushed, by GamepadAxis, and which way.
  std::unordered_map<ui::InputSource, std::array<platform::PadInput, 8>> pushed_;
  std::vector<ui::InputSource> claimed_;
  double now_ = 0.0;  // the time of all updates
  struct Last {
    ui::InputSource source = ui::kKeyboardSource;
    double at = -1.0;
  };
  std::array<Last, 10> last_;  // by NavAction
};

}  // namespace ssx::app
