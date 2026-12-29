# SSX Tricky in SSX Online: plan

Status: **proposed** (2026-12-25), with the owner's answers under "Decided by the owner". What is decided for every game is
in [ADR 0006](../adr/0006-ssx-online-engine.md). The work items are in [online-todo.md](../online-todo.md) under SSX Tricky.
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
Every other course has loaded and run for half a minute, but nobody has ridden them properly yet. (As it was
then: it has had a recorder for rides, and steps at any frame rate, since.)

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
tutorial. Each rider has a body and a head, and suits, boots and boards that are textures over them. Mix Master Mike,
the cheat character, has one of each, and rides with Kaori's size and place.

## What the engine lacks for it

These are every game's, to be added in neutral terms and tested without Tricky:

| What | Why |
| --- | --- |
| Laps | Tokyo Megaplex is ridden three times round. *Done:* `CourseRoute::laps`. |

Three things to watch in the copies:

- **Six riders.** Tricky's tables hold six (`kMaxRiders`). A party can be 16 riders, up to eight of them computer riders. The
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

1. **Groundwork.** *Done:* the lobby's lists come from any number of games, Tricky's courses and riders among them, and
   the menu lets them be mixed. The lobby says what of the choices can't be played yet. Tricky's importer makes their pictures from the loading screens' cards. `online/src/tricky` has
   its library, content ids and place in the app's list of games. Laps are in the engine (`CourseRoute::laps`).
   *Done when* the tests have a made-up second game with a course of three laps.
2. **A course to look at.** *Mostly done, another way:* the owner asked for Tricky's courses under SSX 3 first, so they are
   read whole into `online::Course` by the game's own loading code and drawn by the engine's renderer, which works whichever
   game is played. All ten can be ridden to the finish. What was planned: Tricky's course loading and drawing (`world/coursedata`, `main/courseresolve*`,
   `render/`, and the port's `graphics_*`), as an `online::CoursePicture`, and its ground, rails, paths, start and finish
   read into `online::Course`. Garibaldi first, then the other nine.
   *Done when* all ten can be flown through and look as in the port, side by side, on Vulkan and Direct3D 12.
