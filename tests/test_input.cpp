// What the app makes of the window's events: menu presses (app/src/input_mapper.h) and a game's controls (pad_tracker.h).
#include "../app/src/input_mapper.h"
#include "../app/src/pad_owners.h"
#include "../app/src/pad_tracker.h"
#include "test_framework.h"

using namespace ssx;
using platform::Event;
using platform::EventType;
using platform::GamepadButton;
using platform::Key;
using platform::MouseButton;

namespace {

Event Pad(EventType type, GamepadButton button) {
  Event e;
  e.type = type;
  e.gamepadId = 3;
  e.gamepadButton = button;
  return e;
}

Event Mouse(EventType type, MouseButton button, bool fromTouch = false) {
  Event e;
  e.type = type;
  e.mouseButton = button;
  e.fromTouch = fromTouch;
  return e;
}

Event Wheel(float notches) {
  Event e;
  e.type = EventType::MouseWheel;
  e.y = notches;
  return e;
}

u32 Buttons(const app::PadTracker& pads) {
  SsxPadState state{};
  pads.State(0, state);
  return state.buttons;
}

}  // namespace

SSX_TEST(HoldingTheDPadRepeatsInMenus) {
  app::InputMapper input;
  constexpr float kFrame = 1.0f / 60.0f;
  int presses = 0, repeats = 0;
  const auto frame = [&] {
    input.Update(kFrame);
    if (input.Frame().navDown) ++presses, repeats += input.Frame().navRepeat ? 1 : 0;
  };
  input.BeginFrame();
  input.OnEvent(Pad(EventType::GamepadButtonDown, GamepadButton::DPadDown));
  frame();
  CHECK_EQ(presses, 1);
  CHECK_EQ(repeats, 0);
  for (int i = 0; i < 60; ++i) input.BeginFrame(), frame();
  CHECK(presses >= 5 && presses <= 7);  // after 0.4 s, then every 0.12
  CHECK_EQ(repeats, presses - 1);
  const int before = presses;
  input.BeginFrame();
  input.OnEvent(Pad(EventType::GamepadButtonUp, GamepadButton::DPadDown));
  frame();
  for (int i = 0; i < 60; ++i) input.BeginFrame(), frame();
  CHECK_EQ(presses, before);
  // Held as a game starts, which gets the event of letting go.
  input.OnEvent(Pad(EventType::GamepadButtonDown, GamepadButton::DPadDown));
  input.Release();
  presses = 0;
  for (int i = 0; i < 60; ++i) input.BeginFrame(), frame();
  CHECK_EQ(presses, 0);
}

SSX_TEST(OnePushIsOnePressInMenus) {
  app::InputMapper input;
  int presses = 0;
  const auto frame = [&](const std::vector<Event>& events) {
    input.BeginFrame();
    for (const Event& e : events) input.OnEvent(e);
    input.Update(1.0f / 60.0f);
    if (input.Frame().navDown) ++presses;
  };
  const auto stick = [](float value) {
    Event e;
    e.type = EventType::GamepadAxisMotion;
    e.gamepadId = 3;
    e.gamepadAxis = platform::GamepadAxis::LeftY;
    e.axisValue = value;
    return e;
  };
  for (const float value : {0.62f, 0.58f, 0.63f, 0.5f, 0.61f, 0.1f}) frame({stick(value)});  // unsteady, near where a push begins
  CHECK_EQ(presses, 1);
  for (int i = 0; i < 10; ++i) frame({});
  frame({stick(0.7f)});
  CHECK_EQ(presses, 2);
  frame({stick(0.0f)});
  // A key played for the d-pad, a frame after it and a frame before.
  Event key;
  key.type = EventType::KeyDown;
  key.key = Key::Down;
  for (int i = 0; i < 10; ++i) frame({});
  frame({Pad(EventType::GamepadButtonDown, GamepadButton::DPadDown)}), frame({key}), frame({Pad(EventType::GamepadButtonUp, GamepadButton::DPadDown)});
  CHECK_EQ(presses, 3);
  for (int i = 0; i < 10; ++i) frame({});
  frame({key}), frame({Pad(EventType::GamepadButtonDown, GamepadButton::DPadDown)}), frame({Pad(EventType::GamepadButtonUp, GamepadButton::DPadDown)});
  CHECK_EQ(presses, 4);
  frame({key}), frame({key});  // the keyboard alone, however fast
  CHECK_EQ(presses, 6);
  // One controller that is there twice.
  for (int i = 0; i < 10; ++i) frame({});
  Event twin = Pad(EventType::GamepadButtonDown, GamepadButton::DPadDown);
  twin.gamepadId += 1;
  frame({Pad(EventType::GamepadButtonDown, GamepadButton::DPadDown), twin});
  for (int i = 0; i < 40; ++i) frame({});
  CHECK(presses >= 8 && presses <= 10);  // held, it repeats as one does
}

