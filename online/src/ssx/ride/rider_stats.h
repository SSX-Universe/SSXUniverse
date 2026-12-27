#pragma once

namespace ssx::online::ssx1::ride {

// The four stats that the menus show, from a rider's sixteen abilities (cGameData::averageStats).
void averageRiderStats(unsigned char* out, const unsigned char* values);
inline constexpr int kRiderAbilities = 16;

}  // namespace ssx::online::ssx1::ride
