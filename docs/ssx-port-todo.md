# SSX (2000) port: shared to-do list

A working list for the project owner and the agent: what is left to bring SSX (2000) up in the launcher, natively from
its decomp (ADR 0009, [plans/ssx-port.md](plans/ssx-port.md)), and where each item stands. Open work is at the top. Once
an item is done it moves to "Waiting for an in-game check", and once checked in the game it moves to "Done" at the
bottom. The others' lists: [SSX Tricky](tricky-port-todo.md), [SSX 3](ssx3-port-todo.md).

## Open

### Getting into a race

| Area | Item | Status | Notes |
| --- | --- | --- | --- |
| Race | Showoffs, practice, lessons, the world circuit and two players | open | Only single races have been ridden. |
| Race | Replays | open | They are recorded; none has been watched. |
| Code | What counts on the PS2's sizes | open | Places that find something by its distance on the PS2, or step through records of its size: pointers take twice the room here, and bit fields after a byte more. All the stand-in records and steps have been gone through; left is the speakers' angles for sound. |

### Rendering

| Area | Item | Status | Notes |
| --- | --- | --- | --- |
| Rendering | Fades to black | open | Screens cut instead: the picture's alpha isn't used yet. |
| Rendering | The race's menus in wide pictures | next | The start list, the results and the records are a 4:3 panel in the middle. |
| Rendering | The HUD in wide pictures | open | It stands where it does at 4:3, away from the sides. |
| Rendering | The last picture dissolving into the next | open | At some camera cuts, as in Tricky. |
| Rendering | The rider on character select | open | The panel stays empty; to find out whether they load late or not at all. |
| Rendering | Sharper fonts | open | As Tricky's. |

### Sound

| Area | Item | Status | Notes |
| --- | --- | --- | --- |
| Sound | The launcher's volumes | open | The music, effects and voice volumes don't reach this game yet. |
| Sound | Sounds of a race | open | Films, menus and music play. The riding, the crowd, the announcer and what riders say haven't been listened to. |

### Improvements and new features

| Area | Item | Status | Notes |
| --- | --- | --- | --- |
| Boot | About 11 seconds from Play to the first film | open | The reason hasn't been looked for. |
| Boot | Skip the intro films | open | An option, as the others have. |
| Memory card | Saving and loading | open | Untested, on the shared cards. |
| Options | The game's options in the launcher | open | Only Bright menus so far. Where the game's menu says Options, the launcher's settings should open. |
| Controls | Playing with a keyboard | open | Keys for every input, as in Tricky. |
| Controls | Button pictures | open | The player's choice of prompts in the game's menus and HUD. |
| Performance | Frame rate | open | Races at 60 to 240 and Unlimited; the game counts on 60 for now. |

### Testing and tools

| Area | Item | Status | Notes |
| --- | --- | --- | --- |
| Testing | Long runs | open | Five short races in a row and leaving and playing again work; memory has not been watched. |
| Testing | Android | open | Not built with the new drawing yet. |
| Decomp | Findings for the decomp's session | open | Wrong types and names found while porting, to be sent. |
| Decomp | Its licence | waiting for the owner | The repository has no licence file. |

## Later

| Area | Item | Status | Notes |
| --- | --- | --- | --- |
| Project | A session of its own for this port | agreed | Once it somewhat works (the owner, 2026-12-26). |
| Online | SSX (2000) in SSX Online | open | After the game itself. |

## Waiting for an in-game check

Fixed after the owner's first try of it (2026-12-27); not in a release build yet.

| Area | Item | Notes |
| --- | --- | --- |
| Films | Glitches in the picture | 16 bytes of each piece of film were left out. Pictures now match another decoder's. |
| Sound | No sound at all | The volumes were read from the wrong place. |
| Launcher | A launcher style after the menus | The spheres, chrome-edged panels, course badges, lettering, menu sounds and music, all made from the disc. |
| Launcher | The logo was half as bright as it should be | Its colours stop at half on the console. |
| Menus | The backdrop and panels end inside a wide picture | The backdrop is drawn larger and the panels reach the side; the camera and buttons stay. |
| Menus | The flash covered only 4:3 | It covers the whole picture. |
| Race | The loading screen crashed | Several causes, the last of them the tips: some pointed nowhere, so it depended on the tip. The game's memory is the system's own allocator now. |
| Rendering | The course: snow with its light, models, crowd | Drawn natively, as meshes that stay on the graphics card. |
| Rendering | The riders and their shadows | Turned into plain meshes once, when they are loaded. The shadows haven't been looked at closely. |
| Rendering | Trails, spray, falling snow, the lights' halos | Halos fade when hidden; the original made one of their three squares smaller instead. |
| Rendering | Loading screens in wide pictures | The picture is stretched across, as the owner asked. |
| Race | A race from the gate to the records, and on to the next | Tried by a stand-in that only pushes forward. It has reached the finish on Snowdream; the other seven courses load and ran for their first half minute or so. |
| Controls | Tricks | The buttons for them were read wrongly; not tried by hand yet. |

## Done

| Area | Item | Notes |
| --- | --- | --- |
| Menus | As dim as the original's, brighter as an option | Settings > Games > Bright menus. |
