# SSX (2000)'s own code in SSX Online

Copies of the decomp's files, at the same paths and with the same names, so that a course of SSX (2000)'s is read in SSX Online the way the game reads it (docs/adr/0006-ssx-online-engine.md). As with the other two games' (`../../ssx3/game/README.md`, `../../tricky/game/README.md`): before writing something the game does, copy the code that does it.

- Copies come from the prepared tree of the port (`build/ssx/src/game`), which has the port's fixes; those here were made from decomp commit `868c23c9`. Nothing here is built into the game, and nothing in the game changes because of them.
- Change only what it takes to run here, and mark it `// ONLINE:`. Keep the original's style, names and comments.
- Everything is in the namespace `ssx::online::ssx1::game`. SSX Tricky's files have many of the same names, but not the same layouts, so the two share nothing.
- `common.h`, `elsewhere.cpp`, `object/courseplay` and `object/scriptrecords.h` are ours or cut out of larger files: what the copies count on that isn't here. `courseplay` is what the script and object nodes ask of the running game (riders, timers, the ground), filled in by `../course_life.cpp`.
- `core/arena`, `ps2/ptr32.h` and `ps2/ref32.cpp` are the port's 32-bit references and the memory they reach. Whatever the game's code makes pointers in has to lie in that arena.
- `world/coursedata.cpp` and `coursetables.cpp` turn a course's files (`.wdx`, `.wdf`, `.wdr`, `.wfx`) into what the game works with, and `path/` reads its paths (`.aip`). They trust what they read: `../course_check.cpp` looks at all of it first, never the copies. What only the scripts' commands say is checked where it is used (`object/scriptnode.cpp`, `canMake`).
- `port/graphics_model` and `graphics_light.h` are the port's reading of a mesh's packet and its light, without the drawing. Drawing by the nodes is left to `pose`, `scroll`, `look` and `grid`.
- `sound/` holds the course's sounds: what things and crowds make heard (`bxaudio`) and the surroundings (`soundbox`, which checks its file by itself), for `../course_sounds.cpp`.
- `animation/` (`animbank`, `animblend`) and `ai/boarderanim` play clips on a rider's joints, so far for the menus only (`../standing.cpp`, whose `CheckBank` looks at a bank first). What follows when a clip ends, its events and its sounds come with the riding.
- Differs from the decomp: a spline piece's first flag bit says that it is the first one and the second that it is the last (`object/spline3d.h`). The decomp's names for the two are the wrong way round; with them, ways that go round, such as the gondolas', aren't followed.
- What the preparation writes into the tree from the player's disc must never be copied here.
