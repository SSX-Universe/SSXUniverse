# SSX Universe

> An all-in-one, cross-platform launcher for the SSX games, built **inside the game engine itself** rather than as a separate application.

**Status: pre-alpha.** The engine foundations and the launcher's main and settings screens exist and run on Windows through SDL_GPU, on Vulkan or Direct3D 12. The main screen has a game selection bar, buttons for our Discord, settings and close, a logo area and a Play/Install button, driven by mock data. Settings cover graphics, display (including an aspect ratio choice such as 4:3 for the original-hardware look), audio, controls, per-game options (SSX 3: skip intro videos, debug menu, render distance, loading the whole mountain, quick transport loading) and a placeholder Mods page, and are saved between runs. SSX Online opens its front menu (Online Play, Single Event, Tournament, Speedrun, plus a username box standing in for sign-in). Single Event opens an event lobby with game, map (a dropdown with a tab per game plus Custom; SSX 3 lists its real courses and riders), character (a popup of portraits, tabbed the same way; SSX 3's pictures are extracted from the player's disc at install), outfit (SSX 3's own equipment lists, worn in the race) and event choices, and a splitscreen seat where a second controller picks its own character; other games' maps and characters are placeholders, and Start races the chosen SSX 3 course in SSX Online's own engine, alone or, through Online Play, with others who join by address. SSX 3 (PlayStation 2, NTSC-U) can be installed from an ISO or a disc, and Play starts it inside the launcher's window: it runs natively from the SSX 3 decomp (kept outside this repository, see ADR 0005) with the port work from SSX3AR, drawn through our RHI at 60 fps and three times its own resolution. Building the game needs the decomp, LLVM and your own installed copy; see AGENTS.md. Some effects are still missing (see ROADMAP Phase 7), and leaving the game restarts the launcher. See [ROADMAP.md](ROADMAP.md) for the plan and [AGENTS.md](AGENTS.md) for the working rules for contributors and AI coding agents.

> Working title. SSX and related names are trademarks of Electronic Arts Inc. This project is a fan project and is not affiliated with or endorsed by EA.

---

## What this is

SSX Universe is a single executable that boots straight into an in-engine launcher. From there you pick a game, change settings, manage saves and patches, and launch. The launcher and the games share one window, one renderer, one audio device and one input stack.

The first game to be hosted is **SSX 3**, via the community decompilation project. It is the pilot for the host API. The rest of the roster follows once the host is stable.

## Game roster

**Committed**

| Title | Year | Original platforms* | Source status |
|-------|------|---------------------|---------------|
| SSX | 2000 | PS2 | Not started |
| SSX Tricky | 2001 | PS2, GameCube, Xbox | Not started |
| SSX 3 | 2003 | PS2, GameCube, Xbox | Decomp in progress (pilot title) |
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

**SSX Online** also appears in the game selection menu, with its own set of menus. It plays regular courses from the installed games online and allows full mix-and-matching of courses and all other assets across those games. Every player uses their own installed copies: assets are never sent between players, only content identifiers. It runs on an engine of its own (`docs/adr/0006-ssx-online-engine.md`), built with SSX 3 first. See Phase 9 in [ROADMAP.md](ROADMAP.md).

## Adding games

