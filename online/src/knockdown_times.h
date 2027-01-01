#pragma once
// How long a knockdown lasts on each course, in seconds, whichever game it is played as. No game has times for one, so these are ours, to change by feel: well over
// a third more than the slowest of six riders needed in a race to the bottom (31 December 2026), as fighting holds everybody up, and
// at least a minute. Any other course gets one by its length.

#include <algorithm>
#include <cmath>
#include <optional>
#include <string_view>

namespace ssx::online {

struct KnockdownTime {
  std::string_view course;
  int seconds;
};

inline constexpr KnockdownTime kKnockdownTimes[] = {
    // SSX (2000)
    {"ssx/course/snow", 250},
    {"ssx/course/elysium", 520},
    {"ssx/course/mesa", 380},
    {"ssx/course/merquery", 360},
    {"ssx/course/megaplex", 520},
    {"ssx/course/aloha", 260},
    {"ssx/course/pipe", 150},
    {"ssx/course/untrack", 440},
    // SSX Tricky
    {"tricky/course/gari", 330},
    {"tricky/course/snow", 270},
    {"tricky/course/elysium", 510},
    {"tricky/course/mesa", 340},
    {"tricky/course/merquer", 430},
    {"tricky/course/megaple", 420},
    {"tricky/course/aloha", 230},
    {"tricky/course/alaska", 490},
    {"tricky/course/pipe", 120},
    {"tricky/course/untrack", 410},
    // SSX 3: races, slopestyles, big airs, half pipes, backcountry, whole peaks
    {"ssx3/course/ARA1", 290},
    {"ssx3/course/BRA2", 290},
    {"ssx3/course/CRA3", 300},
    {"ssx3/course/DRA4", 350},
    {"ssx3/course/ERA5", 320},
    {"ssx3/course/ASS1", 250},
    {"ssx3/course/DSS2", 250},
    {"ssx3/course/ESS3", 220},
    {"ssx3/course/ABA1", 60},
    {"ssx3/course/CBA2", 60},
    {"ssx3/course/EBA3", 60},
    {"ssx3/course/BHP1", 60},
    {"ssx3/course/CHP2", 60},
    {"ssx3/course/EHP3", 60},
    {"ssx3/course/ABC1", 300},
    {"ssx3/course/DBC2", 320},
    {"ssx3/course/EBC3", 270},
    {"ssx3/course/PEAK1", 1140},
    {"ssx3/course/PEAK2", 1720},
    {"ssx3/course/PEAK3", 2530},
};

inline std::optional<double> KnockdownSeconds(std::string_view course, float metres) {
  for (const KnockdownTime& t : kKnockdownTimes) {
    if (t.course == course) return t.seconds;
  }
  constexpr float kPace = 12.0f, kTens = 10.0f;  // metres a second
  if (!(metres > 0.0f)) return std::nullopt;
  return std::max(std::ceil(metres / kPace / kTens), 6.0f) * kTens;
}

}  // namespace ssx::online
