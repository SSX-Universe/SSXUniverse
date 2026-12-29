# Android: shared to-do list

What is left of the Android port ([ADR 0008](adr/0008-android.md)) and where each item stands. Done items move to the bottom.

## Open

| Area | Item | Status | Notes |
| --- | --- | --- | --- |
| Controls | Touch controls: size, place and strength of your own | open | They cover parts of the games' displays. Also vibration, and the gyro. |
| Controls | Touch controls in SSX Online | to check | They are wired in the same way as in games; not tried yet. |
| Lifecycle | The system ending the app while it is away | open | Settings and saves up to then must be on the storage already. A party online is lost. |
| Games | SSX Tricky's module | open | `games/tricky/CMakeLists.txt` builds it for Windows only. SSX 3's shows how (`games/ssx3/CMakeLists.txt`). |
| Devices | Running on real phones | open | Only the emulator has been tried. Speed, heat, and the Vulkan drivers of Adreno and Mali. |
| Launcher | What makes no sense on a phone | open | Window mode, resolution, the open-window hints, Close, and games whose module isn't in the package. |
| Launcher | Camera cut-outs and rounded corners | open | Keep the menus inside the safe area. |
| Launcher | On-screen keyboard for text fields | to check | SDL shows the system's; it may cover the field. |
| Release | Signing key, where it is published | open | The owner's decision. |
| SSX Online | Signing in to the official server | open | `platform::Protect` and `HttpTalk` do nothing here yet (the Keystore; a way to make web requests). The system can stop the game while the browser is in front, so an address that opens the app may be better (ADR 0012). |
| Build | Continuous integration | open | |

## Done

| Area | Item | Notes |
| --- | --- | --- |
| Build | Engine, launcher, SSX Online and SSX 3's module for `arm64-v8a` and `x86_64` | `tools/android/build_apk.py`. |
| Launcher | Starts, draws with Vulkan, full screen in landscape, touch, Back | On the emulator (API 36). |
| Games | SSX 3 installs from a disc image through the system's file picker, and plays | On the emulator, about 60 frames a second. |
| Controls | Controllers, and touch controls where there is none | Everything a DualShock has, for two thumbs, so that every trick can be done: d-pad and stick left, the four shoulder buttons together on the right, held in any combination by sliding (`app/src/touch_controls.h`, `docs/controls.md`). They come out as a controller's events, so nothing else knows of touch. Settings > Controls turns them off. |
| Lifecycle | Leaving the app in a game | The game waits, and is paused under the in-game menu on coming back. |
