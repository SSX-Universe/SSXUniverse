# Launcher: shared to-do list

A working list for the project owner and the agent, like those for [the SSX 3 port](ssx3-port-todo.md) and
[SSX Online](online-todo.md), for what belongs to the launcher itself. Open work is at the top. Once an item is done it
moves to "Waiting for a check", and once the owner has checked it, to "Done".

## Open

### Bugs

| Item | Status | Notes |
| --- | --- | --- |
| Menu controls with a controller | needs details | Reported as not right. Which screen and which controller isn't known yet, nor what it does instead. |
| SSX 3 style's snowflakes | open | They don't go across the screen as they should. Compare with the game's own menus, on a wide screen too (`DrawSnow`, `launcher/src/screen_common.cpp`). |
| SSX Online without an installed game | open | Nothing may go wrong when no SSX 3 disc or image has been installed, or its files have gone since: say what is missing before an event or a party starts, also to somebody who joins without the host's game. The "No games installed" popup is on [the SSX Online list](online-todo.md). |

### Improvements and new features

| Item | Status | Notes |
| --- | --- | --- |
| Install SSX, SSX Tricky and SSX On Tour (PS2) | in progress | Asked for by the owner. NTSC-U of each installs from an ISO or a disc (`games/ssx`, `games/tricky`, `games/ontour`, serials read from the owner's discs), with logos and a first launcher style cut from the disc; the styles' colours are by eye. Still to do: other NTSC versions (Greatest Hits, Japan), On Tour's logo placed from the screen's own layout (`pressstart.geo`) instead of by eye, menu sounds, music and fonts in their styles. The games stay hidden until U is pressed, as nothing plays them yet. |
| Memory card manager | open | Asked for by the owner: a screen in the launcher's own style that works like the PS2's memory card screen (the console's browser). It shows each game's saves as on a card, with copy, delete and details, gamepad first. It is the launcher's own screen, drawn through the RHI, and it reads the saves in the saves folder (`--saves` keeps a test run's apart). |
| F11 for full screen | open | In the launcher, in a game and in SSX Online, saved as the setting is. |
| F12 for a screenshot | open | Saves what is on the screen as a picture, in a folder that is easy to find, and says so. |
| Custom control bindings | open | SSX 3's keys can be changed (Settings > Controls has a tab for each game with controls to set). Left: a controller's buttons, and SSX Online's keys. |
| Settings for SSX Online | open | Options of its own for each game played there, such as units or the race display. They stay apart from that game's normal options, which never reach SSX Online. |
| Touch screen controls | open | Buttons and a stick drawn on the screen for games and SSX Online, and menus that work by touch. Needed for Android support later. |
| Controller popup | open | A short message when a controller is connected or disconnected, with its name, in the launcher, in a game and in SSX Online. |

## Waiting for a check

| Item | Notes |
| --- | --- |
| Mute launcher background music | Settings > Audio. Stops the music behind the launcher's own screens; its menu sounds and the games' music stay. Checked in recordings with it on and off. |

## Done

| Item | Notes |
| --- | --- |
