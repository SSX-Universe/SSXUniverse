# SSX Tricky in SSX Online: plan

Status: **proposed** (2026-12-25). Nothing here is a decision until the owner agrees to it; what is decided is in
[ADR 0006](../adr/0006-ssx-online-engine.md). The work items are in [online-todo.md](../online-todo.md) under SSX Tricky.
The port, which this copies from, has [a plan](tricky-port.md) and [a list](../tricky-port-todo.md) of its own.

## Already settled (ADR 0006)

- Tricky's code for SSX Online is **copied**, not rewritten, and its module is never loaded for it. The copies go in
  `online/src/tricky/game/`, at the decomp's paths, in the namespace `ssx::online::tricky::game`, changed only where needed
  and marked `// ONLINE:`. The port and its prepared tree are only read.
- A game joins through `online::Content` (courses, riders, outfits) and `online::Style` (riding, camera, tricks, points,
  race display, sounds). It loads and draws its own courses.
- The rest of the engine knows no game's names, units or rules. Content ids are `tricky/course/<code>` and
  `tricky/rider/<name>`.

## What there is to work with

Looked up on 25 December 2026: decomp commit `74cfed23`, the port's prepared tree, and an install of the NTSC-U disc.

**The port.** It rides Garibaldi from the front end to the finish and the results, with its own drawing, sound and music.
Every other course has loaded and run for half a minute, but nobody has ridden them properly yet. It has no recorder for
rides like SSX 3's, which is what a copy is checked against. Its steps are being made to run at any frame rate right now
(`ps2/tick.h`), which touches most files of the riding.

**Riding has to be copied fresh.** SSX 3 was built on Tricky, but its riding was largely written anew. Functions with the
same name in both, and how many of those have nearly the same body (by comparing their text, so a rough measure):

| Folder | Functions in Tricky | Same name in SSX 3 | Nearly the same |
| --- | --- | --- | --- |
| `ai` (riding, tricks, computer riders) | 667 | 126 | 7 |
| `camera` | 124 | 0 | 0 |
| `animation` | 129 | 3 | 0 |
| `object` (what moves and breaks) | 289 | 74 | 15 |
| `intersect` (collisions) | 153 | 61 | 16 |
| `path` | 35 | 26 | 10 |
| `render` | 408 | 172 | 36 |
| `sound` | 739 | 331 | 193 |

So the way SSX 3 was brought in carries over, and its classes around the copied code are the pattern to follow, but only
the sound has much code in common.

**It is smaller.** Riding, camera, animation, collisions, objects, paths, course and effects are about 45,000 lines
together. SSX 3's copy is 126,000 lines in all, with its drawing, sound and menus.

**Courses are simpler to load.** Each is one archive of 2.5 to 5.5 MB in `DATA/MODELS`, loaded whole: nothing comes in as
riders go down, which was behind many of SSX 3's peak troubles. An archive holds its models and ground (`.pbd`), textures,
light maps and sky (`.ssh`), lights (`.ltg`), scripts (`.ssf`), paths for races (`.aip`) and for showoffs (`.sop`), and
places that sound (`.adl`). SSX-Library reads most of these, to check our reading against.

**Ten courses, twelve riders.** Garibaldi, Snowdream, Elysium Alps, Mesablanca, Merqury City, Tokyo Megaplex, Aloha Ice Jam,
Alaska, Pipedream and Untracked. The game's table also has a Big Air Dome, whose course isn't on the disc, and the trick
tutorial. Each rider has a body and a head, and suits, boots and boards that are textures over them.

## What the engine lacks for it

These are every game's, to be added in neutral terms and tested without Tricky:

| What | Why |
| --- | --- |
| Laps | Tokyo Megaplex is ridden three times round. `CourseRoute` and `Race` only know a way from a start to a finish. |
| An event of one game with another's rider | Today the course's game also gives the riding, and a character from another game is swapped for one of its own (`startOnline` in `app/src/main.cpp`). |
| Lists for more than one game | The app fills the lobby's maps, characters and options for SSX 3 alone. |

Three things to watch in the copies:

- **Six riders.** Tricky's tables hold six (`kMaxRiders`). A party can be six players and up to eight computer riders. The
  tables have to be sized from one number that can grow (AGENTS.md 8b).
- **Two copies of EA's speech library in one program.** SSX 3's copy is C, whose names have no namespace, so Tricky's must be
  put in one or the two would clash when linked.