3. **Riding alone.** *Riding is done*, with all riders, outfits and boards: controls, tricks, points, animation, collisions,
   rails, falls, boost and the computer riders are copies in `online/src/tricky/ride`, around which `race_stage.cpp` stands in
   for the game's race. All ten courses can be ridden to the finish, and so can another game's. The
   camera is the game's too (`ride/camera`), without the flights over the course before a race. Trails, spray
   and boost ribbons are the game's (`ride/ai/boarderrender.cpp`, `ride/render`), handed to the engine by `ride/thrown.cpp`.
   *Done when* a ride recorded in the port is the same here within a stated distance, and all ten courses can be ridden to
   the finish. Taken one step at a time from the recorded state (`--online-check-ride`; the recordings are the game's demo
   races, where the player has a computer rider's abilities), the speed after the step differs by:

   | Recording | On the ground, half / 90% / 99% of steps | In the air, 99% |
   | --- | --- | --- |
   | Garibaldi, Mac | 0.0002 / 0.001 / 0.003 cm/s | 0 |
   | Aloha Ice Jam, Mac | 0.0001 / 0.0006 / 0.19 cm/s | 0.006 cm/s |
   | Alaska, Eddie | 0.07 / 1.5 / 11 cm/s | 0.002 cm/s |

   What a recording leaves out can't be compared: other riders' bumps, things on the course, and how somebody tumbles. Left
   to itself from the gate, the ride stays within a metre of the game's for about 70 steps, for a reason not found yet.
4. **A whole race.** The race display and results, sound, announcer and music, computer riders and event settings.
   *Done so far:* the computer riders, the race display and results (`online/src/tricky/hud`), and
   the sounds, voices and music (`online/src/tricky/racesound`).
   *Done when* a race and a showoff against five computer riders on every course play through in Single Event.
5. **Together.** What others have to know of a Tricky rider (flights, tricks, sounds, hits) sent and checked like SSX 3's;
   raising `kCompatibility`; and the lobby in Tricky's style (below).
   *Done when* two machines finish a race on Garibaldi, also with the connection made bad on purpose.
   *Done so far:* all but the lobby. Two players and two computer riders finish Garibaldi on one computer with 150 ms delay
   and a tenth of the packets lost. Not tried between two computers.
6. **Mixing.** See below.

## Mixing the games

`--online-game=tricky|ssx3` picks whose rules a test run goes by, whatever its course and rider are from.

The aim in ROADMAP Phase 9 is that course, rider and riding can come from different games. That is three separate pieces of
work, from easy to hard:

- **Tricky's riding on SSX 3's courses, and the other way round.** The riding already meets a course only through the engine's
  types. But a course played with another game's riding is drawn by the engine's own renderer, not by its game, so Tricky's
  courses have their looks read into `online::Course`. *Done for Tricky's courses under SSX 3.* What the played game has to
  add or change for a course of another's is in its own `Style::AdaptCourse` (ADR 0006), so a further game only brings its
  content and that one function.
- **Things on the course.** Boosts, breaking glass and scripts belong to the course's game. With another game's riding the
  course's game still runs them (`online::CourseLife`). *Done both ways:* Tricky's by `online/src/tricky/course_life.cpp`,
  SSX 3's by `online/src/ssx3/course_life.cpp`, which also draws its course itself (`CourseLife::Picture`).
- **A rider from another game.** Their skeleton and animations are made for their own game's riding. *Done for Tricky's
  riders under SSX 3:* a character says what its bones are in neutral terms (`Character::anatomy`), and the played game puts
  its own skeleton into that body (`Style::AdaptCharacter`, ADR 0006), so they have all of that game's tricks. *Done for SSX 3's
  riders under Tricky too* (`online/src/tricky/guest_riders.cpp`).

So riders, courses and riding of the two games can be mixed in every way.

## When to start

- **Steps 1 and 2 can start now.** They don't touch what the port is changing.
- Step 3 waited for the port's frame rate work and its recorder (`record_ride`, `record_view`); both are there.
- What the port fixes later doesn't reach the copy by itself. Each copied file is noted with the commit it came from, so that
  later fixes can be looked up and taken over.

## A lobby in Tricky's style

Asked for by the owner, and there since 26 December 2026. The first plan was the stage of the character select; the owner
chose the middle of the map selection area instead, with the camera turning as it does round the gondola.

- **The place:** the ring of ten screens in the front end's own world (`DATA/MODELS/SSXFE.BIG`), 85 m around the point where
  the game's camera stands to choose a course (`fecam_venueSelect_...`). `LoadVenueRing` (`online/src/tricky/venue_ring.cpp`)
  makes an `online::WaitingRoom` of it. The riders stand in a bow in the middle and pass the time as whoever isn't chosen
  does in the game's character select.
- **The chosen course:** the camera looks at its screen, which shows its film (`DATA/VIDEO/<code>.SSS`). Every screen is
  looked at alike, so a change of map is a turn round the middle: `app::LobbyRoom` swings the camera and everybody together
  when a room gives way to another with the same middle. For a map of another game it looks at the first screen, which
  shows the picture that the lobby has of it (`WaitingRoom::screen`, `OnScreen`).
- **When it changes:** the room is that of the *event's* game, so that everybody in a party sees the same one, and changes as
  soon as the host changes the game. The menu lets a character be from another game than the event, so the two can differ.
- **The sky:** `WaitingRoom::underCourseSky` says whether a room hangs in the chosen course's sky, as the gondola does. This
  one is a world of its own.
- **In Single Event:** it has no room for SSX 3 either. Not asked for so far.
- **The look of the menu itself** (letters, colours, sounds) follows Settings > Launcher > Launcher style today, but for the
  outfit screen, which is the rider's own game's (owner, 2026-12-25); never the
  event's game, which was the owner's decision. Tricky's importer already makes such a style (`art/style`), so the lobby could
  take it on while the game is Tricky. To be asked when this is started, since it changes that decision.

## Decided by the owner (2026-12-25)

1. **One game for each event at first**, to have everything working; mixing afterwards. The menu
   shares its map and character lists between the games already, and says what can't be played yet.
2. **Event types:** Race is Tricky's race and Slopestyle its Showoff, with its own time limits, on every course.
3. **Outfits and boards** are all open from the start.
4. **The lobby** is in Tricky's style when the game is Tricky, as above.
5. **The outfit screen** looks like the game's own for a Tricky rider, and SSX 3's for one of its.
