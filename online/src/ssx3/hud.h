#pragma once

#include "ssx/online/hud.h"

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
  std::span<const u8> effects;   // DATA/TEXTURES/PARTICLE.SSH, for a glow; it does without
};

// SSX 3's race HUD; `exactTimes` shows thousandths of a second. Null (with `error`) if the files are damaged.
std::unique_ptr<online::Hud> MakeHud(const HudFiles& files, bool exactTimes, std::string* error);

}  // namespace ssx::online::ssx3
