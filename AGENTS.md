# AGENTS.md

Working rules for AI coding agents and human contributors on SSX Universe. Read this before changing anything.

## Project state

**Early implementation.** The engine layers up to `ui`, the launcher's main and settings screens, and the install pipeline exist. SSX 3 (PS2, NTSC-U) can be installed from an ISO or a disc and played from the launcher, through the host API (ADR 0005), where the decomp and LLVM are set up. Design docs: [README.md](README.md), [ROADMAP.md](ROADMAP.md) and this file. Stack in use so far: C++20, CMake, SDL3 (platform layer and, through SDL_GPU, rendering on Vulkan or Direct3D 12), HLSL compiled by DXC to SPIR-V and DXIL. See `docs/adr/0002-sdl-gpu-backend.md`.

- These stack choices are working defaults, except where an ADR records them: SDL_GPU (ADR 0002), the GPL-3.0 licence (ADR 0003) and the mod system's shape (ADR 0004).
- Do not invent build, test or run commands. Only put commands in the "Commands" section that you have run successfully.
- Anything in the docs marked "suggestion", "proposed" or "TBD" is not a decision. Do not treat it as one. Decisions are recorded as ADRs in `docs/adr/` once they exist.

## What the project is

A single-executable, cross-platform launcher for the SSX games, built into the game engine itself (no separate UI, process or web view). It hosts games, starting with the SSX 3 decomp, as modules in one process sharing one window and one render device. Rendering goes through our RHI, whose GPU backend is SDL_GPU (Vulkan, Direct3D 12, Metal); a software backend will sit beside it. See the README for the architecture diagram.

## Game roster

Committed: SSX (2000), SSX Tricky, SSX 3, SSX On Tour, SSX Blur, SSX (2012). Possible later: SSX Out of Bounds (Gizmondo, N-Gage and Symbian versions), SSX Tricky (GBA), SSX 3 (GBA), SSX Snowboarder (plug-and-play). SSX 3 is the pilot title and the only one with a decomp in progress. See the README for details.

What this means when you write code:

- Design for all six committed titles, not just SSX 3. Do not bake SSX 3 or PS2-era assumptions into the engine, RHI, host API or launcher.
- Per-game code lives in its own `games/<title>/` folder, or for SSX Online in `online/src/<title>/`. Shared shim code goes in `games/common/` only once two or more titles genuinely need it. Do not pre-emptively share.
- Do not assume a hosting route (decomp, reimplementation, emulated core) for any title other than SSX 3. That is decided per title in an ADR.
- Do not add emulator cores or handheld support to engine layers. The later GBA, N-Gage, Gizmondo, Symbian and plug-and-play titles, if they happen, are separate modules behind the host API.
- Platform lists for the original games in the docs are from memory. Verify before depending on them.
- **SSX Online** is a menu entry in the same game list (ROADMAP Phase 9), not a separate app. It has its own engine, `online/`, which never loads, links or includes a game's module or the decomp: what it needs is ported, with the source files named (ADR 0006). Each game's content readers and style of play go in `online/src/<title>/`, a library of its own, apart from that game's port in `games/<title>/`. It is built for SSX 3 only until another game has a decomp, but SSX 3 is one choice among equals, never the default: none of its names, types, units, ids, rules or numbers go into the rest of `online/`, the app's race screen or `engine/net` (metres, seconds, radians, z up; content ids like `ssx3/course/<code>`). Do not special-case it in engine layers, and don't change the normal game for it.

## Non-negotiable rules

1. **The launcher stays in-engine.** Do not introduce Electron, Qt, a web view, a second process for the UI, or any external UI toolkit. Launcher UI is drawn by our own renderer through the RHI. The one exception is the system's open-file dialog for choosing a disc image (`platform::Window::ShowOpenFileDialog`, SDL3 on desktop), which the project owner asked for. It is never the only way in: drag-and-drop and disc detection stay, and platforms without a dialog need the in-engine browser (ROADMAP Phase 2).
2. **No graphics-API types outside their backend.** SDL_GPU calls and types live only in `engine/rhi/src/sdlgpu/`; a future native or software backend gets its own folder the same way. No `SDL_GPU*`, `Vk*`, `ID3D12*`, `HWND` or similar in RHI public headers, the renderer, the UI, the launcher or any game. The window reaches the RHI only as an opaque pointer in `SurfaceInfo`.
3. **No platform types outside the platform layer.** Windows, POSIX, SDL or other OS/library types do not appear above `engine/platform/`. Use PAL types.
4. **Respect the layer order.** Dependencies point downward only:
   `core` ← `platform` ← `rhi` / `net` ← `render` / `audio` / `vfs` ← `install` ← `ui` ← `launcher`, with `host` as the boundary games see. Games depend on the host API and, for their importer only, the install API (`engine/install`); nothing deeper. Lower layers must never include or link higher ones. Enforce this in the build system, not just by convention.
