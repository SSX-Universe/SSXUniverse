# SSX (2000) port: shared to-do list

A working list for the project owner and the agent: what is left to bring SSX (2000) up in the launcher, natively from
its decomp (ADR 0009, [plans/ssx-port.md](plans/ssx-port.md)), and where each item stands. Open work is at the top. Once
an item is done it moves to "Waiting for an in-game check", and once checked in the game it is taken out: what
was done, and how, is in the commits. The others' lists: [SSX Tricky](tricky-port-todo.md), [SSX 3](ssx3-port-todo.md).

## Open

### Found by the owner playing it (2026-12-27)

| Area | Item | Status | Notes |
| --- | --- | --- | --- |

### Getting into a race

| Area | Item | Status | Notes |
| --- | --- | --- | --- |
| Race | A lesson's end, a showoff heat of the circuit, the unlocked and medal screens | open | Not reached yet in a test run. |
| Code | What counts on the PS2's sizes | open | Places that find something by its distance on the PS2, or step through records of its size: pointers take twice the room here, and bit fields after a byte more. All the stand-in records and steps have been gone through; left is the speakers' angles for sound. |

### Rendering

| Area | Item | Status | Notes |
| --- | --- | --- | --- |
| Rendering | Texture filtering crashes the game on somebody's computer | needs their log | Told by the owner (2026-12-31). Not seen here: races at 16x, and switched five times during one, on Vulkan and Direct3D 12 with the drivers' checks on. A card that refuses such a sampler gets the plain kind now, instead of a crash; whether that was it isn't known. To be asked for: the graphics card, the Graphics API in use, and the log (Settings > Launcher > Debug log). |
| Rendering | The black header of "Save Replay" stops at the 4:3 edge | open | In wide pictures. |

### Improvements and new features

From SSX 3's and SSX Tricky's lists and settings, gone through on 2026-12-27; each to be done the way theirs was, on for
what they have on.

| Area | Item | Status | Notes |
| --- | --- | --- | --- |
| Settings | Any song in any event | open | Asked for by the owner. As SSX 3's setting of that name (no music restrictions): every song can play in any kind of event and on any course, where the game keeps some to certain ones; how it picks them is still to be looked up. |
| Settings | Rider shadows on objects | open | As SSX 3's; the original has them on the snow only. |
| Cheats | More cheats and test tools | open | As SSX 3's: rider sizes, freezing riders, quick recovery, no reset, saved places, another course's sky, hiding the HUD, the sky or the trails. |
| Improvements | Photo mode | open | As SSX 3's, from the in-game menu. |
| Saving | Auto saving | open | When it saves is to be agreed, for all three games. |
| Controls | Vibration strength | open | Asked for in SSX 3; the same for all games. |
| Settings | Weather | open | As SSX 3's. This game has falling snow itself (`visualfx/snowfall.cpp`), but no rain, hail or wind. |
| Mods | Run from unpacked files, without BIG archives | open | As SSX 3's installs. |

### Testing and tools

| Area | Item | Status | Notes |
| --- | --- | --- | --- |
| Menus | Two players can crash the menus | open | Seen twice in 18 test runs with `test_players=2` (2026-12-31), before and after that day's changes alike, never with one player: about 11 seconds in, a screen is opened that has no list of entries yet (`cFE3DScreen::getEntryIndex` from `activate`, `fe/fe3dscreen.cpp`). |
| Testing | Seeded races with a crowd | open | With 6 riders a seeded race comes out the same every time. With 64 the same options gave four different races in six runs of one build, so don't compare such runs by their "race check" lines before the cause is found. |
| Testing | Long runs | open | In five minutes the launcher and the menus stay level, and so do 61 short races in a row (303 MB). Within one long race memory climbs by about 0.3 MB a second (231 to 390 MB in five minutes) and is used again by the next race; mostly the pieces of the course sent to the graphics card (23,000 of them and still rising when the count was stopped), which `sweep_patches` keeps for 20000 frames. To do: see whether it levels off over a whole course, and let go of what lies behind sooner. |
| Testing | Android | open | Not built with the new drawing yet. |
| Decomp | Findings for the decomp's session | open | To be sent: the names of a rail piece's two flags are swapped (`isFirst` and `isLast` in `object/spline3d.h`; found by SSX Online, only the names are wrong); two start-up functions that nothing calls (`initBoardObjectValues`, `resetPulseColour`); `gOverlayPictures` really has 146 entries. |

## Later

| Area | Item | Status | Notes |
| --- | --- | --- | --- |
| Project | A session of its own for this port | agreed | Once it somewhat works (the owner, 2026-12-26). |
| Online | SSX (2000) in SSX Online | open | After the game itself. |

## Waiting for an in-game check

Fixed after the owner's first try of it (2026-12-27); not in a release build yet.

