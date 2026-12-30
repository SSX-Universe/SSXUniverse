# SSX Tricky port: shared to-do list

A working list for the project owner and the agent: what is left to bring SSX Tricky up in the launcher, natively from
its decomp (ADR 0007, [plans/tricky-port.md](plans/tricky-port.md)), and where each item stands. Open work is at the
top. Once an item is done it moves to "Waiting for an in-game check", and once checked in the game it is taken
out: what was done, and how, is in the commits. SSX 3 and SSX (2000) have lists of their own, [ssx3-port-todo.md](ssx3-port-todo.md) and
[ssx-port-todo.md](ssx-port-todo.md); what SSX Online needs from Tricky
is in [online-todo.md](online-todo.md).

## Open

### Getting into a race

| Area | Item | Status | Notes |
| --- | --- | --- | --- |
| Race | Steering the courses by hand | to check | Garibaldi is ridden to its finish, record screen and a second race by holding Up; every other course (with `test_course`) loads and runs for its first half minute. Nobody has ridden them properly yet. |

### Rendering

| Area | Item | Status | Notes |
| --- | --- | --- | --- |
| Rendering | Menu animations that look too fast | waiting for the owner | Seen by the project owner in places; which menu is still to be said. Measured so far: the front end and the overlays in a race move on 60 times a second at 240 and Unlimited too. The HUD's uber icon did spin too fast, and is fixed. |
| Rendering | Lighting that looks wrong in some areas | waiting for the owner | The course and the place on it are still to be said; no fault was found by looking around. |

### Improvements and new features

Taken from SSX 3's list, where they were asked for or done there; each to be done the way SSX 3's was.

| Area | Item | Status | Notes |
| --- | --- | --- | --- |
| Settings | Any song in any event | open | Asked for by the owner. As SSX 3's setting of that name (no music restrictions): every song can play in any kind of event and on any course, where the game keeps some to certain ones; how it picks them is still to be looked up. |
| Rendering | The last picture dissolving into the next | open | At some camera cuts and falls the PS2 let the last picture shine through for a moment (`SetLastPictureWeight`); the port cuts straight over. |
| Memory | Check the memory code for what modern functions should replace | open | Asked for by the owner: ports are native, not the PS2's code kept alive. As done in SSX (2000) (`games/ssx/port/game/memory_native.cpp`, `core/arena.cpp`): the game's fixed-size heap (512 MB of the arena), its pools of fixed-size blocks (`bx/blockman`) and its copy and fill routines (`realcore/system/cmn`) give way to one allocator with free lists by size and the C library. |
| Settings | More than 6 race riders | open | As SSX 3's Event settings; it means the game's fixed limits size themselves (AGENTS.md 8b). |
| Cheats | More cheats and test tools in F1 > Cheats | open | The game's own codes, unlimited boost and uncapped speed are there. SSX 3's also has freezing riders, saved places, rider sizes and hiding parts of the picture. |
| Saving | Auto saving | open | Saves are in the shared PS2 cards (`PS2 Memory Cards/mc0`) already. |
| Replays | The automatic replay's highlights after the first drift | original's bug | Left as it is: the project owner doesn't want the game's own code changed for it. On the jump to the next highlight `cReplay::stepFrame` goes on to count an update in which `isPauseAI` holds the riders still (`rewind` cleared `NextFrame`), so the rest plays an update late. A `return` after that `stepFrame(1)` makes them exact (tried on three courses). |
| Mods | Run from unpacked files, without BIG archives | open | As SSX 3's installs. |
| Testing | Quick races and repeatable test races | open | `quick_race`, fixed random numbers, computer-driven player, as SSX 3's. |
| Testing | The course on the graphics card in split screen and on Android | open | Not looked at yet: test runs can't play a second controller, and no Android build has been run with it. |

### Sound

| Area | Item | Status | Notes |
| --- | --- | --- | --- |

## Waiting for an in-game check

| Area | Item | Notes |
| --- | --- | --- |
| Rendering | The course's surface (Bézier patches) with light maps | `port/game/graphics_patch.cpp`. Seen in the front end's ice cave. |
| Rendering | Models and riders lit by the game's light rigs | `port/game/graphics_light.h`. Rigs are in the GS's units (128 is full); character select matched the owner's picture of the original. |
| Rendering | Riders drawn natively | `port/game/graphics_char.cpp`. |
| Launcher | Logo 25% brighter, crop takes in its shadow | Importer version 6. |