5. **Keep the software backend possible.** Before adding an RHI feature, ask whether a CPU rasteriser could implement it. If the answer is no, raise it rather than adding it silently.
6. **No copyrighted assets, ever.** Never commit game data, disc images, extracted or converted assets, ripped textures, models, audio, fonts with restrictive licences, or anything derived directly from them. Test fixtures must be synthetic or original.
7. **Every game is a guest.** Keep changes to any game's source (starting with the SSX 3 decomp) minimal and upstreamable. Adaptation goes in that game's shim layer under `games/<title>/`, not in the game's own files. Never reformat or restyle decomp code. No game-specific special cases in engine, RHI, host or launcher code.
8. **No network access for game data.** The launcher may identify user-supplied discs and images by hash and disc identifier. It must never download or redistribute game data, and SSX Online must never send game assets between players (content identifiers only; each player owns the content locally).
8a. **Install pipeline order is fixed.** Identify, copy the image into the working folder first (a disc is read into an image there), then unpack and convert from that copy, then verify. The user's original is never modified. Never add copy-protection circumvention; media that cannot be read normally is unsupported.
8b. **Limits size themselves.** Pools, tables, buffers and caches grow when they run out and give memory back once it is no longer needed; nobody should have to tweak a number because a scene got busier. This covers new code and the original games' fixed limits when a port runs into them (in SSX 3: `PortPool` in `games/ssx3/port/include/ps2/pool.h`). Where a format, an API or the hardware really does set a limit, take it from there, say so in a comment, log when it is reached, and drop the least important thing instead of failing silently. Never write past a fixed array: size it from the same constant as what indexes it.
9. **Stay in scope.** This is not a general-purpose engine. If a feature does not serve the launcher or a hosted game, do not build it.

## Planned repository layout

Partly real. Exists today: `engine/core`, `engine/platform`, `engine/rhi` (null and sdlgpu), `engine/vfs` (ISO 9660), `engine/install` (importer interface, identification, library, install jobs), `engine/render` (shaders are in `engine/render/shaders`), `engine/ui`, `engine/audio` (the mixer for the launcher's own sound, the stage for SSX Online's), `engine/net` (network sessions, for SSX Online), `online` (SSX Online's engine: the course type, its renderer, a free camera; `src/ssx3`, SSX 3 in it), `games/common` (EA shape and sound decoders, BIG archive reader), `games/ssx3` (importer, the game module: `decomp/`, `port/`, `module/`), `games/ssx`, `games/tricky` and `games/ontour` (importers only: identification, unpacking, logos and a launcher style), `host` (host API, game session, frame player), `launcher`, `app`, `tests`, `tools/ssx3` (decomp preparation), `cmake`, `assets/fonts`, `third_party`, `docs/adr`. Not yet created: SSX Blur and SSX (2012). `upstream/` holds local clones of game sources and is never committed. Confirm against the actual tree before relying on the rest.

```
engine/core        types, memory, logging, assertions, containers, jobs
engine/platform    PAL interface + per-OS backends
engine/rhi         RHI interface + sdlgpu/ (Vulkan, D3D12, Metal) software/ null/
engine/shader      shader sources and compile pipeline
engine/render      renderer, 2D/UI batching
engine/audio
engine/net         network sessions (SSX Online)
engine/vfs         virtual filesystem, game-data discovery and verification
host               game module API and loader
launcher           in-engine launcher UI and screens
online             SSX Online's own engine (ADR 0006)
games/common       shared shim code (only when 2+ titles need it)
games/ssx3         decomp integration and compat shims (pilot)
games/<title>      one folder per title: ssx, tricky, ontour, blur, ssx2012
online/src/<title> that title in SSX Online, apart from its port
tools/             dev utilities
third_party/
tests/
docs/              architecture notes, ADRs
```

## Commands

Windows, from an x64 Native Tools / Developer prompt (Visual Studio with C++, plus the Vulkan SDK, which provides `dxc` and the validation layer). These were run successfully; nothing else has been verified (no Linux or macOS, no CI, no lint).

```powershell
cmake --preset windows-msvc-debug
cmake --build --preset windows-msvc-debug
build\windows-msvc-debug\tests\ssx_tests.exe          # all tests; pass a name fragment to filter
& "build\windows-msvc-debug\app\SSX Universe.exe"          # run the launcher
& "build\windows-msvc-debug\app\SSX Universe.exe" --screenshot=out.png --size=1920x1080 --select=2 --keys=right,down
```

To build the SSX 3 module as well, clone the decomp into `upstream/ssx3` (`git clone https://github.com/GlitcherOG/SSX3Decomp upstream/ssx3`) and install LLVM (clang 23 is the version checked against the game). Configuring finds it by itself: `SSX_LLVM_DIR` (a CMake or environment variable) when set, else clang++ on the PATH, else Visual Studio's own clang (its installer's "C++ Clang tools for Windows"), else `C:\Program Files\LLVM\bin`. An older clang gets a warning. To pick one:

```powershell
cmake --preset windows-msvc-debug -DSSX_LLVM_DIR="<LLVM>\bin"
```

A preset's `app` folder holds only what the program runs with: `SSX Universe.exe` (its icon is `assets/icon/ssx_universe.png`, made into `ssx_universe.ico`) and `modules\`; generated sources go in `generated\` and debug information (`.pdb`) in `pdb\`, beside it. The build then prepares the sources (`tools/ssx3/prepare.py`; nothing is read from the game) and builds `app\modules\ssx3game.dll` with clang. Without those two things the launcher builds as before and Play on SSX 3 logs that the module is missing. To move to a newer decomp commit, change `games/ssx3/decomp/upstream.lock` and rebuild; if `port.patch` no longer applies cleanly, fix the prepared tree (`build\ssx3\src\game.new`, a git repo) and run `prepare.py --out build\ssx3\src --save-patch --tree game.new`. Every preset shares `build\ssx3`: the sources are prepared once into `build\ssx3\src\game` and the module (always built optimised) is compiled once in `build\ssx3\module`, then copied into each preset's `app\modules`, so don't build two presets at the same time. Edits to the decomp go in `build\ssx3\src\game` and are saved with `prepare.py --out build\ssx3\src --save-patch`, which marks the tree as prepared from the new patch so the next build only recompiles the files edited. Don't edit that tree while a build is running.

