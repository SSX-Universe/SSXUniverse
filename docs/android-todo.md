# Android: shared to-do list

What is left of the Android port ([ADR 0008](adr/0008-android.md)) and where each item stands. Done items move to the bottom.

## Open

| Area | Item | Status | Notes |
| --- | --- | --- | --- |
| Controls | Touch controls in games and SSX Online | open | Only a controller plays them now. An overlay of ours, drawn by the launcher over any game and turned into the pad the host API already gives it; gyro could follow. |
| Lifecycle | Leaving the app in a game | open | SDL stops the main thread while the app is away; the game's own threads and sound have to wait too, and the picture has to come back. |
| Games | SSX Tricky's module | open | `games/tricky/CMakeLists.txt` builds it for Windows only. SSX 3's shows how (`games/ssx3/CMakeLists.txt`). |
| Devices | Running on real phones | open | Only the emulator has been tried. Speed, heat, and the Vulkan drivers of Adreno and Mali. |
| Launcher | What makes no sense on a phone | open | Window mode, resolution, the open-window hints, Close, and games whose module isn't in the package. |
| Launcher | Camera cut-outs and rounded corners | open | Keep the menus inside the safe area. |
| Launcher | On-screen keyboard for text fields | to check | SDL shows the system's; it may cover the field. |
| Release | Signing key, where it is published | open | The owner's decision. |
| Build | Continuous integration | open | |

## Done

| Area | Item | Notes |
| --- | --- | --- |
| Build | Engine, launcher, SSX Online and SSX 3's module for `arm64-v8a` and `x86_64` | `tools/android/build_apk.py`. |
| Launcher | Starts, draws with Vulkan, full screen in landscape, touch, Back | On the emulator (API 36). |
