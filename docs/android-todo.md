# Android: shared to-do list

What is left of the Android port ([ADR 0008](adr/0008-android.md)) and where each item stands. Done items are taken out: what was done, and how, is in the commits.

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