```powershell
& "build\windows-msvc-debug\app\SSX Universe.exe" --play=ssx3 --settings-file=<scratch> --no-save --no-disc-watch --saves=<scratch> --screenshot=out.png --frames=4000 --game-keys=start@300,start@500,south@700
```

`--log` also writes everything logged to a file, a new one for each run, in `Logs` in the user data folder (`Data\Logs` beside a portable build); `--log=<path>` picks the file. It also has the steps of the start ("Startup: ..."), what the machine is, what SDL says, and where a crash was (`platform::LogCrashes`; addresses are offsets into the program of that build). What keeps the launcher from starting is shown in a box as well (`CantStart`). The C++ runtime is linked into the program and the game modules, so neither needs Microsoft's redistributable. `--play=<game>` starts an installed game at once, `--saves=<scratch path>` keeps a run's saves out of the user data folder, `--game-keys=button@frame,...` presses pad buttons at given game frames (`key-Space@from-to` holds a key of the keyboard instead, `leave@frame` leaves the game for the launcher, and `--play-again=N` then starts it again N times; `menu@frame` opens or closes the in-game menu and `ui-<name>@frame` presses a `--keys` name in it, such as `ui-down` or `ui-accept`, with frames counted on while it is open; with `--screenshot`, `--frames` then counts game frames), `--render-scale=N` sets the game's resolution multiple (render-target textures such as shadows get it too), `--mute` silences the game, `--background` keeps the window hidden so a test run never takes the focus (use it for every scripted run), `--label` writes on the picture what it is of ("SSX 3 (the game itself)" with the decomp commit, "SSX ONLINE" or "LAUNCHER": use it for every screenshot shown to the owner); the version and the commit built from (a "+" for uncommitted changes, `cmake/BuildVersion.cmake`) are in the bottom right corner, in the launcher always and over a game with `--label` or `--fps`, `--fps` shows the frame-rate counter (F3 toggles it in the launcher and in a game), F11 switches between a window and full screen (`LauncherApp::ToggleFullScreen`, saved as Display > Window mode), a controller connected or disconnected shows a notice with its name (`LauncherApp::NoteController`; `--keys=pad-added` shows one), the memory cards (`launcher/memory_card_screen.h`, the button left of Discord; `--memory-cards` opens them) show each installed game's PS2 cards from `<saves>/<game id>/mc0` and `mc1`, which the app reads (`app/src/memory_cards.cpp`, with `games/common/ps2_save.h` for icon.sys and the 3D .ico icons), F1, Esc or a controller's Guide button (in an SSX Online race Start too, where `menu@frame` and `ui-<name>@frame` work as well) pauses a running game under the in-game menu (Resume, Settings, which opens the launcher's settings screen, Cheats, the game's own test tools listed through the host API's `SsxCheat`, and Quit), and `--game-option=KEY=VALUE` gives the game an option over its saved one. The launcher's Graphics > Frame rate reaches a game through the host API (`frame_rate`; Match display is the default): in SSX 3 it sets how often a race updates, 60 to 240, and can change during one, through the helpers in `games/ssx3/port/include/ps2/tick.h`. `--game-option=frame_rate=120` overrides it for a test run; new per-frame code in the game has to use them, and `--frames` and `--game-keys` count updates, so a race at 120 takes twice the numbers. Frame rate on Unlimited (`frame_rate_unlimited` in the host API, or `--game-option=uncapped=true` for a test run) draws as fast as the machine can between updates (the setting turns VSync off too), and so does an SSX Online race (its menus keep the display's rate) and logs where the game thread's time goes every 5 seconds (measure in release, with vsync off in the scratch settings). For SSX 3, `--game-option=quick_race=1` boots through the debug front end straight into a Snow Jam race (about 15 seconds; `quick_race=<location file>` picks another course, `quick_race_char=<n>` the rider (10 to 29 the hidden ones), `quick_race_mode=freeride` a freeride and `career` a Conquer the Mountain race, `quick_race_loop=<n>` leaves each race after n seconds and starts the next, `quick_race_players=2` a split screen race, `quick_race_ai=1` lets the computer ride for the player, `quick_race_seed=<n>` other random numbers, `test_speed=<n>` runs the game up to n times as fast, drawing only some of its updates; `--frames` and `--game-keys` then count drawn frames, so use it to get far, not to compare pictures), so a test run needs only `--game-keys=south@950` to pass the race intro:

```powershell
& "build\windows-msvc-debug\app\SSX Universe.exe" --play=ssx3 --mute --game-option=quick_race=1 --settings-file=<scratch> --no-save --no-disc-watch --saves=<scratch> --screenshot=out.png --frames=2700 --game-keys=south@950
``` Quick races use fixed random numbers, so with `quick_race_ai=1` the same options give exactly the same race: compare runs by the "race check" lines logged every 10 seconds. Use it for before-and-after measurements. With `uncapped=true` the log also says what took the time in frames that stand out; wrap code in `PORT_PROFILE("name")` (`ps2/tick.h`) to have it listed. For leaks, the log says what the front end needed each time it is left and warns when that keeps growing; `--game-option=memory_check=true` with `quick_race_loop` lists what grew, and `tools/ssx3/memory_report.py` names the code (`games/ssx3/port/game/memory_watch.h`). The port's own large or long-lived buffers go on the system heap (`port/core/sys_alloc.h`), never in the game's. The log notes a running game's frame rate every 5 seconds (Debug level).

