# SSX Universe Roadmap

Status: **Planning.** Nothing below has been started. Phases are ordered by dependency, not by date. No dates are committed until Phase 1 is underway.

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
- [~] Disc image readers in `engine/vfs`: ISO 9660 (PS2 and PSP images) done; other containers per title as the install pipeline needs them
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
- [~] Settings screen with Graphics, Display, Audio and Controls pages. Done in the first version: vsync, frame-rate limit, UI scale, FPS counter, window mode, resolution and aspect ratio (Fill, 4:3, 5:4, 3:2, 16:10, 16:9, 21:9, 32:9, drawn with black bars), volume sliders (saved, but there is no audio output yet), stick deadzone, confirm/cancel swap and keyboard rebinding for menu navigation. A Games page has a tab per game, shows its installed version and can uninstall it (after confirmation; the original disc or ISO is never touched). Settings persist to the user data folder. Still to do: backend selection, language, per-game settings tailored to each game (they come with each game's module), a revert timer for display changes, and gamepad rebinding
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
4. **Unpack and convert.** From the working copy only, the title's importer reads the disc filesystem, extracts what it needs, and converts it into whatever the project's version of that game uses. Output goes to the game's install folder under the user's data directory.
5. **Verify and register.** Check the outputs, record the install in the library, and mark the game ready to play.
6. **Clean up.** Optionally delete the working image after a verified install. Keeping it allows reinstall or repair without the disc.

Importers live with their title under `games/<title>/`. The shared pieces (image readers, the job runner, the identify table format) live in the engine. Nothing the pipeline produces is ever committed to the repository or sent to another machine.

## Phase 6: Game host API and stub game

Goal: a stable module boundary, proven with a fake game before the real one.

- [ ] Define the host API: lifecycle (load, init, update, render, suspend, shutdown), graphics access, audio, input, VFS, timing, logging. Games render into the launcher's picture area, which already honours the player's aspect ratio setting (4:3 for the original look)
- [ ] ABI strategy: C-compatible function table with explicit versioning
- [ ] Module loader: dynamic loading where allowed, static linking as an option for platforms that forbid it
- [ ] State isolation and clean unload (a game must not leave global state behind that breaks the next launch)
- [ ] Stub game exercising the full lifecycle, used in tests
- [ ] Decision record on failure handling: what happens if a game crashes or hangs

Exit criteria: the stub game launches from the launcher, renders, plays sound, reads input, and returns to the launcher cleanly, repeatedly.

## Phase 7: SSX 3 integration (pilot title)

Goal: SSX 3 running as a hosted module. It goes first because its decomp is the only source work in progress, and it proves the host API against a real game. Scope depends heavily on the state of the decomp.

- [ ] Bring the decomp in as a clearly separated component (submodule, subtree or sibling repo, per ADR)
- [ ] Map the decomp's platform and graphics calls onto the host API and RHI via a shim layer in `games/ssx3/`
- [ ] Keep decomp source changes minimal and upstreamable; put adaptation in shims
- [ ] Renderer shim: cover the original hardware's rendering features on top of the RHI (details TBD from the audit)
- [ ] Audio, input, timing and save-data shims
- [ ] Boot to menu, then boot to a playable event
- [ ] Track decomp completeness and document what is and is not working

Exit criteria: SSX 3 starts from the launcher with the user's own data and reaches gameplay on the Tier 1 platforms. Host API gaps found along the way are fixed in the API, not worked around in the shim.

## Phase 8: Remaining committed titles

Goal: the other five committed games hosted, one at a time. Each title gets its own ADR for the hosting route and its own sub-milestones. Order is a starting suggestion and depends on the Phase 0 survey and on what source work exists.

- [ ] Review and revise the host API after SSX 3, before adding more games
- [ ] SSX Tricky: likely close to SSX 3 in lineage, so a good test of shim reuse
- [ ] SSX (2000): the earliest engine; check how much the Tricky work carries back
- [ ] SSX On Tour: includes PSP as an original platform, so check which version is used as the reference
- [ ] SSX Blur: motion-control mapping, pointer input, and a separate engine lineage to evaluate
- [ ] SSX (2012): PS3 and Xbox 360 era engine; the heaviest rendering demands and the biggest hosting question. Expect it to need RHI features beyond the earlier titles, and for the software backend to be out of reach for it
- [ ] Per title: boot to menu, then to a playable event, with a written list of what works
- [ ] Move shared shim code into `games/common/` only when two or more titles really need it
- [ ] Launcher library shows all committed titles with per-game state, settings and saves
- [ ] Per title: an importer for the install pipeline (identify table entries, unpack and convert steps, and logos for the launcher from the game's own front-end textures, as SSX 3 already does)

Exit criteria: all six committed titles launch from the launcher and reach gameplay, each with documented gaps, on at least the Tier 1 platforms where the hosting route allows.

## Phase 9: SSX Online

Goal: an **SSX Online** entry in the game selection menu, with its own set of menus. It plays regular courses from the installed games online, and lets players mix and match courses and all other assets freely across those games.

Depends on Phase 8: mixing only means something once several titles are hosted and their content can be read.

- [ ] Product definition: which modes and player counts, what "regular course play" covers, and exactly which assets are mixable (courses, riders, boards, outfits, music, effects). Rules for fairness when assets from different games differ in handling
- [~] In-engine online menu set, gamepad-first. Done: the front menu (Online Play, Single Event, Tournament, Speedrun) and a username box that stands in for sign-in, saved with the settings. Single Event opens an event lobby: Game, Map, Character, Event settings (event type, opponents) and Leaderboard on the left, the selected character and map below them, the lobby on the right, Start at the bottom right and an X at the top right to leave. A second controller joins for splitscreen with Start, picks its own character with Left/Right and leaves with its back button. Map opens a dropdown and Character a popup grid of portraits with the name under each; both have a tab per installed game plus Custom (empty until mod support), so an event can use any installed game's maps and characters. SSX 3's 20 courses (code, name, short name, peak and type, as given by the project owner; not yet read from the game's files) and its 30 riders (ids and executable names for the 20 unlockables, as given by the project owner; the 10 main riders' names from a GameCube FAQ, ids not known yet) come from `games/ssx3` (`EventCourses` and `EventCharacters`, courses shown with their peak and type, passed in by the app as `GameEventLists` until the host API carries them); other games' maps and characters are numbered placeholders until each game's content provider supplies them; the lobby is built to be reused for Online Play. SSX 3's installs also extract the main riders' portraits (`DATA/UI/CHARPIC.BIG`) and the 17 coded courses' pictures (`DATA/UI/COURSPIC.BIG`), shown in the character popup and the preview cards; the other riders' portraits are stored elsewhere and not extracted yet. An Outfits row is in place but only explains itself: every game has its own outfit menu, and the proposed approach (not decided) is a host API call that opens a game's outfit menu for one rider and hands back an outfit identifier the lobby keeps with the event, so the launcher never models any game's outfits itself. The other riders' head shots are cut from the "CharsOnline" sheets in `DATA/UI/FE_1.SSH` (100x128 cells; the cell for each rider is listed in the SSX 3 importer). The map and character lists scroll with the mouse wheel and a scroll bar as well as by focus. The other modes show a "coming" message for now.

Settings has per-game options supplied by each game's module (SSX 3: skip intro videos, enable debug menu), saved now and read by the game once it can run. A Mods page with per-game tabs is a placeholder: how mods are found, ordered and applied (and kept apart from the kept disc image) is not decided. To do: browse and join, create a session, mix-and-match picker (course and loadout), ready-up, results, an on-screen keyboard for controller-only players, and replacing the username with a real login
- [ ] Cross-game content layer: stable content IDs, a content-provider interface that each hosted game implements to expose its assets, and a common runtime representation that per-game formats map onto. Compatibility rules (rigs, animations, physics differences between games)
- [ ] Gameplay runtime for mixed sessions. Decide between driving the existing game modules with foreign assets and building a shared runtime (ADR, see Open decisions)
- [ ] Netcode: model, tick rate, and the determinism requirements this puts on hosted game code across platforms; NAT traversal and relay
- [ ] Content verification: a session advertises the content IDs it needs, and every player must already own that content locally. Assets are never transmitted between players
- [ ] Lobby and matchmaking service, plus identity, privacy, moderation, reconnects, version compatibility and basic anti-cheat. Decide self-hosted versus official servers
- [ ] Legal review before any public release

Exit criteria: two players on different machines race the same course from one game. Then a mixed session works, with a course from one game and a rider and board from another, each machine using only its own installed content.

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
- [ ] Android and other targets, as demand and decomp support allow
- [ ] Packaging per platform (installer, portable build, Flatpak or AppImage)
- [ ] Update mechanism for the launcher itself (no game data, ever)
- [ ] Accessibility pass: remapping, text scale, colour contrast, subtitle options

## Phase 13: Mod support

Goal: players can install, enable and share mods for any hosted game, from inside the launcher, without the project ever distributing game assets.

Design hooks are needed earlier than this phase: the content-provider interface (Phase 9) and the install pipeline's output layout (Phase 5) must leave room for content layered on top of the base game.

- [ ] Mod format: a manifest (name, version, author, target game and version, dependencies, conflicts, load order hints) plus content files
- [ ] Layered virtual filesystem: mods override or add files on top of the installed game without modifying it, so disabling a mod is instant and the base install stays verifiable
- [ ] Mod manager in the launcher: browse installed mods per game, enable or disable, reorder, see conflicts, gamepad-first like everything else
- [ ] Mod profiles per game, so a player can switch between setups
- [ ] Asset replacement first (textures, models, audio, courses), then scripted or code mods once the host API can sandbox them safely
- [ ] Mods in SSX Online: mod content gets content IDs like base content; sessions require every player to have the same mods
- [ ] Distribution: mods must not contain the original game's files. Prefer patches and deltas against the user's own install over full replacement files. Decide whether to support a mod browser and from which sources
- [ ] Safety: code mods are untrusted. Sandbox them or require an explicit opt-in with a clear warning

Exit criteria: a texture or course mod can be installed, enabled, disabled and removed for one hosted game, and the base install still verifies afterwards.

## Phase 14: Speedrunning support

Goal: the launcher is a good place to speedrun the hosted games, with timing and verification the community can trust.

- [ ] In-game timer driven by game state (load removal where the community wants it), not wall-clock alone
- [ ] Splits: define split points per game and category, compare against personal bests, show a split overlay drawn by the engine
- [ ] Auto-splitter interface that exposes game state to external timing tools (for example LiveSplit) through a documented, read-only channel
- [ ] Input recording and replays: record inputs plus a deterministic seed so a run can be replayed and checked. Depends on the determinism work from Phase 9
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
| SSX Online runtime | Mixed sessions need courses and assets from several games running together | ADR in Phase 0 sketch, decided before Phase 9. Options: drive game modules with foreign assets, or a new shared runtime |
| SSX Online netcode model | Lockstep, rollback and authoritative server put very different demands on hosted game code | Decide with the runtime choice. Check what determinism the decomp can offer |
| Cross-game asset format | Mix-and-match needs one view of assets from different engines | Content IDs plus per-game content providers; avoid converting everything to one format up front |
| Working copy retention | Keeping the copied image costs disk space but allows repair without the disc | Ask the user after a verified install; default to keeping it |
| Image formats supported | PS2, GameCube, Xbox, PSP and Wii images are all different containers | ISO 9660 first, others per title as importers need them |
| Games as DLLs vs. static link | Some platforms forbid dynamic code loading | Support both behind the same host API |
| Decomp isolation | Global state in decompiled code may not survive unload | Prefer clean unload; fall back to re-launching the same executable into a game mode if isolation proves infeasible (still no separate launcher UI) |
| Mod format and distribution | Decides whether mods are safe to share and how they layer on installs | Manifest plus layered VFS; patches against the user's install rather than replacement files; decide on a mod browser later |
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
| Mods shared online could contain the original game's files | Distribute patches against the user's own install, never original files; the mod format checks for this |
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
