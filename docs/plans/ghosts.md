# Ghosts in SSX Online

Asked for by the owner (27 December 2026): race against an earlier run, kept as what its player held and not as a film of it.

## How it works

SSX Online moves its riders in steps of a sixtieth of a second in every game, whatever the frame rate, and all chance in the
riding comes from a seed. So the same input from the same start gives the same run, to the last bit, and a run is an
`online::Ghost` (`online/include/ssx/online/ghost.h`):

- the played game, course, character, outfit, the computer riders, the event's kind, options and seed, and the game's control layout;
- the controller at each step, only written where it changes. Input is rounded to 16 bits before it is ridden by
  (`Quantised`), so that the ghost has exactly what the run had;
- where the board was at every sixth step. A replay that isn't there goes another way, which shows when riding has changed since,
  and the way the run went is still known;
- the time, the points and when it was. No game data, only content ids.

About 25 KB for a minute. The files may be anybody's: they carry a sum against damage, and everything in them is checked.

What moves on a course goes by the count of steps as well now, where it went by the clock since the course showed.

## What keeps a replay the same

- Nothing that reaches a rider may go by the frame rate, the clock, the settings for how races look, or what is heard. Another
  game's course is now told of the camera as it was after the last step, and not of the one the picture was drawn from.
- A new random number in the riding comes from the race's seed (`EventRules::seed`).
- After changing the riding, old ghosts go another way. That is found by itself and needs no version to be raised.

`--online-record-ghost=<file>` writes a finished run of a test ride, `--online-check-ghost=<file>` rides by it, 20 steps a
frame, and logs whether it was the same run.

## Steps

1. **Done:** the moving ground, the file, the recording and the check.
2. **Done:** a ghost is ridden again while the race loads (`OnlineView::Rehearse`, about a second for three minutes), by all that a
   race has but sound and display, and how it moved is kept (`online::GhostTrack`). Then the course is set back, and the ghost is
   drawn see-through and icy blue beside the player, with its time or points over its head, fainter the closer it is. It bumps into nobody,
   breaks nothing and takes nothing. (A second course that lives along with the race was decided against.) One whose replay goes
   more than half a metre another way glides where it was, as "Old ghost". `--online-ghost=<file>` races against one.
3. **Done:** every run that gets onto the leaderboard (the ten best of each course, kind of event and game) keeps its ghost beside the
   records, in `online/ghosts` of the saves (`online::GhostFileName`), and one that drops off loses it. Single Event's Event
   settings have a Ghost row: off, my best, or one of those ten; Settings > Games > SSX Online turns it on and off during an event.
   Against the best, a run that beats it is the ghost of the next race there, without being ridden again. The race display says
   how far off the ghost is (`OnlineView::ToRival`): the time since it was where the player is, or in a slopestyle the
   points it had there; at the finish the whole. `--online-ghost=best` does it in a test run.
4. Ghosts on the leaderboard, and files to hand to others.
5. Later: online leaderboards that check a run by riding it again.

## Limits so far

- Ghosts are for Single Event only (the owner's decision, 27 December): parties neither record nor show them, as every other
  player's input would have to be kept too.
- Only runs alone or against computer riders are recorded, races and slopestyles; no parties, no freerides, none that ran out of time.
- Runs from before ghosts were kept are on the leaderboard without one.
- An old ghost's points on the way aren't known, so against one of those a slopestyle shows no gap.
- The seed is always 1. It is kept, so it could differ from race to race.
- A phone may work out the riding slightly differently from a PC. Not tried; the check would show it.
