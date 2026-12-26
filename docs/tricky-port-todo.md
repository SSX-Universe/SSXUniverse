# SSX Tricky port: shared to-do list

A working list for the project owner and the agent: what is left to bring SSX Tricky up in the launcher, natively from
its decomp (ADR 0007, [plans/tricky-port.md](plans/tricky-port.md)), and where each item stands. Open work is at the
top. Once an item is done it moves to "Waiting for an in-game check", and once checked in the game it moves to "Done"
at the bottom. SSX 3 has a list of its own, [ssx3-port-todo.md](ssx3-port-todo.md); what SSX Online needs from Tricky
is in [online-todo.md](online-todo.md).

## Open

### Getting into a race

| Area | Item | Status | Notes |
| --- | --- | --- | --- |
| Race | Steering the courses by hand | to check | Garibaldi is ridden to its finish, record screen and a second race by holding Up; every other course (with `test_course`) loads and runs for its first half minute. Nobody has ridden them properly yet. |

### Rendering

| Area | Item | Status | Notes |
| --- | --- | --- | --- |

### Improvements and new features

Taken from SSX 3's list, where they were asked for or done there; each to be done the way SSX 3's was.

| Area | Item | Status | Notes |
| --- | --- | --- | --- |
| Rendering | The last picture dissolving into the next | open | At some camera cuts and falls the PS2 let the last picture shine through for a moment (`SetLastPictureWeight`); the port cuts straight over. |
| Settings | More than 6 race riders | open | As SSX 3's Event settings; it means the game's fixed limits size themselves (AGENTS.md 8b). |
| Cheats | More cheats and test tools in F1 > Cheats | open | The game's own codes, unlimited boost and uncapped speed are there. SSX 3's also has freezing riders, saved places, rider sizes and hiding parts of the picture. |
| Saving | Auto saving | open | Saves are in the shared PS2 cards (`PS2 Memory Cards/mc0`) already. |
| Replays | The automatic replay's highlights after the first drift | original's bug | Left as it is: the project owner doesn't want the game's own code changed for it. On the jump to the next highlight `cReplay::stepFrame` goes on to count an update in which `isPauseAI` holds the riders still (`rewind` cleared `NextFrame`), so the rest plays an update late. A `return` after that `stepFrame(1)` makes them exact (tried on three courses). |
| Mods | Run from unpacked files, without BIG archives | open | As SSX 3's installs. |
| Testing | Quick races and repeatable test races | open | `quick_race`, fixed random numbers, computer-driven player, as SSX 3's. |
| Testing | The course on the graphics card in split screen and on Android | open | Not looked at yet: test runs can't play a second controller, and no Android build has been run with it. |

### Sound

| Area | Item | Status | Notes |
| --- | --- | --- | --- |

## Waiting for an in-game check

| Area | Item | Notes |
| --- | --- | --- |
| Rendering | The course's surface (Bézier patches) with light maps | `port/game/graphics_patch.cpp`. Seen in the front end's ice cave. |
| Rendering | Models and riders lit by the game's light rigs | `port/game/graphics_light.h`. Rigs are in the GS's units (128 is full); character select matched the owner's picture of the original. |
| Rendering | Riders drawn natively | `port/game/graphics_char.cpp`. |
| Launcher | Logo 25% brighter, crop takes in its shadow | Importer version 6. |

## Done

