# ADR 0005: SSX 3 decomp integration and the first host API

- **Status:** Proposed (2026-12-18). The route, the upstream folder and porting the renderer to the RHI were the project owner's calls; the rest is up for review.
- **Decided by:** project owner (route), proposed by the implementer (details).

## Context

SSX 3 is the pilot title (ROADMAP Phase 7). Its community decompilation, [SSX3Decomp](https://github.com/GlitcherOG/SSX3Decomp), is mostly complete but still links some functions from the retail executable and takes some data from it, so it is not yet a full matching source. The project owner wants:

- the decomp kept as the source of truth for the game's code, in an `upstream` folder that is never pushed with this repository, with a pipeline that brings in later decomp commits easily;
- the NTSC-U version only, for now;
- the game started from the launcher's Play button, running at a decent frame rate before anything else;
- the native port work from SSX3AR (a Meta Quest AR port by the same owner) brought in, without its AR parts.

SSX3AR runs the decomp natively (no emulation). It converts the matching decomp into plain C++, edits it (`docs/PORTING_CHANGES.md` there), replaces the PS2 hardware and system software at the game's own interfaces (GS, VIF/VU, IOP, SPU2, CD), and draws with OpenGL ES. Its game code keeps 32-bit pointers: the library is linked at a fixed base below 2 GB and allocates from a window there. It writes definitions of the data the decomp still takes from the retail executable into the game's units, generated from the player's `SLUS_207.72`.

## Decision

**Route.** SSX 3 is hosted as a native module built from the decomp, with SSX3AR's port as its shim (`games/ssx3/port`). No emulation.

**Source pipeline.**

- `upstream/ssx3` is a local clone of the decomp. It is gitignored.
- `games/ssx3/decomp/upstream.lock` pins the commit that is built.
- `tools/ssx3/prepare.py` builds the tree that is compiled, in the build folder. It works from the pinned commit's git objects, so the clone's working tree does not matter:
  1. exports the pinned commit (on case collisions, it keeps the spelling the splat config names);
  2. converts it (`convert_decomp.py`, from SSX3AR);
  3. commits the result as a base;
  4. three-way applies `games/ssx3/decomp/port.patch`, which holds SSX3AR's edits to the game files;
  5. lists the units (`gen_sources.py`).
- Nothing is read from the game to build the module. Until 2026-12-23 a sixth step generated the data the decomp still took from the retail executable, from the player's installed `SLUS_207.72`, with a local file of hand-written definitions beside it. Once the decomp defined nearly all of its data, the last few variables it names but doesn't define went into `port.patch` as ordinary source, as the decomp writes its own, in blocks marked "PORT: data the decomp names by address". When the decomp defines one, its line there goes.
- `prepare.py --save-patch` turns edits made in the prepared tree back into `port.patch`.
- Moving to a newer decomp commit takes four steps: change the pin, run `prepare.py --force`, resolve any three-way conflicts, then save the patch.
- The first pin is 04fa0c9, the commit SSX3AR last merged. With it the pipeline reproduces SSX3AR's game tree line for line, apart from ordering and comments inside the generated data blocks.
- The pin moved to ab757bbb on 2026-12-22. The new commit renamed many fields and turned some definitions into declarations, so `retail_symbols.txt` gained their names. Seeded races with the computer riding gave the same race checks before and after. One merge fault was found that way: a stream chunk pointer stored in 32 bits (`snd/cmn/sst.cpp`).
- The pin moved to 73697a2d on 2026-12-23, after the decomp's work on its data: one declaration per variable, matching its definition, and string literals in place of `D_` names. 57 files conflicted. The three-way apply can't merge them, because the new tree has no copy of the old base; committing port.patch on the old base and cherry-picking that commit onto the new one leaves ordinary conflict marks. Names the decomp now defines left `retail_symbols.txt`, the overrides file and the port's own files. Where the port needs a larger table (riders, textures, fog sprites), the decomp's definition has that size under `SSX3_PORT`. Seeded races with the computer riding gave the same race checks before and after: Snow Jam, a career race and split screen.

**Toolchain.**

- The module is built by clang with SSX3AR's settings, as a CMake project of its own (`games/ssx3/module`), run from the main build as an external project. The settings are: `-fno-strict-aliasing -fwrapv -ffp-contract=off`, the general member-pointer representation, and the PS2 compatibility header force-included.
- `SSX_LLVM_DIR` names LLVM's bin folder, through a cache variable or an environment variable. It is a local setting.
- The launcher itself stays on MSVC.
- On Linux clang builds both. The C++ library is linked into the module, as on Windows and Android: the game
  replaces `operator new` and `delete`, and what a shared C++ library allocated with the system's would be freed with the game's.

**Memory.** Revised: this first kept every address the game could see below 2 GB (the module linked at a fixed base, 0x10000000, and a low window the launcher reserved at start-up), so the game's 32-bit pointers held real addresses. That emulated the PS2's address space more than the game needs, and it is gone:

- The module loads at any address, like any library, and asks the host for address space when it starts (`reserve_memory`, `commit_memory`); the host reserves it anywhere. Before that, the library's static constructors allocate with malloc.
- Where the game keeps an address in 32 bits (pointer fields of records read in place from disc files, ints that carry pointers), it keeps a 4-byte reference instead (`games/ssx3/port/include/ps2/ptr32.h`): an offset into the game's arena, an offset from an anchor in the module's own image, a small table for anything else, or a small value as itself. Offsets keep the arithmetic the game does on them. `ps2_ptr_cast` and `ps2::ptr32<T>` encode and decode; the decomp's pointer-to-integer and integer-to-pointer casts were moved onto them (found with clang's pointer-size warnings and clang-tidy's `performance-no-int-to-ptr`). Decoding a value that cannot be a reference stops the game with a message, so a missed raw conversion shows up where it happens.
- The PS2's uncached memory alias (address | 0x30000000) is gone from the decomp; the packet builders write to the address itself.
- Records keep their 4-byte disc layouts: converting each file format to native pointers would rewrite every loader, and mods' modern formats have loaders of their own (ADR 0004; until 2026-12-24 installs were to be converted to those).

**Host API v3** (v1 had the low-memory window instead of `reserve_memory`; v3 added `display_aspect`). `host/include/ssx/host/host_api.h` is plain C, versioned, with size-checked tables. It covers:

- log;
- presenting a frame, and quit requests;
- pads, as abstract gamepad state; the module maps them to the DualShock layout;
- pulled audio;
- install and save folders;
- the game's options;
- address space for the module's own allocator;
- the shape the picture is shown in (`display_aspect`: the launcher's aspect ratio setting, or the window's). SSX 3 widens its 3D views to it (the projection, the scissors and the full-screen passes of views that span the screen) and keeps its HUD and menus at 4:3 in the middle.

**Graphics.**

- Modules hand the host one frame at a time as a command stream with fixed-function state, the kind of rendering the PS2, GameCube and Xbox generations share:
  - clip-space triangles and lines;
  - texture combine modes and a light-map stage;
  - alpha test, depth test, and blending with constant factors;
  - render-to-texture;
  - a few full-screen passes: clear, screen grab, table fog and tint.
- The host plays the stream back through the RHI (`host/src/gfx_player.cpp`), caching pipelines and samplers by state, at a chosen multiple of the game's resolution.
- The PS2 specifics stay in the module (`games/ssx3/port/game/graphics_record.cpp`): the GS's 128 = 1.0 colour unit, its blend modes, its z convention.
- To support this, the RHI gained:
  - render passes into textures, and a depth format (D32);
  - full blend and depth state, and a blend constant;
  - line lists and non-indexed draws;
  - mipmapped textures with mipmap generation, and per-axis address modes and mip modes on samplers.

  SDL_GPU expresses all of it directly. A CPU rasteriser can do all of it: per-pixel blend and compare operations, and box-filtered mip levels.
- SSX3AR's OpenGL renderer and its AR code are not used.

**Threads and leaving.**

- The module runs on a thread of its own and blocks in `present` until the main thread has played its frame. The main thread keeps the window, the device and the input.
- Leaving the game (Quit in the in-game menu, or Back and Start held for a second) ends it and unloads its module, and the launcher carries on in the same window. The decomp has no way to return from where it is, so the module's threads end where they wait:
  - every thread of the module is started and waits through `games/ssx3/port/core/threads.h`; once the host asks to quit, each ends at its next wait, and the game thread jumps back out of the game to the module's `run`;
  - `run` waits for them, closes the game's files and returns. The host then unloads the library, which resets all of the decomp's global state, and gives the game's address space back;
  - the port's own allocations are on a heap of the module's, destroyed with it (`core/sys_alloc.h`): a Windows heap, and elsewhere a list of
    malloc's blocks;
  - on Linux a thread ends with the system call and not `pthread_exit`, which would unwind it first and free into the game's heap (`core/threads.cpp`). A
    detached thread's stack stays reserved, with a few pages in use. Nothing keeps the library loaded for a thread as Windows does, so the module
    waits until each is gone from the process;
  - if a thread doesn't end within a few seconds, the launcher falls back to starting itself again in a new process, with the game's entry selected. That was the only way out at first.
- Starting a game needs no new window or device.

**Versions.** Only the NTSC-U executable is supported; the PAL builds are ignored.

## Alternatives considered

- **An emulated PS2 core.** It would run the retail game unchanged, but it means an emulator inside the engine (against AGENTS.md), and it gains nothing from the decomp.
- **Keeping SSX3AR's OpenGL renderer behind a GL-on-RHI bridge.** Quicker to start, but it would leave a second graphics API in the process and tie the module to GL. The project owner chose to port the renderer to the RHI.
- **Committing the converted source,** or vendoring the decomp as a submodule or subtree. Either gives two copies of the game's source that drift apart. The owner asked for one source of truth, outside this repository.
- **Committing the generated retail data.** It was data read from the retail executable, so it was generated on each machine at build time until the decomp defined its data itself; the few variables left are written in the patch the way the decomp writes its own.
- **Building the module with MSVC.** The decomp's C and C++ lean on GCC behaviour: GNU extensions, member-pointer casts, aliasing. Clang in its GNU mode, simulating the MSVC ABI, is what SSX3AR proved.
- **Ending the process to leave a game.** This was the first version: the window closed and reopened. Kept only for a game that will not stop.

## Consequences

- Building SSX 3 needs LLVM, the decomp clone and an installed SSX 3. Without them the launcher still builds, and Play logs that the game cannot start.
- The module opens files through stdio with UTF-8 paths. On Windows, a library or save folder with non-ASCII characters in its path may not open until file access moves into the host API.
- SSX3AR's known rendering gaps come along, because the AR port was not finished:
  - snow sparkles;
  - patch reflections, and rider shadows on props (shadows on the course surface and LOD stitching have since been fixed);
  - morph targets;
  - bloom;
  - the screen fade;
  - some HUD textures and fonts.

  Movies have since been added: the MPEG-2 video that libmpeg and the IPU decoded on the PS2 is decoded natively in the module (`games/ssx3/port/game/mpeg_video.cpp`, written from the MPEG-2 specification; no third-party decoder).

  Only Snow Jam was tested there.
- The fixed-function graphics stream is the first draft of the host API's graphics. It is revised with the second title. SSX (2012) will need programmable shaders through the host, which this does not yet offer.
- New port code that starts a thread or blocks has to go through `core/threads.h`, or leaving the game falls back to restarting the process.
- Since version 17 the host also hands out pictures of a controller's buttons (`button_pictures`, `button_picture`), as plain pixels, so that every game shows those of the player's choice. A game that doesn't ask keeps its own.
- Since version 18 a frame can say that its depth is the other way round (`SsxGfxFrame::depth_reversed`): 1 near to 0
  far. Depth is kept as a float, whose finest steps are near 0, so this way distant surfaces stay apart; SSX Tricky uses
  it. The host only clears to 0 and turns the comparisons it makes itself (fog, `visible_rect`); the draws' own are the
  game's. SDL_GPU and a CPU rasteriser both take it as another clear value and compare. 0 is as before.
- Since version 19 a mesh's vertices can be shared between bones (`SsxGfxSkin::blended`), as SSX (2000)'s riders are: the
  mesh's morph rows then hold each vertex's place in each of its bones' spaces with that bone's weight. A CPU rasteriser
  does the same sum per vertex.
- Since version 20 a game can ask how many times its own size a frame is drawn (`render_scale`), for what it makes finer itself,
  such as letters.
- Since version 21 a mesh can say what is taken off its vertices before its rows move them (`SsxGfxSkin::origin`; 0 is as
  before). A mesh that lies in a large world's own space gives a place near the eye, with rows to match: on SSX 3's mountain
  the eye is up to 8 km from the middle, where a matrix with its place in it rounds by a millimetre and more, otherwise in
  every picture, and depths at 100 m by a third of a metre. SDL_GPU passes it with the draw's other numbers, and a CPU
  rasteriser takes it off each vertex.
- Since version 22 a game gets the list of files that mods change (`mod_list`); see [mod-format.md](../plans/mod-format.md).
- Since version 26 what is added to or taken from the picture can have alphas above 1, which the PS2's go to
  (`SsxGfxDraw::rgb_from_alpha` 2): what is over goes into the colour, pixel by pixel, as a picture's own alpha can be over too;
  0 and 1 are as before. In SDL_GPU the fragment shader does it, before the blending; a CPU rasteriser multiplies the same way,
  or blends with the whole alpha.
- Since version 27 a game that times itself can say what each frame took (`timings_wanted`, `frame_timings`), for the full view
  of F3, which shows it beside the launcher's own times. A game that doesn't leaves them alone.
- Since version 25 a light that fades by how much of it is in view (`SsxGfxDraw::visible_rect`) can say how many pixels in view are
  nothing of it and how many all (`visible_none`, `visible_full`), and get smaller instead of fainter (`visible_shrinks`,
  `visible_centre`), as SSX (2000)'s lights and sun do; all 0 is as before. In SDL_GPU the vertex shader that counts the pixels
  does it; a CPU rasteriser counts them once for a draw and moves its corners.
- Since version 24 a game says in a few words what the player is doing (`set_activity`), for the launcher to show.
- Since version 29 it can have a bump and a gloss map too (`bump`, `gloss`), which show where the host works out the light (`SsxGfxSkin` with lamps, and
  `eye` for where it is seen from), and say what the picture's colours are multiplied by (`picture_brightness`). In SDL_GPU that is another
  fragment shader with two more textures; a CPU rasteriser can do the same, or leave the maps out.
- Since version 28 it can also have pictures laid over that one or over its own pixels (`layers`), such as paint on a piece of clothing. The host
  mixes them on the CPU as it reads them, so a software backend needs nothing for it.
- Since version 23 a texture can name a mod's picture to be shown in its place (`SsxGfxTextureCommand::picture`), which the host
  reads by itself, so a large one never holds the game up; the game no longer gets its pixels (`mod_picture` is gone). For
  these the RHI has a packed format, `BC7_Unorm`, uploads to one level of a texture, and `Device::SupportsFormat`: in SDL_GPU they are the
  format of that name, `mip_level` and `SDL_GPUTextureSupportsFormat`. A CPU rasteriser says it doesn't support the format, and gets the
  pictures unpacked, as does any other device without it.
- A mesh kept by the host can bring its own colours, for models whose light was worked out beforehand
  (`SsxGfxSkin::vertex_colours`, in what was unused before, so 0 is as before). They take the place of the light map's
  coordinates, so SDL_GPU needs no other vertex layout or pipeline, and a CPU rasteriser multiplies one more colour. The
  host keeps meshes in pages of a fixed size, made and given back as they are needed, so that a course that comes in
  piece by piece never has all of its meshes copied. SSX 3's courses are drawn this way, in the game and
  in SSX Online.
- Quitting in the middle of a save stops it there, as ending the process did.
- Later work (ROADMAP Phase 7):
  - bigless installs, modern formats for mods (glTF, PNG, OGG Vorbis, WAV; ADR 0004), and an open level format;
  - rendering decoupled from the 60 Hz tick;
  - widescreen;
  - VU0 culling.
