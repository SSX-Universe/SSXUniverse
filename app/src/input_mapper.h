#pragma once

#include "ssx/launcher/settings.h"
#include "ssx/platform/event.h"
#include "ssx/ui/context.h"

#include <unordered_map>
#include <vector>

namespace ssx::app {

enum class NavAction { Up, Down, Left, Right, Accept, Cancel };

// Turns platform events into the abstract per-frame input the UI consumes, using the
// player's control settings. A stand-in for the action-mapping layer (ROADMAP Phase 2).
class InputMapper {
public:
  void SetControls(const launcher::ControlSettings& controls) { controls_ = controls; }

  // Clears the single-frame edge flags. Call once at the start of each frame.
  void BeginFrame();
  void OnEvent(const platform::Event& event);
  // Left-stick navigation with key-repeat style timing.
  void Update(float dt);
  // Synthetic input, used for scripted screenshots and tests. Nav comes from the keyboard;
  // InjectJoin presses Start on a pretend second controller; InjectGuest presses a menu
  // button on it.
  void Inject(NavAction action);
  void InjectJoin();
  void InjectGuest(NavAction action);
  void InjectWheel(float notches);  // + scrolls up
  static constexpr ui::InputSource kScriptedGuest = 100;

  // Devices that belong to one player now (splitscreen guests). Their menu presses go to
  // InputFrame::claimedNav instead of the shared nav flags.
  void SetClaimedSources(std::vector<ui::InputSource> sources) { claimed_ = std::move(sources); }

  const ui::InputFrame& Frame() const { return frame_; }

private:
  void Fire(NavAction action, ui::InputSource source);
  static ui::InputSource PadSource(u32 gamepadId) { return gamepadId + 1; }

  launcher::ControlSettings controls_;
  ui::InputFrame frame_;
  // Left-stick state per controller, so two players' sticks never mix.
  struct Stick {
    float x = 0.0f;
    float y = 0.0f;
    int heldDirection = -1;  // -1 none, else NavAction value
    float repeatTimer = 0.0f;
  };
  std::unordered_map<ui::InputSource, Stick> sticks_;
  std::vector<ui::InputSource> claimed_;
};

}  // namespace ssx::app
