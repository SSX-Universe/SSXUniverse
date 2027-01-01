# SSX Universe Roadmap

Status: **early, and playable on Windows and Linux.** Reviewed on 31 December 2026, against version 0.0.5; Linux added with 0.0.7. SSX (2000), SSX Tricky and SSX 3 can be installed and played, and SSX Online is open. Phases are ordered by what depends on what, not by date, and no dates are committed.

Legend: `[ ]` not started · `[~]` in progress · `[x]` done

What is worked on day to day is in the to-do lists: [launcher](docs/launcher-todo.md), [SSX 3](docs/ssx3-port-todo.md), [SSX Tricky](docs/tricky-port-todo.md), [SSX (2000)](docs/ssx-port-todo.md), [SSX Online](docs/online-todo.md) and [Android](docs/android-todo.md). What each version brought is in the [release notes](docs/release-notes.md). This page has the larger steps.

| Phase | Where it stands |
| --- | --- |
| [0: Foundations](#phase-0-foundations-and-decisions) | Done, but for a survey of the later titles and minimum specs |
| [1: Skeleton](#phase-1-project-skeleton) | Built, for Windows and Linux. No automatic builds |
| [2: Platform layer](#phase-2-platform-layer) | Windows and Linux, and Android as a start. No macOS |
| [3: RHI and GPU backend](#phase-3-rhi-and-gpu-backend) | Done for the three hosted games |
| [4: Engine services](#phase-4-engine-services) | Done, but for translations |
| [5: Launcher](#phase-5-launcher) | Done, but for a file browser of its own and some comforts |
| [6: Host API](#phase-6-game-host-api) | In use by three games |
| [7: SSX 3](#phase-7-ssx-3-pilot-title) | Playable, the furthest along |
| [8: The other titles](#phase-8-the-other-committed-titles) | SSX (2000) and SSX Tricky playable; the other three not begun |
| [9: SSX Online](#phase-9-ssx-online) | Open to players, with all three games in it |
| [10: Direct3D 12](#phase-10-direct3d-12) | Done, through SDL_GPU |
| [11: Software backend](#phase-11-software-backend) | Not started |
| [12: Ports and distribution](#phase-12-ports-and-distribution) | Releases and updates on Windows; Android runs in the emulator |
| [13: Mods](#phase-13-mod-support) | The Workshop, with its first four pages. No new models, sounds or scripts yet |
| [14: Speedrunning](#phase-14-speedrunning-support) | Not started, but SSX Online records and checks its runs |

---

## Guiding constraints

These come from the project brief and apply to every phase.

1. **The launcher is built into the game.** It is an in-engine scene in the same process, window and render device as the games. No separate launcher UI, no web view, no spawned UI process.
2. **One RHI, several backends.** All rendering goes through our RHI. Its GPU backend is SDL_GPU (Vulkan, Direct3D 12, Metal; ADR 0002), with a software backend beside it later. SDL_GPU types must not appear outside `engine/rhi/src/sdlgpu/`.
3. **Ports are cheap by design.** A new platform means a new platform-layer backend and, if needed, a new RHI backend. Nothing above those layers may change.
4. **A software backend must remain possible.** RHI design decisions are checked against "could a CPU rasteriser implement this?"
5. **Every game is a guest, not part of the engine.** The decomps talk to a stable host API and are isolated behind per-game shims. No game-specific hacks in engine layers.
6. **Six committed titles, four possible later ones.** Committed: SSX (2000), SSX Tricky, SSX 3, SSX On Tour, SSX Blur, SSX (2012). Possible later: SSX Out of Bounds (Gizmondo, N-Gage and Symbian versions), SSX Tricky (GBA), SSX 3 (GBA), SSX Snowboarder (plug-and-play). The host API and RHI must be designed with the full committed list in mind.
7. **No copyrighted assets in the repo, ever.**
8. **Game data is only ever user-supplied.** It arrives as a disc image or a physical disc, is copied and converted locally on the user's machine, and is never downloaded or redistributed. In SSX Online, players send each other content identifiers only; the one exception is what was painted on an outfit or a board (ADR 0010).
9. **SSX Online is a menu entry, not a separate app.** It sits in the same game selection list as the games and runs in the same window and render device.
10. **Ports are native, not emulated.** The games' own code runs, with what was written for the console's hardware replaced by the host's.

---

## Phase 0: Foundations and decisions

- [x] Licence: GPL-3.0 (ADR 0003)
- [x] Language, build system, platform layer and shader language: C++20, CMake, a PAL of our own on SDL3, HLSL compiled by DXC (in use since ADR 0001, which is still marked provisional)
- [x] RHI on SDL_GPU (ADR 0002)
- [x] The decomps of SSX 3, SSX Tricky and SSX (2000) looked into and taken in (ADRs 0005, 0007, 0009)
- [x] Architecture notes and ADRs, in `docs/`
- [~] What the three PS2 games share: their file formats and some of the shim are in `games/common`
- [ ] Survey SSX On Tour, SSX Blur and SSX (2012): what source or reverse-engineering work exists, which versions and engines, and the likely way to host each
- [ ] The highest rendering features the roster needs (SSX (2012) is the likely ceiling), checked against the RHI
- [ ] Minimum supported specs: Vulkan and Direct3D level, processor, memory

## Phase 1: Project skeleton

- [x] Directory layout and CMake targets, with dependencies that only point downward
- [x] `engine/core`: logging, assertions, containers, text
- [x] Tests, without a GPU, a display or game data
- [x] README and AGENTS.md with commands that have been run
- [x] A Linux build
- [ ] Automatic builds and tests (CI) for Windows and Linux
- [ ] Formatting and static analysis

## Phase 2: Platform layer

- [x] Windows: window, events, timing, threads, files, loading modules, UDP, web requests, crash reports in the log
- [x] Keyboard, mouse and controllers, plugged in at any time, with buttons and keys that players can change, and vibration
- [x] Touch, on Android
- [x] Audio output
- [x] Files dropped on the window, and the system's file picker
- [x] Portable mode: everything beside the program
- [~] Optical drives: finding a disc, its removal, reading it, and drives that stop answering are done on Windows. Only normal reads: no circumvention of copy protection
- [ ] Motion (gyro) and pointer input for games, which SSX Blur needs
- [x] Linux
- [ ] macOS

## Phase 3: RHI and GPU backend

- [x] Interface with opaque handles, command lists, pipeline objects and render targets, and nothing of the graphics API in its headers
- [x] GPU backend: SDL_GPU on Vulkan and Direct3D 12, with debug-mode validation, frame capture and names for RenderDoc
- [x] Null backend, which enforces the same rules, for tests
- [x] Shaders from one HLSL source to SPIR-V and DXIL, built into the program
- [x] Large textures: mipmaps, and pictures packed for the graphics card (BC7)
- [ ] Compute and several colour targets at once, when a title needs them. SSX (2012) will

## Phase 4: Engine services

- [x] 2D renderer, text and fonts, and a UI with focus for a controller, mouse and keyboard, scale and styles
- [x] Disc images: ISO 9660, also in the raw sectors of a CD's BIN/CUE. Other containers as titles need them
- [x] Long work beside the UI, with progress and cancelling
- [x] Audio: the launcher's sounds and music, and a stage for SSX Online's
- [x] Settings, as a text file that survives being edited by hand
- [ ] Localisation: texts that can be translated, and letters beyond Latin

## Phase 5: Launcher

- [x] The list of games with their state, and returning to it from a running game without a new window or device
- [x] Installing from an ISO, a BIN/CUE or a disc, for four games (see below)
- [x] Settings that apply while a game runs: Games, Display, Graphics, Audio, Controls, Launcher
- [x] Vulkan or Direct3D 12 by choice, with a fallback to the other
- [x] The menu over a running game: settings, cheats, the game's own tools
- [x] Launcher styles made from each game's disc, or written by players ([format](docs/launcher-styles.md))
- [x] Memory cards: the saves of the PS2 games, with their icons
- [x] Debug log, console, and all there is to say of a frame (F3)
- [x] What the player is doing, on their Discord profile
- [ ] An in-engine file browser, for controller-only players and platforms without a file picker
- [ ] Saves to and from a real PS2 memory card
- [ ] Auto saving in the games. When it saves is to be agreed
- [ ] First-run setup
- [ ] Display changes that go back by themselves if they aren't confirmed
- [ ] Languages (with Phase 4)

### Install pipeline

Adding a game always follows the same stages, whether the source is an image file or a disc:

1. **Source.** An image through the system file picker or drag-and-drop, or a disc, which the launcher notices by itself.
2. **Identify.** The image or disc is matched against the supported versions, by disc identifier. Unknown media is rejected with a clear message.
3. **Copy to the working folder.** For a disc, it is read into an image file there. The original is never modified. Free space is checked first.
4. **Unpack and convert.** From the working copy only, the title's importer extracts what the game needs. Archives stay whole, and the files keep the game's own formats; only what the game can't use as it is gets changed (such as SSX 3's menu layouts). Launcher art and styles are made here too.
5. **Verify and register.** The outputs are checked and the install is recorded.

An install made by an older importer is rebuilt by itself from the kept image. Importers live under `games/<title>/`; the shared pieces live in the engine. Nothing the pipeline produces is ever committed to the repository or sent to another machine.

| Game | Installs from |
| --- | --- |
| SSX (2000), SSX Tricky, SSX 3 | PlayStation 2, NTSC-U |
| SSX On Tour | PlayStation 2, NTSC-U. Hidden, as nothing plays it yet |

- [ ] Other versions of these games (Greatest Hits, PAL, Japan)
- [ ] Reference hashes of known good dumps, from a verified database
- [ ] Going on with a copy that was interrupted
- [ ] Letting players delete the kept image

## Phase 6: Game host API

- [x] A C function table with versions (`host/include/ssx/host/host_api.h`, ADR 0005; version 27): frames, pads, vibration, sound, folders, options, mods, button pictures, the in-game menu, cheats, activity and timings
- [x] Games as modules that are loaded, run on a thread of their own, and unloaded when the player leaves. One that won't stop has the launcher start again
- [x] Frames as fixed-function commands that the host plays through the RHI, with models whose bones the graphics card moves
- [ ] Games built into the program, for platforms that forbid loading code
- [ ] A review of the API now that three games use it, before a fourth
- [ ] Programmable shaders, for titles that need them
- [ ] A decision on what happens when a game crashes. For now the launcher goes with it, and the log says where

## Phase 7: SSX 3 (pilot title)

- [x] The decomp as a separate part: a local clone, pinned and prepared at build time, with the port's edits in a patch
- [x] Native drawing, sound, films, input and saves
- [x] From the menus to races, freestyle events, the career, replays and split screen
- [x] Races that update 60 to 240 times a second, drawing as fast as the machine can, any resolution, and wide screens
- [x] More than the original: races of up to 128, render distance, sharper fonts, weather, photo mode, mirrored courses, new cheats
- [~] Keeping the edits to the decomp's files few and fit to be handed back
- [ ] Limits that size themselves everywhere, and the game's memory on a modern allocator
- [ ] Vibration strength, and what else is in [its list](docs/ssx3-port-todo.md)

## Phase 8: The other committed titles

Each title gets its own ADR for how it is hosted.

- [~] **SSX Tricky** (ADR 0007): playable from the menus through races, drawn natively, with sound, 60 to 240 updates a second and wide screens. Left: riding every course by hand, races of more than 6, repeatable test races, and [its list](docs/tricky-port-todo.md)
- [~] **SSX (2000)** (ADR 0009): races, showoffs, freeride, lessons, the world circuit, two players, replays and saves work, also with up to 128 riders. Left: much of it has only been ridden by test runs, and [its list](docs/ssx-port-todo.md)
- [ ] **SSX On Tour**: installs, but has no game module and no decomp to build one from yet
- [ ] **SSX Blur**: motion controls, and an engine line of its own to look into
- [ ] **SSX (2012)**: the heaviest rendering demands and the biggest question of how to host it. Probably out of reach for the software backend
- [x] Launcher art, settings, saves and cheats for each hosted title
- [ ] Per title, a written list of what differs from the original

## Phase 9: SSX Online

An entry in the game list with an engine of its own (ADR 0006). Players choose the game they ride as, the map, their rider and the event apart from each other. The working list is [online-todo.md](docs/online-todo.md).

- [x] Courses, riders, outfits, riding, tricks, scoring, race displays, sound and music of SSX (2000), SSX Tricky and SSX 3, in any mix
- [x] Race, Slopestyle, Freeride and Time Challenge, mirrored too (but the last), with modifiers, and SSX 3's whole mountain in a freeride
- [x] Single Event against up to 128 computer riders, and up to four players on one screen
- [x] Parties by direct connection, also going on when the host leaves
- [x] The official server (ADR 0012): signing in with Discord, finding, creating and joining parties, also by code, through a relay that keeps players' addresses to itself
- [x] Rooms that no player hosts, on the server or one's own computer (ADR 0013)
- [x] Ghosts, replays, and leaderboards on this machine and the server
- [x] Boards of any rider on any other, and characters that players make (beta)
- [x] Content stays with its owner: a party names what it needs, and who lacks it is told or shown a stand-in
- [~] Checking runs before they count. The program can ride each again; whether and where the server does it is the owner's decision
- [~] Trying it in earnest: machines with different games, bad connections, three and four controllers
- [ ] Runs with characters that players made, on the leaderboards. Not for now, by the owner's decision
- [ ] More game modes. Their rules are to be agreed
- [ ] Tournament and Speedrun, which are off the menu until work on them begins
- [ ] More games, one at a time: content first, then the style once a decomp exists

## Phase 10: Direct3D 12

- [x] Direct3D 12 and Vulkan from the same code and shaders, through SDL_GPU, chosen in the settings
- [x] Both checked with the same pictures whenever drawing changes, by hand
- [ ] Doing that automatically (with Phase 1's CI, or Phase 11's reference pictures)

## Phase 11: Software backend

Goal: a CPU rasteriser behind the same RHI, for fallback and as a reference that never changes.

- [ ] Assess it against the pipelines that the launcher and the PS2 games actually use. The set is likely finite, so hand-written ones may beat interpreting shaders
- [ ] Tile-based rasteriser with SIMD and several threads
- [ ] Showing its picture through the platform layer
- [ ] Golden-image tests for the other backends
- [ ] Budget: launcher usable, games at reduced resolution where feasible

## Phase 12: Ports and distribution

- [x] Windows releases as a zip that needs no installer, on [GitHub](https://github.com/SSX-Universe/SSXUniverse/releases) and [ssxuniverse.com](https://ssxuniverse.com)
- [x] Signed updates from within the launcher (ADR 0011)
- [~] Android (ADR 0008): the launcher and SSX 3 run in the emulator, with a controller or touch. Real phones, the other games and signing in are left, in [its list](docs/android-todo.md)
- [ ] A code-signing certificate for Windows. The owner's decision
- [x] Linux and Steam Deck: one AppImage for x64 ([docs/linux.md](docs/linux.md)). It updates itself. Out since 0.0.7
- [ ] macOS, through SDL_GPU's Metal
- [~] Accessibility: buttons and keys can be changed and the UI scaled. Left: colour contrast, subtitles
- [ ] Other targets, as demand and the decomps allow

## Phase 13: Mod support

Goal: modding the SSX games is easier here than anywhere else, without the project ever distributing game assets. The shape is in ADR 0004, the format and what is planned in [mod-format.md](docs/plans/mod-format.md), and the [modding guide](docs/mods/README.md) is for those who make mods. The install is never changed, so a mod can always be switched off.

- [x] A mod is a zip or a folder with a `mod.json`, for one game. It can replace files, single files in archives, pictures as PNGs, texts as CSV, and add songs
- [x] The Workshop's Mod List: adding, switches, order, kinds, and what is wrong with one
- [x] Mods made for SSX Mod Manager, converted when added
- [x] Large textures, packed for the graphics card
- [x] Exporting a game's texts and textures, as mods have them
- [x] Outfit Studio and Board Studio, and what they make in SSX Online
- [x] Painted pieces of clothing and boards in SSX 3 itself, in the lists of Equip Gear
- [~] Characters (beta): riders made from pieces of all games' riders, for SSX Online. Left: closing the last gaps, colours of each piece, sharing one as a mod
- [x] Texture packs made for PCSX2, taken in as texture packs of ours
- [x] Texture packs in SSX Online: only mods that change nothing but textures
- [ ] Pieces of clothing with models of their own in SSX 3, each described by a JSON file
- [ ] Models as glTF, and sound as OGG Vorbis and WAV, loaded beside the games' own formats, and exported in them
- [x] SSX Tricky's level mods as courses of their own, on a second wheel in Select Venue
- [ ] Those in SSX Online too: Single Event, then parties
- [ ] New outfits, characters and courses as mods, added to a game's own instead of replacing them. In SSX 3, saved outfits have to stay the same when mods add pieces
- [x] What a mod needs, and which mods change the same things
- [ ] Profiles, to switch whole setups
- [ ] A warning about files in a mod that are the original game's

**Kinds of mods.** The Mod List has outfits, boards, music, levels, textures and other. ADR 0004 also names replacements, characters, UI, fixes, gameplay, scripts, utilities and collections; each gets a kind of its own once there is something behind it.

**Scripts.** An embedded Lua-family language, sandboxed: scripts see only what a game's shim exposes, never files, the network, the system or native code.

- [ ] Choose Lua 5.4 or Luau (ADR)
- [ ] A runtime for each session that leaves nothing behind
- [ ] What a script can hear of (a race's start, a landed trick, the finish), read and do, for each title

**Downloads.** Download mods in the Workshop lists the mods of any number of sources, which the official server gathers (ADR 0004). The mods stay where their authors put them.

- [~] The page, with our own public list as the first source. Left: switching the list on for everybody
- [ ] Lists of other SSX decomp and recomp projects
- [ ] Pictures of the mods, and a search

## Phase 14: Speedrunning support

Goal: the launcher is a good place to speedrun the hosted games, with timing and verification the community can trust. SSX Online already records what was pressed, with the version it was ridden with, and can ride a run again to check it ([ghosts.md](docs/plans/ghosts.md)); the hosted games don't.

- [ ] In-game timer driven by game state (load removal where the community wants it), not wall-clock alone
- [ ] Splits per game and category, compared against personal bests, in an overlay drawn by the engine
- [ ] A documented, read-only channel for external timers (for example LiveSplit)
- [ ] Recording a hosted game's input with its random numbers, so that a run can be played again and checked
- [ ] Run files that record the launcher and game version, the enabled mods, and settings that affect how the game plays
- [ ] Practice tools (sections, saved places, quick retries), marked so that they can't leak into a run. SSX 3's saved places are a start
- [ ] Agreeing with speedrun communities on what is allowed, and writing down how timing differs from the original hardware

## Later / unscheduled

- SSX Out of Bounds (Gizmondo, N-Gage and Symbian versions, which differ slightly from each other), SSX Tricky (GBA), SSX 3 (GBA) and SSX Snowboarder (plug-and-play). These will likely need an embedded emulator core or a reimplementation. Decide that per title before any work starts, and keep it out of the engine layers
- A native Metal backend and others
- Community translations

---

## Open decisions

The right-hand column is a starting suggestion, not a decision. What has been decided is in `docs/adr/`.

| Decision | Why it matters | Starting suggestion |
|----------|----------------|---------------------|
| How to host SSX On Tour, SSX Blur and SSX (2012) | None of them has a decomp that we build from | One ADR per title, after Phase 0's survey. Do not assume a route by default |
| Render feature ceiling | SSX (2012) needs far more than the PS2 games; SDL_GPU has no geometry or tessellation shaders and no bindless resources | Check its renderer against SDL_GPU early; a native backend behind the RHI is the fallback (ADR 0002) |
| Motion input mapping | SSX Blur was designed around Wii motion controls | Motion and pointer sources in the input layer; decide the default when Blur is scheduled |
| Image formats | GameCube, Xbox, PSP and Wii images are all different containers | As importers need them |
| Install Extras | The Xbox versions' textures as mods, and the Mario pack from SSX On Tour's GameCube disc. The page and telling the discs apart are there | SSX Tricky's Xbox textures are looked into: `docs/plans/xbox-textures.md`. The others need an image of each disc |
| Keeping the installed image | It takes disk space, but allows rebuilding without the disc | Kept, as now; let players delete it |
| Checking runs on the leaderboards | Without it, a run is taken at its word | Riding each run again with the program, away from the public server |
| Script language | Decides what script mods are written in | Lua 5.4 or Luau, both sandboxed |
| Speedrun timing source | Leaderboards need timing the community accepts | Driven by the game's state, with load removal configurable per game |
| Translations | Retrofitting is expensive | Full Unicode and fallback fonts first, then texts in files |

## Risks

| Risk | Mitigation |
|------|------------|
| Three committed titles have no source work to build on | Phase 0's survey; schedule by what is available; say in the launcher and the README which titles work |
| SSX (2012) and Blur stretch the design furthest | Check the RHI and input plans against them before the host API is settled |
| Riding comes out differently on another machine or after a change, which breaks ghosts and checked runs | Fixed steps, no chance outside the seed, numbers that mark runs of an older version, and ghost checks after every change |
| Windows and Linux are built and tested by hand, so they can drift apart | CI (Phase 1) |
| The decomps move on, and patches stop applying | Pinned commits, few edits, and the shim for everything else |
| Online play brings hosting cost, moderation and legal exposure | No game assets over the wire, addresses kept by the relay, reports and removal, and the owner's yes for every change to the server |
| What strangers send reaches the game | Every packet and file is checked before use. The room program should be fuzzed |
| Mods shared online could contain the original game's files | The launcher never sends mods, and only downloads what a source lists, whose entries are looked at by people; a warning about such files is planned |
| Speedrun results are not trusted if timing or behaviour differs | Document differences per game; records in run files; agree allowed features with communities |
| Discs may use copy protection or be unreadable | Normal reads only, no circumvention. Images are the other way in |
| The software backend is too slow for the games | Launcher and test reference first; games are a stretch goal |
| Some platforms forbid loading code | Games built into the program, designed in from the start |
| Scope creep into a general engine | Every engine feature must serve the launcher or a hosted game; reject the rest |
| Legal exposure from assets or trademarks | No assets in the repo, user-supplied data only, a clear fan-project notice |
