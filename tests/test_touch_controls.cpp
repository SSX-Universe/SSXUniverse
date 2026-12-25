// The controller on the touch screen (app/src/touch_controls.h): what fingers do comes out as a controller's events.
#include "../app/src/pad_tracker.h"
#include "../app/src/touch_controls.h"
#include "test_framework.h"

using namespace ssx;
using platform::Event;
using platform::EventType;

namespace {

Event Touch(EventType type, u64 id, float x, float y) {
  Event e;
  e.type = type;
  e.touchId = id;
  e.x = x;
  e.y = y;
  return e;
}

// A game's side of it: the state after everything said so far.
struct Player {
  app::TouchControls touch;
  app::PadTracker pads;
  SsxPadState Now(bool listen = true) {
    std::vector<Event> events;
    touch.TakeEvents(events, listen);
    for (const Event& e : events) pads.OnEvent(e);
    SsxPadState state{};
    pads.State(0, state);
    return state;
  }
};

}  // namespace

SSX_TEST(TouchControlsPlayAsAController) {
  Player p;
  p.touch.SetPicture(Rect(100.0f, 0.0f, 1920.0f, 1080.0f));  // bars beside it: the controls are in the picture
  CHECK(!p.touch.Shown());
  // A thumb on the cross, another steering right and up from wherever it came down.
  p.touch.OnEvent(Touch(EventType::TouchDown, 1, 100.0f + 1685.0f, 948.0f));
  p.touch.OnEvent(Touch(EventType::TouchDown, 2, 600.0f, 850.0f));
  CHECK(p.touch.Shown());
  SsxPadState s = p.Now();
  CHECK_EQ(s.buttons, u32{SSX_PAD_SOUTH});
  CHECK(s.left_x == 0.0f && s.left_y == 0.0f);
  p.touch.OnEvent(Touch(EventType::TouchMove, 2, 900.0f, 550.0f));
  s = p.Now();
  CHECK(s.left_x > 0.65f && s.left_x < 0.75f && s.left_y < -0.65f && s.left_y > -0.75f);  // far away is still only all the way
  // Turning back answers at once, although the thumb is still far from where it started.
  p.touch.OnEvent(Touch(EventType::TouchMove, 2, 700.0f, 550.0f));
  CHECK(p.Now().left_x < 0.0f);
  // A thumb slides from the cross to the circle.
  p.touch.OnEvent(Touch(EventType::TouchMove, 1, 100.0f + 1813.0f, 820.0f));
  CHECK_EQ(p.Now().buttons, u32{SSX_PAD_EAST});
  // A menu opens: everything is let go, though the fingers are still down.
  s = p.Now(false);
  CHECK(s.buttons == 0 && s.left_x == 0.0f);
  for (u64 id : {1, 2}) p.touch.OnEvent(Touch(EventType::TouchUp, id, 0.0f, 0.0f));
  CHECK_EQ(p.Now().buttons, 0u);
}

