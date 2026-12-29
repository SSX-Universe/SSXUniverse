#include "console.h"

#include <algorithm>
#include <format>
#include <vector>

namespace ssx::app {

void Console::Add(double seconds, log::Level level, std::string_view text) {
  const std::lock_guard lock(mutex_);
  lines_.push_back({seconds, level, std::string(text)});
  ++added_;
  if (lines_.size() > kMostLines) lines_.pop_front();
}

std::deque<Console::Line> Console::Lines() const {
  const std::lock_guard lock(mutex_);
  return lines_;
}

void Console::Toggle() {
  shown_ = !shown_;
  follows_ = true;
}

void Console::Scroll(long long lines) {
  const std::lock_guard lock(mutex_);
  const long long newest = static_cast<long long>(added_), oldest = newest - static_cast<long long>(lines_.size()) + 1;
  const long long at = std::clamp((follows_ ? newest : static_cast<long long>(last_)) + lines, std::min(oldest, newest), newest);
  last_ = static_cast<unsigned long long>(at);
  follows_ = at == newest;
}

bool Console::TakeEvent(const platform::Event& e, bool typing) {
  using platform::Key;
  const bool down = e.type == platform::EventType::KeyDown;
  if ((down || e.type == platform::EventType::KeyUp) && e.key == Key::Backquote && !typing) {
    if (down && !e.repeat) Toggle();
    return true;
  }
  if (!shown_) return false;
  if (e.type == platform::EventType::MouseWheel) return Scroll(e.y > 0.0f ? -3 : 3), true;
  if (!down) return false;  // a key that was held before still gets let go
  switch (e.key) {
    case Key::PageUp: Scroll(-10); return true;
    case Key::PageDown: Scroll(10); return true;
    case Key::Home: Scroll(-static_cast<long long>(kMostLines)); return true;
    case Key::End: Scroll(static_cast<long long>(kMostLines)); return true;
    default: return false;
  }
}

void Console::Draw(render::Canvas& canvas, render::FontId font, Vec2 size) const {
  if (!shown_ || font == render::kInvalidFont) return;
  const float s = size.y / 1080.0f, px = 22.0f * s, step = 26.0f * s, pad = 14.0f * s;
  const Rect box(0.0f, 0.0f, size.x, size.y * 0.55f);
  canvas.FillRect(box, Color(0.02f, 0.03f, 0.05f, 0.88f));
  canvas.FillRect(Rect(0.0f, box.h - 2.0f * s, box.w, 2.0f * s), Color(1.0f, 1.0f, 1.0f, 0.25f));

  const int rows = std::max(1, static_cast<int>((box.h - pad * 2.0f) / step) - 1);
  std::vector<Line> shown;  // newest first
  bool follows = true;
  {
    const std::lock_guard lock(mutex_);
    follows = follows_;
    const unsigned long long oldest = added_ - lines_.size();
    const unsigned long long end = std::max(follows_ ? added_ : last_, oldest);
    for (unsigned long long n = end; n > oldest && shown.size() < static_cast<size_t>(rows); --n) shown.push_back(lines_[static_cast<size_t>(n - 1 - oldest)]);
  }

  float y = box.h - pad - step - 4.0f * s;
  canvas.DrawTextBaseline(font, px, Vec2(pad, box.h - pad), Color(1.0f, 1.0f, 1.0f, 0.55f),
                          follows ? "Key left of 1  Close     Wheel, Page Up, Page Down  Scroll" : "Key left of 1  Close     Wheel, Page Up, Page Down  Scroll     End  Latest");
  const float width = box.w - pad * 2.0f;
  for (const Line& line : shown) {
    const Color colour = line.level == log::Level::Error  ? Color(1.0f, 0.45f, 0.4f, 1.0f)
                         : line.level == log::Level::Warn ? Color(1.0f, 0.82f, 0.35f, 1.0f)
                         : line.level == log::Level::Info ? Color(0.95f, 0.97f, 1.0f, 1.0f)
                                                          : Color(0.62f, 0.68f, 0.76f, 1.0f);
    // In as many rows as it needs, cut between letters of more than one byte rather than in them.
    std::string rest = std::format("{:8.2f}  {}", line.seconds, line.text);
    std::replace(rest.begin(), rest.end(), '\n', ' ');
    std::vector<std::string> parts;
    while (!rest.empty() && parts.size() < static_cast<size_t>(rows)) {
      size_t fits = rest.size();
      while (fits > 1) {
        const float w = canvas.MeasureText(font, px, std::string_view(rest).substr(0, fits));
        if (w <= width) break;
        size_t less = std::min(fits - 1, static_cast<size_t>(static_cast<float>(fits) * width / w));
        while (less > 1 && (static_cast<unsigned char>(rest[less]) & 0xC0) == 0x80) --less;
        fits = std::max<size_t>(less, 1);
      }
      parts.push_back(rest.substr(0, fits));
      rest.erase(0, fits);
    }
    for (auto part = parts.rbegin(); part != parts.rend(); ++part) {
      if (y < pad + px * 0.7f) return;
      canvas.DrawTextBaseline(font, px, Vec2(pad, y), colour, *part);
      y -= step;
    }
  }
}

}  // namespace ssx::app
