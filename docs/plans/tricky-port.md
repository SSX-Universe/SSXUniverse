# SSX Tricky port: plan

Status: **proposed** (2026-12-24). Nothing here is a decision. The route goes into an ADR (0007) once the decomp has arrived and been looked at, as ADR 0005 did for SSX 3.

The project owner expects a decomp of SSX Tricky soon. This plan is about what to do with it on the port side, so that work can start the day it lands. It follows what worked for SSX 3 (ADR 0005, `games/ssx3/`), but nothing of SSX 3's is assumed to fit until the code shows it does (AGENTS.md: "do not pre-emptively share").

## What we have already

- **Importer:** `games/tricky/` identifies the NTSC-U PS2 disc (`SLUS_203.26`), unpacks it and writes logos and a launcher style. The game's files are already on disk in the install's `files/`.
- **Archive reader:** `games/common/ea_archive.h` reads EA BIG archives as files or as folders. Tricky uses BIG archives too, so the importer can write folders the same way SSX 3's does (`docs/plans/ssx3-bigless-install.md`) if the port wants that.
- **Host API (version 14):** frames of fixed-function drawing (`SsxGfxFrame`), skinned meshes, sound, pads, options, cheats, memory cards (`memory_card_directory`: Tricky saves land on the same shared PS2 cards as SSX 3's, as on the console), frame rate, `open_menu`.
- **The SSX 3 port as a worked example:** `games/ssx3/port` replaces the PS2 at the game's own interfaces (GS, VIF/VU, IOP sound, SPU2, CD, pads, memory card) and runs the game natively with 32-bit pointers kept for the game's data.

## Step 0: when the decomp arrives (a day, before any code)

Look, don't build. Write the answers into ADR 0007's context:

1. **Which version is it?** Region and serial; it should be NTSC-U `SLUS_203.26` to match the importer. A different one needs its serial added to the importer first.
2. **How complete is it?** Matching or not, how much it still links from the retail executable or takes as data from it, and which compiler and SDK versions it targets (Tricky is 2001 code: older CodeWarrior or EE GCC, and an older Sony SDK than SSX 3's).
3. **Licence and where it lives.** It has to be something we may build against and that a GPL-3.0 project can host, like SSX3Decomp. Ask the owner before contacting its authors.
4. **How close is it to SSX 3?** Compare the two source trees: folder names, the renderer's interface, the file system, the sound system, the memory manager, the front end. That decides how much of `games/ssx3/port` carries across.
5. **Build shape.** Its splat config, how its units are listed, whether its source needs converting to plain C++ the way `convert_decomp.py` does for SSX 3.

## Step 1: get the source in (the pipeline)

The same as SSX 3's, in Tricky's own folders, with no shared code yet:

- `upstream/tricky`: a local clone, gitignored.
- `games/tricky/decomp/upstream.lock` pins the commit, `port.patch` holds our edits to the game's files, `excluded_units.cmake` the units not built.
- `tools/tricky/prepare.py`: exports the pinned commit, converts it, applies the patch, lists the units, as `tools/ssx3/prepare.py` does. Start as a copy and change what differs. Only once both are working, and the two copies are clearly the same, move the common part into `tools/common/` (that's a build tool, so the rule about game code doesn't bind it, but the same caution helps).
- Built with clang as its own CMake project (`games/tricky/module`), into `app/modules/trickygame.dll`, found by itself as SSX 3's is. If the decomp isn't there, the launcher builds as before and Play says the module is missing.
- Nothing is read from the game to build it. If the decomp still takes data from the retail executable, the first goal is the same as SSX 3's was: write those definitions as source in `port.patch`, never generate them from the player's disc at build time.

**Done when:** the prepared tree compiles and links into a module that loads and logs its start, with no game code running yet. **Done 2026-12-24** (ADR 0007, "Step 1").

## Step 2: boot (the shim)

The shim is `games/tricky/port/`, laid out like SSX 3's (`core`, `host`, `sce`, `vfs`, `game`, `include/ps2`), each piece first copied from SSX 3's and then changed to what Tricky's code really calls:

1. **Core:** memory (system heap, arena for the game's 32-bit pointers), threads that end when the player leaves, logging, UTF-8 file opening. These are the least game-specific: a strong candidate for `games/common/` once both titles use the same code unchanged.
2. **Files:** the game reads from the install's `files/`, never the image. CD calls and the game's file system mapped onto the host's files.
3. **Pads and timing:** controller through the host; the game's frame tick through a `tick.h` of its own, so Graphics > Frame rate can later reach it.
4. **Graphics:** whatever Tricky sends the GS and VUs turned into `SsxGfxFrame` commands, with the PS2's conventions (128 = 1.0 colour, blend modes, z) converted here, never in the host. Expect textures to need colours doubled and alpha fixed, as the owner warned.

**Done when:** Play on SSX Tricky reaches the title screen, then the main menu, and Quit returns to the launcher; a second Play works too (clean unload).

Where it stands: the game starts, shows the memory card check and the loading screen, and goes through the title screen (its art drawn as 3D models) mode select and character select (its stage drawn as models, its riders skinned on the graphics card) to venue select, and loads and runs a race on Garibaldi with its HUD. Sound downloads finish at once with nothing behind them until step 3 brings SSX 3's native platform layer (`port/game/sound_*.cpp`) in place of `snd/ps2/snddrv.cpp`. Films are skipped for now (`video/ps2videoplayer.cpp`), until SSX 3's decoder (`mpeg_video.cpp`) is brought over.

Drawing is native, the way SSX 3's port does it, not a model of the PS2's hardware: the graphics manager (`port/game/graphics_man.cpp`) keeps the game's maths, and where it wrote GS packets it hands the corners and the game's draw state (`tPS2DrawState`: blend mode, tests, texture ids) to `port/game/graphics_record.cpp`, which makes the host's frame in the draw state manager's order (its sort keys) and decodes textures from the texture manager's records (left unswizzled under `TRICKY_PORT`). Sprites, text and menu strips are done, models (`port/game/graphics_model.cpp`: each context's vertex data read once from the model file, then put through the mesh matrix, the view and projection as VU1 program 5 did), and riders (`port/game/graphics_char.cpp`: each key's chain read once into a mesh the host keeps, as SSX 3's port does, then drawn each frame with the track's bones through the net matrix and the screen's map; the chains are laid out as SSX 3's, the matrices uploaded at VU address 0x0E), and the course's surface (`port/game/graphics_patch.cpp`: each patch's power-form points evaluated into a grid of its level of detail, as the patch programs did, with its light map taking away from the texture as on the PS2). Models and riders are lit by the game's light rigs (`port/game/graphics_light.h`; for riders on the graphics card, as a quadratic of the normal). Not yet: the riders' environment pass and morph targets (faces), the patches' shadow pass (the world's textures are kept at half and the program's lighting doubled them, so for now every vertex gets the brightest colour), texture matrices, and the rest of what VU1 programs drew (particles, shadows, fog), which still writes packets that nothing reads; the log lists them every 5 seconds ("not drawn yet").

What it took, beyond the pieces above:

- The EE's `long` is 64-bit: the converter turns it into `long long`, and an integer literal's `L` into `LL` (`1UL << 60` is 0 on Windows), as the game's memory fill and packets rely on it.
- The converter also turns every `reinterpret_cast` (except to a reference) into `ps2_ptr_cast`, so casts between pointers and integers go through the 32-bit references without the patch carrying them; the decomp has no C-style pointer casts left in its C++ files.
- Structures read straight from files (the course's records, its meshes, materials and animations, the riders' models) keep their pointers 4 bytes, as `ps2::ptr32`, as SSX 3's port does; their offsets are checked against the decomp's comments. Code that reads a file's table of pointers as native pointers reads it as `ps2::ptr32` instead.
- One global `operator delete` (`port/game/memory_native.cpp`), as the decomp's is inline in a header and files without it reached the C runtime's.
- The game's block pool (`bx/blockman.cpp`) has blocks twice their PS2 size, a 16-byte header, and the game heap behind it when it runs out. The texture manager has 64 MB, as SSX 3's port gives its own.
- The PS2's DMA, VU0, scratchpad and SIF are gone: transfers do nothing, the IOP's calls return at once (`port/sce/sif_native.cpp`), and the sound driver's IOP side waits for step 3.
- Strings the game writes to (the sound and path libraries' author strings) are arrays, as a literal is read-only natively.
- As in SSX 3's port: the sound library's default envelope is a pointer, not an address in an int (`snd/cmn/stpparse.cpp`), and the speech library's sample request is a pointer (`SPCH_Init`, `findSpeechBank`).
- The sound library sizes its mixer's decoder states and its packet queues by `sizeof` (`snd/mix/sinit*.cpp`, `snd/cmn/spktplay.cpp`), not by their PS2 sizes, as SSX 3's port does; natively they hold 8-byte pointers.
- `tARGB` is 16-byte aligned (`render/graphicstypes.h`): the front end reads colours as `t4Vector`s, and natively that read is an aligned vector load.
- Character select asks whether a rider is open from `Options.OpenRiders` itself, where retail read `gGameData` as a `tRiderSetup` (whose word at 0x0C is that field on the PS2).
- The memory card is SSX 3's (`port/game/sdk_mc.cpp`), on the PS2 cards every game shares.

## Step 3: race

- Sound: the game's sound calls onto the host's mixer; music streams.
- Riders: skinned meshes through `SsxGfxMeshCommand` if Tricky's characters are drawn with bones, as SSX 3's are (to be checked).
- Memory card saves through `memory_card_directory`, on the shared cards, with icons shown in the launcher's memory card screen.
- A `quick_race` option like SSX 3's, so test runs reach a race in seconds, and seeded races with the computer riding whose "race check" lines can be compared before and after a change.

**Done when:** a race on the first course plays through to the results at full speed, with sound and a save.

## Step 4: fit the launcher

- Options as data (`games/tricky/options.h`), shown in Settings > Games, taking effect while the game runs.
- The game's Options menu calls `open_menu`; anything it had goes into the in-game menu.
- Widescreen and resolution as for SSX 3 (UI anchors, HUD offset), only once the game runs correctly at 4:3.
- Its debug tools and cheats through `SsxCheat`.
- Lobby art (riders, courses) from the importer, for Single Event.

## Later, not in this plan

- **SSX Online:** a Tricky course or style in `online/src/tricky/`, copied from the decomp as SSX 3's is (ADR 0006). Only after the port plays.
- **Other versions:** PAL, NTSC-J, GameCube or Xbox, each needing its own look first.
- **Sharing with SSX (2000):** the earlier game is thought to be close to Tricky; check once its route is chosen.

## Questions for the owner

1. Is the decomp NTSC-U PS2 (`SLUS_203.26`), and is it matching?
2. Where will it live, and under what licence?
3. Same route as SSX 3 (native port, no emulation)? This plan assumes yes.
4. A separate session for the Tricky port, like the SSX 3 port has, with its own build folder (`build/tricky`)?

## Risks

- **An older, less complete decomp** means more data taken from the retail executable and more functions still in assembly. Measure before promising a date.
- **Different hardware use:** Tricky may drive the VUs differently from SSX 3, so the graphics shim may share little.
- **Two ports, one checkout:** keep their build folders apart (`build/ssx3`, `build/tricky`) so sessions don't block each other.
