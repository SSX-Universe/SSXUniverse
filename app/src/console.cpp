#include "console.h"

#include <algorithm>
#include <cctype>
#include <format>
#include <sstream>
#include <utility>
#include <vector>

#include "ssx/platform/time.h"

namespace ssx::app {
namespace {

constexpr size_t kMostTyped = 300, kMostBefore = 50;

bool InsideLetter(const std::string& s, size_t i) { return i < s.size() && (static_cast<unsigned char>(s[i]) & 0xC0) == 0x80; }

}  // namespace

Console::Console() {
  AddCommand({"help", "lists the commands", [this](const auto&) {
                for (const Command& c : commands_) log::Info("  {} - {}", c.name, c.about);
              }});
  AddCommand({"clear", "empties the console; the log file keeps everything", [this](const auto&) {
                const std::lock_guard lock(mutex_);
                lines_.clear();
              }});
}

void Console::AddCommand(Command command) {
  commands_.insert(std::find_if(commands_.begin(), commands_.end(), [&](const Command& c) { return c.name > command.name; }), std::move(command));
}

void Console::Run(const std::string& line) {
  std::istringstream in(line);
  std::vector<std::string> words;
  for (std::string word; in >> word;) words.push_back(word);
  if (words.empty()) return;
  if (before_.empty() || before_.back() != line) before_.push_back(line);
  if (before_.size() > kMostBefore) before_.erase(before_.begin());
  recalled_ = before_.size();
  std::string name = words.front();
  for (char& ch : name) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
  const auto command = std::find_if(commands_.begin(), commands_.end(), [&](const Command& c) { return c.name == name; });
  if (command != commands_.end() && command->alone) {
    Say("> " + line);
    const std::string rest = line.substr(line.find(words.front()) + words.front().size());
    return command->alone(rest.substr(std::min(rest.find_first_not_of(" \t"), rest.size())));
  }
  log::Info("> {}", line);
  words.erase(words.begin());
  if (command == commands_.end()) return log::Warn("There is no command {}. help lists them.", name);
  command->run(words);
}

void Console::Add(double seconds, log::Level level, std::string_view text) {
  const std::lock_guard lock(mutex_);
  lines_.push_back({seconds, level, std::string(text)});
  ++added_;
  if (lines_.size() > kMostLines) lines_.pop_front();
}

void Console::Say(std::string_view text, log::Level level) {
  const std::lock_guard lock(mutex_);
  Add(Seconds(), level, text);
  lines_.back().here = true;
}

double Console::Seconds() {
  static const double start = platform::NowSeconds();
  return platform::NowSeconds() - start;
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

void Console::OnKey(platform::Key key) {
  using platform::Key;
  const auto back = [&](size_t i) {
    if (i > 0) --i;
    while (i > 0 && InsideLetter(typed_, i)) --i;
    return i;
  };
  const auto on = [&](size_t i) {
    if (i < typed_.size()) ++i;
    while (InsideLetter(typed_, i)) ++i;
    return i;
  };
  const auto recall = [&](size_t which) {
    recalled_ = which;
    typed_ = which < before_.size() ? before_[which] : std::string();
    caret_ = typed_.size();
  };
  switch (key) {
    case Key::Enter: {
      const std::string line = std::exchange(typed_, {});
      caret_ = 0, follows_ = true;
      Run(line);
      break;
    }
    case Key::Escape: Toggle(); break;
    case Key::Backspace:
      if (const size_t from = back(caret_); from < caret_) typed_.erase(from, caret_ - from), caret_ = from;
      break;
    case Key::Delete: typed_.erase(caret_, on(caret_) - caret_); break;
    case Key::Left: caret_ = back(caret_); break;
    case Key::Right: caret_ = on(caret_); break;
    case Key::Up:
      if (recalled_ > 0) recall(recalled_ - 1);
      break;
    case Key::Down:
      if (recalled_ < before_.size()) recall(recalled_ + 1);
      break;
    case Key::PageUp: Scroll(-10); break;
    case Key::PageDown: Scroll(10); break;
    case Key::Home: Scroll(-static_cast<long long>(kMostLines)); break;
    case Key::End: Scroll(static_cast<long long>(kMostLines)); break;
    default: break;
  }
}

bool Console::TakeEvent(const platform::Event& e, bool typing) {
  using platform::Key;
  const bool down = e.type == platform::EventType::KeyDown;
  if (down) dropText_ = false;
  if ((down || e.type == platform::EventType::KeyUp) && e.key == Key::Backquote && (shown_ || !typing)) {
    if (down) dropText_ = true;
    if (down && !e.repeat) Toggle();
    return true;
  }
  if (e.type == platform::EventType::TextInput && std::exchange(dropText_, false)) return true;
  if (!shown_) return false;
  if (e.type == platform::EventType::MouseWheel) return Scroll(e.y > 0.0f ? -3 : 3), true;
  if (e.type == platform::EventType::TextInput) {
    if (typed_.size() + e.text.size() <= kMostTyped) typed_.insert(caret_, e.text), caret_ += e.text.size();
    return true;
  }
  // A key that was held before still gets let go; the F keys do what they always do.
  if (!down || (e.key >= Key::F1 && e.key <= Key::F12)) return false;
  OnKey(e.key);
  return true;
}

void Console::Draw(render::Canvas& canvas, render::FontId font, Vec2 size) const {
  if (!shown_ || font == render::kInvalidFont) return;
  const float s = size.y / 1080.0f, px = 22.0f * s, step = 26.0f * s, pad = 14.0f * s;
  const Rect box(0.0f, 0.0f, size.x, size.y * 0.55f);
  canvas.FillRect(box, Color(0.02f, 0.03f, 0.05f, 0.88f));
  canvas.FillRect(Rect(0.0f, box.h - 2.0f * s, box.w, 2.0f * s), Color(1.0f, 1.0f, 1.0f, 0.25f));

  const int rows = std::max(1, static_cast<int>((box.h - pad * 2.0f) / step) - 2);
  std::vector<Line> shown;  // newest first
  bool follows = true;
  {
    const std::lock_guard lock(mutex_);
    follows = follows_;
    const unsigned long long oldest = added_ - lines_.size();
    const unsigned long long end = std::max(follows_ ? added_ : last_, oldest);
    for (unsigned long long n = end; n > oldest && shown.size() < static_cast<size_t>(rows); --n) shown.push_back(lines_[static_cast<size_t>(n - 1 - oldest)]);
  }

  // From the bottom up: what the keys do, what is typed, the log.
  float y = box.h - pad;
  canvas.DrawTextBaseline(font, px, Vec2(pad, y), Color(1.0f, 1.0f, 1.0f, 0.55f),
                          follows ? "Esc  Close     Enter  Run     Up, Down  Earlier commands     Page Up, Page Down  Scroll"
                                  : "Esc  Close     Enter  Run     Up, Down  Earlier commands     Page Up, Page Down  Scroll     End  Latest");
  y -= step + 6.0f * s;
  canvas.FillRect(Rect(pad * 0.5f, y - px * 0.95f, box.w - pad, step), Color(1.0f, 1.0f, 1.0f, 0.08f), 3.0f * s);
  const Color ink(1.0f, 1.0f, 1.0f, 1.0f);
  const float start = pad + canvas.MeasureText(font, px, "> ") + 4.0f * s, at = canvas.MeasureText(font, px, std::string_view(typed_).substr(0, caret_));
  const float shift = std::max(0.0f, start + at - (box.w - pad * 2.0f));  // the end of a long line stays in view
  canvas.DrawTextBaseline(font, px, Vec2(pad, y), ink, ">");
  canvas.PushClip(Rect(start, y - px, box.w - pad - start, step));
  canvas.DrawTextBaseline(font, px, Vec2(start - shift, y), ink, typed_);
  canvas.PopClip();
  canvas.FillRect(Rect(start + at - shift + 1.0f * s, y - px * 0.8f, 2.0f * s, px), ink);
  y -= step + 4.0f * s;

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