| Area | Item | Notes |
| --- | --- | --- |
| Rendering | Light on the course's objects | Trees, rocks, stands and signs that stand turned were lit from the wrong side. Their lights are kept in the object's own space, and the PS2's program (VU1 shader 5, read in the game's executable) lights the normals as stored, while the port turned them into the world first (`graphics_light.h`, `graphics_model.cpp`). Turned by their objects, the stored lights now agree on where the sun is. |
| Rendering | Black bars around the camera's flight before a race | They showed the sky's clear colour. The game clears them to black (`FlipDisplayBuffers`), and so does `present` now. |
| Rendering | Menu animations at high frame rates | The pause menu's pulsing text, the lessons' one, the text cursor, the finish picture's fade and the results' arrows moved on with every drawn frame. They go by 60ths of a second now (`port_tick_drawn_frame60` in `ps2/tick.h`): 60 steps a second at 1,000 frames a second. |
| Performance | The course is moved and lit on the graphics card | The course's models and snow were worked out point by point on the game's thread every frame, over half of its drawing. They now stay with the host as meshes (`graphics_model.cpp`, `graphics_patch.cpp`, `graphics_mesh.h`), and a frame brings only where they are and their lamps (`SsxGfxSkin::lamps`), as SSX 3's riders do. Only what crosses the near plane or the far end still goes the old way, for the PS2's clipping. Twice the frames a second on Garibaldi with the same load (about 810 against 410), half the CPU time a frame. With Unlimited on, the log says what the time goes on (`profile.cpp`, `PORT_PROFILE`). |
| Performance | Files are read on a thread of their own | Speech and music read from a slow disk held the race up, by up to 0.8 s (`cdvd_native.cpp`). |
| Rendering | Light halos, sun and its rays | `port/game/graphics_lens.cpp`. The game works out where they are, as it always did; how much of each is in view is seen by the host as it draws (`SsxGfxDraw`'s `visible_rect`), where the PS2 read its depth back. The rays reach the edges of a wide picture. The original has no glow over the whole picture, unlike SSX 3, so there is none here. Not checked in split screen. |
| Rendering | Render scale and smooth filtering of movies | Render targets (rider shadows) are made at the render scale by the host, and movies are filtered. Checked at 1, 4 and 6. |
| Rendering | Empty billboards | A model whose texture scrolls keeps its data in several blocks (`PackChainCntBlocks`), of which the port read only the first: the frame came without the advert in it, on Garibaldi, Elysium, Merqury and others. All blocks are read now (`port/game/graphics_model.cpp`). |
| Rendering | Scrolling signs that stood still | One node of a model moves its texture each frame and the original keeps that in the model, so every copy of it scrolls; the port moved only the one copy. |
| Rendering | Things missing behind trees, fences and glass | The original draws a see-through model in one go, so its soft edges also hid what was drawn after it. Such a model is now drawn in two: its solid parts first, then the see-through ones from the furthest to the nearest, hiding nothing (`split_see_through`, `port/game/graphics_record.cpp`). Compared in the same frame with the old way. No object of a course is left out by the culling itself: counted on all ten in a race. |
| Rendering | Holes in the film screens' dark parts | 16-bit textures are always solid, as the original sets them up (TEXA). |
| Rendering | Split screen views drew into each other | Each view is kept to its own window (`set_scissor`). Seen with a second view on a computer rider; a race with two controllers hasn't been tried. |
| Settings | Mirror mode | Settings > Games > SSX Tricky, also from the F1 menu. As SSX 3's: every course is shown left for right (`port_mirror_mode` in `ps2/tick.h`), with the players' steering, spins, rail balance and shoves and the stereo sound swapped to match; the HUD and menus aren't, and signs on the course read backwards. The race underneath is the same, so a replay plays either way (exact at 60 and 120). Not in the lessons, which show what to press. The picture is right in split screen; the second player's steering there hasn't been tried. |
| Settings | Racer difficulty, and racers that don't catch up or wait | In every kind of event and at once: the game's own values for easy, medium and hard, and expert riders who don't ease off in the lead. Computer riders already come from all characters, so there was no restriction to lift. |
| Cheats | Unlimited boost and uncapped speed | For players only. These and the two settings above change how a race goes, so they are kept with the recording's update rates and change on its seconds (`port_rule_...` in `ps2/tick.h`): a replay of a race that turned them on and off is exact at 60 and 120. Loading a saved replay with them hasn't been tried. |
| Settings | SSX Tricky's own option menus give way to the launcher's | Options opens the launcher's menu, in the front end and in a race's pause menu (`port/include/ps2/options.h`, `port/game/options_native.cpp`). Saving, loading and the credits, and a race's brightness and song, are rows on that menu. The game's own volumes stay as it starts with them. |
| Rendering | Render distance, terrain detail and rider detail settings | As SSX 3's (`port_render_distance`, `port_terrain_detail` and `port_rider_lod` in `ps2/tick.h`). What the riders do is the same at all of them: compared for 50 seconds of a race. |
| Launcher | Launcher style: menu sounds and music | `games/tricky/src/style_sounds.cpp`, importer version 9. The music is the 27 seconds the game's menus repeat, as loud as there. |
| Rendering | Riders moved and lit on the graphics card, with shine | Moved, lit, faces and shine (`graphics_char.cpp`). |
| Settings | Show times with milliseconds | Not needed: unlike SSX 3's, the game's own clock and results have hundredths. |
| HUD | Tricky meter and fakie icon higher | 16 of 480 up in a single player's view; the original has them close to the bottom edge. Asked for by the project owner. |
| Controls | Keyboard, and vibration for each player | Settings > Controls > SSX Tricky. The keyboard did nothing in the game before. Vibration hasn't been tried with a controller. |
| Settings | The launcher's music, effects and voice volumes | They had no effect. Now they go on top of the volumes in the game's own sound menu; recorded with each at 0. |
| Cheats | The game's own cheat codes in F1 > Cheats | Unlock everything, full rider attributes, the Mallora board and Mix Master Mike. |
| Launcher | Lobby pictures for riders and courses | `art/characters/`, `art/courses/`. |
| Replays | Saved replays load | They were 264 bytes too long for their file (the roster before them is bigger here) and came up as "Broken data". They also bring the update rates they were recorded at. |
| Frame rate | Races at 60 to 240 updates a second, and Unlimited drawing | The helpers of `ps2/tick.h` (as SSX 3's, plus `tickDivisor`), `port/game/tick.cpp`: riders, cameras, objects, effects and particles at the chosen rate; race times, computer riders' decisions, scripts, HUD, menus and sound in 60ths; menus outside a race always at 60. The rate can change during a race (F1), and a replay changes it where the race did. At 60 a race is exactly what it was before; over 36 races of computer riders at 60, 120 and 240 the speed is within 1%. Replays of a whole race match it to the last bit at 60, 120 and 144. |
| Sound | Hardware and IOP reverb | Nothing to do: in the player's executable the only call that sets an effect up is SNDSYS_restore's, at the start, with no effect and level 0. The original has no reverb to play. |
| Rendering | Objects culled at the sides of wide pictures | The game first lists the course's 10000-unit squares near the camera, a block sized for a 4:3 view, so on a wide picture whole squares of the far course were missing at the sides (in the front end too). The squares in view outside the block are now listed as well. Counted by testing everything on a course against the picture: up to 4600 of 11000 frames had something missing before, none after, on four courses at 16:9, 21:9 and 32:9. The lists this fills no longer run past their ends. |
| Rendering | Smaller levels of the world's textures | The original has a smaller level for each of them, blended in with distance; they were never used, so the crowd and far ground shimmered. Now used where a texture came with one. |
| Rendering | Light map edges | A patch's part is always 8 texels of a 128 page, which the original reads corner to corner with its sampling kept inside; ours has the same value at every edge, and is at most half a texel off in between. No seams seen on Garibaldi or course 3. |
| Rendering | Terrain brightness against the original | The patch program in the player's executable gives every point 128 (1.0), and the light map pass is (texture - light map) * its alpha: the same sum as ours. |
| Rendering | Trails behind the board | Compared with the game's code: a dark edge (the frame times 1 - alpha) and a lit one (times 1 + alpha), clamped, drawn with the same blends, colours and coordinates. Not held against a picture of the original. |
| Rendering | Falling snow and particles against the original | Checked against the game's own programs in the player's executable (VU1 programs 6 and 7). The snow lay a whole box to one side, which left few flakes near the camera; its size came from the wrong random value; and near particles were held to 64 pixels, which the original doesn't do: it leaves out those whose middle is out of view. All three now as there. Snow falls only by the game's chance. |
| Race | The race's results and what comes after | Walked through in the game: the podium, records and typing a name, restart, replay (it plays), next event and next course (which loads), Setup Character, and Quit with a save to the memory card, back to the title. All worked. Next Venue lists Pipedream and Untracked too with Unrestrict tracks on. `--game-option=test_finish=<seconds>` ends a test run's races early to get there. |
| Rendering | Sharper fonts | The game's own letters, made 4 times as large with sharp edges as a font loads (`port/game/font_letters.cpp`); their measures and places stay the same, and nothing is written to the install. Settings > Games > SSX Tricky > Sharpen fonts (on at first) switches between them and the disc's at once. Checked in the menus and a race, at 4:3 and 16:9. |
| Rendering | The screens in venue select | They play already: the `.SSS` clips through `cVideoStreamMan`, seen moving on Garibaldi, Pipedream and Untracked. |
| Events | Pipedream and Untracked in race and showoff events | With Settings > Games > SSX Tricky > Unrestrict tracks on (off at first, as in the game; it works at once), single races, showoffs and timed races offer both once they are unlocked, which works as in the game (a medal on the last course), or with its unlock code. Races with six riders finish on both. Pipedream had its showoff already; Untracked had none (its time was 0), so it got 7 minutes, medals at 200000, 140000 and 100000 after its own table of records, and race records that can be beaten (new saves only). It has no snow crystals and no countdown, as before. Running out of time leaves no points, which is the game's rule everywhere. Not ridden by hand yet; the limits may need tuning. |
| Rendering | Fog, banners, bent fences, lines | Fog is clouds of soft sprites from the course's own places (none of them are depth fog); checked by marking them: they stand where the course has them, mostly in tunnels and behind the start. Banners and flags that move, and fences bending after a hit (`cPS2GridMesh`), were missing altogether. Lines (`cLineBuilder`) are drawn too, but no test run has come across one yet. |
| Rendering | Shadows on models; models' texture matrices | Nothing to do: in the original only the ground's patches take shadows (`QueueProjectiveTexture`), and what was taken for texture matrices is the light rig. Scrolling textures (`uvOffset`) already worked. |
| Rendering | Riders' faces and shine | The rest of the character program, read from the player's executable: a face's keys move its vertices by their weights, on the graphics card, and boards and other shiny parts get the program's second pass with the course's environment pictures. Seen in character select (Eddie's face, the turning board) and in races. |
| Rendering | Riders' shadows exploding on the ground | A shadow is drawn into a small picture that is laid on the ground clamped, so whatever touched its edge ran on across the snow as a dark streak (Eddie's hair, mostly). The original kept a texel empty all round (`AddClearPacket`'s scissor); the port does now too. On steep walls a shadow is still long, as the light comes from straight above. |
| Rendering | Title screen on wide pictures | The picture is four textured squares on two doors. It already filled 16:9; at wider shapes the outer part of each square is drawn again beside it, mirrored and as wide as needed (`extend_title_picture`, `port/game/graphics_model.cpp`), in the doors' own plane, so it opens with them. Checked at 4:3 (unchanged), 21:9 and 32:9. |
| Settings | Skip intro videos | Settings > Games > SSX Tricky, whose options are `games/tricky/src/options.cpp`; test runs pass `--game-option=skip_intros=true`. Checked on and off. |
| Rendering | Films | The film player's own code (`video/ps2videoplayer.cpp`) over a copy of SSX 3's MPEG-2 decoder (`port/game/mpeg_video.cpp`), shown by `show_film_picture` in the middle 4:3 of a wide picture and paced by the game's clock. EA's logo and the introduction play through with their sound (2085 pictures in 69.5 s, as long as at 29.97 a second) and Start skips the introduction. The riders' and DVD content films use the same player and weren't watched. |
| Race | A rare crash while loading | `cBlockMan::init` set its size before its start, and the loading screen, drawn on another thread, freed a buffer in between: `operator delete` took it for one of the pool's. The size is now set last and cleared first. |
| Testing | `test_course=<n>` and `test_speed=<n>` | `--game-option`s for test runs: a race on any course, and the game up to 16 times as fast (vsync off in the scratch settings; 6 gets a whole race into a minute and a half). |
| Testing | `test_seed=<n>`, `frame_rate=<n>` and `uncapped=true` | `--game-option`s: a race's random numbers, its update rate over the setting, and Unlimited drawing. With `test_seed` the log says every 10 seconds where the riders are and how they have ridden ("race check", "race ride"), and how far a replay is from the race. |
| Race | The hard crash a few minutes into a race | `main/game.cpp` declared a stand-in `cParticleMan` of the PS2's size (0xB60), and `new` there took that size, smaller than the class natively; the particle pool allocated next overlapped the manager's last fields, so once enough hand particles (the trick boost's stars) were alive they wrote over its free list and `allocParticle` read 0xFFFF... It now includes the real header. Three runs of 30,000 frames finish the race without a crash; the slots' indexes are also checked now, as retail passes -1 back in when they are full. |
| Sound | Music | The music is EA-XA ADPCM, whose decoder (`SNDI_decodexa`, `snd/mix/supxaf.cpp`) was still a silent stub, so it played as nothing; what was heard fading out was speech (MicroTalk). Now written from the game's asm, as are the mixer's last two stubs, the nearest-sample resampler and the reverb's delay lines (SSX 3's newer, float mixer has no asm there to follow). Menus and a race have sound throughout. |
| Launcher | A launcher style after the game's front end | Dark like its dimmed menus, metal grey bars with the slotted top bar, gold for what is chosen, the loading screens' globe and world map behind the logo, the frame's gold and white swooshes, and its bold italic title font enlarged four times at install (`common::EnlargeFont`) so it stays sharp. `games/tricky/src/importer.cpp`, importer version 7. |
| Rendering | Fades, loading screens, hints and the pause menu fill wide pictures | Plain rectangles across the whole screen reach the sides (`c2DRender::drawRect`); in whole-screen overlays and loading screens, rectangles that touch a side of the 640-wide screen have their outer column stretched to the picture's edge (`port_ui_stretch_edges`); text is not stretched. The HUD keeps its own anchoring. |
| Rendering | Menus fill wide pictures | Every screen made by `cFE3DState::createFrame` (character, event, difficulty and venue select, options): its halves and their contents are anchored to the sides (`port_ui_anchor`, `ui/uidef.h`), drawn moved out by the live margin, with each half's inner column stretched into the room between them (`cPortFrameFiller`); full-width dialogs are drawn the same way (`cFE3DDialog::drawBox`). Centred menus stay. Checked at 4:3, 16:9 and 21:9. |
| Rendering | Race HUD at the sides of wide pictures | `portHUDEntry` (`ui/hudoverlay.cpp`) moves the single view's top-level side elements out by the frame's margin (`port_ui_margin`), as SSX 3's `portHUDOffset`; offsets from a parent, centred elements and split screen stay. Checked at 4:3 (unchanged), 16:9, 21:9 and 4K. |
| Sound | Native sound | `port/game/sound_platform.cpp` is Tricky's driver (`snd/ps2/snddrv.cpp`, left out) with SSX 3's port's voices and output (`sound_voices.cpp`, `sound_output.cpp`) in place of the IOP. Sound effects, speech and music reach the host. EA's music timer (`PATHI_servicetimer`) runs as a sync task on the game thread (`sound/musicsys.cpp`): its lock only works when one thread pre-empts the other. Test runs need `audio.mute_in_background = false` in the scratch settings, or a hidden window hears nothing. |
| Rendering | Seams between the terrain's levels of detail | A mixed patch is drawn at its finest grid with each coarser edge fitted to the neighbour's points, as SSX 3's port (`portStitchPatchEdges`); at the start gate the cracks went from 59 pixels to 1. |
| Rendering | Widescreen 3D view, and nothing culled at its sides | The frame is the screen widened to the display's shape (`display_aspect`), the projection unchanged, and the box clip's side planes move out with it (`gVu0ClipWiden` in `math/vu0micro.h`), as SSX 3's port. The objects culled at the sides were the 4:3 picture stretched. |
| Rendering | Riders' shadows | The shadow model is drawn into its locked texture (a host render target) by `cPlayerShadow`'s own projection, and laid on the patches by the second pass of `drawQueued`. `CalculateShadowProjection` left the light's axes unset for a rider on flat ground (the decomp's `else`); the shadow model's vertices are V4-32, as SSX 3's. |
| Rendering | Particles | `RenderParticleEmitter`, as SSX 3's port works out its programs (Tricky's emitter is the same less the size change). |
| Race | Through venue select into a race on Garibaldi | The crash past difficulty select was the film screen's material block, read as course data with native pointers; then course models' textures, the course's sound file, the rider's light vectors (alignment), the camera file's records and a replay offset. |
| Front end | Boots through the title to character select | Sound sizes, `tARGB` alignment and the riders' unlock bits fixed on the way. |