You add a game by giving the launcher a disc image (ISO), by choosing it in the system file picker (the install prompt's Choose image button) or dragging it onto the window. The launcher also checks the optical drive and offers to add a supported disc when one is inserted. Both routes follow the same pipeline:

1. **Identify** the image or disc against the supported versions (hashes and disc identifiers only).
2. **Copy** the image into the launcher's working folder first. For a disc, it is read into an image file there. Your original is never modified.
3. **Unpack and convert** from the working copy into whatever the project needs for that game.
4. **Verify** and add the game to the library. The Install button then becomes Play.

The working copy of the disc is kept, so if the way a game is unpacked changes, the launcher rebuilds its files from that copy automatically without needing the disc again. The library lives in `%LOCALAPPDATA%\SSX Universe\Library` on Windows.

Planned: mods. Each game gets a mods folder for zip files with a `mod.json` manifest and an icon, turned on and ordered from Settings > Mods. Installs will be unpacked into PC formats (PNG textures, FLAC audio, glTF models) so most mods are plain file swaps. See ROADMAP Phase 13 and `docs/adr/0004-mod-system.md`.

To keep a log of a run, for a bug report or when it doesn't start, run `ssxuniverse.exe --log`. It has every step of the start, the system, processor, graphics cards and their drivers, and where a crash was. It lands in `Logs` in the user data folder, or in `Data\Logs` beside a portable build.

So far only SSX 3 for PlayStation 2 (NTSC-U, `SLUS_207.72`) can be installed. The game runs from the files the install unpacks, so a pressed or burned disc is only needed once; the kept disc image is there to unpack from again when a new version of the launcher needs to. The install also extracts the game's logos from your disc (`DATA/UI/FE_1.SSH`) into the library, and the launcher shows them in place of the game's name. Right now the unpack step extracts the disc's files as-is, leaving out two 256 MB padding files (`PAD0.000`, `PAD1.000`, every byte `0x30`); the menu layouts (`DATA/UI/*.LUI`) then get anchors, so that the menus fill pictures wider than 4:3. Converting the rest waits on what the SSX 3 decomp needs.

The launcher does not bypass copy protection, and it never downloads or redistributes game data. Details are in [ROADMAP.md](ROADMAP.md) under "Install pipeline".

What the roster means for the design:

- **How each game gets hosted is undecided.** A decomp, a reimplementation and an emulated core are three different routes. Only SSX 3 has a decomp. The strategy for each title is decided in its own ADR after an audit of its needs.
- **The games span roughly a decade of hardware.** From PS2-era fixed-function-style rendering to SSX (2012) on PS3 and Xbox 360 hardware. The RHI has to cover both ends, so it cannot be a lowest-common-denominator fixed-function design.
- **Input must go beyond gamepads.** SSX Blur was built around Wii motion controls, so the input layer needs motion and pointer sources. Gyro, mouse and touch are candidates for mapping them.
- **The earlier titles probably share code lineage.** If the audits confirm it, per-game shims can share code. This is not assumed until then.

## Core idea: the launcher is part of the game

Most launchers are a separate process with a separate UI toolkit (Electron, Qt, a web view) that spawns the game. SSX Universe deliberately does not do that.

- **One process, one window, one device.** The launcher is just the first "scene" the engine runs. Games are modules hosted by it.
- **Same UI everywhere.** The launcher UI is drawn by our own renderer, so it looks and behaves the same on every platform. There is no per-platform UI port to maintain.
- **Gamepad-first.** Every screen is navigable with a controller, which matters for handheld and console-style targets.
- **Smaller porting surface.** Porting to a new platform means porting the platform layer and a render backend. Nothing else.

## Architecture at a glance

```
 ┌──────────────────────────────────────────────────────────┐
 │  Launcher (in-engine UI: library, settings, saves, mods) │
 ├───────────────────────────┬──────────────────────────────┤
 │  Game host API            │  Games (SSX 3 decomp, ...)   │
 │  (stable module boundary) │  + per-game compat shims     │
 ├───────────────────────────┴──────────────────────────────┤
 │  Engine services: renderer, UI, audio, VFS, jobs, input  │
 ├────────────────────────────┬─────────────────────────────┤
 │  RHI (render hardware      │  Platform layer (PAL):      │
 │  interface)                │  window, input, audio out,  │
 │                            │  files, threads, time       │
 ├──────────┬──────────┬──────┴──────┬──────────────────────┤
 │ SDL_GPU: Vulkan,    │ Software    │ Null (headless/CI)   │
 │ D3D12, Metal        │ (planned)   │                      │
 │ (first)  │ (later)  │ (later)     │                      │
 └──────────┴──────────┴─────────────┴──────────────────────┘
```

Two seams matter most:

1. **The RHI.** Nothing above it knows which graphics API is in use. Its GPU backend is SDL3's SDL_GPU, which drives Vulkan, Direct3D 12 and Metal (and consoles through SDL's console ports); a software rasteriser will sit beside it behind the same interface. A null backend lets us run tests without a GPU. The choice is recorded in `docs/adr/0002-sdl-gpu-backend.md`.
2. **The platform layer.** All OS-specific code (windowing, input, audio output, filesystem, threads) lives behind one small interface, so new targets do not touch engine code.

Details live in `docs/architecture.md` (to be written) and in the ADRs under `docs/adr/`.

## Goals

- A single in-engine launcher that hosts the six committed SSX titles, with room for the later handheld and plug-and-play ones.
- One RHI with SDL_GPU (Vulkan, Direct3D 12, Metal) as the GPU backend and room for a software backend, so ports need no renderer rewrite.
- Cross-platform from the start of the design, even though Windows (and likely Linux) lead in implementation.
- Fully controller-navigable UI with no dependency on an external UI framework or browser engine.
- Clean separation between the engine, the launcher, and each hosted game, so each game's source (starting with the SSX 3 decomp) can evolve independently.

## Non-goals

- **No bundled game assets.** The project never ships or hosts copyrighted game data. Users supply their own legally obtained game files.
- **Not a general console emulator.** The committed titles are intended to run as native code against our host API. The "possible later" handheld and plug-and-play titles may need an embedded emulator core or a reimplementation. That decision is deferred and will not be made by default.
- **Not a general-purpose engine.** The engine exists to host these games and the launcher.
- **No separate launcher application** and no embedded web UI.

