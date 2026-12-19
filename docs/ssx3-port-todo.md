# SSX 3 port: shared to-do list

A working list for the project owner and the agent: everything asked for while bringing SSX 3 up in the launcher,
and where each stands. Open work is at the top. Once an item is done it moves to "Waiting for an in-game check",
and once checked in the game it moves to "Done" at the bottom.

## Open

### Bugs

| Area | Item | Status | Notes |
| --- | --- | --- | --- |
| Gameplay | Wind on Ruthless feels much too strong | open | Reported by the owner; not looked at yet. Compare with the PS2's code, and at 60 and higher frame rates: a push added on every update would grow with the rate. |
| Replays | Replays saved to a memory card | open | Found while fixing replays, not tried. A saved replay holds memory addresses that are only right until the game closes, and not the rate the race ran at, so loading one later may crash or go wrong. |
| Menus | The blank rewards screen is back | open | Reported by the owner after a race on Ruthless: "Congratulations! You've been awarded:" with an empty list and only Continue. An earlier fix (6612826) stopped one cause, pressing Continue in the one update when the screen's opening animation gives it the focus, so there is another. Find what else opens the screen, or leaves it open, with nothing to show. |
| Menus | Check the artist line in Edit Playlist | open | Seen in a test: moving from the first song to the second left the same "Song by" name. May be right for those two songs; compare with the PS2. |
| Gameplay | Some tricks on rails while boosting wipe out when they don't on the PS2 | open | Reported by the owner; cause not found yet. In a test on Metro-City that kept dropping boosting riders onto rails, there were 20 wipe-outs in 218 rail seconds at 240 updates a second against 3 in 133 at 60, so the frame rate looks involved (one run each, not proven). Nearly all were the rider's body touching a solid object beside or under the rail: on a rail any touch counts as a head-on hit at full speed. Next: find which objects, and whether the same contacts happen at 60. |
| Sound | The radio's DJ may not be working correctly | needs details | Logged every line: the DJ's intro, artist intro and first-run lines are asked for and played, the music is turned down under them, and their volume is right. Still needed: what sounded wrong, and where. |
| Sound | Many sounds don't play, at random | open | Not found yet. Logged at 60 and 240 updates: the same sounds are asked for at both, all 60 presses in the pause menu got their sound at full volume, and no voice ran out in normal play. Check again now that the crackle is gone, and note which sound is missing and what was happening. |

### Rendering accuracy

| Area | Item | Status | Notes |
| --- | --- | --- | --- |
| Rendering | Snow particle effects sometimes fail on Ruthless | open | Reported by the owner, seen during the Peak 2 race; not looked at yet. Check whether the effects run out of room (particles or emitters) as a race goes on, and whether the frame rate matters. |
| Rendering | Compare all rendering with the PS2 and close the gaps, with enhancements | doing | Pass by pass against what retail queued for the GS and VU1. Course reflections and sparkles are in; the open rendering items below are the rest found so far. |
| Rendering | Trails don't match the PS2 | open | Reported by the owner; which part looks wrong isn't noted yet. Compare the board trail with the PS2's own code: shape, width, fade, colour and how it sits on the snow. Two earlier trail faults (clipping, showing through patches) are under Done. |

### Improvements and new features

| Area | Item | Status | Notes |
| --- | --- | --- | --- |
| Settings | Options with no effect yet | open | Render distance, Load entire mountain, Quick transport loading, Debug menu, No music restrictions and No AI racer character restrictions are offered (under their own heading) but nothing in the port reads them. The last two were asked for by the owner as options only, not to be made to work yet. |
| Saving | Auto saving | open | Asked for by the owner: save the player's progress without going through the save menu. When it saves (after an event, on leaving the game) is still to be agreed. |
| Mods | Bolt outfits saved so that added items don't change them | open | Asked for by the owner, for mod support: a saved outfit must stay the same when mods put more items in the list. Not looked at yet; if the save holds list positions, it needs a lasting id per item, and old saves carried over. |
| Launcher | Launcher styles that match the games | open | Asked for by the owner: a setting that switches the launcher's look. The current one is the default; each installed game adds its own style, drawn with assets from the player's own install, starting with an SSX 3 style. A game's importer would supply the style (colours, pictures, fonts, sounds), so the launcher names no game and nothing is shipped with it. |
| Cheats | More cheats on the F1 menu's Cheats page | open | Asked for by the owner, who will pick which ones. |
| Improvements | Photo mode | open | Asked for by the owner. What it needs (free camera, hiding the HUD, saving a picture) is to be agreed. |
| Cheats | Change the loaded skybox | open | Asked for by the owner: an option on the F1 menu's Cheats page. |
| Settings | Time display as minutes, seconds and milliseconds | open | Asked for by the owner: a per-game setting under Improvements. The game shows hundredths. |
| Rendering | Shadows on props | open | Not a gap: on the PS2 only the ground (cPS2BezierMan) takes the riders' shadows, models never do. It would be an enhancement, and would need to leave out what is above the rider. |

