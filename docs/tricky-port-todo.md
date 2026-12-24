# SSX Tricky port: shared to-do list

A working list for the project owner and the agent: what is left to bring SSX Tricky up in the launcher, natively from
its decomp (ADR 0007, [plans/tricky-port.md](plans/tricky-port.md)), and where each item stands. Open work is at the
top. Once an item is done it moves to "Waiting for an in-game check", and once checked in the game it moves to "Done"
at the bottom. SSX 3 has a list of its own, [ssx3-port-todo.md](ssx3-port-todo.md); what SSX Online needs from Tricky
is in [online-todo.md](online-todo.md).

## Open

### Getting into a race

| Area | Item | Status | Notes |
| --- | --- | --- | --- |
| Front end | Crash past difficulty select, on the way to course select | open | `cFE3DMovieGeometry::render` (`fe/fe3danim.cpp`) decoded `DEADC0DE` as a pointer. The pin before ce563e75 had SSX 3's layout of `tInstanceRecord`; the decomp's own (`object/instancerecord.h`) is in the new pin, so check again after moving to it. The owner thinks a film plays when it crashes, so films may be what it needs. |
| Front end | Course select and the loading screen | open | Not reached yet. |
| Loading | A course loads | open | Not reached yet: the course's files, its models and patches, the paths and the rider's set-up. |
| Race | A race starts and runs | open | Not reached yet. `resetTrickBooks` writes 13 entries into 12 and `getSettings` reads index 12 of 12: slips of the original that the decomp keeps; the port has to fix them under `TRICKY_PORT` when it reaches them. |

### Rendering

| Area | Item | Status | Notes |
| --- | --- | --- | --- |
| Rendering | Shadows over the course's patches | open | The second pass in `render/ps2bezierman.cpp` calls `unported("patch shadows")`. |
| Rendering | Riders' faces (morph targets) | open | The character program blended the face's keys; the port draws one. |
| Rendering | Riders' environment (shine) pass | open | The second pass of the character program. |
| Rendering | Particles | open | `RenderParticleEmitter` and the other places that built VU packets. |
| Rendering | Fog | open | |
| Rendering | Models' texture matrices | open | `RenderModel`'s second matrix set: scrolling and other moving textures. |
| Rendering | Terrain brightness against the original | to check | Patches are drawn at twice the texture before the light map takes away, as the models' textures are kept at half. Compare the menu's ice cave with the original. |
| Rendering | Light map edges | to check | Each patch now samples half a texel inside its own part of the page, as the PS2's region clamp kept it there. Reported broken before that; look at the edges up close. |
| Rendering | Films | open | SSX 3's MPEG decoder is the model (`games/ssx3`). |

### Improvements and new features

Taken from SSX 3's list, where they were asked for or done there; each to be done the way SSX 3's was.

| Area | Item | Status | Notes |
| --- | --- | --- | --- |
| Frame rate | Races at 120, 144, 165 or 240 updates a second, and Unlimited drawing | open | SSX 3's tick helpers (`games/ssx3/port/include/ps2/tick.h`); every per-frame step in the game has to use them. Remove any 30 fps lock. |
| Rendering | Widescreen: the 3D view follows the launcher's aspect ratio | open | Then menus, loading screens and the race HUD anchored to fill wide pictures, as SSX 3's LUI anchors and `portHUDOffset`. |
| Rendering | Render distance, terrain detail and rider detail settings | open | SSX 3's: 2, 4 or 8 times the PS2's distance; finer patches (and no gaps where a fine patch meets a coarse one); simpler riders from further away. |
| Rendering | Render scale and smooth filtering of movies | open | `--render-scale`, render targets included. |
| Rendering | Light glow (bloom), sun and lens flares | open | As SSX 3's from the course's settings; the PS2 read its depth back for the flares. |
| Rendering | Riders moved and lit on the graphics card, with shine | partly | Moved and lit already (`graphics_char.cpp`); the shine pass is under Rendering. |
| Controls | Vibration, with a setting for each player | open | |
| Controls | PC controls (keyboard layout), key names in the game | open | `docs/controls.md`. |
| Settings | SSX Tricky's own option menus give way to the launcher's | open | Options calls `open_menu`; its settings go on Settings > Games > SSX Tricky. |
| Settings | Skip intro videos | open | |
| Settings | Show times with milliseconds | open | |
| Settings | Racer difficulty, more race riders, no character restrictions for computer riders | open | As SSX 3's Event settings; more riders means the game's fixed limits size themselves (AGENTS.md 8b). |
| Settings | Mirror mode | open | |
| Cheats | The game's cheats and test tools in F1 > Cheats | open | Unlock everything, the hidden riders and boards, uncapped speed, unlimited boost; listed through `SsxCheat`. |
| Saving | Memory card saves in the shared PS2 cards, and auto saving | open | Every PS2 game shares `PS2 Memory Cards/mc0`; pointers in saved records must stay 4 bytes. |
| Replays | Replays, saved and loaded | open | SSX 3's needed every saved pointer and flag in step. |
| Launcher | Launcher style made from the disc | open | Pictures, menu sounds and music, as SSX 3's `launcher_style.cpp`. |
| Launcher | Lobby pictures for riders and courses | open | `art/characters/`, `art/courses/`. |
| Mods | Run from unpacked files, without BIG archives | open | As SSX 3's installs. |
| Testing | Quick races and repeatable test races | open | `quick_race`, fixed random numbers, computer-driven player, as SSX 3's. |
| Performance | Measure with Unlimited and fix what is slow | open | |

### Sound

| Area | Item | Status | Notes |
| --- | --- | --- | --- |
| Sound | Native sound (step 3 of the plan) | open | The mixer runs, but nothing reaches the host yet. |

## Waiting for an in-game check

| Area | Item | Notes |
| --- | --- | --- |
| Rendering | The course's surface (Bézier patches) with light maps | `port/game/graphics_patch.cpp`. Seen in the front end's ice cave. |
| Rendering | Models and riders lit by the game's light rigs | `port/game/graphics_light.h`. Rigs are in the GS's units (128 is full); character select matched the owner's picture of the original. |
| Rendering | Riders drawn natively | `port/game/graphics_char.cpp`. |
| Launcher | Logo 25% brighter, crop takes in its shadow | Importer version 6. |

## Done

| Area | Item | Notes |
| --- | --- | --- |
| Front end | Boots through the title to character select | Sound sizes, `tARGB` alignment and the riders' unlock bits fixed on the way. |