Pass `--settings-file=<scratch path>` (and `--no-save` where the run should not write) for scripted or screenshot runs, so they never read or change the developer's real settings in the user data folder. Likewise pass `--library=<scratch path>` for any run that installs, so tests never touch the real game library, and `--no-disc-watch` when disc drives are irrelevant. `--install=<image>` opens the install prompt for an image as if it had been dropped on the window, `--online` starts on the SSX Online menu, `--online-course=<content id>` (such as `ssx3/course/ARA1`) opens an SSX Online course at once, with `--online-camera=X,Y,Z,YAW,PITCH` (metres and degrees) to look from a given place (`--frames` then counts from when the course shows) `--online-rider=ID` (such as `ssx3/rider/mac`) to pick the rider, `--online-outfit=TEXT` (as the settings file has it) to dress them, `--online-opponents=N` for that many computer riders, and `--online-ride=LIST` to ride it by a script, one step a frame (`up@0-400,jump@405-440`: left, right, up, down, jump, boost, reset, spin-left, spin-right, flip-forward, flip-back, grab1 to grab4, and press-nose and press-tail; `menu-up@...`, `menu-down@...` and `menu-accept@...` press on the results; `race@0-1` starts at the gate with the countdown, `follow@...` steers along the course, `fast@...` takes 20 steps a frame, and `--online-start=X,Y,Z,YAW` sets off from another place, such as just above a rail), `--online-host=N` hosts an online party on `--online-course` that starts once N players are in it, `--online-join=127.0.0.1` joins it and is ready at once (start both, with `--background`, which also keeps them off the network, and `--online-net=DELAY,JITTER,LOSS`, in ms and percent, to make what each sends arrive as over the internet; `again@...` in the host's ride races again from the finish), and `--single-event` starts in the Single Event lobby (`--keys=...,join` presses Start on a pretend second controller, and `guest-left`, `guest-right` and `guest-back` press its buttons). Games whose work hasn't begun (`GameEntry::started`) are left out of the list and the settings' game tabs until U is pressed on the main screen; `--all-games` starts with them listed, which `--select` counts. F1 or the Guide button opens the settings from any of the launcher's screens and goes back to it (`LauncherApp::ToggleSettings`; `settings` in `--keys`). Runs with `--keys` ignore the real mouse so they are repeatable. Open a settings page directly with `--settings=graphics|display|audio|controls|games|mods`.

Visual changes should be checked with `--screenshot` (it captures through the RHI, so it works headless of the OS) with SDL_GPU's debug mode on (it enables the Vulkan validation layer or the D3D12 debug layer), which is the default in Debug. `--gpu-driver=vulkan|direct3d12` picks the driver for one run; check visual changes on both. Tests run on the Null backend and need no GPU.

Versions and licences of dependencies are in `third_party/README.md`. The provisional stack decisions are in `docs/adr/0001-initial-stack.md`.

## Design guidance

### RHI

- Modern explicit-API shape matching SDL_GPU: opaque resource handles, command lists, pipeline objects, combined texture+sampler slots and pushed uniform blocks per stage, explicit buffer uploads before render passes.
- Must be able to serve both PS2-era titles and SSX (2012): programmable shaders, multiple render targets and compute must not be blocked by the interface, even if they are implemented later. The software backend is expected to cover the launcher and the older titles, not necessarily SSX (2012).
- Resource lifetime and synchronisation are the RHI's problem. Callers must not see barriers, image layouts or memory types unless the RHI deliberately exposes an abstract form of them.
- Public RHI headers must compile with no backend headers on the include path.
- Debug builds run SDL_GPU in debug mode; its messages go to our log as `[sdl]` lines and must stay clean. The Null backend enforces the same usage rules (no uploads inside a render pass, no draws outside one) so tests catch misuse.
- Any change to the RHI interface needs a note on how it maps to SDL_GPU and to a CPU rasteriser. If SDL_GPU cannot express something a game needs, raise it: the answer may be a native backend behind the same RHI (ADR 0002).
- Name GPU objects for debugging. Keep captures RenderDoc-friendly.

### Platform layer

- Small interface, one backend per OS (or per library such as SDL if ADR'd). All OS access goes through it: windowing, events, input, audio output, files, threads, timing, dynamic library loading.
- Every path and text is UTF-8, whatever the computer's language: take arguments from `CommandLineArguments`, and never give a path to `fopen`, a `...A` Windows function or a library that opens files itself (use the platform layer; in SSX 3's port `core/open_file.h`). Try it from a folder named in another alphabet.
- Handle platforms that forbid dynamic code loading. Do not assume games are always DLLs or shared objects.

### Launcher and UI

