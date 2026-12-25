# ADR 0008: Android

- **Status:** Accepted (2026-12-25) for the approach; the project owner asked for the port. What is marked "open" below isn't decided.

## Context

The engine keeps the operating system behind the platform layer and draws through SDL_GPU, both of which SDL carries to Android. Until now only Windows had been built.

## Decision

- **The same program, as a library.** On Android the launcher is `libmain.so`, SDL linked into it, loaded by a small activity on top of SDL's own (`android/`). Its entry is `engine/platform/src/sdl/android_main.cpp`; the program's `main` is unchanged. There is still no other process, toolkit or web view for the UI.
- **64-bit only**, `arm64-v8a` for devices and `x86_64` for the emulator: the games' modules reserve a 2 GB arena.
- **Android 10 (API 29) and Vulkan 1.1** at least, the version our SPIR-V is compiled for.
- **Built with the NDK's clang and CMake, packed by `tools/android/build_apk.py`** with the SDK's own tools (aapt2, d8, zipalign, apksigner). No Gradle: there is one activity and no Java dependency, and it would bring a second build system with downloads of its own. Android Studio can still debug the result.
- **Game modules are libraries in the package** (`lib<name>.so` beside `libmain.so`), found by name. Android allows no code from outside the package, so a module can't be added later; the package has the modules it was built with.
- **The library and the logs' data live in the app's own folder on shared storage** (`Android/data/<app>/files`), settings and saves in its private folder. Both go when the app is uninstalled. No storage permission is asked for.
- **Nothing is backed up to a server** (`allowBackup` off): the library holds copies of the player's discs.
- SSE code in the ports goes through `ps2/simd.h`, which gives the same operations over NEON.

## Alternatives considered

- **Gradle**, as SDL's template has it. It can be added around the same CMake project if a store's bundle format needs it.
- **Streaming or a separate app.** Not the project.

## Consequences

- Command-line options reach a debuggable build through the activity's `args` extra (see `LauncherActivity`), so scripted test runs work as on Windows.
- Open: the release's signing key and where it is published; the application id is `io.github.glitcherog.ssxuniverse`, which can't change after a first release.
- The system's file picker hands out `content://` addresses, not paths: `platform::FileReader` reads both.
- Touch controls are the launcher's, over any game, and reach it as a controller. A game waits while the player is in another app.
