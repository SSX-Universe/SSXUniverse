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
  p.touch.OnEvent(Touch(EventType::TouchDown, 1, 100.0f + 1650.0f, 932.0f));
  p.touch.OnEvent(Touch(EventType::TouchDown, 2, 400.0f, 700.0f));
  CHECK(p.touch.Shown());
  SsxPadState s = p.Now();
  CHECK_EQ(s.buttons, u32{SSX_PAD_SOUTH});
  CHECK(s.left_x == 0.0f && s.left_y == 0.0f);
  p.touch.OnEvent(Touch(EventType::TouchMove, 2, 700.0f, 400.0f));
  s = p.Now();
  CHECK(s.left_x > 0.65f && s.left_x < 0.75f && s.left_y < -0.65f && s.left_y > -0.75f);  // far away is still only all the way
  // Turning back answers at once, although the thumb is still far from where it started.
  p.touch.OnEvent(Touch(EventType::TouchMove, 2, 500.0f, 400.0f));
  CHECK(p.Now().left_x < 0.0f);
  // A thumb slides from the cross to the circle; the other hand's trigger is all or nothing.
  p.touch.OnEvent(Touch(EventType::TouchMove, 1, 100.0f + 1792.0f, 790.0f));
  p.touch.OnEvent(Touch(EventType::TouchDown, 3, 100.0f + 160.0f, 400.0f));
  s = p.Now();
  CHECK_EQ(s.buttons, u32{SSX_PAD_EAST});
  CHECK(s.left_trigger == 1.0f);
  // A menu opens: everything is let go, though the fingers are still down.
  s = p.Now(false);
  CHECK(s.buttons == 0 && s.left_x == 0.0f && s.left_trigger == 0.0f);
  for (u64 id : {1, 2, 3}) p.touch.OnEvent(Touch(EventType::TouchUp, id, 0.0f, 0.0f));
  CHECK_EQ(p.Now().buttons, 0u);
}

SSX_TEST(TouchControlsGiveWayToAController) {
  Player p;
  p.touch.OnEvent(Touch(EventType::TouchDown, 1, 1650.0f, 932.0f));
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
  CHECK(p.touch.Shown());
}
