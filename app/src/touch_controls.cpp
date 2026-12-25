#include "touch_controls.h"

#include <algorithm>
#include <cmath>

namespace ssx::app {
namespace {

using platform::Event;
using platform::EventType;
using platform::GamepadAxis;
using platform::GamepadButton;

constexpr float kStickReach = 130.0f;  // how far the thumb moves for the whole way
constexpr float kStickRest = 0.12f;    // less than this of it is no steering
constexpr Vec2 kStickHome{280.0f, 790.0f};

float Length(Vec2 v) { return std::sqrt(v.x * v.x + v.y * v.y); }

}  // namespace

// The right hand's buttons hang on the picture's right edge and the left hand's on its left, whatever its shape.
TouchControls::Shape TouchControls::ShapeOf(Control control, float width) {
  constexpr Vec2 kRound{82.0f, 82.0f}, kShoulder{92.0f, 50.0f}, kSmall{58.0f, 34.0f};
  const Vec2 face{width - 270.0f, 790.0f};
  constexpr float kApart = 142.0f;
  switch (control) {
    case South: return {{face.x, face.y + kApart}, kRound};
    case North: return {{face.x, face.y - kApart}, kRound};
    case West: return {{face.x - kApart, face.y}, kRound};
    case East: return {{face.x + kApart, face.y}, kRound};
    case L1: return {{390.0f, 400.0f}, kShoulder};
    case L2: return {{160.0f, 400.0f}, kShoulder};
    case R1: return {{width - 390.0f, 400.0f}, kShoulder};
    case R2: return {{width - 160.0f, 400.0f}, kShoulder};
    case Select: return {{width * 0.5f - 150.0f, 1000.0f}, kSmall};
    case Menu: return {{width * 0.5f, 1000.0f}, kSmall};
    case Start: return {{width * 0.5f + 150.0f, 1000.0f}, kSmall};
    default: return {};
  }
}

Vec2 TouchControls::Units(const Event& e) const {
  const float scale = picture_.h > 0.0f ? 1080.0f / picture_.h : 1.0f;
  return {(e.x - picture_.x) * scale, (e.y - picture_.y) * scale};
}

// The nearest control whose edge is within a thumb's inaccuracy.
std::optional<TouchControls::Control> TouchControls::ControlAt(Vec2 at) const {
  std::optional<Control> found;
  float nearest = 34.0f;
  for (int i = 0; i < kControls; ++i) {
    const Shape s = ShapeOf(static_cast<Control>(i), Width());
    const Vec2 d{std::fabs(at.x - s.centre.x), std::fabs(at.y - s.centre.y)};
    const float gap = s.half.x == s.half.y ? Length(d) - s.half.x
                                           : Length({std::max(d.x - s.half.x, 0.0f), std::max(d.y - s.half.y, 0.0f)});
    if (gap < nearest) {
      nearest = gap;
      found = static_cast<Control>(i);
    }
  }
  return found;
}

void TouchControls::OnEvent(const Event& e) {
  const auto finger = std::find_if(fingers_.begin(), fingers_.end(), [&](const Finger& f) { return f.id == e.touchId; });
  switch (e.type) {
    case EventType::GamepadConnected: ++controllers_; break;
    case EventType::GamepadDisconnected: controllers_ = std::max(0, controllers_ - 1); break;
    case EventType::TouchDown: {
      touched_ = true;
      if (finger != fingers_.end()) fingers_.erase(finger);
      Finger f{e.touchId, Units(e), Units(e), false};
      const bool stickTaken = std::any_of(fingers_.begin(), fingers_.end(), [](const Finger& other) { return other.stick; });
      f.stick = !stickTaken && !ControlAt(f.at) && f.at.x < Width() * 0.45f;
      fingers_.push_back(f);
      break;
    }
    case EventType::TouchMove:
      if (finger != fingers_.end()) finger->at = Units(e);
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
  Vec2 stick;
  if (shown && listen) {
    for (Finger& f : fingers_) {
      if (f.stick) {
        Vec2 way{f.at.x - f.from.x, f.at.y - f.from.y};
        const float far = Length(way);
        // The stick comes along when the thumb goes further than it reaches, so that turning back answers at once.
        if (far > kStickReach) {
          const float back = (far - kStickReach) / far;
          f.from = {f.from.x + way.x * back, f.from.y + way.y * back};
          way = {f.at.x - f.from.x, f.at.y - f.from.y};
        }
        const float part = std::min(far / kStickReach, 1.0f);
        if (part > kStickRest) {
          const float much = (part - kStickRest) / (1.0f - kStickRest) / std::max(Length(way), 1.0f);
          stick = {way.x * much, way.y * much};
        }
      } else if (const auto control = ControlAt(f.at)) {
        held[*control] = true;  // where it is now: a thumb can slide from one button to the next
      }
    }
  }

  static constexpr GamepadButton kButtons[kControls] = {
      GamepadButton::South, GamepadButton::East, GamepadButton::West, GamepadButton::North,
      GamepadButton::LeftShoulder, GamepadButton::RightShoulder, GamepadButton::Unknown, GamepadButton::Unknown,
      GamepadButton::Start, GamepadButton::Back, GamepadButton::Guide};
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
  if (stick.x != stick_.x) axis(GamepadAxis::LeftX, stick.x);
  if (stick.y != stick_.y) axis(GamepadAxis::LeftY, stick.y);
  stick_ = stick;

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
  stick_ = {};
  wasShown_ = false;
}

void TouchControls::Draw(render::Canvas& canvas, render::FontId font, Vec2 size) const {
  if (!Shown() || size.y <= 0.0f) return;
  const float s = size.y / 1080.0f, width = size.x / s;
  const auto at = [&](Vec2 v) { return Vec2(v.x * s, v.y * s); };
  const auto ink = [](bool on) { return Color(1.0f, 1.0f, 1.0f, on ? 0.95f : 0.5f); };
  const auto ground = [](bool on) { return on ? Color(1.0f, 1.0f, 1.0f, 0.35f) : Color(0.0f, 0.0f, 0.0f, 0.22f); };

  // The stick: where the thumb came down, or faintly where it may.
  const auto thumb = std::find_if(fingers_.begin(), fingers_.end(), [](const Finger& f) { return f.stick; });
  const bool steering = thumb != fingers_.end();
  const Vec2 base = steering ? thumb->from : kStickHome;
  canvas.FillCircle(at(base), kStickReach * s, ground(false));
  canvas.StrokeCircle(at(base), kStickReach * s, ink(steering), 3.0f * s);
  canvas.FillCircle(at({base.x + stick_.x * kStickReach, base.y + stick_.y * kStickReach}), 58.0f * s, Color(1.0f, 1.0f, 1.0f, steering ? 0.6f : 0.3f));

  static constexpr const char* kNames[kControls] = {"", "", "", "", "L1", "R1", "L2", "R2", "START", "SELECT", "MENU"};
  for (int i = 0; i < kControls; ++i) {
    const Shape shape = ShapeOf(static_cast<Control>(i), width);
    const bool on = held_[i];
    const Vec2 c = at(shape.centre);
    const Color line = ink(on);
    if (shape.half.x == shape.half.y) {
      canvas.FillCircle(c, shape.half.x * s, ground(on));
      canvas.StrokeCircle(c, shape.half.x * s, line, 3.0f * s);
    } else {
      const Rect box(c.x - shape.half.x * s, c.y - shape.half.y * s, shape.half.x * 2.0f * s, shape.half.y * 2.0f * s);
      canvas.FillRect(box, ground(on), 20.0f * s);
      canvas.StrokeRect(box, line, 3.0f * s, 20.0f * s);
    }
    // The signs the PS2 games name their buttons by.
    const float r = 32.0f * s, thick = 6.0f * s;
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
        const float px = (shape.half.y > 40.0f ? 46.0f : 26.0f) * s, w = canvas.MeasureText(font, px, kNames[i]);
        canvas.DrawTextBaseline(font, px, {c.x - w * 0.5f, c.y + px * 0.35f}, line, kNames[i]);
        break;
      }
    }
  }
}

}  // namespace ssx::app
