# SSX Universe Roadmap

Status: **early implementation.** The engine, the launcher, SSX 3 (Phase 7) and SSX Online (Phase 9) are under way; each item below is marked. Phases are ordered by dependency, not by date, and no dates are committed.

Legend: `[ ]` not started · `[~]` in progress · `[x]` done

---

## Guiding constraints

These come from the project brief and apply to every phase.

1. **The launcher is built into the game.** It is an in-engine scene in the same process, window and render device as the games. No separate launcher UI, no web view, no spawned UI process.
2. **One RHI, several backends.** All rendering goes through our RHI. Its GPU backend is SDL_GPU (Vulkan, Direct3D 12, Metal; ADR 0002), with a software backend beside it. SDL_GPU types must not appear outside `engine/rhi/src/sdlgpu/`.
3. **Ports are cheap by design.** A new platform means a new platform-layer backend and, if needed, a new RHI backend. Nothing above those layers may change.
4. **A software backend must remain possible.** RHI design decisions are checked against "could a CPU rasteriser implement this?"
5. **Every game is a guest, not part of the engine.** The SSX 3 decomp and every later title talk to a stable host API and are isolated behind per-game shims. No game-specific hacks in engine layers.
6. **Six committed titles, four possible later ones.** Committed: SSX (2000), SSX Tricky, SSX 3, SSX On Tour, SSX Blur, SSX (2012). Possible later: SSX Out of Bounds (Gizmondo, N-Gage and Symbian versions), SSX Tricky (GBA), SSX 3 (GBA), SSX Snowboarder (plug-and-play). The host API and RHI must be designed with the full committed list in mind, not just SSX 3.
7. **No copyrighted assets in the repo, ever.**
8. **Game data is only ever user-supplied.** It arrives as a disc image or a physical disc, is copied and converted locally on the user's machine, and is never downloaded or redistributed. That includes SSX Online: game assets are never sent between players, only content identifiers.
9. **SSX Online is a menu entry, not a separate app.** It sits in the same game selection list as the games and runs in the same window and render device.

---

## Phase 0: Foundations and decisions

Goal: agree on the tooling and the big architectural choices before writing engine code.

- [x] Choose and add a licence: GPL-3.0 (ADR 0003)
- [ ] Decide implementation language(s) (see Open Decisions)
- [ ] Decide build system and dependency management
- [ ] Decide platform-layer approach (own PAL vs. building on an existing library such as SDL)
- [ ] Decide shader authoring language and compile pipeline
- [ ] Audit the SSX 3 decomp: language, build system, what it expects from graphics/audio/input/filesystem/timing, and how much global state it holds
- [ ] Survey the other five committed titles: what source or reverse-engineering work exists, which original platforms and engines they use, and the likely hosting route for each (decomp, reimplementation or emulated core)
- [ ] Find out how much code the earlier titles share (SSX, Tricky, SSX 3, On Tour) so shims can be shared where it is real
- [ ] Define the highest rendering feature level the roster needs (SSX 2012 is the likely ceiling) and check the RHI plan against it
- [ ] Define input needs across the roster, including motion and pointer input for SSX Blur
- [ ] Write `docs/architecture.md` and the first ADRs under `docs/adr/`
- [ ] Define the minimum supported spec per backend (Vulkan version and features, D3D feature level, CPU baseline for software)

Exit criteria: ADRs accepted for language, build, PAL, shaders and RHI shape; decomp audit written up; Phase 1 scope agreed.

## Phase 1: Project skeleton

Goal: a repo that builds and runs an empty app on the first two platforms, with CI.

- [ ] Scaffold directory layout and CMake targets with enforced layer dependencies (lower layers cannot link to higher ones)
- [ ] `engine/core`: logging, assertions, memory/allocator hooks, basic containers, string utilities
- [ ] CI for Windows and Linux (build, lint/format check, unit tests)
- [ ] Formatting and static-analysis configuration
- [ ] Test framework wired up
- [ ] Update README and AGENTS.md with real build and test commands

Exit criteria: clean checkout builds and passes CI on Windows and Linux.

## Phase 2: Platform layer

Goal: a window, input and a main loop, behind the PAL interface.

- [ ] PAL interface: window and surface, events, timing, threads, filesystem, dynamic library loading
- [ ] Input abstraction: keyboard, mouse, gamepads with a unified action-mapping layer; hot-plug
- [ ] Motion and pointer input sources (gamepad gyro, mouse, touch) so SSX Blur's motion-based controls can be mapped later
- [ ] Audio output device abstraction (minimal: open a stream, pull-based callback)
- [ ] Fixed/variable timestep main loop with frame pacing hooks
- [ ] Windows and Linux PAL backends
- [ ] Headless PAL backend for tests
- [x] File-drop events (drag an image onto the window) so games can be added without a native file dialog
- [~] Optical drive support: enumerate drives, detect disc insert and removal, read raw sectors. Done on Windows, including a cancellable media check for drives that stop answering; Linux and macOS to do; optional on platforms without optical drives. Only normal reads: no circumvention of copy protection, and a disc that cannot be read normally is simply unsupported

Exit criteria: an app opens a window, logs input events from keyboard and gamepad, and exits cleanly on both platforms.

## Phase 3: RHI v0 and GPU backend

Goal: the minimum RHI needed to draw the launcher. First built on a hand-written Vulkan backend, then moved to SDL_GPU (ADR 0002), which renders identically on Vulkan and Direct3D 12.