- Gamepad-first. Every screen must be fully navigable with a controller; mouse, keyboard and touch are additions, not the primary path.
- Build settings-style screens from the row widgets in `engine/ui/widgets.h` (toggle, slider, option, button, info, key bind, text field) so every screen behaves the same. Text fields turn on OS text input through `Context::SetTextInput`; the app switches it on the window each frame.
- When spatial navigation can't reach a widget sensibly (corners, off-axis layouts), add `Context::LinkNav` links instead of moving the layout. Widgets that use Left/Right themselves register with `InteractFlags::CaptureHorizontal`.
- New settings go in `launcher/settings.h` with a default, a range or option list enforced in `Sanitize`, a line in the text format, and a round-trip test. Old or hand-edited settings files must never stop the launcher from starting.
- Settings and game options must take effect while a game runs (F1 > Settings), not only at the next launch. Games read their options as they use them; where a restart is unavoidable, the setting says so.
- Per-game settings are tailored to each game (its own options), so they come from that game's module, never from the launcher. Until the host API exists, a module lists its options as data, on/off or a list of choices (`games/ssx3/options.h`), the app passes them in with `LauncherApp::SetGameOptions`, and Settings > Games shows them as toggles or option rows, under the category headings the module gives, between the installed version and the Uninstall row. They are the games' alone and never reach SSX Online, which has a tab of its own there (`SettingsScreen::DrawOnline`) for what it lets players choose about its races (`OnlineSettings`): the app hands those to `OnlineView::SetLook` every frame, and a style hears of them in neutral terms (`Riders::SetRenderDistance`, `Riders::Detail` with `Character::simpler`). An option can also be a key of the keyboard (`input` in `games/ssx3/options.h`, `GameOption::isKey`), which names the controller input it stands for; `app::PadTracker` plays those as player 1's controller. Keys, and options with `controls` set, are listed on Settings > Controls, where each game that has any gets a tab beside the launcher's own, and not on the Games page. Values are saved as `game.<game id>.<key>` in the settings file, only once changed. Settings > Mods has the same tabs, for the games only, and is a placeholder for the mod system in ROADMAP Phase 13; its shape (zips per game folder, PC-format unpacked installs, sandboxed Lua-family scripts, no downloads) is decided in ADR 0004.
- Long lists scroll by focus with a controller; for the mouse they also take the wheel (`InputFrame::wheel`) and draw a `ui::ScrollBar` (an `InteractFlags::NoFocus` widget). Entries kept just outside the view for focus to step onto register as `InteractFlags::NavOnly`.
- Local multiplayer: `ui::InputFrame` carries an abstract `InputSource` per device (`navSource`, `startPressed`, `disconnected`) so screens can tell players apart without seeing device types. A device the app claims for one player (`InputMapper::SetClaimedSources`, fed from `LauncherApp::ClaimedSources`) reports its presses in `claimedNav` instead of the shared nav flags, so a guest never moves the host's focus. Lobby content (games, maps, characters) is passed in as data (`LauncherApp::SetEventLists`, gathered by the app from `games/<title>`); the launcher never names a game's maps or characters itself.
- The input layer must support motion and pointer sources (gyro, mouse, touch) as well as buttons and sticks, because SSX Blur was built around motion controls. Games read abstract actions and axes from the host API, never device types.
- Styles (Settings > Display > Launcher style): a game's importer may write a look for the launcher into its art folder (`install::kArtStyleDir`: `style.cfg`, with pictures, menu sounds and music made from the player's disc, format in `launcher/include/ssx/launcher/style.h`; SSX 3's is `games/ssx3/src/launcher_style.cpp`). The launcher reads it as data and names no game. So draw with the theme: `Ink` for plates, lines and icons, `barText` in the side bar, `RowFill` and `OnRow` for rows that take focus, `Round` for corners; never a fixed white or dark blue. Text can be wider in a game's font: shrink it to fit. Check UI changes in both looks (`launcher.style = ssx3` in the scratch settings).
- Plan for Unicode, localisation and text scaling from the first screen. No hard-coded user-facing strings outside the localisation system once it exists.
- The launcher must be able to hand control to a game and take it back without recreating the window or the render device.
- Everything is drawn into the picture area from `FitAspect` (the Display > Aspect ratio setting), not the whole window. Screens get the picture's size from the UI context and mouse input arrives already shifted into it; never use the window or backbuffer size directly for layout.

### Install pipeline and importers

- Each game's importer lives in `games/<title>/` and implements `install::GameImporter`. Bump `ImporterVersion()` whenever its output changes: installs made by an older version are rebuilt automatically from the kept disc image at start-up.
- Known versions are matched by boot serial (and volume label). Values must come from a real disc, with the source noted in a comment. SHA-1 reference hashes go in `KnownVersion::sha1` only from a verified dump database, never from an unverified local copy.
- Library layout: `<library>/<game>/<version>/image/disc.iso` (kept working copy), `files/` (unpacked; what the game runs from, so a module never reads the image) and `install.cfg` (written last; its presence means the install finished). The default library is `%LOCALAPPDATA%\SSX Universe\Library`.
- Portable mode: with a file named `portable.ini` beside the executable, settings, saves and the library all live in `Data` beside it (`platform::PortableDataPath`). Get data folders only from `GetUserDataPath` and `GetLocalDataPath`, so that nothing is left outside it.
- Disc drives can hang inside the OS. Never make a blocking drive call on the UI thread or anywhere shutdown waits for; use `platform::ProbeOpticalDrive` (it times out).
- Importers may write launcher art (`install::kArtLogoFull`, `kArtLogoBasic`) as TGA into `ImportContext::artDir`; it lands in `<library>/<game>/<version>/art/` and the launcher shows it in place of the game's name. Lobby pictures go in `art/characters/` and `art/courses/` (`kArtCharactersDir`, `kArtCoursesDir`), one `<key>.tga` per entry, named by the key the game's module also gives the lobby (SSX 3: rider art keys and course codes). Art failures must never fail an install. EA BIG archives are read with `games/common/ea_big.h`. Pictures in more than one piece are put together with `games/common/art.h`; SSX On Tour's shapes are the newer "ShpS" kind, which `ReadShapeFile` also reads.
- SSX 3's UI layouts (`DATA/UI/*.LUI`) are 640x480. The importer gives their elements anchors (`games/ssx3/src/lui.cpp`), which the game's UI code reads (`games/ssx3/port/include/ps2/ui.h`) to use the space beside a 4:3 screen; at 4:3 every anchor does nothing. The race HUD is placed by code, through `portHUDOffset` in the same header. Change menu layouts there, not in the decomp, and compare screenshots at 4:3 (no change) and wide.
- Uninstalling (`install::RemoveInstall`, run by `InstallController::Uninstall` on a worker thread) deletes the install record first, then the whole version folder including the kept image. It never touches the player's original. It is only offered behind a confirmation whose focused button is Cancel.
- Test with synthetic images (`tests/iso_builder.h`), never with game data.

### Game host API

