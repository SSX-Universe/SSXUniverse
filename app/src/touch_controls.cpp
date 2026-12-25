#include "touch_controls.h"

#include <algorithm>
#include <cmath>
#include <tuple>

namespace ssx::app {
namespace {

using platform::Event;
using platform::EventType;
using platform::GamepadAxis;
using platform::GamepadButton;

constexpr float kStickReach = 120.0f;  // how far the thumb moves for the whole way
constexpr float kStickRest = 0.12f;    // less than this of it is no steering
constexpr float kPadReach = 150.0f, kPadRest = 34.0f;  // the d-pad's outside, and its middle, which is no direction
constexpr float kSlack = 30.0f;        // a thumb's inaccuracy
constexpr Vec2 kStickHome{480.0f, 880.0f}, kPadCentre{225.0f, 600.0f};
constexpr Vec2 RightHome(float width) { return {width - 565.0f, 900.0f}; }

float Length(Vec2 v) { return std::sqrt(v.x * v.x + v.y * v.y); }

}  // namespace

// The right hand's controls hang on the picture's right edge and the left hand's on its left, whatever its shape.
TouchControls::Shape TouchControls::ShapeOf(Control control, float width) {
  constexpr Vec2 kRound{74.0f, 74.0f}, kCell{84.0f, 62.0f}, kSmall{56.0f, 30.0f};
  const Vec2 face{width - 235.0f, 820.0f}, grab{width - 235.0f, 440.0f};
  constexpr float kApart = 128.0f, kRow = 1036.0f, kStep = 128.0f;
  switch (control) {
    case South: return {{face.x, face.y + kApart}, kRound};
    case North: return {{face.x, face.y - kApart}, kRound};
    case West: return {{face.x - kApart, face.y}, kRound};
    case East: return {{face.x + kApart, face.y}, kRound};
    // Side by side as on the controller's back, without a gap: a thumb between two of them is on its way to the other.
    case L2: return {{grab.x - kCell.x, grab.y - kCell.y}, kCell};
    case R2: return {{grab.x + kCell.x, grab.y - kCell.y}, kCell};
    case L1: return {{grab.x - kCell.x, grab.y + kCell.y}, kCell};
    case R1: return {{grab.x + kCell.x, grab.y + kCell.y}, kCell};
    case L3: return {{width * 0.5f - kStep * 2.0f, kRow}, kSmall};
    case Select: return {{width * 0.5f - kStep, kRow}, kSmall};
    case Menu: return {{width * 0.5f, kRow}, kSmall};
    case Start: return {{width * 0.5f + kStep, kRow}, kSmall};
    case R3: return {{width * 0.5f + kStep * 2.0f, kRow}, kSmall};
    default: return {};
  }
}

Vec2 TouchControls::Units(const Event& e) const {
  const float scale = picture_.h > 0.0f ? 1080.0f / picture_.h : 1.0f;
  return {(e.x - picture_.x) * scale, (e.y - picture_.y) * scale};
}

std::optional<TouchControls::Control> TouchControls::ControlAt(Vec2 at, Control from, Control to, float slack) const {
  std::optional<Control> found;
  float nearest = slack;
  for (int i = from; i <= to; ++i) {
    const Shape s = ShapeOf(static_cast<Control>(i), Width());
    const Vec2 d{std::fabs(at.x - s.centre.x), std::fabs(at.y - s.centre.y)};
    const float gap = s.half.x == s.half.y ? Length(d) - s.half.x : std::max(d.x - s.half.x, d.y - s.half.y);
    if (gap < nearest) {
      nearest = gap;
      found = static_cast<Control>(i);
    }
  }
  return found;
}

// A stick's push, -1..1. Its middle comes along when the thumb goes further than it reaches, so that turning back
// answers at once.
Vec2 TouchControls::Push(Finger& f) {
  Vec2 way{f.at.x - f.from.x, f.at.y - f.from.y};
  const float far = Length(way);
  if (far > kStickReach) {
    const float back = (far - kStickReach) / far;
    f.from = {f.from.x + way.x * back, f.from.y + way.y * back};
    way = {f.at.x - f.from.x, f.at.y - f.from.y};
  }
  const float part = std::min(far / kStickReach, 1.0f);
  if (part <= kStickRest) return {};
  const float much = (part - kStickRest) / (1.0f - kStickRest) / std::max(Length(way), 1.0f);
  return {way.x * much, way.y * much};
}

// A finger on the shoulder buttons: what it is over now joins what it holds. A new one has to be entered by a little,
// so that a thumb resting on a border doesn't take both.
void TouchControls::Slide(Finger& f) const {
  if (const auto grab = ControlAt(f.at, L1, R2, f.grabs ? -14.0f : kSlack)) f.grabs |= 1u << *grab;
  if (ControlAt(f.at, West, West, 0.0f)) f.grabs |= 1u << West;
}

void TouchControls::OnEvent(const Event& e) {
  const auto finger = std::find_if(fingers_.begin(), fingers_.end(), [&](const Finger& f) { return f.id == e.touchId; });
  switch (e.type) {
    case EventType::GamepadConnected: ++controllers_; break;
    case EventType::GamepadDisconnected: controllers_ = std::max(0, controllers_ - 1); break;
    case EventType::TouchDown: {
      touched_ = true;
      if (finger != fingers_.end()) fingers_.erase(finger);
      Finger f{e.touchId, Units(e), Units(e), Use::Nothing, 0};
      const auto taken = [&](Use use) { return std::any_of(fingers_.begin(), fingers_.end(), [&](const Finger& other) { return other.use == use; }); };
      const Vec2 right = RightHome(Width());
      if (ControlAt(f.at, L1, R2, kSlack)) {
        f.use = Use::Grab;
        Slide(f);
      } else if (ControlAt(f.at, South, North, kSlack) || ControlAt(f.at, Start, R3, kSlack)) {
        f.use = Use::Button;
      } else if (Length({f.at.x - kPadCentre.x, f.at.y - kPadCentre.y}) < kPadReach + kSlack) {
        f.use = Use::DPad;
      } else if (Length({f.at.x - right.x, f.at.y - right.y}) < kStickReach + kSlack) {
        if (!taken(Use::RightStick)) f.use = Use::RightStick;
      } else if (f.at.x < Width() * 0.42f && !taken(Use::LeftStick)) {
        f.use = Use::LeftStick;  // wherever the thumb comes down
      }
      fingers_.push_back(f);
      break;
    }
    case EventType::TouchMove:
      if (finger != fingers_.end()) {
        finger->at = Units(e);
        if (finger->use == Use::Grab) Slide(*finger);
      }
      break;
    case EventType::TouchUp:
      if (finger != fingers_.end()) fingers_.erase(finger);
      break;
    default: break;
  }
}

void TouchControls::TakeEvents(std::vector<Event>& out, bool listen) {
  const bool shown = Shown();
  bool held[kControls] = {};
  Vec2 leftStick, rightStick;
  if (shown && listen) {
    for (Finger& f : fingers_) {
      switch (f.use) {
        case Use::LeftStick: leftStick = Push(f); break;
        case Use::RightStick: rightStick = Push(f); break;
        case Use::DPad: {
          // Eight ways: between two of them is both, for a spin with a flip.
          const Vec2 way{f.at.x - kPadCentre.x, f.at.y - kPadCentre.y};
          const float far = Length(way);
          if (far < kPadRest) break;
          constexpr float kHalfWay = 0.3827f;  // the sine of 22.5 degrees
          if (way.y < -far * kHalfWay) held[Up] = true;
          if (way.y > far * kHalfWay) held[Down] = true;
          if (way.x < -far * kHalfWay) held[Left] = true;
          if (way.x > far * kHalfWay) held[Right] = true;
          break;
        }
        case Use::Grab:
          for (int i = 0; i < kControls; ++i) held[i] = held[i] || (f.grabs & (1u << i)) != 0;
          break;
        case Use::Button:  // the one it is on now: a thumb can slide from one to the next
          if (const auto face = ControlAt(f.at, South, North, kSlack)) held[*face] = true;
          else if (const auto small = ControlAt(f.at, Start, R3, kSlack)) held[*small] = true;
          break;
        case Use::Nothing: break;
      }
    }
  }

  static constexpr GamepadButton kButtons[kControls] = {
      GamepadButton::South, GamepadButton::East, GamepadButton::West, GamepadButton::North,
      GamepadButton::LeftShoulder, GamepadButton::RightShoulder, GamepadButton::Unknown, GamepadButton::Unknown,
      GamepadButton::Start, GamepadButton::Back, GamepadButton::Guide, GamepadButton::LeftStick, GamepadButton::RightStick,
      GamepadButton::DPadUp, GamepadButton::DPadDown, GamepadButton::DPadLeft, GamepadButton::DPadRight};
  const auto axis = [&](GamepadAxis which, float value) {
    Event e;
    e.type = EventType::GamepadAxisMotion;
    e.gamepadId = kGamepadId;
    e.gamepadAxis = which;
    e.axisValue = value;
    out.push_back(e);
  };
  for (int i = 0; i < kControls; ++i) {
    if (held[i] == held_[i]) continue;
    held_[i] = held[i];
    if (i == L2 || i == R2) {
      axis(i == L2 ? GamepadAxis::LeftTrigger : GamepadAxis::RightTrigger, held[i] ? 1.0f : 0.0f);
      continue;
    }
    Event e;
    e.type = held[i] ? EventType::GamepadButtonDown : EventType::GamepadButtonUp;
    e.gamepadId = kGamepadId;
    e.gamepadButton = kButtons[i];
    out.push_back(e);
  }
  if (leftStick.x != leftStick_.x) axis(GamepadAxis::LeftX, leftStick.x);
  if (leftStick.y != leftStick_.y) axis(GamepadAxis::LeftY, leftStick.y);
  if (rightStick.x != rightStick_.x) axis(GamepadAxis::RightX, rightStick.x);
  if (rightStick.y != rightStick_.y) axis(GamepadAxis::RightY, rightStick.y);
  leftStick_ = leftStick;
  rightStick_ = rightStick;

  if (wasShown_ && !shown) {  // a real controller takes the player over
    Event e;
    e.type = EventType::GamepadDisconnected;
    e.gamepadId = kGamepadId;
    out.push_back(e);
  }
  wasShown_ = shown;
}

void TouchControls::Reset() {
  fingers_.clear();
  std::fill(std::begin(held_), std::end(held_), false);
  leftStick_ = rightStick_ = {};
  wasShown_ = false;
}

void TouchControls::Draw(render::Canvas& canvas, render::FontId font, Vec2 size) const {
  if (!Shown() || size.y <= 0.0f) return;
  const float s = size.y / 1080.0f, width = size.x / s;
  const auto at = [&](Vec2 v) { return Vec2(v.x * s, v.y * s); };
  const auto ink = [](bool on) { return Color(1.0f, 1.0f, 1.0f, on ? 0.95f : 0.5f); };
  const auto ground = [](bool on) { return on ? Color(1.0f, 1.0f, 1.0f, 0.35f) : Color(0.0f, 0.0f, 0.0f, 0.22f); };

  // The sticks: where the thumb came down, or faintly where it may.
  const auto drawStick = [&](Use use, Vec2 home, float ring, Vec2 push) {
    const auto thumb = std::find_if(fingers_.begin(), fingers_.end(), [&](const Finger& f) { return f.use == use; });
    const bool moved = thumb != fingers_.end();
    const Vec2 base = moved ? thumb->from : home;
    const float reach = moved ? kStickReach : ring;
    canvas.FillCircle(at(base), reach * s, ground(false));
    canvas.StrokeCircle(at(base), reach * s, ink(moved), 3.0f * s);
    canvas.FillCircle(at({base.x + push.x * reach, base.y + push.y * reach}), 50.0f * s, Color(1.0f, 1.0f, 1.0f, moved ? 0.6f : 0.3f));
  };
  drawStick(Use::LeftStick, kStickHome, kStickReach, leftStick_);
  drawStick(Use::RightStick, RightHome(width), 90.0f, rightStick_);

  // The d-pad: a disc with an arrow each way.
  canvas.FillCircle(at(kPadCentre), kPadReach * s, ground(false));
  canvas.StrokeCircle(at(kPadCentre), kPadReach * s, ink(held_[Up] || held_[Down] || held_[Left] || held_[Right]), 3.0f * s);
  for (const auto& [control, dx, dy] : {std::tuple{Up, 0.0f, -1.0f}, {Down, 0.0f, 1.0f}, {Left, -1.0f, 0.0f}, {Right, 1.0f, 0.0f}}) {
    const Vec2 tip{kPadCentre.x + dx * 122.0f, kPadCentre.y + dy * 122.0f}, foot{kPadCentre.x + dx * 72.0f, kPadCentre.y + dy * 72.0f};
    const Color c = ink(held_[control]);
    canvas.FillTriangle({at(tip), at({foot.x + dy * 38.0f, foot.y + dx * 38.0f}), at({foot.x - dy * 38.0f, foot.y - dx * 38.0f})}, {c, c, c});
  }

  static constexpr const char* kNames[kControls] = {"", "", "", "", "L1", "R1", "L2", "R2", "START", "SELECT", "MENU", "L3", "R3"};
  for (int i = South; i <= R3; ++i) {
    const Shape shape = ShapeOf(static_cast<Control>(i), width);
    const bool on = held_[i];
    const Vec2 c = at(shape.centre);
    const Color line = ink(on);
    if (shape.half.x == shape.half.y) {
      canvas.FillCircle(c, shape.half.x * s, ground(on));
      canvas.StrokeCircle(c, shape.half.x * s, line, 3.0f * s);
    } else {
      const Rect box(c.x - shape.half.x * s, c.y - shape.half.y * s, shape.half.x * 2.0f * s, shape.half.y * 2.0f * s);
      canvas.FillRect(box, ground(on), 14.0f * s);
      canvas.StrokeRect(box, line, 3.0f * s, 14.0f * s);
    }
    // The signs the PS2 games name their buttons by.
    const float r = 28.0f * s, thick = 6.0f * s;
    switch (i) {
      case South:
        canvas.DrawLine({c.x - r, c.y - r}, {c.x + r, c.y + r}, thick, line);
        canvas.DrawLine({c.x - r, c.y + r}, {c.x + r, c.y - r}, thick, line);
        break;
      case East: canvas.StrokeCircle(c, r * 1.1f, line, thick); break;
      case West: canvas.StrokeRect(Rect(c.x - r, c.y - r, r * 2.0f, r * 2.0f), line, thick); break;
      case North: {
        const Vec2 top{c.x, c.y - r * 1.2f}, left{c.x - r * 1.15f, c.y + r * 0.75f}, right{c.x + r * 1.15f, c.y + r * 0.75f};
        canvas.DrawLine(top, left, thick, line);
        canvas.DrawLine(left, right, thick, line);
        canvas.DrawLine(right, top, thick, line);
        break;
      }
      default: {
        if (font == render::kInvalidFont) break;
        const float px = (shape.half.y > 40.0f ? 44.0f : 26.0f) * s, w = canvas.MeasureText(font, px, kNames[i]);
        canvas.DrawTextBaseline(font, px, {c.x - w * 0.5f, c.y + px * 0.35f}, line, kNames[i]);
        break;
      }
    }
  }
}

}  // namespace ssx::app
