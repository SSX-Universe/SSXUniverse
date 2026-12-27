# SSX Universe

> An all-in-one, cross-platform launcher for the SSX games, built **inside the game engine itself** rather than as a separate application.

**Status: early implementation, Windows only so far.** SSX 3 (PlayStation 2, NTSC-U) can be installed from your own disc or disc image and played inside the launcher, and SSX Online races SSX 3's courses in an engine of its own, alone, against computer riders or with others. The other titles have not been started. See [ROADMAP.md](ROADMAP.md) for the plan and [AGENTS.md](AGENTS.md) for the working rules for contributors and AI coding agents.

> Working title. SSX and related names are trademarks of Electronic Arts Inc. This is a fan project, not affiliated with or endorsed by EA.

---

## What this is

SSX Universe is a single executable that boots straight into an in-engine launcher. From there you pick a game, change settings and play. The launcher and the games share one window, one renderer, one audio device and one input stack, and the launcher takes control back when you leave a game, without restarting.

## What works today

**The launcher.** A main screen with the game list, Play or Install, and buttons for our Discord, settings and closing. Settings start with each game's own options, then display (frame rate up to unlimited, aspect ratio, such as 4:3 for the original look), graphics (the games' resolution), audio, controls (each game's controller buttons and keys can be changed) and the launcher's own look. Each says what it does and marks what you changed; they are saved between runs and take effect while a game runs. Launcher styles are made from your discs at install, so the menus can take on a game's look, and you can write your own as an XML file ([docs/launcher-styles.md](docs/launcher-styles.md)). Everything is drawn by our own renderer through SDL_GPU on Vulkan or Direct3D 12, and every screen works with a controller.

**SSX 3.** Play starts it inside the launcher's window. It runs as native code built from the community [SSX 3 decompilation](https://github.com/GlitcherOG/SSX3Decomp) (kept outside this repository, ADR 0005), drawn through our RHI at a multiple of its own resolution, with menus that fill wide screens. Races can update at 60 to 240 times a second, or match the display. F1 or a controller's Guide button pauses it under an in-game menu with Resume, Settings, Cheats (the game's own test tools) and Quit. Building it needs the decomp and LLVM; playing it needs your own installed copy. See AGENTS.md. Some of the original's effects are still missing; see [docs/ssx3-port-todo.md](docs/ssx3-port-todo.md).

**SSX Online.** An entry in the same game list, with its own menus and its own engine (ADR 0006). Single Event opens a lobby: game, map, character and outfit, event (Race or Slopestyle) and its settings, computer riders, a split-screen seat for a second controller, and a leaderboard of your best runs. Direct Connect hosts or joins a party by address (Online Play is the screen for an official server, which there is none of yet); it has only been tried between copies on one machine. The courses are SSX 3's, read from your install, including whole peaks raced from top to bottom. How SSX 3 rides is the game's own code, copied into `online/src/ssx3/game` and changed only where needed: riding, tricks, scoring, camera, race display, sounds, music and the course's moving things. Another game's courses, riders and style of play can be added beside it, and mixed with SSX 3's, once that game has a decomp. What is left is in [docs/online-todo.md](docs/online-todo.md).

## Game roster

**Committed**

| Title | Year | Original platforms* | Source status |
|-------|------|---------------------|---------------|
| SSX | 2000 | PS2 | Not started |
| SSX Tricky | 2001 | PS2, GameCube, Xbox | Not started |
| SSX 3 | 2003 | PS2, GameCube, Xbox | Decomp in progress; playable here (pilot title) |
| SSX On Tour | 2005 | PS2, GameCube, Xbox, PSP | Not started |
| SSX Blur | 2007 | Wii | Not started |
| SSX (2012) | 2012 | PS3, Xbox 360 | Not started |

**Possible later additions**

| Title | Original platform* | Why it is separate |
|-------|--------------------|--------------------|
| SSX Out of Bounds | Gizmondo, N-Gage, Symbian (three slightly different versions) | Three distinct handheld/mobile builds |
| SSX Tricky (GBA) | Game Boy Advance | Different hardware and a different game |
| SSX 3 (GBA) | Game Boy Advance | Different hardware and a different game |
| SSX Snowboarder | Plug-and-play device | Dedicated hardware |

\* Platform lists are from memory and need verifying before anything depends on them. "Not started" means this project has no source for the title yet. It says nothing about whether other community work exists.

What the roster means for the design:

- **How each game gets hosted is decided per title.** A decomp, a reimplementation and an emulated core are three different routes. Only SSX 3 has a decomp; each other title gets its own ADR after an audit of its needs.
- **The games span roughly a decade of hardware.** From PS2-era fixed-function rendering to SSX (2012) on PS3 and Xbox 360, so the RHI cannot be a lowest-common-denominator fixed-function design.
- **Input must go beyond gamepads.** SSX Blur was built around Wii motion controls, so the input layer needs motion and pointer sources.
- **SSX Online has no default game.** SSX 3 is the first game in it, not its rules: the shared engine names no game.

## Adding games

You add a game by giving the launcher a disc image (an `.iso`, or the `.bin` or `.cue` of a CD, as SSX (2000) was sold on): choose it with the install prompt's Choose image button or drag it onto the window. The launcher also watches the optical drive and offers to add a supported disc when one is inserted. Both routes follow the same pipeline:

1. **Identify** the image or disc against the supported versions (hashes and disc identifiers only).
2. **Copy** the image into the launcher's working folder first. A disc is read into an image file there. Your original is never modified.
3. **Unpack and convert** from the working copy into what the game needs.
4. **Verify** and add the game to the library. The Install button then becomes Play.

The working copy is kept, so when a new version of the launcher unpacks a game differently, it rebuilds the game's files from that copy at start-up without needing the disc again. The install also takes the game's logos, rider and course pictures and the launcher style from your disc. So far only SSX 3 for PlayStation 2 (NTSC-U, `SLUS_207.72`) can be installed.

The launcher does not bypass copy protection, and it never downloads or redistributes game data. Details are in [ROADMAP.md](ROADMAP.md) under "Install pipeline".

Where things are kept on Windows: the library in `%LOCALAPPDATA%\SSX Universe\Library`, settings in `%APPDATA%\SSX Universe\Launcher\settings.cfg` (a plain text file you can edit). With a file named `portable.ini` beside the executable, settings, saves and games all live in `Data` beside it instead.

To keep a log of a run, for a bug report or when it doesn't start, run `"SSX Universe.exe" --log` (`--log-details` adds the play-by-play). It has every step of the start, the system, its graphics cards and drivers, and where a crash was. It lands in `Logs` in the user data folder, or in `Data\Logs` beside a portable build.

Planned: mods. Each game gets a mods folder for zip files with a `mod.json` manifest, turned on and ordered from a page in the settings. See ROADMAP Phase 13 and `docs/adr/0004-mod-system.md`.

## Core idea: the launcher is part of the game

Most launchers are a separate process with a separate UI toolkit (Electron, Qt, a web view) that starts the game. SSX Universe deliberately does not do that.

- **One process, one window, one device.** The launcher is the first scene the engine runs. Games are modules hosted by it.
- **Same UI everywhere.** The launcher is drawn by our own renderer, so it looks and behaves the same on every platform.
- **Gamepad-first.** Every screen is navigable with a controller.
- **Smaller porting surface.** Porting to a new platform means porting the platform layer and, if needed, a render backend. Nothing else.

## Architecture at a glance

```
 ┌──────────────────────────────────────────────────────────┐
 │  Launcher (in-engine UI: library, settings, lobbies)     │
 ├──────────────────┬───────────────────┬───────────────────┤
 │  Game host API   │  Games (SSX 3     │  SSX Online       │
 │  (stable module  │  decomp, ...)     │  (own engine,     │
 │  boundary)       │  + per-game shims │  per-game styles) │
 ├──────────────────┴───────────────────┴───────────────────┤
 │  Engine services: renderer, UI, audio, net, VFS, install │
 ├────────────────────────────┬─────────────────────────────┤
 │  RHI (render hardware      │  Platform layer (PAL):      │
 │  interface)                │  window, input, audio out,  │
 │                            │  files, threads, time, UDP  │
 ├─────────────────────┬──────┴──────┬──────────────────────┤
 │ SDL_GPU: Vulkan,    │ Software    │ Null (headless,      │
 │ D3D12, Metal        │ (planned)   │ tests)               │
 └─────────────────────┴─────────────┴──────────────────────┘
```

Two seams matter most:

1. **The RHI.** Nothing above it knows which graphics API is in use. Its GPU backend is SDL3's SDL_GPU, which drives Vulkan, Direct3D 12 and Metal; a software rasteriser will sit beside it behind the same interface. A null backend runs the tests without a GPU. See `docs/adr/0002-sdl-gpu-backend.md`.
2. **The platform layer.** All OS-specific code (windowing, input, audio output, files, threads, sockets) lives behind one small interface, so new targets do not touch engine code.

The decisions so far are recorded as ADRs in `docs/adr/`.

## Goals

- A single in-engine launcher that hosts the six committed SSX titles, with room for the later handheld and plug-and-play ones.
- One RHI with SDL_GPU as the GPU backend and room for a software backend, so ports need no renderer rewrite.
- Cross-platform by design, even though Windows leads in implementation.
- A fully controller-navigable UI with no external UI framework or browser engine.
- Clean separation between the engine, the launcher and each hosted game, so each game's source (starting with the SSX 3 decomp) can evolve independently.

## Non-goals

- **No bundled game assets.** The project never ships or hosts copyrighted game data. Users supply their own legally obtained games.
- **Not a general console emulator.** The committed titles are meant to run as native code against our host API. The "possible later" titles may need an emulator core or a reimplementation; that is decided per title, never by default.
- **Not a general-purpose engine.** The engine exists to host these games and the launcher.
- **No separate launcher application** and no embedded web UI.

## Platform targets

| Tier | Platforms | Notes |
|------|-----------|-------|
| 1 | Windows (Vulkan or Direct3D 12), Linux (Vulkan) | Windows is verified on both drivers; Linux is not built yet |
| 2 | Steam Deck / handhelds, macOS | macOS through SDL_GPU's Metal driver. Handhelds need motion/touch input mapping for SSX Blur |
| 3 | Android, others | Depends on demand and what the games' sources can support |
| Fallback | Software rasteriser | For machines without a usable GPU API, and as a deterministic reference for tests |

This is a plan, not a promise.

## Repository layout

After cloning, run `git submodule update --init` to fetch `third_party/SSX-Library`.

```
SSXUniverse/
├─ README.md  ROADMAP.md  AGENTS.md
├─ docs/                 ADRs and the shared to-do lists
├─ cmake/                build helpers
├─ engine/
│  ├─ core/              types, logging, assertions, containers
│  ├─ platform/          PAL interface + backends (SDL3)
│  ├─ rhi/               RHI interface + sdlgpu/ and null/
│  ├─ render/            renderer, 2D/UI batching, shaders
│  ├─ ui/                widgets and layout for the launcher
│  ├─ audio/             mixer for the launcher and SSX Online
│  ├─ net/               network sessions for SSX Online
│  ├─ vfs/               disc images (ISO 9660)
│  └─ install/           identification, library, install jobs
├─ host/                 game host API, sessions, frame player
├─ launcher/             launcher screens and settings
├─ online/               SSX Online's engine; src/<title>/ for each game in it
├─ games/
│  ├─ common/            code shared by two or more games (EA formats)
│  └─ ssx3/              importer, decomp integration and port (pilot)
├─ app/                  the executable
├─ tools/ssx3/           preparing the decomp's sources
├─ assets/fonts/
├─ third_party/
├─ tests/
└─ upstream/             local clones of game sources (never committed)
```

## Building

Windows is the only platform verified so far. You need Visual Studio with the C++ workload and the [Vulkan SDK](https://vulkan.lunarg.com/) (it provides `dxc` for the shaders and the Vulkan validation layer). Run these from an x64 Native Tools / Developer prompt. The first configure downloads SDL3 (pinned, see [third_party/README.md](third_party/README.md)).

```powershell
cmake --preset windows-msvc-debug
cmake --build --preset windows-msvc-debug
build\windows-msvc-debug\tests\ssx_tests.exe
& "build\windows-msvc-debug\app\SSX Universe.exe"
```

To build SSX 3 as well, clone the decomp into `upstream/ssx3` and install LLVM (clang 23); the build finds it by itself, or takes its bin folder from `-DSSX_LLVM_DIR=...`. The steps are in AGENTS.md. Without those the launcher builds as before and Play on SSX 3 says the module is missing.

The keys are in [docs/controls.md](docs/controls.md). Run the app with `--help` for its options, among them `--screenshot=out.png`, `--size=1920x1080`, `--settings=graphics` (open a settings page) and `--settings-file=PATH` or `--no-save` to keep test runs away from your real settings.

## Game data and legal

- You must provide your own copy of each game, as a disc image or a physical disc. The launcher identifies it (by hash and disc identifier), copies it to a local working folder and converts it there. It never downloads or redistributes game data, and SSX Online never sends game assets between players, only which content is played.
- The repository holds source code, tooling and documentation only. Extracted or converted game assets are never committed.
- SSX Universe is licensed under the **GNU General Public License v3.0** (see `LICENSE` and `docs/adr/0003-licence-gpl3.md`). Some format code is ported from [SSX-Library](https://github.com/GlitcherOG/SSX-Library) (GPL-3.0), included as a git submodule in `third_party/SSX-Library`.

## Related projects

- [SSX 3 decompilation](https://github.com/GlitcherOG/SSX3Decomp), which the SSX 3 module is built from.
- [SSX-Library](https://github.com/GlitcherOG/SSX-Library), the source of the format readers in `games/common`.

## Contributing

The most useful things right now:

- Trying SSX 3 and SSX Online and reporting what differs from the original, against the to-do lists in `docs/`.
- Documenting what each game expects from its host (graphics, audio, input, files, timing).
- Documenting the state of decomp or reverse-engineering work for the other titles on the roster.

Please read [AGENTS.md](AGENTS.md) before contributing code, whether you are a human or an AI agent.