- C-compatible, versioned function table at the module boundary (`host/include/ssx/host/host_api.h`, version 13, ADR 0005). No C++ types, exceptions or STL across it. Games include only that header; the session and the frame player in `host/` are the engine's side.
- Graphics cross as a frame of fixed-function commands (`SsxGfxFrame`) that the host plays through the RHI. Console specifics (the PS2's 128 = 1.0 colour unit, its blend modes, its z convention) are converted in the game's shim, never in the host.
- Models moved by bones stay with the host (`SsxGfxMeshCommand`): a frame brings only their bones, light and morph weights (`SsxGfxSkin`), and `host/shaders/game_skin.hlsl` does the rest on the GPU. SSX 3's riders and their shadows are drawn this way (`games/ssx3/port/game/graphics_char.cpp`); don't go back to working out their vertices on the CPU.
- `run` returns only once every thread the module started has ended; the host then unloads it. In SSX 3's port, start threads and wait through `core/threads.h`, so that they end when the player leaves.
- A game has no option menus of its own: its options are in the launcher (Settings > Games, with the volumes and the picture's shape in Audio and Display), and where its menus say Options it calls `open_menu`. What else such a menu had goes on the in-game menu as a row of the game's (`SSX_CHEAT_MENU_ROW`). SSX 3's side is `games/ssx3/port/game/options_native.cpp`.
- A game must not be able to leave state behind that breaks the next launch. State isolation and clean unload are design requirements, not nice-to-haves.
- Games reach graphics, audio, input, files and timing only through the host API.

### Network (`engine/net`)

- Everything that arrives is untrusted: read packets only through `net::Reader`, which stops at the end, and check every value before use. A bad packet is dropped, never an assertion.
- Sockets exist only in `engine/platform` (`udp.h`). A `Session` takes a `Transport`, so tests run on an in-memory one that loses, repeats and reorders packets.
- Only the session's players are ever contacted, and never with game data: send content ids.

### SSX Online (`online/`)

- A game plugs in through `online::Content` (`online/include/ssx/online/content.h`), its courses and its riders, and through `online::Style` (`style.h`), how it plays: controls, riding, scoring, camera, HUD and sounds. Both come from its `online/src/<title>/`. The two are chosen apart, so a course can be another game's than the one that is played. Only the app knows which games there are (`kOnlineGames` in `app/src/main.cpp`); the engine and the launcher see content ids (`LobbyMap::contentId`, `AppResult::courseId`).
- The shared engine has no usual values for a game's rules. Before adding a number, button or meter to it, ask whether every SSX game has it: if not, it belongs to the style, or to the course where a game's content fills it in (`CourseLook`, `CourseTracks`), and what a game leaves out it doesn't have. `RideInput` is only the controller; what a button does is the style's business. The test `AnyGameCanPlay` has a game that shares nothing with SSX 3: keep it that way.
- `online::Course` holds what every game's courses have in common (`pointsRoute` is a way of a course's own for events that go by points, such as SSX 3's peak showoffs). When a game needs something new, add it there in neutral terms; never a game's flags or numbers. A reader's output must pass `ValidCourse`, and a damaged file must be refused or give a wrong picture, never a crash.
- A course's way down is an `online::CourseRoute` (`route.h`), and a rider's race against the clock an `online::Race` (`race.h`), which knows only where the rider is. After changing either, or the riding, race every course with `--online-ride=race@0-1,follow@0-60000,up@0-60000,fast@0-60000 --frames=1500`: the log says when each is finished. A line that goes through something standing only in some events is led round it with `LeadRound` (SSX 3's are `PeakFences` in `online/src/ssx3/content.cpp`). SSX 3 loads the parts of a peak around this machine's own player: nobody else may set off the scripts that do it (`bringsInSections`).
- A style of play (`online/include/ssx/online/style.h`) moves its riders in steps of a fixed length on an `online::Ground`, and sees nothing of the game's files. Everybody in a race is in one `online::Riders`, so that they can touch each other: players, computer riders, and those whom another machine moves, who are only put where that one says. What a rider here does to one of those is an `online::Blow`, sent through the party for their own machine to let them feel; everybody's bumps are worked out by their own machine. SSX 3's is `online/src/ssx3/style.cpp`, around the game's own code (`stage.cpp` gives that code what it asks of the game: the course, the paths, the controller, the race's state). Hold changes to it against the game: record a race with `--play=ssx3 --game-option=quick_race=<course> --game-option=quick_race_ai=1 --game-option=record_ride=<file>`, then run `--online-course=ssx3/course/<course> --online-check-ride=<file>`, which logs how far apart the two are (on ARA1 half of all steps on the snow are within 0.001 cm/s; what is further off comes from what a recording leaves out). `record_view=<file>` records the camera, light and every bone instead, to compare pictures and poses.
- What players can choose about a game's events is a list of `online::EventOption`s from its style (`Style::Options`), which the lobby's Event settings show and the host sends along; the style gets the choices back in `NewRiders`. Use it for rules such as how able riders are. `--online-options=abilities=11;difficulty=2` sets them for a test run. The kind of event, Race or Slopestyle (`online::EventKind`, in `EventRules` with those choices), is every game's and is chosen apart from them; a slopestyle event ranks by `RiderState::points`. How long an event may last is the style's (`Style::TimeLimit`; SSX 3's from the game's table); the app ends it then, and the HUD can count down. `--online-event=slopestyle` picks it for a test run. After this player's finish the app watches whoever is still riding (`Riders::Watch`, which moves the style's camera), and a minute after the first finish the race is over for all (`Party::kToFinish`).
- What a race shows over the picture is an `online::Hud` (`hud.h`): the style's game reads its own pictures, letters and layout from the install and returns rectangles to draw, in units of which the screen is 480 high; the engine and the app know nothing of its looks. It is told of every step (`Hud::Step`) and draws whenever it is asked. SSX 3's is the game's own (`game/fe/ovstatehud.cpp`; `fe/hudworld.h` stands in for the game's drawing), which `online/src/ssx3/hud.cpp` feeds; its layout tables are read from the player's `SLUS_207.72`. After the finish a HUD can show the results and ask what to do next as well (`Hud::ShowsResults`, `Press`, `TakeChoice`); without one the app does it in its own plain way. SSX 3's are the game's overlays: its UI code (`game/ui`) plays the screens of the player's `OV.LUI`, which `screens.cpp` checks first, as that code trusts them. What else a game keeps about a rider, such as points, a boost meter and trick names, travels from its style to its HUD as an `online::RideDetails` that only that game looks into (SSX 3's is `RideShow`, `show.h`). SSX Online's menus follow the Launcher style setting like every other screen, never the event's game (the owner's decision).
- What a race sounds like is an `online::RideSounds` (`sounds.h`) from its style: it is told of every step and plays on an `audio::Stage` (`engine/audio`), which mixes any number of sounds that can be changed as they play, and one stream of music. Which sound goes with what, how loud, and which song is the game's alone. SSX 3's is the game's own (`online/src/ssx3/game/sound`), which `sounds.cpp` tells of each step and gives a sound library over the stage, and `song.cpp` (songs cut into pieces, with a map of what may follow what); riders say what there is to hear of them in `RideNoise`, with every call the ride made to the game's sound system. The course's own sounds are the game's too (`game/sound/worldsound.cpp`, `worldtriggermanager.cpp`): `LoadSounds` gets the course's details, whose places that sound `sounds.cpp` checks before that code reads them. What the course's things do (a script's sound, one attached to a thing that moves, a rider hitting one, the sections' own banks) the ride notes with the thing's resource id and where it is (`game/outside.h`, `course_world.cpp`), for the game's sound code to play. So are the announcers and what riders say (`game/sound/speechsys.cpp`, `ssxSpeech.cpp`, and EA's speech library in `game/lib/spch`, which stays C): the race tells the sounds the event's kind and the player's place at the finish (`SoundMoment`). Only here may chance decide, since each player hears their own. Check changes with `--online-record-sound=<file.wav>`, which writes a scripted ride's sound step by step (with `audio.music = 0` or `audio.effects = 0` in the scratch settings, and without `--mute`, for one part of it, but with `SDL_AUDIO_DRIVER=dummy` so that nobody hears the test), against the game's own with the environment variables `SDL_AUDIO_DRIVER=disk` and `SDL_AUDIO_DISK_OUTPUT_FILE=<file>` (raw 16-bit stereo, 48 kHz).
- People who play together are an `online::Party` (`party.h`) over a `net::Session`: what is chosen, a start at the same moment by the host's clock, each machine moving only its own rider and sending its `RiderState` (`rider_wire.h`), the others shown by `RemoteRider`, which guesses from the latest word of them and goes by what a style foresees of a flight, `RiderState::flight`; the test `Ssx3JumpsLookRightElsewhere` holds that to numbers. Computer riders in a party are members that the host moves and speaks for (`Party::SetComputers`, ids from `Party::kFirstComputer`, above `net::kLastPlayerId`). It knows no game. `app::PartyLink` opens the network for it and tells the launcher's screens what they show (`launcher::PartyView`). Change what is sent, and raise `kCompatibility` (`app/src/party_link.cpp`). In a shared race the course's time and the rider's steps follow `Party::Clock`, never a machine's own frames.
- A rider's look is an `online::Figure` (`figure.h`: a skin over bones, textures), which the engine draws. How it moves is the game's `online::Moves`, which only that game's style looks into; the style hands out where each bone is (`RiderState::bones`). SSX 3's are in `online/src/ssx3`: `outfit`, `rider_model` and `animations`, which checks the files before the game's own code gets them, since that trusts them. Nothing in them may depend on chance: everyone must see the same ride.
- What a character wears is chosen on the launcher's outfit screen (`launcher/outfit_screen.h`), which shows the lists of an `online::Wardrobe` (`outfit.h`) that the character's game fills in, and them as an `online::Standing`, drawn by `FigurePicture` with what burns or smokes on them (`State::spray`); `app/src/outfit_room` is between them. An outfit is a text only that game can read: saved as `outfit.<content id>`, sent in a party, given to `Content::LoadCharacter`. It comes from others too, so what it names is checked. SSX 3's is the game's equipment screen (`online/src/ssx3/outfit`, `wardrobe`).
- What riders throw up is an `online::RiderSpray` (`course_effects.h`): puffs and ribbons that a style's riders hand out after each step (`RiderState::spray`), with its own pictures (`Style::LoadPictures`); the engine only draws them. Each machine makes them up for everybody, so nothing is sent, and they may depend on chance but must never reach the ride. SSX 3's are the game's own (`online/src/ssx3/game/visualfx`, `render/particle.cpp`), which leave their list through `visualfx/fxworld.cpp`. How a rider's own body or board shines (`RiderState::glow`) comes with it; what others need to know to make these up, such as a boost or an uber, goes in `RiderState::doing`.
- What moves on a course by itself (`course_motion.h`) is worked out from the course's time alone, never step by step, so that every player sees the same without it being sent. Particles follow the same rule (`course_effects.h`); only falling snow is each player's own.
- A course can be drawn by its own game: the style's riders hand out an `online::CoursePicture` (`course_picture.h`, `Riders::Picture`), whose colour and depth the course renderer puts under everything else, and then draws none of the course itself. SSX 3's is the game's own drawing (`cGame::render` and the port's drawing layer, copied into `online/src/ssx3/game`) played by the host's `GfxPlayer`: check it against the game with `--label` pictures on both drivers.
- Things on a course that riders set going are `Course::things` (`things.h`): the shared engine only knows their pieces and draws them where the style's `Riders::Things` says they are now; with another game's style they just stand there. What a game's content keeps for its own style alone travels as `Course::details`, which checks the game by `GameId`. Each machine works them out for itself from where all riders are, so nothing about them is sent. SSX 3's run the game's object nodes and scripts (`online/src/ssx3/things.cpp`, `script_machine.cpp`, `game/object`, `game/wscript`), from records that `things.cpp` checks first. The debug log says which object a rider sets off, by its id.
- SSX 3's systems are copies of the game's own code, not rewrites (the owner's decision, ADR 0006): they live in `online/src/ssx3/game/` at the decomp's paths, changed only where needed and never with retail data in them. Read its `README.md` first. The camera, riding, controls, tricks, animation, scoring (`../stage.h`) and the race display (`../hud.cpp`) and sound (`../sounds.cpp`) are there. With `<ride file>.view` (a `record_view` of the same race) beside it, `--online-check-ride` also holds the camera against the game's (half of all steps within 0.04 cm on ARA1).
- This player's best runs are an `online::Records` (`records.h`), saved as `online/records.txt` in the saves folder (so `--saves` keeps a test run's apart); the lobby's Leaderboard shows them, as lines the app makes (`LauncherApp::SetLeaderboards`).
- Content readers read the install's unpacked files and nothing else. Test them on files built in the test (`tests/test_online.cpp`).

### Shaders

- One authoring language for all backends (proposed: HLSL via DXC to SPIR-V and DXIL; Slang under evaluation). Do not write backend-specific shader sources unless an ADR allows it.
- Shaders and the launcher's fonts are built into the program (`ssx_add_shaders`, `cmake/EmbedFile.cmake`, `ssx/rhi/embedded_shader.h`): the launcher must start from the executable alone. Don't add files it needs beside it; only game modules live there.
- The software backend may use hand-written CPU pipelines for the finite set of pipelines actually in use rather than interpreting shaders.

## Code conventions

Final conventions will be set in Phase 0 and recorded in `docs/`. Until then:

- Prefer clear, boring code. No clever metaprogramming in engine layers.
- No exceptions or RTTI across module boundaries. Check how the final language ADR treats them inside the engine.
- No global mutable state in engine code unless it is an explicit, documented singleton. Hosted games must not be able to observe or corrupt it.
- Fixed-width integer types for anything that crosses a boundary or touches file formats. Be explicit about endianness in file and network formats. Decomp code originates from big-endian and little-endian consoles, so never assume host endianness.
- Every platform-specific `#ifdef` belongs in the platform layer or an RHI backend. If you find yourself adding one elsewhere, stop and reconsider.
- Comments explain why, not what. Link ADRs or issues for non-obvious decisions.

## Testing expectations

- New logic ships with tests where it can be tested. Prefer testing through the null RHI backend and the headless PAL so tests run without a GPU or display.
- Rendering features should get golden-image tests once the software backend exists. Until then, keep scenes deterministic so they can be captured later.
- A test must never require real game data. Use synthetic fixtures.
- Do not disable or weaken a failing test to make a change pass. Fix the cause, or report it.

## Working in this repo

- Prefer small, reviewable changes that do one thing.
- Read the relevant ROADMAP phase before starting. If your task conflicts with it, say so instead of working around it.
- For any decision that is hard to reverse (language, build system, RHI shape, ABI, licence, decomp integration), write or update an ADR in `docs/adr/` rather than just changing code. Use the format: context, decision, alternatives considered, consequences.
- When behaviour or structure changes, update the affected docs in the same change. README, ROADMAP and this file must not drift from reality.
- Do not add dependencies casually. Each new third-party dependency needs a stated reason, a GPL-3.0-compatible licence (the project is GPL-3.0, ADR 0003), and a note in the ADR or docs. Prefer vendored or pinned versions over floating ones.
- Format code ported from SSX-Library (`third_party/SSX-Library`, a git submodule) must name the source files it came from in its header comment. Formats used by more than one SSX title go in `games/common/`.
- Ask before doing anything outward-facing or hard to reverse: publishing, tagging releases, force-pushing, deleting history, changing licences, or contacting the decomp project or other third parties.
- If a request is ambiguous about a design decision listed under "Open decisions" in the ROADMAP, ask rather than choosing silently.

### Commits

- Short imperative subject line, with a body explaining why when it is not obvious.
- One logical change per commit. Do not mix formatting, refactors and behaviour changes.
- Never commit secrets, local paths, or generated binaries.

## Definition of done

A change is done when:

- It builds and its tests pass on every platform currently covered by CI.
- It respects the layer and API-isolation rules above.
- It introduces no game assets and no unexplained dependencies.
- Docs and ADRs affected by the change are updated.
- Anything not verified (for example, a platform you could not test) is stated plainly in the change description rather than implied to work.

## Glossary

- **PAL**: Platform abstraction layer. The only code that touches the OS.
- **RHI**: Render hardware interface. The only API through which anything draws.
- **Host API**: The stable boundary between the engine and a hosted game.
- **Shim**: Per-game adaptation code that maps a game's original platform calls onto the host API and RHI.
- **Decomp**: The community decompilation of SSX 3, hosted here as a guest module. The only game source work in progress so far.
- **Pilot title**: SSX 3, the first game hosted, used to prove the host API before the others.
- **ADR**: Architecture decision record, stored in `docs/adr/`.