| Area | Item | Notes |
| --- | --- | --- |
| Rendering | Fences came apart when ridden into | The 40 bent copies that fences and flags share were drawn in the shape they first had, so a hit panel took another one's shape and place. They are read again for each picture now, and a hit at full force no longer flips the middle to the far side. |
| Race | Restart in World Circuit | Asked for by a player. It is in the pause menu there too, and starts the same heat again: same riders, same boost at the start. So does Restart after a lost heat or the final, which went back to the quarter final. Tried in the quarter and semi final of a race; not in a showoff. |
| Rendering | Things behind fences, nets and glass showed on top of them | See-through models are drawn in two halves, and the solid one came last. It comes first now, and spray, sparks and falling snow are sorted in by distance. |
| Memory card | Saving crashed the game | Closing the save, load or replay screen did: its memory was given back to the wrong allocator. |
| Rendering | Halos stopped at the 4:3 edge | What lay beside a 4:3 picture was left out; that goes for the lights' halos, and for sprites and moving things near the sides. |
| Films | Glitches in the picture | 16 bytes of each piece of film were left out. Pictures now match another decoder's. |
| Sound | No sound at all | The volumes were read from the wrong place. |
| Menus | The backdrop and panels end inside a wide picture | The backdrop is drawn larger and the panels reach the side; the camera and buttons stay. |
| Menus | The flash covered only 4:3 | It covers the whole picture. |
| Race | The loading screen crashed | Several causes, the last of them the tips: some pointed nowhere, so it depended on the tip. The game's memory is the system's own allocator now. |
| Rendering | The course: snow with its light, models, crowd | Drawn natively, as meshes that stay on the graphics card. |
| Rendering | The riders and their shadows | Turned into plain meshes once, when they are loaded. The shadows haven't been looked at closely. |
| Rendering | Trails, spray, falling snow, the lights' halos | Particles, snow and halos are held to the original's own programs and code: see the row on the visual effects. |
| Rendering | Loading screens in wide pictures | The picture is stretched across, as the owner asked. |
| Race | A race from the gate to the records, and on to the next | Tried by a stand-in that only pushes forward. It has reached the finish on Snowdream; the other seven courses load and ran for their first half minute or so. |
| Testing | Recordings of a race for SSX Online | `record_ride` and `record_view`, with `quick_race_ai=1` for a race that is the same each time. The same race recorded twice is the same but for the smoothed ground's normal in the first moments, off in its ninth digit. |
| Controls | Tricks | The buttons for them were read wrongly; not tried by hand yet. |
| Menus | The rider on character select | They stand in the panel, also on the other screens that show one. |
| Rendering | Fades to black, and the last picture dissolving into the next | Not compared with the original picture by picture. |
| Race | The HUD in wide pictures | At the sides of the picture; unchanged at 4:3. Split screen hasn't been seen. |
| Race | The race's menus in wide pictures | The start list, results and records are spread over the whole picture. The screens of showoffs and of what is unlocked haven't been seen. |
| Settings | Double HUD and menu brightness | The owner's wish (2026-12-27): all textures of the HUD, the menus and the text at twice their colours, as they stop at half in the files. Settings > Games, off by default, also during a game. Replaces "Brighter menus and text". Only this game needs it (the owner). |
| Sound | The launcher's volumes | Music, effects and voice, also during a game. Recorded one at a time; all at 0 is silent. |
| Settings | The game's options are the launcher's | Launcher (Options before) in the front end and in the pause menu opens the launcher's menu. Riders, HUD display, speed units, replay controls, control layouts and vibration are there; only saving, loading, the credits, the brightness and the choice of song are still the game's own pages (rows on the in-game menu). Of these, the control layouts, vibration, replay controls haven't been tried. |
| Controls | Playing with a keyboard | Keys for every input, on Settings > Controls. One key tried in the menus, no race ridden with them. |
| Boot | Skip the intro films | An option. |
| Films | Pictures left out | A film that falls behind shows some of its late pictures instead of standing still. |
| Race | Showoffs, freeride, lessons, the world circuit and two players | Each started and ridden by the stand-in; the circuit went on from heat to heat, and races can be restarted. Freeride only since the decomp's newer names: what was tried as freeride before was an unused timed race. |
| Race | Replays | Watched after a race, saved to a card, loaded and played again. They end where the race did, at each frame rate, and keep the rate they were ridden at. |
| Sound | The sounds of a race | Heard only as recordings: riding, crowd, announcer and riders all play. How they sound beside the original hasn't been compared. |
| Boot | The first film comes 7 seconds earlier | Each big file was waited for in small pieces. |
| Memory card | Saving and loading | Games and replays, on the cards all PS2 games share. |
| Controls | Button pictures | The player's choice of prompts, in the menus, the message boxes and the replay's panel. |
| Performance | Drawing takes less time | 15 to 20% more pictures a second with 6 riders, 35% with 64, and the same pictures to the last pixel. Draws of the same state go to the host as one, what is out of view or wholly see-through isn't sent, and what was worked out for the draw before is used again. With Frame rate on Unlimited the log also says what of a frame took how long ("of a frame, in ms"). |
| Performance | Frame rate | Races update 60 to 240 times a second and Unlimited draws as fast as it can (1200 to 2200 pictures a second at 1080p here with 6 riders, about 700 with 64); the menus stay at 60. At 60 a race is the same as before to the last bit; at others, speeds, jumps and falls come out alike. The rate can be changed during a race. How it feels, and spray and camera in motion, needs a person. |
| Launcher | A launcher style after the menus | The spheres, chrome-edged panels, course badges, lettering, menu sounds and music, all made from the disc. |
| Launcher | The logo was half as bright as it should be | Its colours stop at half on the console. |
| Launcher | The style's sound for pressing a button | It was the one of a screen sliding in (importer version 4). |
| Sound | Crackling audio | Music and speech lost a sample at the end of every piece the MicroTalk decoder made (432 samples, some 100 times a second): the decoder and its owner disagreed by four bytes on where the samples are. |
| Rendering | Characters broken when they first appear | In the menus a character that had just been loaded was drawn before its first pose was worked out, several times over on a fast display. |
| Rendering | Characters and riders drawn by the graphics card | They already were, in the menus as well as in races, and their shadows too: their meshes stay with the host and only the bones and the light go over each frame (`graphics_char.cpp`). Nothing works out their vertices on the CPU. |
| Rendering | The menus' background and its ghosting | The background flies towards the camera as two copies, the nearer one fading out over the other. We drew it solid, as our model drawing left out how see-through the menus want a thing; whatever else a menu dims or fades follows from the same thing. |
| Menus | Options is now Launcher | In every menu and in the pause menu, and it opens the launcher's menu at once. What the launcher doesn't have is a row there: "Save, load and credits" in the menus, "Brightness and song" in a race. |
| Settings | The brightness bar | Its fill was a little higher than its frame, which showed as a red and white line below it. The slanted shape is the game's own. Tell if something else was meant. |
| Race | The demo crashed on some courses | Left alone, the menus start a race of computer riders. Something that keeps ahead of the player (Tokyo's course has one) looked for a player who isn't there. |
| Graphics | The visual effects, held to the original | Every effect was compared with the PS2's own programs and code. Put right: a particle's trail fades along its length and shortens instead of vanishing at once, falling snow is spread as it was, lights' halos fade by the PS2's own share of what is in view, their turned square and the sun's glare get smaller instead of fainter as they are hidden, and glows can be brighter than full (the trails from the hands). There is no recording of a console to compare pictures with. |
| Graphics | A boost's blur at every frame rate | The last picture shows through for as long as on the PS2; above 60 pictures a second it was gone too soon to be seen. The same goes for the camera's dissolves. The trails from the hands and the boost's sound were right. |
| Decomp | The decomp's newer version, with its new names | We build from 3f194f84, the last one for now: its 25 commits after 868c23c9 change nothing in how the game plays, only how 14 functions are written so that they match. It is under GPL-3.0 now. In 868c23c9 before it: Riding is the same as before; what changed: a rider alone on the course no longer looks back at riders who aren't there, and the two grabs that were swapped are right. A replay's pieces of 1 KB or more could be read four bytes off; they no longer are. |
| Settings | Fonts | Original, Scaled or Vectorized (at first), in the menus and in races. The tiny SMLFONT stays Scaled, and the pictures with writing on them stay as they are. |
| Settings | Rider detail, terrain detail | High by default: riders at their full detail from any distance, and finer snow; Original is the game's. |
| Settings | Render distance | Original by default, or 2, 4 or 8 times as far. |
| Settings | Racer difficulty | Easy, medium or hard in any event, with the game's own numbers for them. Original leaves it to the event. Can change during a race. |
| Settings | Race riders up to 128 | 12, 32, 64 or 128 in a single race, as SSX 3 has; 6 plays as before. The player starts at the gate and the riders past the sixth in rows down the hill. Riders come again in other outfits, a crowd's sounds and snow are turned down, and the results list the first six with the player's own place. A replay can be watched but not saved. 128 ran at 84 to 114 frames a second here, uncapped. |
| Settings | Racers catch up and wait | On, as the original. Off, computer riders keep their own pace. The player's own small push while a rival is ahead stays as it is. |
| Settings | Mirror mode | The course, the steering and the stereo sound, not the HUD, and not in lessons. In the starting gate forward and back stay as they are (they were swapped). The sound has not been listened to. |
| Cheats | The game's own codes in F1 > Cheats | Unlock everything, full rider attributes, the hidden board, Running man (the owner's name for it) and all loading tips. They count from the next menu or event. |
| Cheats | Unlimited boost, uncapped speed | For players only. Kept with replays, as are the two settings for the computer riders; a replay goes exactly as the race did. |
