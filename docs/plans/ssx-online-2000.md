# SSX (2000) in SSX Online: plan

Status: **step 2, the levels, is done** (2026-12-27); characters are next. The code is copied from decomp `868c23c9`. The owner's order: levels,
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
2. **Levels.** Done. The world files are read by the game's loading code into `online::Course` (`course_files.cpp`, `content.cpp`),
   and what moves, breaks, cheers, blows, boosts and sounds is run by the game's own code (`course_life.cpp`, `course_scripts.cpp`,
   `course_sounds.cpp`, over `game/`). Damaged files are refused (`course_check.cpp`), and what gets through does no harm
   (`tests/test_online_ssx.cpp`). All eight courses are ridden to the finish by a script under SSX 3's and SSX Tricky's riding.
   Compared by eye with the port: the starts of Snowdream and Tokyo Megaplex only. Elysium Alps and Tokyo Megaplex were looked at on
   both drivers. The sounds were checked by the log, not by ear.
3. **Characters.** Done. A rider is joined from body, head and board (`rider_model.cpp`), named, sized and dressed by what the game's
   program says (`riders.cpp`), and stands in the menus by the game's own animation code (`standing.cpp`, over `game/animation`), whose
   files are checked first. Both other games ride with them. They are dressed on
   the game's own screen (`dressing.cpp`, `menu_scene.cpp`, `hud/charcust.cpp`).
4. **Gameplay.** Done but for one check. The game's own riding, controls, tricks, points, animation, camera and computer riders
   (`online/src/ssx/ride`), race display and results (`hud`), sounds, announcer, voices and music (`racesound`), and what a party
   sends (`kCompatibility` 23). A scripted rider finished every course of this game's alone, but for Aloha Ice Jam, where it only
   does so among computer riders, as the script never jumps. Races on courses of SSX 3's and SSX Tricky's with riders of all three
   games finish as well. Held against rides recorded in the port (`record_ride`, `record_view`; how is in [ssx-port.md](ssx-port.md)),
   the riding is the game's to thousandths of a cm/s; what is left, crashes and Tokyo Megaplex, is in [online-todo.md](../online-todo.md).

## Found out about the levels

- How far a texture has slid is kept in the model, not the thing (`cUVScrollNode::render`), so everything drawn from that model slides, though only one has the script: 359 things on seven courses. In SSX Tricky each has its own script.
- A spline piece's flag 1 means first and 2 last; the decomp has the names the wrong way round. Gondolas' ways are rings in the file.
- What breaks into pieces (`ATYPE_MESHANIM`) is 44 bytes long in the files, though the game's record of it has 48: nothing reads the last number.
- Tokyo Megaplex's riders start just before its lap line, so the game says "3 laps to go" at once; both games count down from 4.
- The first nine scripts of a course are the race's own (countdown, go, race, showoff and so on), started for no thing.
- Lists of sounds around a place name boxes that the file doesn't have, on several courses: those are passed over.
- What goes along a way is drawn as bright as it is, without the light of its place; its rope is the way itself, drawn as a line. It is
  only there for as long as the thing has a node, which its script gives it with a debounce that never ends.
- The model of a fence or flag is told by the size of its packet with the tag after it (400), not by its data (384).
- `t4Vector offsets[16] = {}` isn't cleared: its constructor leaves the memory as it was.
- A crowd is drawn as copies of a few models, each lit in one of up to eight ways.
- Courses with laps: the lap line counts only on the way that it lies on, as others pass near it (`online/src/race.cpp`).
- Pipedream has two bowls to do tricks in below the rails after the first tunnel. A scripted ride that falls into one takes minutes to
  come out again (under SSX Tricky's riding it does, 6:06 rather than about 2 minutes); that is the script, which only follows the line.
- Untracked has a bank of sounds of its own without the countdown's beep and others, so it is quieter there, as in the game.

- Untracked's helicopter is one thing with four meshes: its body, its bay and two rotors, whose records turn them once in 30 frames, played at
  three times the usual pace. The floor that riders stand on in it is another, unseen thing. The party's waiting room is made of the first
  alone (`LoadWaitingRoom` in `online/src/ssx/content.cpp`); its bank `helicopt.bnk` has one sound, which goes round.

## Found out about the riders

- The menus have models of their own, bare-headed and finer (`*_hi.mpf`, "5000"); races use the plainer ones in hats and helmets
  (`*_lo.mpf`, "2500", "1200" and "750"). Ours raced with the menus' until 27 December, which made the riders look too bright. Their
  light is the game's: held against the port at the gates of Mesablanca and Snowdream, a rider's back is within 4%.

## Found out about the riding

- The game turns riders to the slope they will land on only while they spin or tweak, not in a plain jump; SSX Tricky and SSX 3 do it in
  plain jumps too. Measured on one course of each game under all three ridings (27 December): each helps as much on the others'
  courses as on its own.
- What an old animation still shows while it fades out has to turn with the rider when they switch round (`changeHeadingOffset`), or the
  board jumps back to front. The game forgets it in three places; SSX Tricky's code has it.
- The game doesn't move its riders nearer to the camera, so its boards sink into snow that bends. Ours do by Tricky's distance
  (`kRidersNearer`).

## To be found out

- Before the computer riders are copied, take the port's commit `71e17fa` or later: it has this game's own numbers for how able they
  are, where there were Tricky's.
- Said of decomp `dbadd637` and not yet checked in `868c23c9`: trick-name tables off by one, two grabs swapped, the
  board trail's sides swapped, wrong values for `AnimLean`, `RailBoardTolScale`, `BoostPulse` and `BoostPulseHold`; its `tVenue`
  names are in Tricky's order and wrong. Look at these again in the new tree before step 4.
- The table of riders goes on after the eight with the sixteen who only race against a player in the game: Luther, Anton, Claude,
  Moses, Guy, Spike, Mike, Ron, Troy, Willy, Polly, Macy, Molly, Chase, Saskia and Ruby. They are in the list too. Their files are
  `m_npc1` to `m_npc10` and `f_npc1` to `f_npc6` (suit, boots, hat, board: one of each), on six bodies and nine heads that they
  share (`kShared` in `online/src/ssx/riders.cpp`, from the decomp's `animation/riderload.cpp`). They have no portrait and no
  voice, and no animations for the menus, where they borrow those of one of the eight (`kStandsLike`, `standing.cpp`). What they can
  do is the game's own numbers, which are lower than the eight's. Computer riders can be them, as in the game.
- Names of SSX's speech library clash with the other two's unless they are put in a namespace.
- Which events the warm-up course has: it may only be for the lessons. It isn't listed until that is known.
- Whether Untracked has races, or only freeriding.
