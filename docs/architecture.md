# How SSX Universe is built

The design in short, for those who work on it. The rules for contributors are in [AGENTS.md](../AGENTS.md), the plan in [ROADMAP.md](../ROADMAP.md), and the reasons for decisions in [adr/](adr/).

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
 │  Game host API   │  Games (from their│  SSX Online       │
 │  (stable module  │  decomps)         │  (own engine,     │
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

1. **The RHI.** Nothing above it knows which graphics API is in use. Its GPU backend is SDL3's SDL_GPU, which drives Vulkan, Direct3D 12 and Metal; a software rasteriser will sit beside it behind the same interface. A null backend runs the tests without a GPU. See `adr/0002-sdl-gpu-backend.md`.
2. **The platform layer.** All OS-specific code (windowing, input, audio output, files, threads, sockets) lives behind one small interface, so new targets do not touch engine code.

The decisions so far are recorded as ADRs in `adr/`.

## Goals

- A single in-engine launcher that hosts the six committed SSX titles, with room for the later handheld and plug-and-play ones.
- One RHI with SDL_GPU as the GPU backend and room for a software backend, so ports need no renderer rewrite.
- Cross-platform by design, even though Windows leads in implementation.
- A fully controller-navigable UI with no external UI framework or browser engine.
- Clean separation between the engine, the launcher and each hosted game, so each game's source can evolve independently.

## Non-goals

- **No bundled game assets.** The project never ships or hosts copyrighted game data. Users supply their own legally obtained games.
- **Not a general console emulator.** The committed titles are meant to run as native code against our host API. The "possible later" titles may need an emulator core or a reimplementation; that is decided per title, never by default.
- **Not a general-purpose engine.** The engine exists to host these games and the launcher.
- **No separate launcher application** and no embedded web UI.

## Platform targets

| Tier | Platforms | Notes |
|------|-----------|-------|
| 1 | Windows (Vulkan or Direct3D 12), Linux (Vulkan) | Windows is verified on both drivers; on Linux the launcher builds with clang 23 (and GCC 15) and starts; SSX 3 and SSX Tricky build with clang 23 and run there, SSX (2000) doesn't build yet; web requests and keeping a sign-in work there; SSX Online was ridden to the finish there on a course of each game (Snowdream, Garibaldi, Snow Jam), and SSX 3's other courses for the first seconds |
| 2 | Steam Deck / handhelds, macOS | macOS through SDL_GPU's Metal driver. Handhelds need motion/touch input mapping for SSX Blur |
| 3 | Android, others | Android starts and plays SSX 3 in the emulator; not tried on real phones yet (ADR 0008) |
| Fallback | Software rasteriser | For machines without a usable GPU API, and as a deterministic reference for tests |

This is a plan, not a promise.

## Games to come

SSX On Tour, SSX Blur and SSX (2012) are planned. Handheld and plug-and-play games may follow: SSX Out of Bounds (Gizmondo, N-Gage, Symbian), SSX Tricky and SSX 3 for the Game Boy Advance, and SSX Snowboarder. They are different games on different hardware, so each would be a module of its own.

What the list means for the design:

- **How each game gets hosted is decided per title**, in an ADR: a decompilation, a reimplementation or an emulated core. SSX (2000), SSX Tricky and SSX 3 run as native code from decompilations.
- **The games span roughly a decade of hardware**, from PS2-era fixed-function rendering to the PS3 and Xbox 360, so the RHI can't be a lowest-common-denominator design.
- **Input must go beyond gamepads.** SSX Blur was built around Wii motion controls, so the input layer needs motion and pointer sources.
- **SSX Online has no default game.** Each game brings its courses and its style of play, and the shared engine names none of them.

## Repository layout

After cloning, run `git submodule update --init` to fetch `third_party/SSX-Library`.

```
SSXUniverse/
├─ README.md  ROADMAP.md  AGENTS.md
├─ docs/                 ADRs, plans, guides and the shared to-do lists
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
│  ├─ ssx/ tricky/ ssx3/ importer, decomp integration and port of each
│  └─ ontour/            importer only
├─ app/                  the executable
├─ tools/                preparing the decomps' sources, building for Android
├─ assets/               fonts and icon
├─ third_party/
├─ tests/
└─ upstream/             local clones of game sources (never committed)
```
