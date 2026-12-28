#include "ssx/ui/context.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace ssx::ui {
namespace {

WidgetId Fnv1a(std::string_view s, u32 seed) {
  u32 h = 2166136261u ^ seed;
  for (char c : s) {
    h ^= static_cast<u8>(c);
    h *= 16777619u;
  }
  return h == kNoWidget ? 1u : h;
}

bool Contains(const std::vector<Focusable>& items, WidgetId id) {
  return std::any_of(items.begin(), items.end(), [&](const Focusable& f) { return f.id == id; });
}

}  // namespace

WidgetId HashId(std::string_view name) { return Fnv1a(name, 0); }
WidgetId HashId(std::string_view name, int index) { return Fnv1a(name, static_cast<u32>(index) * 2654435761u + 1u); }

WidgetId FindNeighbor(const std::vector<Focusable>& items, WidgetId current, NavDirection dir) {
  const auto curIt = std::find_if(items.begin(), items.end(), [&](const Focusable& f) { return f.id == current; });
  if (curIt == items.end()) return kNoWidget;
  const Vec2 c = curIt->rect.Center();

  WidgetId best = kNoWidget;
  float bestScore = std::numeric_limits<float>::max();
  for (const Focusable& f : items) {
    if (f.id == current) continue;
    const Vec2 d = f.rect.Center() - c;
    float primary = 0.0f;
    float sideways = 0.0f;
    switch (dir) {
      case NavDirection::Left: primary = -d.x; sideways = std::fabs(d.y); break;
      case NavDirection::Right: primary = d.x; sideways = std::fabs(d.y); break;
      case NavDirection::Up: primary = -d.y; sideways = std::fabs(d.x); break;
      case NavDirection::Down: primary = d.y; sideways = std::fabs(d.x); break;
    }
    if (primary <= 0.5f) continue;
    if (sideways > primary) continue;  // outside the 45 degree cone: pressing Up must not jump across the screen
    const float score = primary + 2.0f * sideways;
    if (score < bestScore) {
      bestScore = score;
      best = f.id;
    }
  }
  return best;
}

void Context::BeginFrame(const InputFrame& input, Vec2 screenSize, float scale, float dt) {
  input_ = input;
  screenSize_ = screenSize;
  scale_ = scale;
  dt_ = dt;
  time_ += dt;
  prevLinks_.swap(links_);
  links_.clear();
  prevFocusables_.swap(focusables_);
  focusables_.clear();
  cue_ = Cue::None;
  capturedLeft_ = false;
  capturedRight_ = false;

  rawInput_ = input;
  if (keyCapture_) {
    // Rebinding: the key goes to the capturing widget, not to navigation.
    input_.navLeft = input_.navRight = input_.navUp = input_.navDown = false;
    input_.navAccept = input_.navCancel = false;
    input_.navPrevTab = input_.navNextTab = false;
    if (mouseCapture_) {
      input_.mousePressed = false;
      input_.wheel = 0.0f;
    }
  } else {
    // Typed text only goes to a widget that asked for text input.
    if (!textInput_) {
      input_.text.clear();
      input_.backspaces = 0;
    }
  }

  if (input_.mouseMoved || input_.mousePressed) usingNav_ = false;
  if (input_.navPrevTab || input_.navNextTab || input_.navPickUp) usingNav_ = true;

  const bool navPressed = input_.navLeft || input_.navRight || input_.navUp || input_.navDown;
  if (!navPressed) return;
  usingNav_ = true;

  const auto current = std::find_if(prevFocusables_.begin(), prevFocusables_.end(),
                                    [&](const Focusable& f) { return f.id == focus_; });
  if (focus_ == kNoWidget || current == prevFocusables_.end()) {
    // Nothing valid is focused: the first press only establishes focus.
    if (defaultFocus_ != kNoWidget && Contains(prevFocusables_, defaultFocus_)) focus_ = defaultFocus_;
    else if (!prevFocusables_.empty()) focus_ = prevFocusables_.front().id;
    if (focus_ != kNoWidget) AddCue(Cue::Move);
    return;
  }

  const bool captureHorizontal = HasFlag(current->flags, InteractFlags::CaptureHorizontal);
  if (captureHorizontal) {
    capturedLeft_ = input_.navLeft;
    capturedRight_ = input_.navRight;
  }

  const std::pair<bool, NavDirection> moves[] = {
      {input_.navUp, NavDirection::Up},
      {input_.navDown, NavDirection::Down},
      {input_.navLeft && !captureHorizontal, NavDirection::Left},
      {input_.navRight && !captureHorizontal, NavDirection::Right}};
  for (const auto& [pressed, dir] : moves) {
    if (!pressed) continue;
    WidgetId next = kNoWidget;
    bool end = false;  // of a list that goes round, with the direction held
    for (const NavLink& link : prevLinks_) {
      if (link.from != focus_ || link.dir != dir || !Contains(prevFocusables_, link.to)) continue;
      if (link.wrap && input_.navRepeat) end = true;
      else next = link.to;
    }
    if (next == kNoWidget && !end) next = FindNeighbor(prevFocusables_, focus_, dir);
    if (next != kNoWidget) {
      focus_ = next;
      AddCue(Cue::Move);
    }
  }
}

void Context::EndFrame() {
  if (input_.mouseReleased) {
    pressed_ = kNoWidget;
    drag_ = kNoWidget;
  }
}

Interaction Context::Interact(WidgetId id, Rect rect, InteractFlags flags) {
  if (!interactionEnabled_) return {};
  const bool noFocus = HasFlag(flags, InteractFlags::NoFocus);
  if (!noFocus) {
    focusables_.push_back({id, rect, flags});
    if (focus_ == kNoWidget && id == defaultFocus_) focus_ = id;
  }

  Interaction r;
  // A NoFocus widget answers the mouse even in nav mode: it has no other way in.
  r.hovered = (noFocus || !usingNav_) && !HasFlag(flags, InteractFlags::NavOnly) && rect.Contains(input_.mousePos) &&
              (!hasPointerArea_ || pointerArea_.Contains(input_.mousePos));
  if (r.hovered && input_.mouseMoved && !noFocus) focus_ = id;
  if (r.hovered && input_.mousePressed) {
    pressed_ = id;
    if (!noFocus) focus_ = id;
  }
  r.held = pressed_ == id && input_.mouseDown;
  if (input_.mouseReleased && pressed_ == id && r.hovered) r.clicked = true;
  r.focused = focus_ == id;
  if (input_.navAccept && r.focused) r.clicked = true;
  if (r.focused && HasFlag(flags, InteractFlags::CaptureHorizontal)) {
    r.navLeft = capturedLeft_;
    r.navRight = capturedRight_;
    if (r.navLeft || r.navRight) AddCue(Cue::Change);
  }
  if (r.clicked && !noFocus) AddCue(Cue::Accept);
  return r;
}

float Context::Animate(WidgetId id, float target, float rate) {
  auto [it, inserted] = anim_.try_emplace(id, target);
  if (!inserted) it->second += (target - it->second) * (1.0f - std::exp(-rate * dt_));
  return it->second;
}

}  // namespace ssx::ui