- [ ] RHI interface design, written down first (resources as opaque handles, command lists, pipeline state objects, a backend-neutral binding model, explicit-API shape)
- [ ] Backend-independent RHI validation layer (debug builds)
- [ ] Null backend (no-op, used by tests and CI)
- [x] GPU backend: SDL_GPU on Vulkan and Direct3D 12, with resize, minimise, vsync control, frame capture and debug-mode validation (the original hand-written Vulkan backend was retired after matching it pixel for pixel)
- [ ] Shader pipeline: single source language compiled to SPIR-V at build time, with reflection feeding the binding model
- [ ] Milestones in order: clear screen, triangle, textured quad, uniform/constant data, depth buffer, offscreen render target
- [ ] Design for programmable shaders, multiple render targets and compute-capable hardware from the start, because SSX (2012) will need more than PS2-era rendering. Implementing those features can wait; the interface must not block them
- [ ] GPU debug naming, validation-layer-clean in CI where possible
- [ ] Frame capture friendliness (RenderDoc-compatible)

Exit criteria: textured, depth-tested geometry renders on Windows and Linux through the RHI with zero validation errors. No Vulkan symbols leak outside the backend.

## Phase 4: Engine services for the launcher

Goal: everything the launcher UI needs, with no launcher logic yet.

- [ ] 2D/UI renderer: batching, clipping, rounded rects, images, nine-slice
- [ ] Text: font loading, SDF or MSDF glyph rendering, shaping needs assessed (Latin first, plan for CJK and RTL), localisation hooks
- [ ] UI framework: layout, focus navigation, gamepad/keyboard/mouse/touch input, animations, theming
- [ ] Virtual filesystem: mount points, per-game roots, save and config locations per platform
- [~] Disc image readers in `engine/vfs`: ISO 9660 (PS2 and PSP images) done, also in the raw sectors of a CD's BIN/CUE (`DiscReader`); other containers per title as the install pipeline needs them
- [~] Background job runner for long tasks (copying and unpacking) with progress, cancel and resume, so the UI never blocks. Install jobs run on a worker thread with progress and cancel; resuming an interrupted copy is still to do
- [ ] Audio mixer: UI sounds and music, per-game bus
- [ ] Job system / worker threads
- [ ] Config and settings storage

Exit criteria: a demo scene with menus, text, navigation and sound, fully usable with only a gamepad.

## Phase 5: Launcher shell

Goal: a usable launcher that does everything except run a real game.

- [ ] Boot flow: splash, first-run setup, then the library screen
- [ ] Game library: detect installed games and show their state
- [~] Game install pipeline: add a game from a disc image (ISO or another supported image format) or from a disc in an optical drive. See "Install pipeline" below. Working end to end for SSX 3 (PS2, NTSC-U) from an ISO or a disc, verified against a real image. Not yet: a reference SHA-1 for a known-good dump, other games and versions
- [~] "Add game" flow entirely in-engine: drag an image onto the window, an automatic prompt when a supported disc is inserted, and a Choose image button that opens the system file picker (SDL3, desktop only; not gamepad-friendly) are done. An in-engine file browser, for controller-only players and platforms without a file picker, is still to do
- [x] The Install button in the library shows the real stages: Install, Copying, Unpacking, then Play
- [ ] Clear, friendly error states: unknown disc, damaged image, not enough disk space, unsupported format
- [x] SSX Online entry in the game list. Play opens the SSX Online menu (a preview until Phase 9)
- [~] Settings screen with Games, Display, Graphics, Audio, Controls and Launcher pages. Done in the first version: vsync, frame-rate limit, UI scale, FPS counter, window mode, resolution and aspect ratio (Fill, 4:3, 5:4, 3:2, 16:10, 16:9, 21:9, 32:9, drawn with black bars), volume sliders (saved, but there is no audio output yet), stick deadzone, confirm/cancel swap and keyboard rebinding for menu navigation. A Games page has a tab per game, shows its installed version and can uninstall it (after confirmation; the original disc or ISO is never touched). Settings persist to the user data folder. The games' controller buttons can be changed as well, each row says what it is about and marks a changed value, and the games' resolution is a setting. Still to do: language, a revert timer for display changes, and rebinding for SSX Online
- [~] Backend selection and automatic fallback: the Graphics API setting (Automatic, Vulkan, Direct3D 12) applies at the next start, and an unavailable choice falls back to automatic. Software fallback waits on the software backend
- [ ] Save management per game
- [ ] Patch and mod management (scope to be decided)
- [ ] Crash reporting and log export UI
- [ ] Return to launcher from a running game, without recreating the window or device

Exit criteria: launcher boots, configures, and lists stub games on Windows and Linux, using only the in-engine UI. The install pipeline runs end to end against a synthetic test image.

### Install pipeline

Adding a game always follows the same stages, whether the source is an image file or a disc:

1. **Source.** The user gives the launcher an ISO (or another supported image) through the system file picker or drag-and-drop (an in-engine file browser later), or inserts a disc. On launch and on every disc-insert event the launcher checks the optical drive for a supported disc and offers to add it.
2. **Identify.** Match the image or disc against a table of supported game versions (content hashes and disc identifiers only, no game data). Unknown or unsupported media is rejected with a clear message.
3. **Copy to the working folder.** The image is copied into the launcher's working folder first. For a disc, it is read into an image file there. The original is never modified. The copy is resumable and cancellable, shows progress, and checks free space up front.
4. **Unpack and convert.** From the working copy only, the title's importer reads the disc filesystem, and extracts what it needs. Archives stay whole: mods lie over them by the paths inside (Phase 13, ADR 0004). The files keep the game's own formats; only what the game can't use as it is gets changed (such as SSX 3's menu layouts). Output goes to the game's install folder under the user's data directory.
5. **Verify and register.** Check the outputs, record the install in the library, and mark the game ready to play.
6. **Clean up.** Optionally delete the working image after a verified install. Keeping it allows reinstall or repair without the disc.

