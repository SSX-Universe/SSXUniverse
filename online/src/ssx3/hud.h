#pragma once

#include "ssx/online/hud.h"
#include "words.h"

#include <memory>
#include <span>

namespace ssx::online::ssx3 {

// The files the race HUD is made of, unpacked as they are in the install.
struct HudFiles {
  std::span<const u8> layout;    // DATA/UI/OV.LUI
  std::span<const u8> textures;  // DATA/UI/OV_1.SSH
  std::span<const u8> hudFont;   // DATA/FONTS/HUDFONT.SFN
  std::span<const u8> textFont;  // DATA/FONTS/FEFONT.SFN
  std::span<const u8> program;   // SLUS_207.72, for where everything goes
  const Words* words = nullptr;  // the game's own, for the results
  std::span<const u8> effects;   // DATA/TEXTURES/PARTICLE.SSH, for a glow; it does without
  std::span<const u8> lens;      // DATA/TEXTURES/EFFECTS.SSH, for drops on the camera; it does without
  std::span<const u8> hudOutlines, textOutlines;  // the fonts made of the two when the game was installed (vector_font.h); the same
};

// SSX 3's race HUD. Null (with `error`) if the files are damaged.
std::unique_ptr<online::Hud> MakeHud(const HudFiles& files, std::string* error);

}  // namespace ssx::online::ssx3
