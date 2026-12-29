# SSX (2000) port: plan

Status: **under way** (2026-12-27); the route is ADR 0009. Steps 0 to 2 are done, and most of 3 and 4: the menus, a course and its
riders are drawn, with sound, and races can be ridden to their end. What is left, and where each thing stands, is in [../ssx-port-todo.md](../ssx-port-todo.md).

To see it: `--play=ssx --game-option=quick_race=1` goes through the menus to a race and rides it by itself, pushing forward only.
`test_course=<n>` picks the course (`games/ssx/port/game/port_game.h`), `test_finish=<n>` ends each race after n seconds and
`test_speed=4` with vsync off in the scratch settings runs it all four times as fast.
`test_mode=<n>` is the kind of event (1 freeride, 2 race, 3 showoff, 4 and 5 the circuit's, 6 lessons with `test_course=10`, 8 the demo),
`test_players=2` a split screen, and `test_stay=true` leaves what follows the race to `--game-keys`. `test_seed=<n>` gives the same
race each time and logs "race check" lines to compare; a replay of it logs how far it is off. After the update at which `test_finish`
ended the race a replay may drift, as that end is forced from outside. `test_boost=true` boosts again and again. `test_snow=true` has snow fall, which it otherwise does by chance, on three courses and with at most two riders. `test_rules=<bits>` sets what the cheats and settings change about
a race: 1 unlimited boost, 2 uncapped speed, 4 no catching up, and 8, 16 or 24 for easy, medium or hard computer riders.

**Many riders.** A race can have up to 128 (`race_riders=<n>`, `PORT_MAX_RIDERS` in `ps2/riders.h`). What the game keeps for each
rider is sized from that constant; where six are part of a saved replay or a loaded table, `PortRiderList` and members named `More...`
have the others, which go into a replay's frames only in a race that has them. Whatever loops over riders has to work for all of them.
With more than six, `test_finish` brings the player in a second after the others.

`quick_race_ai=1` lets the computer ride for the player: the race has no player then, as in the game's demo, and the screen follows the
last rider. With `test_seed` the same race comes out each time, to the last bit. `record_ride=<file>` and `record_view=<file>` write
down what every rider did, and the camera and bones of whom the screen shows, at each update (columns in `port/game/tick.cpp`), to
hold SSX Online's copy of the riding against. To record a race and check it:

```powershell
& "SSX Universe.exe" --play=ssx --game-option=quick_race=1 --game-option=quick_race_ai=1 --game-option=test_seed=7 --game-option=test_course=0 --game-option=frame_rate=60 --game-option=test_stay=true --game-option=test_speed=8 --game-option=record_ride=ride.txt --game-option=record_view=ride.txt.view --frames=24000 --background --mute --settings-file=<scratch> --no-save --no-disc-watch --saves=<scratch>
& "SSX Universe.exe" --online-course=ssx/course/snow --online-rider=ssx/rider/mac --online-check-ride=ride.txt --frames=5 --background --mute --settings-file=<scratch> --no-save --no-disc-watch --saves=<scratch>
```

Races follow the launcher's Frame rate setting (`frame_rate=120` or `uncapped=true` for a test run), so new code that runs once an
update has to go by `games/ssx/port/include/ps2/tick.h`. What counts frames, such as the race's states, the lessons and the
particles, runs only on the updates that fall on a sixtieth of a second. `--frames` and `--game-keys` count drawn frames.

**In short:** take SSX Tricky's port as the start, not SSX 3's. SSX is the same engine a year younger.

## What we have

- **The decomp:** `GlitcherOG/SSXOGDecomp` (private), built from 3f194f84 (`games/ssx/decomp/upstream.lock`), cloned into `upstream/ssx`. NTSC-U `SLUS_200.95`, the version
  `games/ssx` identifies and unpacks already.
- 5,749 of 5,752 functions match retail, so the decomp itself is seldom the reason when something misbehaves. The three left are
  the memory card box at the start and the two that write text (`drawMessageBox`, `cFont::text`).
- Every function of the game and of EA's libraries has C++; Sony's libraries don't, as with the other two.
- **SSX Tricky's port** (`games/tricky/port`, `tools/tricky`), which does the same job for the closest relative.

## How close it is to SSX Tricky

Counted on 2026-12-26 over `src/` of both decomps: lines (without comments and very short ones) that also stand somewhere in Tricky's.
It is a rough measure, too low where only a name differs, and says nothing of what the lines do.

| Part | Also in Tricky |
| --- | --- |
| Everything | 52% of 118,000 lines; 265 of 426 files at the same path |
| Speech library, maths | 81 to 84% |
| Path, `util`, intersection | 71 to 77% |
| Objects, replays, EA's file and memory code, sound | 60 to 69% |
| Rendering | 58% |
| Riders and computer riders | 48% |
| HUD and overlays, `main` | 41 to 43% |
| Front end, animation | 21 to 29% |

Of the 148 files that Tricky's `port.patch` touches, 107 are at the same path in SSX.

What differs, from the decomp's notes (`docs/notes/tricky_differences.md`):

- No application pointer: the game's systems are global objects.
- Structures have other sizes and offsets. Everything read from a file as it lies has to be checked again, never copied from Tricky.
- Another GS memory layout, no type information, assertions left in, script nodes with shorter headers.
- 59 files have no name yet and will move, so our patch should lean on them as little as it can.
- The VU1 programs have no source. The port doesn't run them: it draws what they drew, natively. The decomp plans a survey of what
  each does. Until then Tricky's port is the guide (the four patch programs have the same table of entry points).

## Steps

0. **Before any code.** The data in the decomp is finished, as a module can't link without it. The decomp has no licence file; ADR 0003
   needs an answer to that from the owner, as for the others. Then the ADR.
1. **Source in.** `tools/ssx/prepare.py`, `games/ssx/decomp` (lock, patch, units left out) and `games/ssx/module`, as Tricky's. The code is
   under `SKIP_ASM`. *Done when* the module compiles, links and logs its start.
2. **Boot.** `games/ssx/port` from Tricky's: memory, threads, files (read on a thread of their own from the start), pads, clock,
   memory card on the shared cards. *Done when* Play reaches the title screen and the main menu, and leaving and playing again works.
3. **Drawing.** Menus and text, then models, riders, the course, particles and shadows, always as host draws and never as a PS2's
   packets. *Done when* a race on one course can be ridden and compared with the console.
4. **Sound.** Tricky's native sound platform; the game's calls are the same library's.
5. **What the others have.** Frame rate, wide pictures, options in the launcher, films, the fonts, test options (`quick_race` or its
   like as early as possible, since every test needs it), then all courses, modes and a memory card saved and loaded.

## Sharing with Tricky's port

Two titles now need the same shim code, which is when AGENTS.md lets it move to `games/common/port`. Start from copies; move a file
once both games build from it unchanged (threads, system heap, file opening, reading files, the sharp letters look likely).

## Risks

- SSX's front end and HUD are mostly its own: that is where the most new work is.
- Nobody has run the decomp's C++ yet. The first run will find mistakes in it as well as in the port. Those in the decomp go to
  its session, which wants them; nothing is changed in its repository from here.

## To decide (the owner)

- When the port moves to a session of its own: once it somewhat works (the owner, 2026-12-26).
- The decomp's licence.