Importers live with their title under `games/<title>/`. The shared pieces (image readers, the job runner, the identify table format) live in the engine. Nothing the pipeline produces is ever committed to the repository or sent to another machine.

## Phase 6: Game host API and stub game

Goal: a stable module boundary, proven with a fake game before the real one.

- [~] Define the host API: lifecycle (load, init, update, render, suspend, shutdown), graphics access, audio, input, VFS, timing, logging. Games render into the launcher's picture area, which already honours the player's aspect ratio setting (4:3 for the original look); the module is told that shape and may draw for it (SSX 3 widens its 3D view, its HUD stays 4:3). Version 3 (`host/include/ssx/host/host_api.h`, ADR 0005) was built for SSX 3: a module's `run` owns its own loop on a game thread and hands over one frame at a time as a fixed-function command stream that the host plays back through the RHI (`host/src/gfx_player.cpp`). It also covers abstract pads, pulled audio, install and save folders, the game's options, logging, the display's aspect ratio and address space for the module's allocator. Not yet: suspend, file access through the host, timing, motion and pointer input, and programmable shaders
- [x] ABI strategy: C-compatible function table with explicit versioning (size-checked tables, `SSX_HOST_API_VERSION`)
- [~] Module loader: dynamic loading where allowed, static linking as an option for platforms that forbid it. Done: Windows DLLs, at any address (`platform::LoadDynamicLibrary`). Static linking is not built yet
- [x] State isolation and clean unload (a game must not leave global state behind that breaks the next launch). SSX 3 ends its threads and is unloaded when the player leaves it, and the launcher carries on in the same window; a game that will not stop falls back to restarting the launcher (ADR 0005)
- [ ] Stub game exercising the full lifecycle, used in tests
- [ ] Decision record on failure handling: what happens if a game crashes or hangs

Exit criteria: the stub game launches from the launcher, renders, plays sound, reads input, and returns to the launcher cleanly, repeatedly.

## Phase 7: SSX 3 integration (pilot title)

Goal: SSX 3 running as a hosted module. It goes first because its decomp is the only source work in progress, and it proves the host API against a real game. Scope depends heavily on the state of the decomp.

