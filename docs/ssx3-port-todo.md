# SSX 3 port: shared to-do list

A working list for the project owner and the agent: everything asked for while bringing SSX 3 up in the launcher,
and where each stands. Open work is at the top. Once an item is done it moves to "Waiting for an in-game check",
and once checked in the game it moves to "Done" at the bottom.

## Open

| Area | Item | Status | Notes |
| --- | --- | --- | --- |
| Builds | Commit the work | doing | Split by change once the debug build and tests pass. |
| Builds | Release and debug builds in separate folders | doing | `build\windows-msvc-release` is for playing, `build\windows-msvc-debug` for the agent's tests. Release needs a rebuild with the results-screen fix. |
| Frame rate | Uncap the frame rate (above 60) | open | cAppMan's loop renders only after a fixed 60 Hz update, and each render draws the state of the last update, so extra renders would repeat frames. Two routes: try a higher game rate (`GameRate`) and see what assumes a fixed 1/60 s step; otherwise interpolate camera and object transforms between updates. |
| Movies | Random lag spikes during movies | open | Not the build type (the module is optimised in debug too). Next: log slow frames to see whether decoding, disc reads or frame pacing is at fault. |
| Rendering | Rider lighting looks wrong | open | The colour comes from the game's irradiance; the specular highlight is still a stand-in. |
| Rendering | Rider morph targets (faces) | open | Only the base shape is drawn. |
| Rendering | Shadows on props | open | |
| Rendering | White column of light under the rider in the air | open | Seen in a Snow Jam test run. Cause not known yet. |
| Rendering | Dark wedge at the start gate | open | |
| Rendering | Light glow, bloom, screen fade | open | |
| Rendering | HUD textures and fonts that differ from the PS2 | open | Needs a list of which ones. |
| Builds | Delete `build\windows-msvc-debug\app\ssxuniverse.running-old.exe` | open | A copy left over from a locked exe. Safe to delete once no launcher from before is running. |

## Later (agreed to wait)

| Area | Item | Notes |
| --- | --- | --- |
| UI | Hide Online in the SSX 3 menu | Patch FE.LUI at install, not in code. The code edits were reverted. |
| UI | UI changes for other resolutions and aspect ratios | Install-time LUI patching, with the Online item above. |

## Waiting for an in-game check

Done and built; tick off by moving to "Done" once seen working in the game.

| Area | Item | Notes |
| --- | --- | --- |
| Crashes | Crash on the results screen right after crossing the line | The race replay restored moving objects 6 bytes out of step (two flags written as 1-byte bools, read as 4 bytes). Both sides now use 4 bytes. Needs a full race to the results screen. |
| Rendering | Trails clip through the terrain | Retail's five-pass board trail method ported. |
| Rendering | Trails show through two layers of patches | Same change. Needs a test on the spot where it showed. |
| Rendering | Gaps between patches from the level of detail | Mixed-detail patch edges are fitted to the neighbours' grids. |
| Rendering | Animated textures don't move | The UV scroll matrix is applied. Not yet compared course by course. |
| Rendering | Course reflection pass (patch flags 0x600000) | Drawn as retail queued it: course reflection texture, normals through the specular matrix, added. Look for hard edges where course pieces meet. |
| Rendering | Snow sparkles (patch flag 0x800000) | The PS2 program isn't in the decomp. Rebuilt from the inputs the game sends: count, size range, a twinkle that follows the camera. Brightness and how many show at once are a best guess. |
| Movies | Movies look pixelated | Retail drew them point-sampled; the port now filters them smoothly. |
| UI | Red outlines over option boxes (for example the cheats list) | A locale debug flag read from the wrong bytes on PC. It is now read by field name. |
| Frame rate | Remove the 30 fps lock | Split screen and heavy course areas no longer halve the frame rate. |
| Frame rate | Frame-rate counter in the top left, toggled with F3 | In game and in the launcher; `--fps` shows it from the start. |
| Builds | Builds take too long | `prepare.py` now keeps the converted upstream and copies over only the files that changed, and saving the patch no longer forces a re-prepare. Time to measure. |

## Done

| Area | Item | Notes |
| --- | --- | --- |
| Crashes | Crash when the equip screen opens | Committed in 3164b55. |
| Crashes | Crash on the ending screen | Null guards in the focus box and replay frame code. |
| Rendering | Rider shadows missing, low quality, too dark | Committed in 6404904. |
| Rendering | Widescreen: the game follows the launcher's aspect ratio | The UI stays 4:3 for now. |
| Movies | Intro movies don't play | Native MPEG-2 decoder, plus fixes to the decomp's movie code. |
| Movies | Movie sound | Owner reports it is fine. |
| Testing | Mute and quick-start options for test runs | `--mute`, `--game-option=quick_race=1`. |
