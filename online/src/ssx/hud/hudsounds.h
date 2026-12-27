#pragma once

// What of the race display is to be heard, by the numbers that Hud::TakeSounds gives to RideSounds::Play. This file is ours.
namespace ssx::online::ssx1::hud {

enum tHUDSound {
    kHUDSound_PointsCount,
    kHUDSound_CountdownBeep,
    kHUDSound_BoostSection,
    kHUDSound_TenSeconds,
    kHUDSound_MenuMove,
    kHUDSound_MenuSelect,
    kHUDSound_Results,
    kHUDSound_MeterPart = 32 // the first of the boost meter's 14 pieces
};

} // namespace ssx::online::ssx1::hud
