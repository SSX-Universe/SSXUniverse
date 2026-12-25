#pragma once

// What of the race display is to be heard, by the numbers that Hud::TakeSounds gives to RideSounds::Play. This file is ours.
namespace ssx::online::tricky::hud {

enum tHUDSound {
    kHUDSound_PointsCount,
    kHUDSound_CountdownBeep,
    kHUDSound_TenSeconds,
    kHUDSound_MenuMove,
    kHUDSound_MenuSelect,
    kHUDSound_MenuBack,
    kHUDSound_Results
};

} // namespace ssx::online::tricky::hud