// What a trick takes, with two thumbs: a spin with a flip on the d-pad, and every way of holding the shoulder buttons.
SSX_TEST(TouchControlsReachEveryTrick) {
  constexpr float kFaceX = 1685.0f, kGrabY = 440.0f;
  Player p;
  p.touch.OnEvent(Touch(EventType::TouchDown, 1, 225.0f - 80.0f, 600.0f - 80.0f));
  CHECK_EQ(p.Now().buttons, u32{SSX_PAD_LEFT | SSX_PAD_UP});
  p.touch.OnEvent(Touch(EventType::TouchMove, 1, 225.0f + 90.0f, 600.0f + 5.0f));
  CHECK_EQ(p.Now().buttons, u32{SSX_PAD_RIGHT});
  struct Way { Vec2 at; u32 bit; int trigger; };
  const Way ways[4] = {{{kFaceX - 84.0f, kGrabY + 62.0f}, SSX_PAD_LEFT_SHOULDER, 0}, {{kFaceX + 84.0f, kGrabY + 62.0f}, SSX_PAD_RIGHT_SHOULDER, 0},
                       {{kFaceX - 84.0f, kGrabY - 62.0f}, 0, 1}, {{kFaceX + 84.0f, kGrabY - 62.0f}, 0, 2}};
  const auto check = [&](u32 mask, bool square) {
    const SsxPadState s = p.Now();
    u32 buttons = SSX_PAD_RIGHT | (square ? u32{SSX_PAD_WEST} : 0u);
    for (int i = 0; i < 4; ++i) {
      if (mask & (1u << i)) buttons |= ways[i].bit;
    }
    CHECK_EQ(s.buttons, buttons);  // the spin goes on all the while
    CHECK_EQ(s.left_trigger, (mask & 4u) ? 1.0f : 0.0f);
    CHECK_EQ(s.right_trigger, (mask & 8u) ? 1.0f : 0.0f);
  };
  // Each two of the four with one thumb: down on one, slid to the other in small steps, straight across the middle too.
  for (int a = 0; a < 4; ++a) {
    for (int b = 0; b < 4; ++b) {
      if (a == b) continue;
      p.touch.OnEvent(Touch(EventType::TouchDown, 2, ways[a].at.x, ways[a].at.y));
      check(1u << a, false);
      for (int step = 1; step <= 20; ++step) {
        const float t = static_cast<float>(step) / 20.0f;
        p.touch.OnEvent(Touch(EventType::TouchMove, 2, ways[a].at.x + (ways[b].at.x - ways[a].at.x) * t, ways[a].at.y + (ways[b].at.y - ways[a].at.y) * t));
      }
      check(1u << a | 1u << b, false);
      // On to square, for the tweak: over the other buttons on the way, which don't count.
      p.touch.OnEvent(Touch(EventType::TouchMove, 2, kFaceX, 692.0f));
      check(1u << a | 1u << b, false);
      p.touch.OnEvent(Touch(EventType::TouchMove, 2, kFaceX - 128.0f, 820.0f));
      check(1u << a | 1u << b, true);
      p.touch.OnEvent(Touch(EventType::TouchUp, 2, 0.0f, 0.0f));
      check(0, false);
    }
  }
  // All four in one sweep round.
  p.touch.OnEvent(Touch(EventType::TouchDown, 2, ways[0].at.x, ways[0].at.y));
  for (int i : {2, 3, 1}) p.touch.OnEvent(Touch(EventType::TouchMove, 2, ways[i].at.x, ways[i].at.y));
  check(15u, false);
  p.touch.OnEvent(Touch(EventType::TouchUp, 2, 0.0f, 0.0f));
  // The right stick, for a board press, and its button.
  p.touch.OnEvent(Touch(EventType::TouchDown, 3, 1355.0f, 900.0f));
  p.touch.OnEvent(Touch(EventType::TouchMove, 3, 1355.0f, 700.0f));
  CHECK(p.Now().right_y == -1.0f && p.Now().right_x == 0.0f);
  p.touch.OnEvent(Touch(EventType::TouchDown, 4, 960.0f + 256.0f, 1036.0f));
  CHECK_EQ(p.Now().buttons, u32{SSX_PAD_RIGHT | SSX_PAD_RIGHT_STICK});
}

SSX_TEST(TouchControlsGiveWayToAController) {
  Player p;
  p.touch.OnEvent(Touch(EventType::TouchDown, 1, 1685.0f, 948.0f));
  CHECK_EQ(p.Now().buttons, u32{SSX_PAD_SOUTH});
  Event pad;
  pad.type = EventType::GamepadConnected;
  pad.gamepadId = 7;
  p.touch.OnEvent(pad);
  p.pads.OnEvent(pad);
  CHECK(!p.touch.Shown());
  CHECK_EQ(p.Now().buttons, 0u);
  CHECK_EQ(p.pads.GamepadOf(0), 7u);  // it is the first player's now, not a second one's
  pad.type = EventType::GamepadDisconnected;
  p.touch.OnEvent(pad);
  p.pads.OnEvent(pad);
  CHECK(p.touch.Shown());
  // Turned off while a button is held: it is let go.
  p.touch.OnEvent(Touch(EventType::TouchDown, 2, 1685.0f, 948.0f));
  CHECK_EQ(p.Now().buttons, u32{SSX_PAD_SOUTH});
  p.touch.SetEnabled(false);
  CHECK(!p.touch.Shown());
  CHECK_EQ(p.Now().buttons, 0u);
}
