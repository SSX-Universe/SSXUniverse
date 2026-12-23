#include "ssx/launcher/memory_card_screen.h"

#include "screen_common.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"
#include "ssx/ui/widgets.h"

#include <algorithm>
#include <cmath>
#include <ctime>
#include <format>

namespace ssx::launcher {
namespace {

constexpr float kMargin = 120.0f;
// The browser's grey room is the same in every style, so its words are light whatever the style's are.
constexpr Color kText(1.0f, 1.0f, 1.0f, 1.0f);
constexpr Color kTextDim(0.75f, 0.82f, 0.90f, 0.75f);

std::string SizeText(u64 bytes) { return std::format("{} KB", (bytes + 1023) / 1024); }

std::string DateText(i64 unix) {
  if (unix <= 0) return {};
  const std::time_t t = static_cast<std::time_t>(unix);
  std::tm tm{};
#if defined(_WIN32)
  localtime_s(&tm, &t);
#else
  localtime_r(&t, &tm);
#endif
  char text[32];
  std::strftime(text, sizeof text, "%Y-%m-%d %H:%M", &tm);
  return text;
}

}  // namespace

ui::WidgetId MemoryCardScreen::SaveId(int index) { return ui::HashId("mc_save", index); }
ui::WidgetId MemoryCardScreen::CardId(int shelf, int card) { return ui::HashId("mc_card", shelf * 16 + card); }
ui::WidgetId MemoryCardScreen::ActionId(int action) { return ui::HashId("mc_action", action); }

void MemoryCardScreen::Open(std::vector<SaveShelf> shelves) {
  shelves_ = std::move(shelves);
  shelf_ = card_ = selected_ = 0;
  mode_ = Mode::Browse;
  focusNext_ = true;
}

void MemoryCardScreen::SetShelves(std::vector<SaveShelf> shelves) {
  shelves_ = std::move(shelves);
  shelf_ = std::clamp(shelf_, 0, std::max(0, static_cast<int>(shelves_.size()) - 1));
  const int cards = shelves_.empty() ? 0 : static_cast<int>(shelves_[static_cast<size_t>(shelf_)].cards.size());
  card_ = std::clamp(card_, 0, std::max(0, cards - 1));
  const int saves = Card() ? static_cast<int>(Card()->saves.size()) : 0;
  selected_ = std::clamp(selected_, 0, std::max(0, saves - 1));
  focusNext_ = true;
}

const SaveCard* MemoryCardScreen::Card() const {
  if (shelf_ < 0 || shelf_ >= static_cast<int>(shelves_.size())) return nullptr;
  const auto& cards = shelves_[static_cast<size_t>(shelf_)].cards;
  return card_ >= 0 && card_ < static_cast<int>(cards.size()) ? &cards[static_cast<size_t>(card_)] : nullptr;
}

const SavedGame* MemoryCardScreen::Selected() const {
  const SaveCard* c = Card();
  return c && selected_ >= 0 && selected_ < static_cast<int>(c->saves.size()) ? &c->saves[static_cast<size_t>(selected_)] : nullptr;
}

int MemoryCardScreen::OtherCard() const {
  if (shelf_ < 0 || shelf_ >= static_cast<int>(shelves_.size())) return -1;
  const int n = static_cast<int>(shelves_[static_cast<size_t>(shelf_)].cards.size());
  return n > 1 ? (card_ + 1) % n : -1;
}

bool MemoryCardScreen::CopySave(const SavedGame& save, const SaveCard& to) {
  const std::string target = platform::JoinPath(to.path, save.folder);
  if (save.path.empty() || save.folder.empty() || target == save.path) return false;
  if (!platform::CreateDirectories(to.path)) return false;
  // Into a new folder beside it first, so a copy that fails half way leaves the old save there whole.
  const std::string temporary = target + ".copying";
  platform::RemovePath(temporary);
  if (!platform::CopyPath(save.path, temporary)) {
    platform::RemovePath(temporary);
    return false;
  }
  if (platform::PathExists(target) && !platform::RemovePath(target)) {
    platform::RemovePath(temporary);
    return false;
  }
  return platform::RenamePath(temporary, target);
}

bool MemoryCardScreen::DeleteSave(const SavedGame& save) { return !save.path.empty() && platform::RemovePath(save.path); }

void MemoryCardScreen::DrawIcon(render::Canvas& canvas, const SavedGame& save, Vec2 centre, float size, float angle,
                                float alpha) {
  const SaveIconModel* model = save.icon.get();
  const render::CanvasImage* image =
      model ? canvas.ImageFromPixels(std::format("savedicon:{}:{}", save.path, save.modifiedUnix), model->texture) : nullptr;
  if (!model || !image || model->corners.size() < 3) {
    // No icon to show: a plain card.
    const Rect r(centre.x - size * 0.45f, centre.y - size * 0.6f, size * 0.9f, size * 1.2f);
    canvas.FillRect(r, theme_.Ink(0.18f * alpha), theme_.Round(size * 0.08f));
    canvas.StrokeRect(r, theme_.Ink(0.5f * alpha), size * 0.03f, theme_.Round(size * 0.08f));
    return;
  }
  // Turned about the upright axis and tipped a little towards the viewer, then drawn far to near.
  const float c = std::cos(angle), s = std::sin(angle);
  const float tilt = 0.25f, ct = std::cos(tilt), st = std::sin(tilt);
  struct Tri {
    float depth;
    size_t first;
  };
  std::vector<Tri> order;
  // Fitted by its own bounds: games made their icons at their own sizes.
  float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
  for (const auto& k : model->corners) {
    const float v[3] = {k.x, k.y, k.z};
    for (int a = 0; a < 3; ++a) lo[a] = std::min(lo[a], v[a]), hi[a] = std::max(hi[a], v[a]);
  }
  const float mx = (lo[0] + hi[0]) * 0.5f, my = (lo[1] + hi[1]) * 0.5f, mz = (lo[2] + hi[2]) * 0.5f;
  float reach = 1e-3f;
  for (const auto& k : model->corners) {
    reach = std::max(reach, std::sqrt((k.x - mx) * (k.x - mx) + (k.z - mz) * (k.z - mz)));
    reach = std::max(reach, std::abs(k.y - my));
  }
  const float scale = size * 0.5f / reach;
  std::vector<Vec2> screen(model->corners.size());
  std::vector<float> depth(model->corners.size());
  for (size_t i = 0; i < model->corners.size(); ++i) {
    const auto& k = model->corners[i];
    const float px = k.x - mx, py = k.y - my, pz = k.z - mz;
    const float x = px * c + pz * s, z0 = -px * s + pz * c;
    const float y = py * ct - z0 * st, z = py * st + z0 * ct;
    screen[i] = Vec2(centre.x + x * scale, centre.y + y * scale);
    depth[i] = z;
  }
  for (size_t i = 0; i + 2 < model->corners.size(); i += 3) order.push_back({depth[i] + depth[i + 1] + depth[i + 2], i});
  std::sort(order.begin(), order.end(), [](const Tri& a, const Tri& b) { return a.depth > b.depth; });
  for (const Tri& t : order) {
    Vec2 p[3], uv[3];
    Color col[3];
    for (int k = 0; k < 3; ++k) {
      const auto& corner = model->corners[t.first + static_cast<size_t>(k)];
      p[k] = screen[t.first + static_cast<size_t>(k)];
      uv[k] = Vec2(corner.u, corner.v);
      col[k] = corner.color.WithAlpha(corner.color.a * alpha);
    }
    canvas.DrawImageTriangle(*image, p, uv, col);
  }
}

MemoryCardScreen::Result MemoryCardScreen::Update(ui::Context& ui, render::Canvas& canvas) {
  const detail::ScreenFrame f = detail::MakeFrame(ui, canvas);
  const float s = f.s;
  const double t = ui.Time();
  Result result = Result::None;
  // The style's own look, but with light words, as everything here is over the grey room.
  ui::Theme dark = theme_;
  dark.textPrimary = kText;
  dark.textDim = kTextDim;
  dark.ink = Color(1.0f, 1.0f, 1.0f, 1.0f);

  // The PS2 browser's grey room: lighter towards the top right, darker down to the bottom left.
  canvas.FillRectGradientV(Rect(0, 0, f.W * s, f.H * s), Color::Hex(0x8E8E8E), Color::Hex(0x3C3C3C));
  canvas.FillRectGradientH(Rect(0, 0, f.W * s, f.H * s), Color(0, 0, 0, 0.35f), Color(1, 1, 1, 0.08f));

  const SaveCard* card = Card();
  const SavedGame* chosen = Selected();
  const bool browsing = mode_ == Mode::Browse;
  if (!browsing) ui.SetInteractionEnabled(false);

  // A save opened: the whole room takes the colours its icon.sys gives, as on the PS2.
  if (!browsing && chosen) {
    const Rect all(0, 0, f.W * s, f.H * s);
    const Color k[4] = {chosen->background[0], chosen->background[1], chosen->background[2], chosen->background[3]};
    canvas.FillTriangle({Vec2(all.x, all.y), Vec2(all.Right(), all.y), Vec2(all.x, all.Bottom())}, {k[0], k[1], k[2]});
    canvas.FillTriangle({Vec2(all.Right(), all.y), Vec2(all.Right(), all.Bottom()), Vec2(all.x, all.Bottom())}, {k[1], k[3], k[2]});
  }

  // White words with a soft shadow, as the browser wrote them.
  const auto say = [&](render::FontId font, float px, float x, float y, Color c, const std::string& text, bool right = false) {
    const float w = canvas.MeasureText(font, px * s, text);
    const float left = right ? x * s - w : x * s;
    canvas.DrawTextBaseline(font, px * s, Vec2(left + 3 * s, f.CapBaseline(font, px * s, y * s) + 3 * s), Color(0, 0, 0, 0.45f * c.a), text);
    canvas.DrawTextBaseline(font, px * s, Vec2(left, f.CapBaseline(font, px * s, y * s)), c, text);
  };
  const Color kTitle(1.0f, 0.93f, 0.25f, 1.0f);  // the chosen save's name, in the browser's yellow

  // Top left: the card and the room left on it.
  say(theme_.fontSemiBold, 56, kMargin, 80, kText, card ? card->name : "Memory cards");
  if (card && card->capacity > 0) {
    u64 used = 0;
    for (const SavedGame& g : card->saves) used += g.bytes;
    say(theme_.fontSemiBold, 34, kMargin, 140, kText, std::format("{} free", SizeText(card->capacity > used ? card->capacity - used : 0)));
  }
  // Under it, whose cards these are and the others to choose from.
  {
    float x = kMargin;
    for (int si = 0; si < static_cast<int>(shelves_.size()); ++si) {
      const auto& cards = shelves_[static_cast<size_t>(si)].cards;
      for (int ci = 0; ci < static_cast<int>(cards.size()); ++ci) {
        const std::string label = std::format("{} {}", shelves_[static_cast<size_t>(si)].gameName, ci + 1);
        const float w = 40.0f + canvas.MeasureText(theme_.fontSemiBold, 30 * s, label) / s;
        if (ui::Button(ui, canvas, dark, CardId(si, ci), f.R(x, 175, w, 52), label, si == shelf_ && ci == card_)) {
          shelf_ = si, card_ = ci, selected_ = 0;
          card = Card();
          chosen = Selected();
        }
        x += w + 12.0f;
      }
    }
  }

  // Top right: the chosen save's name, in two lines where the game broke it.
  if (chosen) {
    float y = 80.0f;
    size_t from = 0;
    while (from <= chosen->title.size()) {
      const size_t nl = chosen->title.find('\n', from);
      say(theme_.fontSemiBold, 56, f.W - kMargin, y, kTitle, chosen->title.substr(from, nl == std::string::npos ? std::string::npos : nl - from), true);
      y += 64.0f;
      if (nl == std::string::npos) break;
      from = nl + 1;
    }
    const std::string details = SizeText(chosen->bytes) + (chosen->modifiedUnix > 0 ? "   " + DateText(chosen->modifiedUnix) : "");
    say(theme_.fontSemiBold, 28, f.W - kMargin, y + 4, kTextDim, details, true);
  }

  // The icons, five to a row, standing free: the chosen one turns in a glow, the others face ahead.
  if (card && browsing) {
    constexpr int kColumns = 5;
    const float cell = std::min(300.0f, (f.W - 2 * kMargin) / kColumns), row = 220.0f, top = 300.0f;
    const float left = (f.W - cell * kColumns) * 0.5f;
    if (card->saves.empty()) {
      const std::string empty = "There are no saves on this card.";
      say(theme_.fontSemiBold, 36, (f.W * s - canvas.MeasureText(theme_.fontSemiBold, 36 * s, empty)) * 0.5f / s, f.H * 0.55f, kTextDim, empty);
    }
    for (int i = 0; i < static_cast<int>(card->saves.size()); ++i) {
      const float x = left + static_cast<float>(i % kColumns) * cell, y = top + static_cast<float>(i / kColumns) * row;
      const ui::Interaction ia = ui.Interact(SaveId(i), f.R(x, y, cell, row));
      if (focusNext_ && i == selected_) {
        ui.SetFocus(SaveId(i));
        focusNext_ = false;
      }
      if (ia.focused) selected_ = i;
      const bool on = i == selected_;
      const float hot = ui.Animate(SaveId(i) ^ 0x5A5A5A5Au, on ? 1.0f : 0.0f);
      const Vec2 centre((x + cell * 0.5f) * s, (y + row * 0.5f) * s);
      for (int g = 0; g < 6; ++g) canvas.FillCircle(centre, (40.0f + g * 14.0f) * s, Color(1, 1, 1, 0.07f * hot));
      DrawIcon(canvas, card->saves[static_cast<size_t>(i)], centre, 170.0f * s, on ? static_cast<float>(t) * 1.4f : 0.0f, 1.0f);
      if (ia.clicked) {
        mode_ = Mode::Actions;
        focusNext_ = true;
      }
    }
    if (focusNext_ && card->saves.empty()) {
      ui.SetFocus(CardId(shelf_, card_));
      focusNext_ = false;
    }
  }

  // Bottom right: what the buttons do, with the PS2 pad's marks.
  {
    const float y = f.H - 70.0f;
    float x = f.W - kMargin;
    const auto hint = [&](int mark, const std::string& word) {
      const float w = canvas.MeasureText(theme_.fontSemiBold, 38 * s, word) / s;
      x -= w;
      say(theme_.fontSemiBold, 38, x, y, kText, word);
      x -= 40.0f;
      const Vec2 c((x + 14.0f) * s, y * s);
      if (mark == 0) {
        const Color blue(0.55f, 0.65f, 1.0f, 1.0f);
        canvas.DrawLine(c + Vec2(-11, -11) * s, c + Vec2(11, 11) * s, 4 * s, blue);
        canvas.DrawLine(c + Vec2(-11, 11) * s, c + Vec2(11, -11) * s, 4 * s, blue);
      } else {
        canvas.StrokeCircle(c, 12 * s, Color(1.0f, 0.45f, 0.4f, 1.0f), 4 * s);
      }
      x -= 50.0f;
    };
    hint(1, "Back");
    hint(0, browsing ? "Enter" : "Choose");
  }
  ui.SetInteractionEnabled(true);

  if (browsing) {
    if (ui.Input().navCancel) result = Result::Leave;
    return result;
  }

  // A save opened: it turning on the left, what can be done with it on the right.
  const float bx = f.W * 0.55f, bw = f.W * 0.45f - kMargin;
  if (chosen) {
    const Vec2 centre(f.W * 0.28f * s, f.H * 0.55f * s);
    for (int g = 0; g < 8; ++g) canvas.FillCircle(centre, (90.0f + g * 22.0f) * s, Color(1, 1, 1, 0.06f));
    DrawIcon(canvas, *chosen, centre, 420 * s, static_cast<float>(t) * 1.4f, 1.0f);
  }
  const float py = 360.0f;

  std::string question;
  std::vector<std::pair<std::string, int>> buttons;  // label, action
  const int other = OtherCard();
  const std::string otherName =
      other >= 0 ? shelves_[static_cast<size_t>(shelf_)].cards[static_cast<size_t>(other)].name : std::string();
  switch (mode_) {
    case Mode::Actions:
      if (other >= 0) buttons.push_back({"Copy to " + otherName, 10});
      buttons.push_back({"Delete", 11});
      buttons.push_back({"Back", 0});
      break;
    case Mode::ConfirmDelete:
      question = "Delete this save? It can't be brought back.";
      buttons = {{"Cancel", 1}, {"Delete", 12}};  // the safe answer first, and focused
      break;
    case Mode::ConfirmCopy:
      question = otherName + " already has this save. Replace it?";
      buttons = {{"Cancel", 1}, {"Replace", 13}};
      break;
    case Mode::Message:
      question = message_;
      buttons = {{"OK", 1}};
      break;
    case Mode::Browse: break;
  }
  float y = py;
  if (!question.empty()) {
    const std::string fitted = question;
    canvas.DrawTextBaseline(theme_.fontSemiBold, 34 * s, Vec2(bx * s, f.CapBaseline(theme_.fontSemiBold, 34 * s, (y + 30) * s)),
                            kText, fitted);
    y += 110;
  }
  int pressed = -1;
  for (size_t i = 0; i < buttons.size(); ++i) {
    const ui::WidgetId id = ActionId(static_cast<int>(i));
    if (focusNext_ && i == 0) {
      ui.SetFocus(id);
      focusNext_ = false;
    }
    if (ui::Button(ui, canvas, dark, id, f.R(bx, y, std::min(bw, 620.0f), 84), buttons[i].first, i == 0)) pressed = buttons[i].second;
    y += 104;
  }
  if (ui.Input().navCancel && pressed < 0) pressed = mode_ == Mode::Actions ? 0 : 1;

  const auto back = [&](Mode to) {
    mode_ = to;
    focusNext_ = true;
  };
  switch (pressed) {
    case 0: back(Mode::Browse); break;  // focus goes back to the save
    case 1: back(mode_ == Mode::Message ? Mode::Browse : Mode::Actions); break;
    case 10: {
      const SaveCard& to = shelves_[static_cast<size_t>(shelf_)].cards[static_cast<size_t>(other)];
      const bool there = chosen && std::any_of(to.saves.begin(), to.saves.end(), [&](const SavedGame& g) { return g.folder == chosen->folder; });
      if (there) {
        back(Mode::ConfirmCopy);
        break;
      }
      [[fallthrough]];
    }
    case 13:
      if (chosen && other >= 0) {
        const bool ok = CopySave(*chosen, shelves_[static_cast<size_t>(shelf_)].cards[static_cast<size_t>(other)]);
        message_ = ok ? "Copied to " + otherName + "." : "The save couldn't be copied.";
        back(Mode::Message);
        result = Result::Changed;
      }
      break;
    case 11: back(Mode::ConfirmDelete); break;
    case 12:
      if (chosen) {
        const bool ok = DeleteSave(*chosen);
        message_ = ok ? "The save was deleted." : "The save couldn't be deleted.";
        back(Mode::Message);
        result = Result::Changed;
      }
      break;
    default: break;
  }
  return result;
}

}  // namespace ssx::launcher