- [x] Bring the decomp in as a clearly separated component: a local clone in `upstream/ssx3` (never pushed), pinned in `games/ssx3/decomp/upstream.lock` and prepared at build time by `tools/ssx3/prepare.py`, with the port's edits in `port.patch` (ADR 0005)
- [x] Map the decomp's platform and graphics calls onto the host API and RHI via a shim layer in `games/ssx3/`: SSX3AR's native port (`games/ssx3/port`), with its OpenGL renderer replaced by a recorder of host frames (`graphics_record.cpp`) and its AR parts left out
- [~] Keep decomp source changes minimal and upstreamable; put adaptation in shims. The port's edits to game files (`port.patch`, 394 files) come from SSX3AR and are listed in its `docs/PORTING_CHANGES.md`; shrinking them is ongoing
- [ ] Load mods' modern formats (PNG, glTF, OGG Vorbis, WAV) in the shim, beside the game's own, where gameplay is unchanged (ADR 0004)
- [~] Renderer shim: cover the original hardware's rendering features on top of the RHI. Done: textures and render targets, the GS blend modes, alpha and depth tests, table fog, tint, screen grabs, all at a chosen multiple of the game's resolution (`--render-scale`, default 3). Rider shadows fall on the course surface (the shadow level of detail's vertex format decoded, the pass drawn right after its patch, a quarter darker as on the PS2) but not yet on props such as the start gate; mixed-detail patch edges are stitched to their neighbours; board trails are depth tested. SSX3AR's other gaps remain: snow sparkles, patch reflections, morph targets, bloom, the screen fade, some HUD textures and fonts, and rider lighting (its scale and highlight are guesses). The intro movies play, decoded natively from their MPEG-2 video
- [x] Audio, input, timing and save-data shims (from SSX3AR; saves go to `<user data>/Saves/ssx3`)
- [x] Boot to menu, then boot to a playable event: Play on the SSX 3 entry starts the game, and Peak 1 races run at 60 fps on Direct3D 12 and Vulkan (Windows, Debug launcher). Leave with Escape, or Back and Start held for a second
- [~] Run faster than the game's 60 Hz tick (races update at 60 to 240, Settings > Games), widescreen, and the VU0 culling SSX3AR skips
- [ ] Track decomp completeness and document what is and is not working

Exit criteria: SSX 3 starts from the launcher with the user's own data and reaches gameplay on the Tier 1 platforms. Host API gaps found along the way are fixed in the API, not worked around in the shim.

## Phase 8: Remaining committed titles

Goal: the other five committed games hosted, one at a time. Each title gets its own ADR for the hosting route and its own sub-milestones. Order is a starting suggestion and depends on the Phase 0 survey and on what source work exists.

- [ ] Review and revise the host API after SSX 3, before adding more games
- [ ] SSX Tricky: likely close to SSX 3 in lineage, so a good test of shim reuse (plan: `docs/plans/tricky-port.md`, step 0 findings in the ADR 0007 draft)
- [ ] SSX (2000): the earliest engine; its port, from Tricky's, reaches the menus (`docs/plans/ssx-port.md`)
- [ ] SSX On Tour: includes PSP as an original platform, so check which version is used as the reference
- [ ] SSX Blur: motion-control mapping, pointer input, and a separate engine lineage to evaluate
- [ ] SSX (2012): PS3 and Xbox 360 era engine; the heaviest rendering demands and the biggest hosting question. Expect it to need RHI features beyond the earlier titles, and for the software backend to be out of reach for it
- [ ] Per title: boot to menu, then to a playable event, with a written list of what works
- [ ] Move shared shim code into `games/common/` only when two or more titles really need it
- [ ] Launcher library shows all committed titles with per-game state, settings and saves
- [ ] Per title: an importer for the install pipeline (identify table entries, unpack and convert steps, and logos for the launcher from the game's own front-end textures, as SSX 3 already does)

Exit criteria: all six committed titles launch from the launcher and reach gameplay, each with documented gaps, on at least the Tier 1 platforms where the hosting route allows.

## Phase 9: SSX Online

Goal: an **SSX Online** entry in the game selection menu, with its own set of menus and its own engine (ADR 0006). Players choose the game (physics, HUD and style of play), the map, their outfits and the event type separately. It is built with SSX 3 alone first; other games join as their decomps are ready. The working list is `docs/online-todo.md`.

Depends on SSX 3 being installable and playable (Phase 7), as the source of the content and the reference for the physics. No longer on Phase 8.

- [~] In-engine online menu set, gamepad-first. Done: the front menu (Online Play, Direct Connect, Single Event, Leaderboards) and a username box that stands in for sign-in, saved with the settings. Single Event opens an event lobby: Game, Map, Character, Event settings (event type, opponents) and Leaderboard on the left, the selected character and map below them, the lobby on the right, Start at the bottom right and an X at the top right to leave. A second controller joins for splitscreen with Start, picks its own character with Left/Right and leaves with its back button. Map opens a dropdown and Character a popup grid of portraits with the name under each; both have a tab per installed game plus Custom (empty until mod support), whichever game the event is of, so an event can use any installed game's maps and characters. What of a mix can't be played yet, the lobby says (`docs/plans/tricky-online.md`). SSX Tricky's ten courses and twelve riders are listed (`games/tricky/include/ssx/games/tricky/events.h`) but can't be played yet. SSX 3's 20 courses (code, name, short name, peak and type, as given by the project owner; not yet read from the game's files) and its 30 riders in id order (the 10 main riders' ids 0-9 and names from the disc's `DATA/BE/CHARDB.DBL`; ids and executable names for the 20 unlockables, 10-29, as given by the project owner) come from `games/ssx3` (`EventCourses` and `EventCharacters`, courses shown with their peak and type, passed in by the app as `GameEventLists` until the host API carries them); other games' maps and characters are numbered placeholders until each game's content provider supplies them; the lobby is built to be reused for parties. SSX 3's installs also extract the main riders' portraits (`DATA/UI/CHARPIC.BIG`) and the 17 coded courses' pictures (`DATA/UI/COURSPIC.BIG`), shown in the character popup and the preview cards; the other riders' portraits are stored elsewhere and not extracted yet. The Outfits row opens the outfit screen of the character's game (`online::Wardrobe`; SSX 3's equipment screen, with everything there is to wear), and says so for characters with nothing else to wear; Phase 13 adds outfit mods to it. The other riders' head shots are cut from the "CharsOnline" sheets in `DATA/UI/FE_1.SSH` (100x128 cells; the cell for each rider is listed in the SSX 3 importer). The map and character lists scroll with the mouse wheel and a scroll bar as well as by focus. Start opens the chosen SSX 3 map to ride or fly around; the other choices do nothing there yet. Online Play is the official server's screen (quick match, creating a party, joining by code, the open parties), which says that there is no server yet. Direct Connect hosts a party or joins one by its address (a keypad on the screen puts it in with a controller), then uses the same lobby: the host picks the game and map, everybody their character, the others press Ready. Leaderboards, also opened from a lobby, show this machine's ten best runs on each map, by kind of event and game played. Tournament and Speedrun are left off the menu until work on them begins (the owner's wish).

Settings has per-game options supplied by each game's module (on/off or a list of choices, each with a line on what it does), read by the game as it runs. A page for mods comes with the mod system planned in Phase 13 (ADR 0004). To do: browsing sessions, mix-and-match picker (course and loadout), an on-screen keyboard for controller-only players, and replacing the username with a real login
- [~] Network layer (`engine/net`): sessions of one host and those who joined by address, over UDP, with reliable messages and state updates
- [~] SSX 3 courses: read an installed course into the online engine's own types (surface, objects, rails, paths, start and finish) and draw it, with a free camera. Done: the 17 coded courses are read from the install (`online/src/ssx3`) and drawn (`online/`) with their surface, standing objects, baked light, sky, haze, glow and tint, from the start gates, with the ground to ride on and what it is made of, and Single Event's Start opens them. The rails, the way down and the finish are read too. To do: the three courses without a code. Halos, sun, fog clouds, snow and particles are drawn too. Not drawn yet: objects riders set off
- [~] SSX 3 riders and outfits: model, skeleton and animations from the install. Done: every rider, and choosing what the ten main ones wear. To do: the flames, smoke and sparks some pieces give off
- [~] SSX 3 style: riding, controls, tricks, scoring, camera and HUD ported from the decomp, checked against rides recorded in the hosted game. Done: riding on the snow, turning, braking, boosting, jumping and flying, hitting things and crashing, rails, spins, flips, grabs and the boost they earn, races from the gate to the finish, the riders' animations, and the check itself; the race HUD in the game's own look; a plain camera stands in
- [~] Online riders: each machine sends its own riders' state, the others show them smoothed. Done but for contact between players and their sounds (`online::Party`, `online::RemoteRider`)
- [~] Host and join through Direct Connect and its lobby: address, name, choices, ready-up, countdown, results, someone leaving. Tried between programs on one machine only
- [x] Content check: a session names the content it needs, and every player must have it installed. Nothing of it is ever sent
- [ ] Event types: race first, then the others SSX 3 has
- [ ] More games, one at a time: content first, then the style once a decomp exists. The first mixed event proves the split
- [ ] Server: join codes and no port forwarding; then identity, privacy, moderation, anti-cheat, reconnects. Self-hosted or official is still open
- [ ] Legal review before any public release

