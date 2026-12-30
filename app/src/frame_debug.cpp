#include "frame_debug.h"

#include <algorithm>
#include <format>
#include <functional>
#include <numeric>

namespace ssx::app {

void FrameDebug::Note(std::vector<Row>& rows, const std::string& name, double ms, double times, bool inside) {
  auto row = std::find_if(rows.begin(), rows.end(), [&](const Row& r) { return r.name == name; });
  if (row == rows.end()) {
    rows.push_back({.name = name, .inside = inside});
    row = rows.end() - 1;
  }
  row->sum += ms;
  row->most = std::max(row->most, ms);
  row->times += times;
}

void FrameDebug::Settle(std::vector<Row>& rows, int frames) {
  for (Row& r : rows) {
    r.shownUsual = frames > 0 ? r.sum / frames : 0.0;
    r.shownMost = r.most;
    r.shownTimes = frames > 0 ? r.times / frames : 0.0;
    r.sum = r.most = r.times = 0.0;
  }
}

void FrameDebug::Clear() { *this = {}; }

void FrameDebug::Picture(std::span<const char* const> names, std::span<const double> seconds) {
  if (names.data() != names_) {
    Clear();
    names_ = names.data();
  }
  double all = 0.0;
  for (size_t i = 0; i < std::min(names.size(), seconds.size()); ++i) {
    Note(parts_, names[i], seconds[i] * 1000.0, 1.0, false);
    all += seconds[i];
  }
  if (all <= 0.0) return;
  history_[next_] = static_cast<float>(all * 1000.0);
  next_ = (next_ + 1) % kHistory;
  kept_ = std::min(kept_ + 1, kHistory);
  ++frames_;
  span_ += all;
  constexpr double kEvery = 0.5;  // seconds
  if (span_ < kEvery) return;
  Settle(parts_, frames_);
  if (gameFrames_ > 0) Settle(game_, gameFrames_);
  else game_.clear();  // it has nothing to say, such as during a film
  frames_ = gameFrames_ = 0;
  span_ = 0.0;
  std::vector<float> sorted(history_.begin(), history_.begin() + static_cast<std::ptrdiff_t>(kept_));
  std::sort(sorted.begin(), sorted.end(), std::greater<>());
  const size_t hundredth = std::max<size_t>(sorted.size() / 100, 1);
  usual_ = std::accumulate(sorted.begin(), sorted.end(), 0.0) / static_cast<double>(sorted.size());
  slowest_ = sorted.front();
  slow_ = std::accumulate(sorted.begin(), sorted.begin() + static_cast<std::ptrdiff_t>(hundredth), 0.0) / static_cast<double>(hundredth);
}

void FrameDebug::Game(std::span<const host::GameSession::Timing> timings) {
  if (timings.empty()) return;
  ++gameFrames_;
  for (const host::GameSession::Timing& t : timings) Note(game_, t.name, t.ms, t.times, t.inside);
}

void FrameDebug::Draw(render::Canvas& canvas, render::FontId font, float scale, float top, float height, std::span<const std::string> facts) const {
  if (font == render::kInvalidFont) return;
  const float px = 17.0f * scale, line = 22.0f * scale, pad = 8.0f * scale, width = 560.0f * scale, graph = 70.0f * scale;
  const float left = pad * 2.0f, right = pad + width - pad, usualAt = right - 90.0f * scale;
  const Color ink(0.92f, 0.95f, 1.0f, 1.0f), dim(0.65f, 0.72f, 0.8f, 1.0f), head(0.6f, 1.0f, 0.6f, 1.0f), slow(1.0f, 0.7f, 0.35f, 1.0f);

  // How many lines there will be, and how many there is room for: the last ones are left out.
  std::vector<const Row*> pieces;
  for (const Row& r : game_) {
    if (!r.inside || r.shownTimes > 0.0) pieces.push_back(&r);
  }
  const int wanted = 2 + static_cast<int>(parts_.size()) + (pieces.empty() ? 0 : 1 + static_cast<int>(pieces.size())) + static_cast<int>(facts.size());
  const int room = std::max(static_cast<int>((height - top - pad * 3.0f - graph) / line), 1);
  int left_ = std::min(wanted, room);
  canvas.FillRect(Rect(pad, top, width, static_cast<float>(left_) * line + graph + pad * 2.0f), Color(0.0f, 0.0f, 0.0f, 0.72f), 4.0f * scale);

  float y = top + pad;
  const auto textRight = [&](float at, Color c, const std::string& text) { canvas.DrawTextBaseline(font, px, Vec2(at - canvas.MeasureText(font, px, text), y + px), c, text); };
  const auto fit = [&](std::string text, float most) {
    while (text.size() > 4 && canvas.MeasureText(font, px, text) > most) {
      do text.pop_back();
      while (!text.empty() && (static_cast<unsigned char>(text.back()) & 0xC0) == 0x80);  // whole letters
    }
    return text;
  };
  const auto next = [&] {
    y += line;
    return --left_ > 0;
  };

  canvas.DrawTextBaseline(font, px, Vec2(left, y + px), ink, std::format("{:.2f} ms a frame   slowest 1%: {:.1f}   longest: {:.1f}", usual_, slow_, slowest_));
  const bool more = next();

  // The latest pictures, the newest on the right, with lines at 60 and 30 a second.
  constexpr float kFull = 40.0f;  // ms, at the top
  const float base = y + graph - 4.0f * scale, tall = graph - 8.0f * scale, step = (right - left) / static_cast<float>(kHistory);
  for (size_t i = 0; i < kept_; ++i) {
    const float ms = history_[(next_ + kHistory - 1 - i) % kHistory];
    const float h = std::max(std::min(ms / kFull, 1.0f) * tall, 1.0f);
    canvas.FillRect(Rect(right - static_cast<float>(i + 1) * step, base - h, std::max(step, 1.0f), h), ms > 34.0f ? Color(1.0f, 0.35f, 0.3f, 1.0f) : ms > 17.5f ? slow : head);
  }
  for (const float rate : {60.0f, 30.0f}) {
    const float at = base - 1000.0f / rate / kFull * tall;
    canvas.FillRect(Rect(left, at, right - left, std::max(scale, 1.0f)), Color(1.0f, 1.0f, 1.0f, 0.35f));
    canvas.DrawTextBaseline(font, 12.0f * scale, Vec2(left + 2.0f * scale, at - 2.0f * scale), dim, std::format("{:.0f}", rate));
  }
  y += graph;
  if (!more) return;

  const auto heading = [&](const char* text) {
    canvas.DrawTextBaseline(font, px, Vec2(left, y + px), head, text);
    textRight(usualAt, dim, "ms");
    textRight(right, dim, "longest");
    return next();
  };
  const double whole = std::max(std::accumulate(parts_.begin(), parts_.end(), 0.0, [](double sum, const Row& r) { return sum + r.shownUsual; }), 0.001);
  const auto row = [&](const Row& r) {
    const float in = r.inside ? 16.0f * scale : 0.0f;
    const float share = std::clamp(static_cast<float>(r.shownUsual / whole), 0.0f, 1.0f);
    canvas.FillRect(Rect(left, y + 2.0f * scale, (right - left) * share, line - 4.0f * scale), Color(0.35f, 0.65f, 1.0f, r.inside ? 0.18f : 0.32f));
    std::string name = r.name;
    if (r.inside || r.shownTimes > 1.05) name += std::format("  x{:.1f}", r.shownTimes);
    canvas.DrawTextBaseline(font, px, Vec2(left + in, y + px), r.inside ? dim : ink, fit(std::move(name), usualAt - left - in - 60.0f * scale));
    textRight(usualAt, ink, std::format("{:.2f}", r.shownUsual));
    textRight(right, r.shownMost > 2.0 * r.shownUsual + 2.0 ? slow : dim, std::format("{:.2f}", r.shownMost));
    return next();
  };
  if (!heading("SSX Universe")) return;
  for (const Row& r : parts_) {
    if (!row(r)) return;
  }
  if (!pieces.empty()) {
    if (!heading("The game, on its own thread")) return;
    for (const Row* r : pieces) {
      if (!row(*r)) return;
    }
  }
  for (const std::string& fact : facts) {
    canvas.DrawTextBaseline(font, px, Vec2(left, y + px), dim, fit(fact, right - left));
    if (!next()) return;
  }
}

}  // namespace ssx::app
