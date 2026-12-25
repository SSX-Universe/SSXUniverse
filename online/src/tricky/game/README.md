# SSX Tricky's own code in SSX Online

Copies of the decomp's files, at the same paths and with the same names, so that a course of SSX Tricky's is read in SSX Online the way the game reads it (docs/adr/0006-ssx-online-engine.md). As with SSX 3's (`../../ssx3/game/README.md`): before writing something the game does, copy the code that does it.

- Copies come from the prepared tree (`build/tricky/src/game`), which has the port's fixes; the first were made from decomp commit `74cfed23`, those for scripts and sounds from `32a9e58f`. Nothing here is built into the game, and nothing in the game changes because of them.
- Change only what it takes to run here, and mark it `// ONLINE:`. Keep the original's style, names and comments.
- Everything is in the namespace `ssx::online::tricky::game`.
- `common.h` and `elsewhere.cpp` are ours: what the files count on that isn't here.
- `core/arena`, `ps2/ptr32.h` and `ps2/ref32.cpp` are the port's 32-bit references and the memory they reach. Whatever the game's code makes pointers in has to lie in that arena.
- `main/courseresolve_*` turns the offsets in a course's file (`.pbd`) into pointers, `world/coursedata.cpp` reads its scripts and collision shapes (`.ssf`), and `path/` its paths (`.aip`, `.sop`). They trust what they read: `../course_check.cpp` looks at all of it first, never the copies.
- `port/graphics_model` and `graphics_light.h` are the port's reading of a mesh's packet and its light, without the drawing.
- `object/courseplay` is ours: what the script and object nodes ask of the running game (riders, timers, the ground), filled in by `../course_life.cpp`. Drawing is left to `pose`, `scroll`, `look` and `grid`. `sound/` works the same way for `../course_sounds.cpp`.
- `ai/` and `animation/` play a rider's animations: the tracks (`animation/skelsequence`), a rider's sequences (`ai/boardersequence`) and the rules for what follows what (`ai/boarderanim`). Of the last only the front end's are here, for the outfit screen and the lobby; riding uses the played game's. They trust the bank of animations and the joints, which `../standing.cpp` (`CheckClips`) and `../rider_model.cpp` look at first.
- What the preparation writes into the tree from the player's disc must never be copied here.
- `../ride` holds the riding, copied the same way (from `32a9e58f`) into the namespace `ssx::online::tricky::ride`, which uses this one: riders, their motion and control, the computer riders, collisions, tricks, abilities, points and the camera (`ride/camera`; without its scenes, which move riders, and the replays' own camera). `ride/race_stage.cpp` and `ride/outside.cpp` are ours: the race the copies ask for, with the engine's `Ground`, route, course things and controllers behind it. `../style.cpp` checks the riders' joints, animations and trick books, and `../ride/camera_files.cpp` the camera files, before the copies get them.