## Planned platform targets

| Tier | Platforms | Notes |
|------|-----------|-------|
| 1 | Windows (Vulkan or Direct3D 12), Linux (Vulkan) | First implementation targets; Windows is verified on both drivers |
| 2 | Steam Deck / handhelds, macOS | macOS likely via MoltenVK first; a native Metal backend is possible later. Handhelds need motion/touch input mapping for SSX Blur |
| 3 | Android, others | Depends on demand and what the decomp can support |
| Fallback | Software rasteriser | For machines without a usable GPU API, and as a deterministic reference for tests |

This is a plan, not a promise. Tiers will be revised as the decomp's requirements become clearer.

## Repository layout (planned)

Partly built. `engine/core`, `platform`, `rhi`, `vfs`, `install`, `render` and `ui`, plus `games/common`, `games/ssx3`, `launcher`, `app` and `tests`, exist today. `engine/audio`, `host`, the other titles and `tools/` are still to come. After cloning, run `git submodule update --init` to fetch `third_party/SSX-Library`.

```
SSXUniverse/
├─ README.md  ROADMAP.md  AGENTS.md
├─ docs/                 architecture notes and ADRs
├─ cmake/                build helpers and toolchain files
├─ engine/
│  ├─ core/              types, memory, logging, assertions, containers, jobs
│  ├─ platform/          PAL interface + per-OS backends
│  ├─ rhi/               RHI interface + sdlgpu/ software/ null/
│  ├─ shader/            shader sources and the compile pipeline
│  ├─ render/            renderer, 2D/UI batching, higher-level helpers
│  ├─ audio/
│  └─ vfs/               virtual filesystem, game-data discovery and verification
├─ host/                 game module API and loader
├─ launcher/             in-engine launcher: UI, screens, library, settings
├─ games/
│  ├─ common/            shared shim code, only once two or more games need it
│  ├─ ssx3/              decomp integration and compat shims (pilot)
│  └─ ...                one folder per title: ssx, tricky, ontour, blur, ssx2012
├─ tools/                asset verification, shader tooling, dev utilities
├─ third_party/
└─ tests/
```

## Building

Windows is the only platform verified so far. You need Visual Studio with the C++ workload and the [Vulkan SDK](https://vulkan.lunarg.com/) (it provides `dxc` for the shaders and the Vulkan validation layer). Run these from an x64 Native Tools / Developer prompt so the compiler is on the path. The first configure downloads SDL3 (pinned, see [third_party/README.md](third_party/README.md)).

```powershell
cmake --preset windows-msvc-debug
cmake --build --preset windows-msvc-debug
build\windows-msvc-debug\tests\ssx_tests.exe
build\windows-msvc-debug\app\ssxuniverse.exe
```

The keys to play with are in [docs/controls.md](docs/controls.md).

Useful options for the app: `--backend=null`, `--size=1920x1080`, `--no-validation`, `--settings=graphics|display|audio|controls|games|mods` (open a settings page), `--screenshot=out.png` (render, save a PNG, exit), `--select=N` and `--keys=down,right,accept,back` (scripted input for testing). Run with `--help` for the full list.

Settings are saved to `%APPDATA%\SSX Universe\Launcher\settings.cfg` on Windows (a plain text file you can edit). Use `--settings-file=PATH` or `--no-save` to keep test runs away from your real settings.

## Game data and legal

- You must provide your own copy of each game, as a disc image or a physical disc. The launcher identifies it (by hash and disc identifier), copies it to a local working folder and converts it there. It never downloads or redistributes game data, and SSX Online never sends game assets between players.
- Repository contents are source code, tooling and documentation only. Extracted or converted game assets must never be committed.
- SSX Universe is licensed under the **GNU General Public License v3.0** (see `LICENSE` and `docs/adr/0003-licence-gpl3.md`). Some format code is ported from [SSX-Library](https://github.com/GlitcherOG/SSX-Library) (GPL-3.0), included as a git submodule in `third_party/SSX-Library`.

## Related projects

- The SSX 3 decompilation project (link to be added once the integration approach is decided).

## Contributing

The project is in the design stage. If you want to help, the most useful things right now are:

- Reviewing the architecture and open questions in [ROADMAP.md](ROADMAP.md).
- Documenting what each game expects from its host (graphics, audio, input, filesystem, timing), starting with the SSX 3 decomp.
- Documenting the state of any existing decomp or reverse-engineering work for the other titles on the roster.

Please read [AGENTS.md](AGENTS.md) before contributing code, whether you are a human or an AI agent.