Exit criteria: two players on different machines race an SSX 3 course in SSX Online, each using only their own install. Then a mixed event works, with the course, rider and physics not all from one game.

## Phase 10: Direct3D 12 backend

Goal: prove the RHI really is backend-neutral.

- [ ] D3D12 backend implementing the existing RHI interface
- [ ] Shader pipeline extended to emit DXIL from the same sources
- [ ] Any RHI changes forced by D3D12 reviewed and recorded in an ADR
- [ ] Backend parity tests (same scene, compared output)
- [x] Choosing Vulkan or D3D12 from the launcher settings (via SDL_GPU; applies at the next start)

Exit criteria: the launcher and every title hosted so far run on D3D12 with feature parity to the Vulkan backend.

## Phase 11: Software backend

Goal: a CPU rasteriser behind the same RHI, for fallback and as a deterministic test reference.

- [ ] Assess feasibility against the set of pipelines the launcher and SSX 3 actually use (the set is likely finite, so hand-written CPU pipelines may beat interpreting shaders)
- [ ] Tile-based rasteriser with SIMD paths and multithreading
- [ ] Present path through the PAL (CPU framebuffer blit)
- [ ] Golden-image tests: software output as the reference for other backends
- [ ] Performance budget: launcher usable, game playable at reduced resolution where feasible

Exit criteria: launcher fully usable on a machine with no Vulkan or D3D12 support; golden-image tests running in CI.

## Phase 12: Ports and distribution

Goal: widen the platform list and make installing and updating painless.

- [ ] macOS (MoltenVK first; evaluate a native Metal backend)
- [ ] Steam Deck and handheld tuning (resolution scaling, power, suspend and resume)
- [~] Android (ADR 0008): the launcher and SSX 3's module build for arm64 phones and the emulator, and SSX 3 installs and plays on the emulator, with a controller or touch controls; real phones, and what else is left, are in `docs/android-todo.md`
- [ ] Other targets, as demand and decomp support allow
- [ ] Packaging per platform (installer, portable build, Flatpak or AppImage)
- [~] Update mechanism for the launcher itself (no game data, ever). A mockup for Windows that takes signed updates from this machine (ADR 0011); what is left is releases, their keys and a setting
- [ ] Accessibility pass: remapping, text scale, colour contrast, subtitle options

## Phase 13: Mod support

Goal: modding the SSX games is easier here than anywhere else. Players drop a zip in a folder, turn it on from the launcher, and it works, for any hosted game, without the project ever distributing game assets. Shape decided in ADR 0004; the scripting runtime is still open.

Design hooks are needed earlier than this phase: the install pipeline's unpacked layout (Phase 5), the game shims' modern loaders (Phase 7) and the content-provider interface (Phase 9) must all be built with mods layered on top in mind.

### How it works

The zip and its `mod.json` are being designed anew in [mod-format.md](docs/plans/mod-format.md), with the Workshop in the main menu in place of a page in the settings; where the two differ, the plan is newer. Done: the Mod List, and mods in SSX (2000), SSX Tricky and SSX 3 (whole files, archives as folders, texture files as folders of PNGs; a mod can be a folder while it is made). To do: SSX Online, SSX 3's course textures, other modern formats, and the Workshop's other pages.

- **Folders.** One folder per game, by game id, next to the library: `<user data>/SSX Universe/Mods/ssx/`, `tricky/`, `ssx3/`, `ontour/`, `blur/`, `ssx2012/`. Players drop `.zip` files in (or drop them on the launcher window). The launcher unpacks enabled mods into `Mods/_cache/` and redoes it when a zip's hash changes.
- **The zip.**
  ```
  mod.json          manifest
  icon.png          square, shown on the Mods page
  preview/*.png     optional screenshots
  files/...         mirrors the game's unpacked install tree, in modern formats
  ```
  A texture pack is just PNGs at the paths of the textures they replace, e.g. `files/DATA/MODELS/BOARDS/board01.png` for the install's `board01.ssh`.