SSX_TEST(ShoulderButtonsAreTheHostsAlone) {
  app::InputMapper input;
  input.BeginFrame();
  input.OnEvent(Pad(EventType::GamepadButtonDown, GamepadButton::RightShoulder));
  CHECK(input.Frame().navNextTab);
  CHECK(!input.Frame().navPrevTab);
  input.SetClaimedSources({4});  // that controller, a guest's
  input.BeginFrame();
  input.OnEvent(Pad(EventType::GamepadButtonDown, GamepadButton::LeftShoulder));
  CHECK(!input.Frame().navPrevTab);
  CHECK(input.Frame().claimedNav.empty());
}

SSX_TEST(MouseButtonsAndWheelPlayAGame) {
  app::PadTracker pads;
  pads.SetKeys({{Key::MouseLeft, "south"}, {Key::Mouse4, "west"}, {Key::WheelUp, "up"}, {Key::WheelDown, "down"}});
  pads.OnEvent(Mouse(EventType::MouseButtonDown, MouseButton::Left));
  pads.OnEvent(Mouse(EventType::MouseButtonDown, MouseButton::Side1));
  CHECK_EQ(Buttons(pads), static_cast<u32>(SSX_PAD_SOUTH | SSX_PAD_WEST));
  pads.OnEvent(Mouse(EventType::MouseButtonUp, MouseButton::Left));
  pads.OnEvent(Mouse(EventType::MouseButtonUp, MouseButton::Side1));
  CHECK_EQ(Buttons(pads), 0u);
  pads.OnEvent(Mouse(EventType::MouseButtonDown, MouseButton::Left, true));  // a finger, which has the touch controls
  CHECK_EQ(Buttons(pads), 0u);

  // Two notches are two presses with a pause between them, however long a frame takes.
  for (const float dt : {1.0f / 240.0f, 1.0f / 60.0f, 0.1f}) {
    pads.OnEvent(Wheel(2.0f));
    int presses = 0, frames = 0;
    bool was = false;
    for (float t = 0.0f; t < 1.0f; t += dt) {
      pads.Update(dt);
      const u32 buttons = Buttons(pads);
      CHECK((buttons & SSX_PAD_DOWN) == 0);
      const bool now = (buttons & SSX_PAD_UP) != 0;
      if (now && !was) ++presses;
      frames += now ? 1 : 0;
      was = now;
    }
    CHECK_EQ(presses, 2);
    CHECK(frames >= 2);
    CHECK(!was);
  }
  pads.OnEvent(Wheel(-0.5f));  // a wheel that turns by parts of a notch
  pads.Update(0.01f);
  CHECK_EQ(Buttons(pads), 0u);
  pads.OnEvent(Wheel(-0.5f));
  pads.Update(0.01f);
  CHECK_EQ(Buttons(pads), static_cast<u32>(SSX_PAD_DOWN));
}

// As SSX Online reads them.
SSX_TEST(AllControllersPlayTogether) {
  using platform::PadInput;
  app::PadTracker pads;
  pads.SetKeys({{Key::X, "south"}, {Key::MouseLeft, "west"}});
  pads.SetPadBindings(0, {{PadInput::West, PadInput::South}, {PadInput::South, PadInput::West}, {PadInput::East, PadInput::East}});
  Event one = Pad(EventType::GamepadButtonDown, GamepadButton::West), other = Pad(EventType::GamepadButtonDown, GamepadButton::DPadUp);
  one.gamepadId = 5, other.gamepadId = 9;
  CHECK(pads.Plays(one, PadInput::South) && !pads.Plays(one, PadInput::West) && pads.Plays(other, PadInput::Up));
  pads.OnEvent(one);
  pads.OnEvent(other);
  CHECK_EQ(pads.Together().buttons, static_cast<u32>(SSX_PAD_SOUTH | SSX_PAD_UP));
  const Event click = Mouse(EventType::MouseButtonDown, MouseButton::Left);
  CHECK(pads.Plays(click, PadInput::West) && !pads.Plays(click, PadInput::South));
  pads.OnEvent(click);
  CHECK_EQ(pads.Together().buttons, static_cast<u32>(SSX_PAD_SOUTH | SSX_PAD_UP | SSX_PAD_WEST));
}

