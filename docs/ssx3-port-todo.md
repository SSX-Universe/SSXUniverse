# SSX 3 port: shared to-do list

A working list for the project owner and the agent: everything asked for while bringing SSX 3 up in the launcher,
and where each stands. Open work is at the top. Once an item is done it moves to "Waiting for an in-game check",
and once checked in the game it moves to "Done" at the bottom.

## Open

| Area | Item | Status | Notes |
| --- | --- | --- | --- |
| Frame rate | Frame interpolation isn't right yet | doing | Settings > Games > Frame interpolation (off by default). The owner's test on the release build: lots of terrain patch jittering, some see-through objects jittering, and an unstable frame rate. Fixes made after that test, not yet tried by the owner: draws are matched without the two draw-state words that change every frame (the see-through draws' depth-sort reference, a packet address), which left many draws unmatched and so jumping at 60 while the rest moved smoothly; and frames between updates now reuse the frame built at the update and only move vertices (before, each one rebuilt and re-sorted the whole frame, which cost more in busy areas). Release measured about 105-110 fps in a race before the second fix. Next: check patches still jitter (the identity from corner points may change with level-of-detail stitching), then the cost per shown frame. |
| Frame rate | Changing Frame interpolation in the F1 menu does nothing | to test | Game options were handed over once at launch. The host now updates a running game's options when settings change (`GameSession::SetOptions`), and SSX 3 rechecks the setting every 16 updates. Built, not yet tried in game. |
| Performance | The game ran badly in the owner's release test | open | The launcher's log showed a steady 60 updates a second (5-second averages), so probably hitches rather than a low rate; my debug test runs were sharing the machine at the time. The face morphs also copied their vertices into new memory every frame (fixed: they reuse their buffers). Needs a check of frame times, not averages. |
| Menus | In the menu, after selecting Conquer the Mountain, pressing down does nothing | open | Reported by the owner; not looked at yet. |
| Rendering | Player shadows sometimes glitch and stretch | open | Reported by the owner; not looked at yet. The native shadow places its texture over a ground square of its own (not retail's projection matrices), so that square is the first suspect. |
| Stability | A test run stopped at start-up with `ref32: ... is not a reference` | open | Seen once, on two debug runs started at the same moment with the same saves folder; a run on its own and two with separate saves folders were fine. Not looked at yet. |
| Rendering | Rider shows another outfit for a moment after Go to saved spot | open | Seen in a test run right after the jump back (a shirtless model in place of the rider's), gone a second later. Possibly a level-of-detail model picked for the old camera distance. |
| Rendering | Some skybox UV seams look wrong | open, test together | Seen on Snow Jam: a horizontal seam across the mountains where a sharp band meets a blurrier one that doesn't line up. The sky is 18 meshes on 9 textures (256x256 for the top, 256x128 panels), 8-bit, clamped both ways, linear, no mip levels (so not a mip problem: turning mips off changed nothing). 17 meshes are alpha blended and depth sorted. Next: check the panel edges (clamp, the GS's texel centres) and their draw order with the owner in game. |
| Sound | Pause menu sounds sometimes don't play | open | Reported by the owner; not looked at yet. |
| Rendering | Compare all rendering with the PS2 and close the gaps, with enhancements | doing | Pass by pass against what retail queued for the GS and VU1. Course reflections and sparkles are in; the open rendering items below are the rest found so far. |
| Rendering | Gaps between patches from the level of detail | open | Better after the edge fitting, but gaps still show in game. |
| Rendering | Shadows on props | open | |
| Rendering | Dark wedge at the start gate | open | |
| Rendering | HUD textures and fonts that differ from the PS2 | open | Needs a list of which ones. |

## Later (agreed to wait)

| Area | Item | Notes |
| --- | --- | --- |
| UI | Hide Online in the SSX 3 menu | Patch FE.LUI at install, not in code. The code edits were reverted. |
| UI | UI changes for other resolutions and aspect ratios | Install-time LUI patching, with the Online item above. |

## Waiting for an in-game check

Done and built; tick off by moving to "Done" once seen working in the game.

| Area | Item | Notes |
| --- | --- | --- |
| Launcher | Cheats page in the F1 menu (SSX 3: freeze, saved spot, render toggles) | The menu is now a full-height side bar. Games list their cheats through the host API (version 4); the page shows them as toggles and buttons. SSX 3 offers Freeze rider, Save this spot, Go to saved spot (with the rider's path tracking, so the game doesn't reset it away) and hides for light glow, course reflections, rider shine, snow sparkles, shadows and light maps. |
| Launcher | F1 in-game menu: Resume, Settings, Quit | F1 or the controller's Guide button pauses the game (it waits at its next frame, and its sound stops where it is) under a drop-down in the launcher's side-panel style. Settings opens the launcher's settings screen and Back returns to the menu; Quit goes back to the launcher. Buttons held as it closes are kept from the game until let go. Uninstalling is refused while a game runs. Some systems keep the Guide button for themselves (Steam, Xbox Game Bar). |
| Boot | Memory card check screen's extra wait | Cut: after each file check the game waited 90 ticks (1.5 s, twice at boot) before polling for a memory card to be plugged in; the port's card is always there, so it polls at once (`SSX3_PORT` in memcard.cpp). The check finishes about 0.3 s after start instead of 3.3 s, and the title shows by frame 120 instead of after 400, with fresh and copied saves. |
| Rendering | Rider lighting and shine | Riders are lit as the PS2's VU1 program did (irradiance at the normal times 255, the fourth channel as the sheen; the reflection pass reuses those colours). The owner finds it mostly right, maybe a bit more glowy around the edges; to confirm against a retail copy. |
| Rendering | Light glow (bloom) | Drawn as retail's QueueGlowPass from the course areas' settings: the host's new CAPTURE pass copies the view into a 256x256 level, then draws take off the threshold, blur to 128, 64 and 32 with four offset taps, and add each level back over the frame times the destination scale. Strongest on Gravitude; Kick Doubt, Much-2-Much and The Throne fade it in. `SSX3AR_NO_GLOW=1` turns it off to compare. |
| Rendering | Terrain detail setting (patch gaps) | Settings > Games > Terrain detail: Original (the PS2's 30 m and 150 m), High (default, twice as far) or Maximum (four times). Moves the seams between detail levels, where the small gaps open, further away. |
| Gameplay | Races not yet played show platinum medals | `cBECharProfileDB` read the score table at the PS2 offset 0xAD0 of the career record, but natively the record's pointer is 8 bytes, so everything after it moved: unplayed races read 0 (platinum). The type now takes its offsets from the record (checked at compile time). Results written with the broken build went to the wrong bytes, so races played before this fix may show odd medals or scores in the current save. |
| Rendering | Trails show through two layers of patches | Same change. Needs a test on the spot where it showed. |
| Rendering | Course reflection pass (patch flags 0x600000) | Drawn as retail queued it: course reflection texture, normals through the specular matrix, added. Look for hard edges where course pieces meet. |
| Rendering | Snow sparkles (patch flag 0x800000) | The PS2 program isn't in the decomp. Rebuilt from the inputs the game sends: count, size range, a twinkle that follows the camera. Brightness and how many show at once are a best guess. |

## Done

| Area | Item | Notes |
| --- | --- | --- |
| Movies | Movies look pixelated | Retail drew them point-sampled; the port now filters them smoothly, with the tiles clamped so no lines show between them. Checked in game. |
| Movies | Random lag spikes during movies | Gone in the owner's testing after the 30 fps lock was removed and the release build was used. |
| Gameplay | Collecting a snowflake leaves the counter at 0 | The recount shifted `1 << i` up to 63, which is undefined in C++ for 32 and over (the PS2 only used the low five bits); it now shifts within each 32-bit word. Checked in game. |
| Builds | Delete `build\windows-msvc-debug\app\ssxuniverse.running-old.exe` | Deleted by the owner. |
| Crashes | Crash on the results screen right after crossing the line | The race replay restored moving objects 6 bytes out of step (two flags written as 1-byte bools, read as 4 bytes). Both sides now use 4 bytes. Checked in game. |
| Settings | Skip intro videos | Works: the game starts on the title screen. Checked in game. |
| Rendering | Rider morph targets (faces) | Applied as the rider's VU1 morph routine did. Checked in game. |
| Rendering | White column of light under the rider in the air | Not a bug: the owner checked a capture of Snow Jam's first jump and it is the board trail. Closed. |
| Rendering | Trails clip through the terrain | Retail's five-pass board trail method ported. Checked in game. |
| Rendering | Animated textures don't move | The UV scroll matrix is applied. Checked in game. |
| UI | Red outlines over option boxes (for example the cheats list) | A locale debug flag read from the wrong bytes on PC. It is now read by field name. Checked in game. |
| Frame rate | Remove the 30 fps lock | Split screen and heavy course areas no longer halve the frame rate. Checked in game. |
| Frame rate | Frame-rate counter in the top left, toggled with F3 | In game and in the launcher; `--fps` shows it from the start. Checked in game. |
| Builds | Builds take too long | Debug and release share one prepared tree and one module build (`build\ssx3`). The tree is the working copy, and the patch is applied only when the tree is made. An edit rebuilds in seconds. Committed in 444ee58. |
| Builds | Release and debug builds in separate folders | `build\windows-msvc-release` is for playing, `build\windows-msvc-debug` for tests. |
| Builds | Commit the work | 46d1099, 444ee58, b1b768d, 42b913f (not pushed). |
| Crashes | Crash when the equip screen opens | Committed in 3164b55. |
| Crashes | Crash on the ending screen | Null guards in the focus box and replay frame code. |
| Rendering | Rider shadows missing, low quality, too dark | Committed in 6404904. |
| Rendering | Widescreen: the game follows the launcher's aspect ratio | The UI stays 4:3 for now. |
| Movies | Intro movies don't play | Native MPEG-2 decoder, plus fixes to the decomp's movie code. |
| Movies | Movie sound | Owner reports it is fine. |
| Testing | Mute and quick-start options for test runs | `--mute`, `--game-option=quick_race=1`. |
