// Where a course's moving things are drawn between two steps of the race (online/src/ssx3/game/port/between_steps.h).
#include "port/between_steps.h"

#include "test_framework.h"

namespace ssx::online::ssx3::game {
extern float gBoardTrailBetween;  // visualfx/boardtrailfx.h: how far a picture lies between the last two steps
}

using namespace ssx::online::ssx3::game;

SSX_TEST(Ssx3ThingsAreDrawnBetweenSteps) {
  const auto at = [](float x) {
    t4Matrix m = t4Matrix::Identity;
    m.Matrix.M[3][0] = x;
    return m;
  };
  const int thing = 0, other = 0;
  const auto shown = [&](const void* of, const t4Matrix& now, float between) {
    gBoardTrailBetween = between;
    return port::between_steps(of, &now, 1)->Matrix.M[3][0];
  };
  port::world_stepped();
  CHECK_EQ(shown(&thing, at(100.0f), 0.5f), 100.0f);  // nothing is known of where it was
  port::world_stepped();
  CHECK_EQ(shown(&thing, at(110.0f), 0.0f), 100.0f);
  CHECK_EQ(shown(&thing, at(110.0f), 0.5f), 105.0f);  // however many pictures a step has
  CHECK_EQ(shown(&thing, at(110.0f), 1.0f), 110.0f);
  CHECK_EQ(shown(&other, at(7.0f), 0.5f), 7.0f);
  port::world_stepped();
  CHECK_EQ(shown(&thing, at(5000.0f), 0.5f), 5000.0f);  // put elsewhere: it wasn't in between
  port::world_stepped();
  port::world_stepped();
  CHECK_EQ(shown(&thing, at(5010.0f), 0.5f), 5010.0f);  // not drawn for a step
  // Turned right round: neither is halfway of that a place it was in.
  port::world_stepped();
  t4Matrix turned = at(5010.0f);
  turned.Matrix.M[0][0] = turned.Matrix.M[1][1] = -1.0f;
  gBoardTrailBetween = 0.5f;
  CHECK_EQ(port::between_steps(&thing, &turned, 1)->Matrix.M[0][0], -1.0f);
  gBoardTrailBetween = 1.0f;
}
