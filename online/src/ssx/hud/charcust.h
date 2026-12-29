#pragma once

// SSX (2000)'s screen where a rider is dressed. This file is ours; charcust.cpp has the game's own drawing in it.
#include "menu_scene.h"
#include "riders.h"
#include "ssx/online/hud.h"

#include <memory>
#include <string>
#include <vector>

namespace ssx::online::ssx1 {

class CharCustScreen {
public:
  enum class Cursor { Accept, Board, Outfit };
  struct State {
    float width = 640.0f;  // of the screen, 480 high
    Cursor cursor = Cursor::Accept;
    bool choosing = false;  // one of them, with the arrows
    RiderFacts::Board board;  // what they ride: its name, its type, and what it gives them
    float abilities = 1.0f;  // DressingRoom::View::abilities
    int tick = 0, pulseTick = 0;  // 60ths of a second, and when the cursor came to where it is
    bool mods = false;      // whether the button for the mods' outfits is there, or for everybody's boards
    std::vector<std::string> modList;  // while that list is open: all of it, which one is chosen and the first that is shown
    int modChosen = 0, modFirst = 0;
    int leftUntil = 0, rightUntil = 0;  // until which tick an arrow is red
  };
  virtual ~CharCustScreen() = default;
  virtual const std::vector<Image>& Pictures() const = 0;
  // By layer, from back to front; the rider and their board belong before kRiderLayer.
  static constexpr i32 kRiderLayer = 0xD;
  virtual void Draw(const State& state, std::vector<online::HudQuad>& out) const = 0;
  // Where an entry's icon is, and the two buttons that are explained.
  virtual Rect Icon(const State& state, Cursor cursor) const = 0;
  virtual Rect Prompt(const State& state, bool back) const = 0;
  virtual Rect ModPrompt(const State& state) const = 0;
  static constexpr int kModsShown = 5;
  virtual Rect ModRow(const State& state, int line) const = 0;  // of the shown ones; also for one before or after them
};

std::unique_ptr<CharCustScreen> MakeCharCustScreen(const std::string& filesDir, const RiderFacts& rider, float arrows, std::string* error);

}  // namespace ssx::online::ssx1