### Performance and memory

| Area | Item | Status | Notes |
| --- | --- | --- | --- |
| Performance | Look each model's decoded strips up once, not on every draw | open | Small win: about 10% of the game's main thread (decode_chain's table and the strip recount in draw_chain, graphics_model.cpp). |
| Performance | Work out rider models on the other cores too | open | Small win: about 4% of the main thread (draw_chain in graphics_char.cpp, as add_vertex_job does for scenery). |
| Memory | Consider a well-known allocator | open | Suggested by the owner. The game's heap is the port's own first-fit allocator over a fixed 192 MB (port/game/dynamicmem_native.cpp); mimalloc (MIT) could replace it over the same address space, as the game's references are 32-bit offsets into it. It wouldn't have caught the leak or the overrun found on 2026-12-19 (the memory check does that), but it resists fragmentation and has no fixed size. |

### Testing and tools

| Area | Item | Status | Notes |
| --- | --- | --- | --- |
| Testing | Two races at different frame rates can't be compared exactly | open | Test races repeat exactly at one rate (quick_race_ai); across rates the physics steps differ, so contacts send riders different ways. |

## Later (agreed to wait)

| Area | Item | Notes |
| --- | --- | --- |
| UI | Hide Online in the SSX 3 menu | Patch FE.LUI at install, not in code. The code edits were reverted. |
| UI | UI changes for other resolutions and aspect ratios | Install-time LUI patching, with the Online item above. |

## Waiting for an in-game check

Done and built; tick off by moving to "Done" once seen working in the game.

| Area | Item | Notes |
| --- | --- | --- |
| Launcher | Unlimited frame rate | Asked for by the owner. The Uncapped drawing (benchmark) toggle under Settings > Games is now Settings > Graphics > Frame rate > Unlimited (Not recommended). It ignores VSync, and races still update at the display's rate, drawing as often as possible in between. It still logs the benchmark figures. |
| Crash | A rider touching an object by exactly nothing crashed the race | Found while testing rails at 240 updates a second, though it isn't tied to the frame rate. The contact had no direction, and scaling it divided by zero: zero on the PS2, "not a number" here. The rider's position went bad, every nearby-object test then matched, and the list ran past its end over the rider's data. Dividing a vector by zero now gives the PS2's answer, and the lists stop at their end. The crashing test race now finishes. It may also explain some random crashes. |
| Rendering | Snow wake behind the board too strong at its start | The PS2's program (0x3A08) holds the wake's fade to 1.0; the port let the 1.25 it starts from through. |

## Done

| Area | Item | Notes |
| --- | --- | --- |
| Launcher | Quitting a game closed the program and started it again | Asked for by the owner. Quit (F1 menu, Escape, or Back and Start held) now ends the game and shows the launcher in the same window, in under a third of a second, and Play starts it afresh. Tested while loading, in menus and videos, in races at 60 and 240, from the F1 menu, and 15 times in a row with memory staying level. If a game ever won't stop within 5 seconds the program restarts as it used to. Checked in game by the owner. |
| Gameplay | Riders can clip through the floor on a wipe-out | Not the frame rate: hitting anything while wiping out set the wrong two values, so a rider sliding on the snow carried on along the flight from before the landing, straight through it. A thrown board's speed was overwritten too. In about 340 forced wipe-outs on three courses, at 60 and 240 updates a second, nobody falls through a landing any more (one rider, thrown into an overhang by the test, still left the course). Checked in game by the owner. |
| Replays | Replays are broken | A replay re-runs the recorded inputs, and riders soon went their own way. The saved state was cut short on PC (its sizes were the PS2's): riders lost their turn, scripts and the podium some of their data. Above 60 updates a second the parts that run 60 times a second also fell on other updates than in the race. Slopestyle, big air and superpipe replays wrote 40 bytes past their scores. Long races no longer run out of room for inputs. In test races at 60, 100 and 240 the riders now follow the recording exactly for 20 seconds. Fast forward, rewind and freestyle events still need a look in game. Checked in game by the owner. |
| Crashes | Random crash on a loading screen | The loading screen looked text up in a language file that was still being loaded. Seen once in a test between two heats. Checked in game by the owner. |
| Animation | Face morphs and cutscene animation were slow | Scripted scenes run 60 times a second, but the riders in them were animated with the race's shorter step: at 240 updates, 5 seconds of a scene played 1.25 seconds of animation, faces included. It is exact now, also for riders shown by the menus during a race. Not checked in game by the owner yet; look at the career finals win screen in particular, which no test has reached. |
| Sound | Sound was crackly | Two causes. Looping sounds stored compressed (MicroTalk) had one wrong sample in every 432, about 70 clicks a second each: the decoder read the frame from where it is in the PS2's memory layout. And busy moments went up to twice over full scale and were cut off; they are turned down now. Not checked in game by the owner yet. |
| Movies | Videos during play lagged | A video during play paused itself on every drawn frame that had no update since the last, which above 60 updates a second is most of them: at 240 it showed 3 pictures a second in place of 30, and its sound stopped and started. Only a missed update pauses it now. The decoder itself takes about 2.6 ms a picture. Not checked in game by the owner yet. |
| Movies | F1 during a video froze it | While the in-game menu was open, the game's clock and its sound kept going without the picture. Both now wait with the game, and so does the music. Not checked in game by the owner yet. |
| Rendering | Everything loaded was drawn, in view or not | The PS2's visibility tests (off screen, past the far distance, behind a vis curtain) are worked out from its VU0 programs (include/vu0micro.h); before, they always answered "visible". The side planes move out with the launcher's picture on wide screens. Uncapped in release at 1080p, Snow Jam went from about 285 to 1,030-1,660 frames a second and Metro-City from 270-380 to 900-1,400, so this also covers the report that the frame rate seemed lower. `SSX3AR_NO_CULLING=1` in the environment turns the tests off to compare. Not checked in game by the owner yet. |
| Stability | Start-up sometimes stopped with `ref32: ... is not a reference` | The online voice module's set-up took a buffer's address for a 4-byte number and cut it in two, which only worked when Windows happened to load the game low enough. The keyboard module and DirtySock's ELF loader had the same mistake. The conversion now refuses to compile when it is given a pointer. |
| Menus | Menus stuck on their first item | After an event only Transport could be picked, and down did nothing in Conquer the Mountain's menu. A menu's switches were cleared at a fixed PS2 address, which is elsewhere here, so they kept whatever was in memory. When the scrolling one came up on, menus that don't scroll skipped every item but the first. Checked in game by the owner. |
| Rendering | Gaps between terrain patches | Where a finer patch meets a coarser one, their edges were up to 1.4 m apart: the fine edge cut across the coarse one's bends, and three-sided patches weren't fitted at all. They now share the same points, as on the PS2 (within 1 mm on Snow Jam and Metro-City). A few edges still differ by about 10 cm at every detail level; that looks like the course's own data. Checked in game by the owner. |
| Rendering | Rider detail setting | New option, Settings > Games > Rider detail. The PS2 swaps in simpler riders from 6 m and 10 m, and some of the simplest are the wrong colour on the disc (one rider's green coat turns dark brown). High, the default, always draws the full rider; Original is the PS2's way. The other outfit once seen after Go to saved spot was probably one of these; it couldn't be made to happen again. An enhancement more than a fix. Checked in game by the owner. |
| Rendering | Gondola and rail cables were hairlines | A PS2 line is one pixel of its 448-line picture; ours were one pixel of the whole screen. They now have the PS2's thickness at any resolution. Checked in game by the owner. |
| Saving | Load failed after saving | Every save was written wrong: a pointer in each career record is 8 bytes here and 4 on the PS2, so the ten careers outgrew the save's fixed size, which cut off the end and the checksum. Saved options were 4 bytes over too, and the back end's data in a replay 24. All three have the PS2's sizes again, checked when the game is built; saving and loading a game and the options works in test runs (replays not tried). The save list shows each save's name, which was blank. Saves made before this fix don't load. Checked in game by the owner. |
| Rendering | HUD textures and fonts that differ from the PS2 | Seems to have been fixed along the way. Checked in game by the owner. |
| Testing | Faster test runs | `--game-option=test_speed=10` runs the game up to ten times as fast, with the same updates: a whole race takes well under a minute. |
| Crashes | The Peak 2 video crashed the game | The game's own heap had no room for a video frame. The port's decoded models filled it, course after course, and were never let go. They and the video decoder now use the system's memory, unused models are dropped, and a full heap falls back to the port's memory instead of crashing. 16 events in a row now need the same memory each time. Checked in game by the owner. |
| Rendering | Player shadows broke the longer you played | Two causes fixed. A model loaded over an old one's memory was taken for the old one when their first 32 bytes matched, so the wrong shape was drawn: models are now checked whole, once a frame. And the shadow's square was placed by one body part, so the others could hang over its edge and smear: it now fits the whole rider. Checked in game by the owner. |
| Settings | Settings change while a game runs | Race frame rate, Terrain detail, Frame rate limit and Show FPS counter now take effect in the game from the F1 menu (F3 switches the same counter setting). Only Graphics API needs a restart, and Skip intro videos only matters at start-up. Checked in game by the owner. |
| Settings | One frame rate setting | Graphics > Frame rate sets both the launcher's and a game's; Match display is the default. SSX 3's own option is gone. At 30 a race still updates at 60 and every other frame is shown. Checked in game by the owner. |
| UI | Race progress bar: markers over the % text | The space for the markers was read from a PS2 address the port had left at 0. They now sit between the bar and the number, and above the bar for riders ahead. Checked in game by the owner. |
| Rendering | Patch lighting: rider shadows and course reflections | The base texture and light map already matched the PS2 exactly; the passes on top didn't. Shadows took a quarter of the light off, so they were too dark on bright snow: they now take off the PS2's fixed amount. Reflections flipped the normals of some patches, which mirrored and brightened them there. Checked in game by the owner. |
| Rendering | Skybox seams | Not a fault. On Snow Jam the line across the mountains is where the sky's side panels meet its lower ones. A measuring pattern on those textures showed the port draws both edges exactly, and a picture worked out from the disc's textures alone has the same line: the lower panels are stretched to about half the detail. Hiding it would be an enhancement. |
| Rendering | Dark wedge at the start gate | Not seen any more on Snow Jam, from the countdown to the start. If it still shows, note the course and a screenshot. Checked in game by the owner. |
| Rendering | Reflections and light on props | Compared with the PS2's own VU1 program (0x435BD0). Nearly every shiny prop (grandstand glass, Metro-City's buildings) has its light baked in, and those never got their reflection; now they do, tinted by that light as on the PS2. Props lit as they move were twice as bright as they should be. Props that fade out no longer show their back faces (not seen in a test yet: look at things that vanish after being hit). Checked in game by the owner. |
| Crashes | Edit Playlist in the lodge crashed the game | The Preview button's icon was looked up by a name read 0xC0 bytes past another string, which only works with the PS2's memory layout. Named directly now. The 21 other names written that way were compared with the retail ones and are in data copied whole. Checked in game by the owner. |
| Rendering | Snow sparkles were much too strong | Two faults. The PS2's program is given the guard band's matrix, whose x and y are about a third and a fifth of the screen's, so sparkles are dimmer than drawn. And only patches within 30 m sparkle; the Terrain detail setting had stretched that to 60 m on High and 120 m on Maximum. Checked in game by the owner. |
| Rendering | Snow coming off the rider, falling snow and snow sparkles | Now do what the PS2's own VU1 programs did, read from the retail executable. Spray was twice as bright as it should be (its tint counted 128 as full, the PS2 counts 255) and too small; its colour now follows the light on the snow. Falling snow was drawn in the wrong space and hardly showed; its fluffs fade near and far. Sparkles use the PS2's own places, twinkle and size. Checked in game by the owner. |
| Settings | Per-game settings in categories | Settings > Games lists a game's options under headings its module gives (SSX 3: Graphics, Start-up, Testing, Planned, Installed game). The list scrolls by focus, the wheel and a scroll bar. Checked in game by the owner. |
| Testing | Repeatable test races | The owner's idea: quick races use fixed random numbers (all three of the game's generators) and `quick_race_ai=1` lets the computer ride for the player. Three runs, one uncapped and one with the intro skipped later, matched exactly; the log has a "race check" line every 10 seconds to compare. In use for every test run. |
| Gameplay | Review the unlock rewards | Nothing wrong found. The owner got more than expected for the Peak 1 race, but it also completes the Peak 1 race goal: $25,000 for gold, the Peak 2 pass, a poster, four trading cards and an accessory. Won in order in a test, the Peak 1 events gave exactly what the game's own tables say. |
| Frame rate | Races at 120, 144, 165 or 240 updates a second | Replaces frame interpolation, which is gone. Settings > Games > Race frame rate (60 by default; menus stay at 60). It can be changed during a race from the F1 menu and takes effect within a second; a replay of such a race plays each part at the rate it was recorded at (not tried yet). Riders, physics, cameras, effects and world objects run at the chosen rate; race time, scripts, the HUD and menus, sound mixing and replays stay in 60ths. In test races the riders at 120, 144 and 240 match 60 to about 1 km/h for the first seconds. To try by hand: tricks, rails, jumps, replays, cutscenes, the results screen, split screen. The owner finds it working fine in game. |
| Performance | The game ran slower than modern hardware should | Found with the new Uncapped drawing (benchmark) option: one CPU thread did all the per-vertex work. Snow Jam race at 2560x1369, release, uncapped: about 115 frames a second before, 295 after (strips batched, vector maths, work shared with other cores, the launcher takes a frame while the game draws the next, and it no longer redraws the old picture while waiting). The owner finds it working fine in game. |
| Performance | Long frames while a race streams in | A frame of 10 to 20 ms now and then is down to the usual 5 to 10 in test races. Causes: the draw sorting made its working memory anew each frame, the frame lists grew when a new stretch of course appeared, and a frame waited for workers that were slow to wake. The game's thread also runs at a raised priority. One frame of about 50 ms is left as the race appears, when the graphics driver takes in the course. The owner finds it working fine in game. |
| Launcher | Cheats page in the F1 menu (SSX 3: freeze, saved spot, render toggles) | The menu is now a full-height side bar. Games list their cheats through the host API (version 4); the page shows them as toggles and buttons. SSX 3 offers Freeze rider, Save this spot, Go to saved spot (with the rider's path tracking, so the game doesn't reset it away) and hides for light glow, course reflections, rider shine, snow sparkles, shadows and light maps. Checked in game by the owner. |
| Launcher | F1 in-game menu: Resume, Settings, Quit | F1 or the controller's Guide button pauses the game (it waits at its next frame, and its sound stops where it is) under a drop-down in the launcher's side-panel style. Settings opens the launcher's settings screen and Back returns to the menu; Quit goes back to the launcher. Buttons held as it closes are kept from the game until let go. Uninstalling is refused while a game runs. Some systems keep the Guide button for themselves (Steam, Xbox Game Bar). Checked in game by the owner. |
| Boot | Memory card check screen's extra wait | Cut: after each file check the game waited 90 ticks (1.5 s, twice at boot) before polling for a memory card to be plugged in; the port's card is always there, so it polls at once (`SSX3_PORT` in memcard.cpp). The check finishes about 0.3 s after start instead of 3.3 s, and the title shows by frame 120 instead of after 400, with fresh and copied saves. Checked in game by the owner. |
| Rendering | Rider lighting and shine | Riders are lit as the PS2's VU1 program did (irradiance at the normal times 255, the fourth channel as the sheen; the reflection pass reuses those colours). The owner finds it mostly right, maybe a bit more glowy around the edges; to confirm against a retail copy. Checked in game by the owner. |
| Rendering | Light glow (bloom) | Drawn as retail's QueueGlowPass from the course areas' settings: the host's new CAPTURE pass copies the view into a 256x256 level, then draws take off the threshold, blur to 128, 64 and 32 with four offset taps, and add each level back over the frame times the destination scale. Strongest on Gravitude; Kick Doubt, Much-2-Much and The Throne fade it in. `SSX3AR_NO_GLOW=1` turns it off to compare. Checked in game by the owner. |
| Rendering | Terrain detail setting (patch gaps) | Settings > Games > Terrain detail: Original (the PS2's 30 m and 150 m), High (default, twice as far) or Maximum (four times). Moves the seams between detail levels, where the small gaps open, further away. Checked in game by the owner. |
| Gameplay | Races not yet played show platinum medals | `cBECharProfileDB` read the score table at the PS2 offset 0xAD0 of the career record, but natively the record's pointer is 8 bytes, so everything after it moved: unplayed races read 0 (platinum). The type now takes its offsets from the record (checked at compile time). Results written with the broken build went to the wrong bytes, so races played before this fix may show odd medals or scores in the current save. Checked in game by the owner. |
| Rendering | Trails show through two layers of patches | Same change. Needs a test on the spot where it showed. Checked in game by the owner. |
| Rendering | Course reflection pass (patch flags 0x600000) | Drawn as retail queued it: course reflection texture, normals through the specular matrix, added. Look for hard edges where course pieces meet. Checked in game by the owner. |
| Rendering | Snow sparkles (patch flag 0x800000) | The PS2 program isn't in the decomp. Rebuilt from the inputs the game sends: count, size range, a twinkle that follows the camera. Brightness and how many show at once are a best guess. Checked in game by the owner. |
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