- **The manifest** (`mod.json`, read leniently like the settings file; a broken mod shows an error on its card and is skipped, never stopping the launcher or a game):
  ```json
  {
    "format": 1,
    "id": "author.mod-name",
    "name": "HD Boards",
    "version": "1.2.0",
    "authors": ["..."],
    "description": "...",
    "category": "texture-pack",
    "game": "ssx3",
    "gameVersions": ["ps2-ntsc-u"],
    "icon": "icon.png",
    "requires": [{ "id": "someone.base-lib", "version": ">=1.0" }],
    "conflicts": ["other.boards"],
    "priority": 0,
    "data": {}
  }
  ```
  `id` is unique across all mods and is what load order and SSX Online refer to. `gameVersions` limits a mod to the disc versions it was made for. `data` holds fields specific to the category (a character's name, portrait and slot; an outfit's rider and slot; a course's code, name, peak and type).
- **Categories.**

  | Category | What it is |
  |----------|------------|
  | Texture Pack | Pictures only, swapped one-for-one by path |
  | Replacement | Any other one-for-one swap: models, sounds, data files |
  | Outfit | New or replaced outfits for a rider; shown in the lobby's Outfits row and the game's outfit menu |
  | Character | New or replacement riders with portrait and name; shown in the lobby's character popup (its Custom tab) |
  | Board | New or replaced boards |
  | Course | Custom or edited courses; shown in the lobby's map dropdown (its Custom tab) and usable in SSX Online |
  | Audio | Soundtrack swaps and added songs (added to playlists, not only replaced) |
  | UI | Menu skins, fonts and fan translations |
  | Fix | Bug fixes, widescreen and HUD fixes, restored cut content; loaded first by default |
  | Gameplay | Physics, AI or rule changes made through data files |
  | Script | Behaviour written in the sandboxed scripting language |
  | Utility | Helpers that change no content (frame-rate unlock, practice menus); script API only, never native code |
  | Collection | Lists other mods by id and version, to share a whole setup |

- **Load order.** Each game has an enabled list in the settings file (`mods.<game id> = id, id, ...`). Default order is by category (Fix first, then Gameplay, Replacement, Texture Pack and so on), then `priority`; the player can reorder. Later mods win. Two enabled mods writing the same path is a conflict, shown on the Mods page ("overrides 12 files from X") rather than silent.
- **Loading.** A game asks its content provider for a file; the provider looks through enabled mods from the top of the order, then the unpacked install. Nothing in the install is ever modified, so disabling a mod is instant and the install still verifies.
- **Modern formats, from mods.** Installs keep the game's own files as they are on the disc, so that nothing is lost (the owner's choice, ADR 0004). Mods bring PNG textures, glTF 2.0 (`.glb`) models, and OGG Vorbis or WAV audio, which game shims load directly beside the game's own formats, as long as gameplay is unchanged (physics, collision, rider and AI behaviour, scoring, timing). Mods are never converted back into console formats, so higher-resolution textures and better audio just work. A tool exports a game's own textures, models and sounds in those formats for modders to edit.
- **Scripts.** An embedded Lua-family language (Lua 5.4 or Luau), sandboxed: scripts see only a game API the shim exposes, never files, the network, the OS or native code.

### Outfits

Every game lets riders change outfits, and Outfit and Character mods are where most players will start, so outfits get a full system rather than a file swap.

