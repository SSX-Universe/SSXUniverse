#pragma once

// What the game's menus and displays are made of, read from the player's install: letters, words and pictures. Checked here, as
// the game's UI code (game/ui) trusts them. Its screens are in screens.h.
#include "ssx/core/image.h"
#include "ssx/games/common/ea_refpack.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/online/hud.h"
#include "words.h"

#include "fe/hudworld.h"

#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ssx::online::ssx3 {

// The console's alpha, 128 for solid, as everyone else has it.
void Widen(Image& image);
// A font's letters for the game's cFont, which refers to `file` from then on, and the picture they are on, added to `pictures`.
bool ReadFont(std::span<const u8> file, game::cFont& font, std::vector<Image>& pictures);
// The same picture with its letters larger and sharp, each in the same place of it, or drawn from their outlines (the port's
// font_letters.cpp).
Image SharpLetters(std::span<const u8> file, std::span<const u8> outlines = {});
// Into the one byte a letter that the fonts have.
std::string Plain(std::string_view text);

// The game's words, as its UI looks them up.
class Locale final : public game::cUILocaleInterface {
public:
  void Read(const Words& words) { words_ = &words; }
  void Done() { words_ = nullptr; }  // whatever is asked for from now on has been before
  unsigned short* getStringByHash(unsigned int hash) override;
  // All that a screen of the game's says (tUIScreenData).
  void Remember(const std::vector<char>& screen);

private:
  const Words* words_ = nullptr;
  std::map<unsigned int, std::vector<unsigned short>> known_;
};

// Has `read` see what is in a file that may be packed.
template <class Read>
bool Unpacked(std::span<const u8> file, Read read) {
  if (!games::common::IsRefPack(file)) return read(file);
  std::vector<u8> bytes;
  return games::common::RefPackDecompress(file, bytes) && read(bytes);
}

// cUITextureBank::setData: where on which sheet each picture of a .lui file is. False if the file is damaged.
bool FindElements(std::span<const u8> lui, const std::vector<games::common::ShapeImage>& sheets, game::cUITextureBank& bank);
// Adds the sheets of which something has been looked for by now to `pictures`, and forgets all other elements. Nothing may
// refer to one.
void KeepUsed(game::cUITextureBank& bank, const std::vector<games::common::ShapeImage>& sheets, std::vector<Image>& pictures);

// What the game has drawn, back to front.
void TakeQuads(const game::cHUDWorld& world, std::vector<online::HudQuad>& out);

}  // namespace ssx::online::ssx3
