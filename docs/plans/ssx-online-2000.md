# SSX (2000) in SSX Online: plan

Status: **waiting** (2026-12-27) for the port's move to the newest decomp commit; no code is copied before that. The owner's order: levels,
then characters, then gameplay, with systems like those of SSX Tricky and SSX 3. What holds for every game is in
[ADR 0006](../adr/0006-ssx-online-engine.md), what was learned with the second game in [tricky-online.md](tricky-online.md), and the
port in [ssx-port.md](ssx-port.md).

## How it joins

As the other two: a library `online/src/ssx`, with the game's own code copied to `online/src/ssx/game/` at the decomp's paths, in a
namespace of its own and marked `// ONLINE:` where changed; `online::Content` for courses and riders, `online::Style` for riding;
content ids `ssx/course/<code>` and `ssx/rider/<name>`; one more line in `kOnlineGames`. The port is only read. The engine, the
launcher and the other games' folders learn nothing of it, except where another game's riding has to know a kind of thing it has
never met.

## What there is to work with

Measured on the port's prepared tree (decomp `dbadd637`) and an install of the NTSC-U disc; to be done again after the upgrade.

**Courses.** Nine archives in `DATA/MODELS`, each loaded whole: Snowdream, Elysium Alps, Mesablanca, Merqury City, Tokyo Megaplex,
Aloha Ice Jam, Pipedream, Untracked and the warm-up course. The files in them aren't Tricky's: the world is in `.wdf`, `.wdr`, `.wdx`,
`.wds` and `.wfx` where Tricky has `.pbd` and `.ssf`; textures, light maps and sky are `.ssh` and the sky's model an `.mdr`; paths are
`.aip`. There are no `.ltg`, `.sop` or `.adl` files. So the reading has to come from SSX's code, not from ours for Tricky.

**The code.** Share of the lines of SSX's file that also stand somewhere in Tricky's decomp, for the files we copied for Tricky:

| Part | Also in Tricky |
| --- | --- |
| Trees, lines and collisions | 72 to 91% |
| Paths | 69 to 71% |
| Air, ground and rail motion, computer riders | 44 to 56% |
| Things on the course | 23 to 57% |
| Rider, controls, spins | 21 to 42% |
| Tricks and points (`ridermetrix`, `riderstats`) | 2 to 16% |
| Animation (`boarderanim`) | 3% |

So the classes around the copies can follow Tricky's, but the copies come fresh from SSX. What is the same in both after all may be
shared once it is seen to be; structures read from files as they lie never are.

## Steps

1. **Groundwork.** Done: the lobby lists the eight courses and eight riders (`games/ssx/include/ssx/games/ssx/events.h`) with
   pictures cut from the loading screens (`games/ssx/src/lobby_pictures.cpp`, importer version 5), and says that they can't be played
   yet. They have no content ids until there is a library that can load them, which comes with the levels.
2. **Levels.** The world files read by the game's loading code into `online::Course`: ground, models, textures, light maps, sky,
   rails, paths, start and finish; then what moves, breaks, boosts and sounds, run by the game's own code as `online::CourseLife`.
   Damaged files are refused (`ValidCourse`). *Done when* every course looks as in the port beside it, on both drivers, and can be
   ridden to the finish under Tricky's and SSX 3's riding.
3. **Characters.** Bodies, suits and boards, the outfit lists, their pictures, and `Character::anatomy`, so that both other games can
   ride with them. *Done when* each stands in the lobby and races under both.
4. **Gameplay.** Riding, controls, tricks, points, animation, camera, computer riders, then the race display, results, sounds, voices
   and music, then what a party sends (raising `kCompatibility`), and last the other games' riders and courses under SSX's riding.
   *Done when* a ride recorded in the port is the same here within a stated distance, and all mixes finish.

## To be found out

- Found out: the port records rides (`--game-option=record_ride=<file>`, `record_view=<file>`; format in
  `games/ssx/port/game/tick.cpp`), which step 4's comparison needs. Not tried from here yet.
- The port moves to decomp `868c23c9`. Said of `dbadd637` and not yet checked: trick-name tables off by one, two grabs swapped, the
  board trail's sides swapped, wrong values for `AnimLean`, `RailBoardTolScale`, `BoostPulse` and `BoostPulseHold`; its `tVenue`
  names are in Tricky's order and wrong. Look at these again in the new tree before step 4.
- Found out: the table of riders goes on after the eight with sixteen names that have no files of their own.
- Names of SSX's speech library clash with the other two's unless they are put in a namespace.
- Which events the warm-up course has: it may only be for the lessons. It isn't listed until that is known.
- Whether Untracked has races, or only freeriding.
