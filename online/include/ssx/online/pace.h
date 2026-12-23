#pragma once

namespace ssx::online {

// How long pictures last, for moving what is in them. A display shows them evenly, but when the program gets to measure
// that varies by a tenth or more, and what goes by would jerk past whom the camera follows. This gives each picture about
// as long as they usually last and makes up what that leaves over time a little at a time. All the time that passes comes
// out in the end; a hitch, or another frame rate, at once.
class Pace {
public:
  // Seconds as measured since the last picture; below zero when a shared clock is put right. Returns those to move by.
  double Step(double measured);

private:
  double usual_ = 0.0;
  double owed_ = 0.0;
};

}  // namespace ssx::online