- **One outfit model for every game.** Each game's module describes its riders' outfits as data: per rider, a list of *slots* (whatever that game has: head, jacket, pants, board, full outfit…), the *items* that fit each slot (id, name, icon, model and texture paths, how it unlocks), the default for each slot, and rules between items (wearing one changes or hides another). The launcher draws one outfit picker from that data, in the lobby's Outfits row, and never names a game's items itself.
- **SSX 3: the bolt database as the base.** SSX 3's gear lives in `DATA/CHAR/BOLTPS2.DAT` ("bolts"), read by SSX-Library's `BoltHandler.cs`: per rider, items with a part slot, category, menu order, cost and unlock condition, a parent item, high/medium/low/shadow model paths, a texture path and a small icon; equip links (equipping one item changes another); the default outfit per class; and pairs of cutscene and race models. The importer ports that reader and the export tool writes the database out as JSON (`bolt.json`) for modders; the install keeps `BOLTPS2.DAT`.
- **Outfit mods add to the database.** An Outfit mod carries JSON entries for its new items (or changes to existing ones) plus their models, textures and icons. The launcher merges enabled mods' entries into the game's database at load, so mods add outfits instead of overwriting each other's slots, and two mods adding to the same rider both work.
- **No fixed limits.** SSX 3's shim builds the game's outfit data from `BOLTPS2.DAT` and the mods' JSON at load instead of the fixed PS2 table, so the number of items, slots and riders is no longer bounded by the disc's file (a modern system replacing the original, allowed because outfits do not change how the game plays; ADR 0004). Whether any bolt field affects riding (for example `ItemLimitWeight`) is checked first; anything that does is left as the game had it.
- **Progression stays the game's.** Costs and unlock conditions are kept as data. The launcher shows locked items as locked and never unlocks them itself; a setting or a mod may choose to unlock everything.
- **SSX (2000) and SSX Tricky.** Their outfit systems are simpler (a few complete outfits per rider, unlocked by playing; to be confirmed against each game's files), so they map onto the same model as one "full outfit" slot per rider. Their modules describe them in the same format, and Outfit mods for them add whole outfits.
- **On Tour, Blur and SSX (2012)** are described the same way once their formats are understood; nothing in the model assumes PS2-era data.

### Steps

1. Unpacked installs (extends Phase 5)
   - [x] BIG archives stay as they are in each install's `files/` (the owner, 2026-12-28), and a game's files are found by their path in an archive, whether that is a file or a folder of the same name (done for SSX 3: [plan](docs/plans/ssx3-bigless-install.md); reader in `games/common/ea_big.h`, decompression in `ea_refpack.h`)
   - [ ] Export tool, only for what a modder asks for: `.ssh` to PNG (shape decoder exists; needs a PNG writer, already vendored as `stb_image_write`), models to glTF, audio to WAV, each ported from SSX-Library where it reads the format
   - [ ] Sidecar metadata per exported file for what the modern format has no place for (names, palette, shine, how bones are mirrored)
   - [ ] Importer version bump rebuilds existing installs; free-space check covers the output
2. Mod library (launcher, no game needed)
   - [ ] Mods folder per game, created on first run; zips dropped on the window are copied into the right game's folder
   - [ ] Manifest reader with lenient parsing and per-mod error reporting; icon and previews loaded like lobby art
   - [ ] Enabled list and order per game in the settings file, with round-trip tests
   - [ ] Mods page (Settings > Mods, which is left out until then): per-game tabs, a card per mod with icon, name, version, category and a toggle, filter by category, reorder, conflicts, missing requirements, details panel. Gamepad-first
   - [ ] Unpacking enabled mods into `_cache`, keyed by zip hash
   - [ ] Warn about mod files identical to the player's own install (original game data, which should not be shared)
3. Outfits
   - [ ] Generic outfit model (riders, slots, items, defaults, item rules) that game modules fill in as data, like the lobby's event lists
   - [ ] SSX 3: port SSX-Library's `BoltHandler.cs` to `games/ssx3/`; export `BOLTPS2.DAT` as JSON for modders; check which fields affect riding
   - [~] Outfit picker in the lobby's Outfits row: the first player's, with lists, pictures and the outfit's limit, from `online::Wardrobe`. To do: splitscreen guests, locked items
   - [ ] Outfit mods: JSON entries merged into the game's database at load, with conflicts shown when two mods change the same item
   - [ ] SSX (2000) and SSX Tricky outfit data in the same model (one full-outfit slot per rider)
4. Content resolution (with Phase 9's content providers)
   - [ ] Layered lookup: enabled mods in order, then the unpacked install
   - [ ] Lobby integration: Character, Course and Outfit mods appear in the lobby's Custom tabs and Outfits row with their pictures
5. Game-side support (with each game's shim, starting with SSX 3 in Phase 7)
   - [ ] Shim loads mods' PNG, glTF, OGG Vorbis and WAV directly, beside the game's own formats; mods' texture and model sizes aren't bound by the console's
   - [ ] Per-game list of which systems were modernised, each checked to leave gameplay unchanged
6. Scripting
   - [ ] Choose Lua 5.4 or Luau (ADR), vendor it, document it in `third_party/README.md`
   - [ ] Sandboxed runtime per game session, torn down on exit so nothing survives into the next launch
   - [ ] Game API per title through the host API: events (race start, trick landed, finish), read-only state, a small set of safe actions
7. Sharing and online
   - [ ] Mod profiles per game (switch whole setups)
   - [ ] Development option: load a mod from a folder instead of a zip, with reload, for mod makers
   - [ ] SSX Online: sessions compare enabled mods by id, version and hash and say what is missing; mod files are never sent between players, but for what is painted on outfits, for now (ADR 0010)
   - [ ] Speedrun run files record enabled mods; Gameplay, Script and Utility mods mark a run as modded (Phase 14)

No mod browser or downloads in the launcher: mods come from wherever players share them.

Exit criteria: a texture pack and a character mod for SSX 3 can be dropped in, enabled, reordered, disabled and removed from the Mods page; the game shows them; and the install still verifies afterwards.

## Phase 14: Speedrunning support

Goal: the launcher is a good place to speedrun the hosted games, with timing and verification the community can trust.

- [ ] In-game timer driven by game state (load removal where the community wants it), not wall-clock alone
- [ ] Splits: define split points per game and category, compare against personal bests, show a split overlay drawn by the engine
- [ ] Auto-splitter interface that exposes game state to external timing tools (for example LiveSplit) through a documented, read-only channel
- [ ] Input recording and replays (SSX Online records and checks runs already, `docs/plans/ghosts.md`; hosted games don't): record inputs plus a deterministic seed so a run can be replayed and checked. Depends on the determinism work from Phase 9
- [ ] Run integrity: the run file records the launcher version, game version and install hash, the enabled mods, and settings that affect gameplay. Runs with gameplay-affecting mods are flagged
- [ ] Practice tools: section select, save states where the hosted game allows them, and retry shortcuts, all clearly marked as practice so they cannot leak into a recorded run
- [ ] Work with speedrun communities on which features are allowed for leaderboard runs, and keep this version's timing differences from original hardware documented per game

Exit criteria: a run of one course in one hosted game can be timed with automatic splits, saved with its integrity record, and replayed from its input recording.

## Later / unscheduled

- SSX Out of Bounds (Gizmondo, N-Gage and Symbian versions, which differ slightly from each other), SSX Tricky (GBA), SSX 3 (GBA) and SSX Snowboarder (plug-and-play). These are different hardware and will likely need an embedded emulator core or a reimplementation. Decide that route per title before any work starts, and keep it out of the engine layers
- Replay sharing (recording itself is part of Phase 14)
- Online features (scope and legal review required first)
- Native Metal backend and other API backends
- Localisation and community translations

---

## Open decisions

Each should become an ADR in Phase 0. The right-hand column is a starting suggestion, not a decision.

| Decision | Why it matters | Starting suggestion |
|----------|----------------|---------------------|
| Implementation language | Decomp is likely C; engine ergonomics and safety differ | C++20 for engine and launcher, C-compatible host API at the module boundary. Revisit after the decomp audit |
| Build system | Cross-platform, IDE-friendly, supports multiple toolchains | CMake with presets |
| Platform layer | Own PAL vs. SDL (or similar) | Thin own PAL interface, with SDL3 as the first backend implementation if it fits; keeps a path to platforms SDL does not cover |
| Shader language and pipeline | One source for Vulkan, D3D12, and possibly CPU | HLSL compiled by DXC to SPIR-V and DXIL; evaluate Slang as an alternative |
| GPU feature ceiling | SDL_GPU has no geometry or tessellation shaders and no bindless resources | Decided: SDL_GPU (ADR 0002). Check SSX (2012)'s renderer against it early; a native backend behind the RHI is the fallback |
| RHI binding model | The hardest thing to change later | Decided: SDL_GPU's model (combined texture+sampler slots and pushed uniform blocks per stage), which a CPU rasteriser can also implement |
| Hosting route per title | Only SSX 3 has a decomp. Other titles may need reimplementation or an emulated core, and the later handheld titles almost certainly do | One ADR per title after the Phase 0 survey. Do not assume a route by default |
| Render feature ceiling | SSX (2012) needs far more than PS2-era rendering | Make the RHI programmable-shader, multi-target and compute-capable by design; build features as titles need them |
| Motion input mapping | SSX Blur was designed around Wii motion controls | Motion and pointer sources in the input layer; decide the default mapping when Blur is scheduled |
| SSX Online runtime | Mixed sessions need courses and assets from several games running together | Decided (ADR 0006): an engine of its own, with each game's content and style ported to it. SSX 3 first |
| SSX Online netcode model | Lockstep, rollback and authoritative server put very different demands on the game code | Decided (ADR 0006): each machine simulates its own riders and sends their state; joining by address first. Still open: the server |
| Cross-game asset format | Mix-and-match needs one view of assets from different engines | Content IDs plus per-game content providers. Installs keep their games' own formats (ADR 0004), so each game's provider hands out its content in neutral terms, as SSX Online's `Content` does |
| Working copy retention | Keeping the copied image costs disk space but allows repair without the disc | Ask the user after a verified install; default to keeping it |
| Image formats supported | PS2, GameCube, Xbox, PSP and Wii images are all different containers | ISO 9660 first (`.iso`, and `.bin`/`.cue` of CDs), others per title as importers need them |
| Games as DLLs vs. static link | Some platforms forbid dynamic code loading | Support both behind the same host API |
| Decomp isolation | Global state in decompiled code may not survive unload | Prefer clean unload; fall back to re-launching the same executable into a game mode if isolation proves infeasible (still no separate launcher UI) |
| Mod format and distribution | Decides whether mods are safe to share and how they layer on installs | Decided (ADR 0004): zips with a JSON manifest per game folder, in modern formats, layered over an unpacked install in the game's own; no mod browser. Still open: Lua 5.4 or Luau for scripts |
| Speedrun timing source | Leaderboards need timing the community accepts | Game-state driven timer with load removal configurable per game; read-only auto-splitter channel for external tools |
| Licence | Affects contributors and decomp compatibility | Decide with the decomp project's licence in mind |
| UI text and i18n scope | Retrofitting is expensive | Plan for full Unicode and fallback fonts from the start |

## Risks

| Risk | Mitigation |
|------|------------|
| Decomp expects hardware-specific rendering that is hard to express through a clean RHI | Audit early (Phase 0); keep the RHI expressive enough and push console-specific emulation into the SSX 3 shim, not the engine |
| RHI over-fits Vulkan and D3D12 port becomes painful | Design from the common subset; write the D3D12 mapping on paper during Phase 3; review RHI changes against both |
| Mix-and-match assets from different games do not behave well together (rigs, physics, scale) | Define compatibility rules in the Phase 9 product definition; start with a small set of mixable asset types and grow it |
| Determinism: hosted game code may not behave identically across machines, which breaks lockstep and rollback | Audit determinism in Phase 0 for the decomp; pick the netcode model with that evidence |
| SSX Online servers and legal exposure (hosting cost, moderation, copyrighted content) | No assets over the wire, content ownership checked locally, legal review before release, self-hosting option |
| Mods shared online could contain the original game's files | The launcher never downloads or sends mods; it warns about mod files identical to the player's own install; large replacements can ship as patches against the install |
| Speedrun results are not trusted if timing or game behaviour differs from what the community expects | Document timing differences per game; integrity records in run files; agree allowed features with communities |
| Discs may use copy protection or be unreadable | Support normal reads only, no circumvention. Unreadable discs fall back to the ISO route |
| The install pipeline writes a lot of data and can fail halfway | Free-space check up front, resumable copy, verify before marking ready, cleanup on cancel |
| Several committed titles have no source work to build on | Phase 0 survey; schedule titles by what is actually available; be honest in the launcher about which titles are supported |
| SSX (2012) and Blur stretch the design furthest | Check the RHI and input plans against them in Phase 0, not in Phase 8 |
| Software backend is too slow to be useful for the game | Treat it as launcher-capable and test-reference first; game playability is a stretch goal |
| Cannot unload a decomp game cleanly in-process | Decide isolation strategy in Phase 0 and prove it with the stub game in Phase 6, before the real integration |
| Dynamic loading is forbidden on some targets | Static-link option designed in from the start |
| Scope creep into a general engine | Every engine feature must serve the launcher or a hosted game; reject the rest |
| Legal exposure from assets or trademarks | No assets in repo, hash-verified user data, clear fan-project notice, review before any public release |