SSX_TEST(AControllersButtonsCanBeMoved) {
  using platform::GamepadAxis;
  using platform::PadInput;
  app::PadTracker pads;
  const auto axis = [&](GamepadAxis which, float value) {
    Event e;
    e.type = EventType::GamepadAxisMotion;
    e.gamepadId = 3;
    e.gamepadAxis = which;
    e.axisValue = value;
    pads.OnEvent(e);
  };
  const auto state = [&] {
    SsxPadState s{};
    pads.State(0, s);
    return s;
  };
  // South and the left trigger swapped, and the d-pad's left on the stick's, which is left with nothing but its right.
  pads.SetPadBindings(0, {{PadInput::LeftTrigger, PadInput::South}, {PadInput::South, PadInput::LeftTrigger},
                       {PadInput::LeftStickLeft, PadInput::Left}, {PadInput::LeftStickRight, PadInput::LeftStickRight}, {PadInput::East, PadInput::East}});
  pads.OnEvent(Pad(EventType::GamepadButtonDown, GamepadButton::South));
  CHECK_EQ(state().buttons, 0u);
  CHECK_EQ(state().left_trigger, 1.0f);
  pads.OnEvent(Pad(EventType::GamepadButtonUp, GamepadButton::South));
  axis(GamepadAxis::LeftTrigger, 0.8f);
  CHECK_EQ(state().buttons, static_cast<u32>(SSX_PAD_SOUTH));
  CHECK_EQ(state().left_trigger, 0.0f);
  axis(GamepadAxis::LeftTrigger, 0.0f);
  axis(GamepadAxis::LeftX, -0.9f);
  CHECK_EQ(state().buttons, static_cast<u32>(SSX_PAD_LEFT));
  pads.SetStickSensitivity(2.0f);
  axis(GamepadAxis::LeftY, -0.25f);
  CHECK(state().left_y == -0.5f && pads.Together().left_y == -0.5f);
  axis(GamepadAxis::LeftY, -0.75f);
  CHECK_EQ(state().left_y, -1.0f);
  axis(GamepadAxis::LeftY, 0.0f);
  pads.SetStickSensitivity(1.0f);
  CHECK_EQ(state().left_x, 0.0f);
  axis(GamepadAxis::LeftX, 0.3f);  // as far as it is pushed
  CHECK_EQ(state().left_x, 0.3f);
  axis(GamepadAxis::LeftX, 0.0f);
  pads.OnEvent(Pad(EventType::GamepadButtonDown, GamepadButton::North));  // nothing was said of it
  pads.OnEvent(Pad(EventType::GamepadButtonDown, GamepadButton::East));
  CHECK_EQ(state().buttons, static_cast<u32>(SSX_PAD_NORTH | SSX_PAD_EAST));

  // What is pressed to choose one, once for each push of a stick.
  app::InputMapper input;
  const auto push = [&](float value) {
    Event e;
    e.type = EventType::GamepadAxisMotion;
    e.gamepadId = 3;
    e.gamepadAxis = GamepadAxis::RightY;
    e.axisValue = value;
    input.BeginFrame();
    input.OnEvent(e);
    return input.Frame().padPressed;
  };
  CHECK(push(0.5f) == PadInput::Unknown);
  CHECK(push(0.9f) == PadInput::RightStickDown);
  CHECK(push(1.0f) == PadInput::Unknown);
  CHECK(push(0.0f) == PadInput::Unknown);
  CHECK(push(-1.0f) == PadInput::RightStickUp);
}

SSX_TEST(AControllerThatComesBackIsItsGuests) {
  using platform::EventType;
  app::PadOwners owners;
  owners.AddGuest(11);
  owners.AddGuest(12);
  const auto of = [&](EventType type, u32 pad) {
    platform::Event e;
    e.type = type;
    e.gamepadId = pad;
    return owners.Of(e);
  };
  CHECK(of(EventType::GamepadButtonDown, 10) == 0 && of(EventType::GamepadButtonDown, 11) == 1 && of(EventType::GamepadButtonDown, 12) == 2);
  CHECK(of(EventType::GamepadConnected, 20) == 0);  // nobody waits for one
  CHECK(of(EventType::GamepadDisconnected, 12) == 2 && of(EventType::GamepadDisconnected, 11) == 1 && owners.Guest(0) == 0);
  CHECK(of(EventType::GamepadConnected, 13) == 2 && of(EventType::GamepadConnected, 14) == 1);  // the longest without first
  CHECK(of(EventType::GamepadButtonDown, 13) == 2 && owners.Guest(0) == 14);
  // The first player's own coming back stays theirs, unless they play on with another.
  CHECK(of(EventType::GamepadDisconnected, 10) == 0 && of(EventType::GamepadDisconnected, 14) == 1);
  CHECK(of(EventType::GamepadConnected, 15) == 0 && of(EventType::GamepadConnected, 16) == 1);
}