- **Its own kinds of ground.** Tricky has kinds of its own (such as chutes, and several nobody has identified) that
  `GroundKind` has no word for. The engine gets the nearest kind; Tricky's own number travels in `Course::details`, for its
  own riding.

What the two games' copies both need and is ours, not theirs (4-byte pointers and their arena, the worker threads, the
SSE wrappers), can move from SSX 3's folder to a shared one, now that there are two that use it. Only what turns out to be the
same: the sound code is compared function by function first.

## Steps

Each ends with something to look at, and SSX 3 has to ride exactly as before after each (`--online-check-ride` and the
tests).

1. **Groundwork.** `online/src/tricky` with its library, content ids and place in the app's list of games; the lobby filled
   from any number of games; laps in the engine. Tricky's list of courses and riders goes in `games/tricky`, and their lobby
   pictures come from its importer, so both are agreed with the port's session. Nothing of Tricky shows in SSX Online until
   step 3 works.
   *Done when* the tests have a made-up second game with a course of three laps.
2. **A course to look at.** Tricky's course loading and drawing (`world/coursedata`, `main/courseresolve*`,
   `render/`, and the port's `graphics_*`), as an `online::CoursePicture`, and its ground, rails, paths, start and finish
   read into `online::Course`. Garibaldi first, then the other nine.
   *Done when* all ten can be flown through and look as in the port, side by side, on Vulkan and Direct3D 12.
3. **Riding alone.** Riding, controls, tricks, points, animation, collisions and camera (`ai/`, `animation/`, `camera/`,
   `intersect/`, `path/`), what moves and breaks on the course (`object/`), snow spray, and the riders in their first outfits.
   *Done when* a ride recorded in the port is the same here within a stated distance, and all ten courses can be ridden to
   the finish.
4. **A whole race.** The race display and results, sound, announcer and music, computer riders, event settings, and choosing
   an outfit and board.
   *Done when* a race and a showoff against five computer riders on every course play through in Single Event.
5. **Together.** What others have to know of a Tricky rider (flights, tricks, sounds, hits) sent and checked like SSX 3's;
   raising `kCompatibility`; a waiting room if there is to be one.
   *Done when* two machines finish a race on Garibaldi, also with the connection made bad on purpose.
6. **Mixing.** See below.

## Mixing the games

The aim in ROADMAP Phase 9 is that course, rider and riding can come from different games. That is three separate pieces of
work, from easy to hard:

- **Tricky's riding on SSX 3's courses, and the other way round.** The riding already meets a course only through the engine's
  types. But a course played with another game's riding is drawn by the engine's own renderer, not by its game, so Tricky's
  courses then also need their looks read into `online::Course`. The better way may be to let a game's drawing come from its
  content instead of its riding; to be settled in step 2, before Tricky's drawing is built on the present way.
- **Things on the course.** Boosts, breaking glass and scripts belong to the course's game. With another game's riding they
  only stand there today.
- **A rider from another game.** Their skeleton and animations are made for their own game's riding. Someone from Tricky
  riding as SSX 3 does needs their bones matched to SSX 3's, and has no moves for tricks their game doesn't have.

So the first version keeps an event to one game: its course, riders and riding. Both games can be chosen, one event at a
time.

## When to start

- **Steps 1 and 2 can start now.** They don't touch what the port is changing.
- **Step 3 waits for three things from the port:** its frame rate work saved in `port.patch` (copied earlier, the riding
  would have to be done twice); every course ridden through once by somebody; and a recorder for rides and views like SSX 3's
  (`record_ride`, `record_view`), with repeatable races.
- What the port fixes later doesn't reach the copy by itself. Each copied file is noted with the commit it came from, so that
  later fixes can be looked up and taken over.

## Questions for the owner

1. **One game for each event at first**, and mixing afterwards as a step of its own? Proposed: yes.
2. **Event types:** Race as Tricky's race, and Slopestyle as its Showoff, with its own time limits, on every course. Proposed:
   yes, as Settings > Games > SSX Tricky > Unrestrict tracks does in the port.
3. **Outfits and boards:** all open from the start, as with SSX 3? In Tricky they are earned, and boards differ in how they
   ride. Proposed: all open.
4. **The lobby:** which place of Tricky's should a party wait in? Its character select stage is there and drawn by the port.
   Proposed: that, and the plain list of players until step 5.
