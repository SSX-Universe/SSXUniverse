# SSX (2000) port: shared to-do list

A working list for the project owner and the agent: what is left to bring SSX (2000) up in the launcher, natively from
its decomp (ADR 0009, [plans/ssx-port.md](plans/ssx-port.md)), and where each item stands. Open work is at the top. Once
an item is done it moves to "Waiting for an in-game check", and once checked in the game it moves to "Done" at the
bottom. The others' lists: [SSX Tricky](tricky-port-todo.md), [SSX 3](ssx3-port-todo.md).

## Open

### Getting into a race

| Area | Item | Status | Notes |
| --- | --- | --- | --- |
| Race | Ride a first race to the finish | next | The first course loads, its fly-over plays and the riders stand at the gate. The countdown, the riding, the HUD, the finish and what comes after it have not been seen yet. |
| Race | The other courses, showoffs, practice, lessons, the world circuit and two players | open | Only Snowdream has been loaded. |
| Race | Replays | open | They are recorded; none has been watched. |
| Code | PS2 byte offsets still in the code | open | Places that find a rider's or a camera's values by their distance on the PS2, which is another one here. Each found so far crashed or did nothing (no sound, no course). The ones known are the scripts' view of a rider (`tScriptRider`), the speakers' angles, the finish line's camera and the HUD's score. |

### Rendering

| Area | Item | Status | Notes |
| --- | --- | --- | --- |
| Rendering | Snow spray, particles and falling snow | next | Tricky's drawing can be taken over: the records are the same. |
| Rendering | Light flares and the sun's glare | open | Three squares to a light, with a texture of its own. |
| Rendering | Fades to black | open | Screens cut instead: the picture's alpha isn't used yet. |
| Rendering | The last picture dissolving into the next | open | At some camera cuts, as in Tricky. |
| Rendering | The rider on character select | open | The panel stays empty; to find out whether they load late or not at all. |
| Rendering | The sky | open | It is black above Snowdream; to be compared with the original. |
| Rendering | The HUD and the race's menus in wide pictures | open | The menus, the flash and the loading screen fill 16:9; nothing of a race has been looked at. |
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
| Launcher | A launcher style of its own | open | As SSX 3 and Tricky have. |
| Launcher | The logo is half as bright as it should be | open | As Tricky's was. |

### Testing and tools

| Area | Item | Status | Notes |
| --- | --- | --- | --- |
| Tools | Start straight in a race | open | `quick_race`, as SSX 3's: a test needs 45 seconds of menus to reach the gate now. |
| Testing | Leaving and playing again, long runs | open | Not tried since the game's memory went over to the system's own allocator. |
| Testing | Direct3D 12, Android | open | The new drawing has been seen on Vulkan only. |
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
| Menus | The backdrop and panels end inside a wide picture | The backdrop is drawn larger and the panels reach the side; the camera and buttons stay. |
| Menus | The flash covered only 4:3 | It covers the whole picture. |
| Race | The loading screen crashed | Several causes. The game's memory is the system's own allocator now. |
| Rendering | The course: snow with its light, models, crowd | Drawn natively, as meshes that stay on the graphics card. |
| Rendering | The riders and their shadows | Turned into plain meshes once, when they are loaded. The shadows haven't been looked at closely. |

## Done

| Area | Item | Notes |
| --- | --- | --- |
| Menus | As dim as the original's, brighter as an option | Settings > Games > Bright menus. |
