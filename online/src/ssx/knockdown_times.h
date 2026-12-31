#pragma once
// How long a knockdown lasts on each course, in seconds. The game has no times for one, so these are ours, to change by feel: a
// fifth more than the slowest of six riders needed to the bottom (31 December 2026), and at least a minute. Any other course gets
// one by its length.

#include <algorithm>
#include <cmath>
#include <optional>
#include <string_view>

namespace ssx::online::ssx1 {

struct KnockdownTime {
  std::string_view course;
  int seconds;
};

inline constexpr KnockdownTime kKnockdownTimes[] = {
    // SSX (2000)
    {"ssx/course/snow", 210},
    {"ssx/course/elysium", 450},
    {"ssx/course/mesa", 330},
    {"ssx/course/merquery", 310},
    {"ssx/course/megaplex", 450},
    {"ssx/course/aloha", 220},
    {"ssx/course/pipe", 130},
    {"ssx/course/untrack", 380},
    // SSX Tricky
    {"tricky/course/gari", 280},
    {"tricky/course/snow", 230},
    {"tricky/course/elysium", 440},
    {"tricky/course/mesa", 290},
    {"tricky/course/merquer", 370},
    {"tricky/course/megaple", 360},
    {"tricky/course/aloha", 200},
    {"tricky/course/alaska", 420},
    {"tricky/course/pipe", 100},
    {"tricky/course/untrack", 350},
    // SSX 3: races, slopestyles, big airs, half pipes, backcountry, whole peaks
    {"ssx3/course/ARA1", 250},
    {"ssx3/course/BRA2", 250},
    {"ssx3/course/CRA3", 260},
    {"ssx3/course/DRA4", 300},
    {"ssx3/course/ERA5", 270},
    {"ssx3/course/ASS1", 210},
    {"ssx3/course/DSS2", 210},
    {"ssx3/course/ESS3", 190},
    {"ssx3/course/ABA1", 60},
    {"ssx3/course/CBA2", 60},
    {"ssx3/course/EBA3", 60},
    {"ssx3/course/BHP1", 60},
    {"ssx3/course/CHP2", 60},
    {"ssx3/course/EHP3", 60},
    {"ssx3/course/ABC1", 260},
    {"ssx3/course/DBC2", 270},
    {"ssx3/course/EBC3", 230},
    {"ssx3/course/PEAK1", 990},
    {"ssx3/course/PEAK2", 1490},
    {"ssx3/course/PEAK3", 2200},
};

inline std::optional<double> KnockdownSeconds(std::string_view course, float metres) {
  for (const KnockdownTime& t : kKnockdownTimes) {
    if (t.course == course) return t.seconds;
  }
  constexpr float kPace = 12.0f, kTens = 10.0f;  // metres a second
  if (!(metres > 0.0f)) return std::nullopt;
  return std::max(std::ceil(metres / kPace / kTens), 6.0f) * kTens;
}

}  // namespace ssx::online::ssx1
