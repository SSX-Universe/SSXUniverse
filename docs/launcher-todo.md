# Launcher: shared to-do list

A working list for the project owner and the agent, like those for [the SSX 3 port](ssx3-port-todo.md), [the SSX Tricky port](tricky-port-todo.md) and
[SSX Online](online-todo.md), for what belongs to the launcher itself. Open work is at the top. Once an item is done it
moves to "Waiting for a check", and once the owner has checked it, to "Done".

## Open

### Bugs

| Item | Status | Notes |
| --- | --- | --- |
| Menu controls with a controller | needs details | Reported as not right. Which screen and which controller isn't known yet, nor what it does instead. |
| Memory cards: no copy and delete animations | open | Reported by the owner. On the PS2 a save's icon plays its animation for copying or deleting while it is asked about. Here the icon only turns: the first shape of the usual icon is all that is read (`games/common/ps2_save.h`). To do: read the icon's animation, and the icons that icon.sys names for copying and deleting, and play them on those screens (`launcher/src/memory_card_screen.cpp`). |
| Memory cards: no way back by touch | open | Reported by the owner. The screen with the saves is left only with a controller's or keyboard's Back: the marks at the bottom right are drawn, not pressed. To do: make "Back" there something to tap (a mouse needs it as well), and see that everything else on the screen works by touch. |
| SSX Online without an installed game | open | Nothing may go wrong when no SSX 3 disc or image has been installed, or its files have gone since: say what is missing before an event or a party starts, also to somebody who joins without the host's game. The "No games installed" popup is on [the SSX Online list](online-todo.md). |

### Improvements and new features

| Item | Status | Notes |
| --- | --- | --- |
| Install SSX, SSX Tricky and SSX On Tour (PS2) | in progress | Asked for by the owner. NTSC-U of each installs from an ISO or a disc (`games/ssx`, `games/tricky`, `games/ontour`, serials read from the owner's discs), with logos and a first launcher style cut from the disc; the styles' colours are by eye. Still to do: other NTSC versions (Greatest Hits, Japan), On Tour's logo placed from the screen's own layout (`pressstart.geo`) instead of by eye, menu sounds, music and fonts in their styles. The games stay hidden until U is pressed, as nothing plays them yet. |
| Memory cards: saves between the PC port and a real PS2 | open | Asked for by the owner. Export a port's save to what a PS2 can read (a memory card image or a save file that PS2 tools copy onto a card) and import one made on a PS2 into the port's card folder. Which file kinds (such as .psu, .max or a whole .ps2 card image) is still to be decided. The save's own data stays as the game wrote it; only how it is packed changes. |
| Launcher style that matches the last launched game | open | Asked for by the owner: a choice in Settings > Display > Launcher style with which the launcher takes the look of the game that was launched last, and keeps it at the next start. A game that has no style, or is no longer installed, gives the default look. Still to be decided: whether SSX Online counts, and then as which game. |
| Setting to show the version | open | Asked for by the owner: a toggle (Graphics or Display) for the version and commit in the bottom right corner (`DrawVersion`, `app/src/main.cpp`), in the launcher and over a game. `--label` runs still show it, so screenshots for checking keep saying what built them. |
| F12 for a screenshot | open | Saves what is on the screen as a picture, in a folder that is easy to find, and says so. |
| Custom control bindings | open | SSX 3's keys can be changed (Settings > Controls has a tab for each game with controls to set). Left: a controller's buttons, and SSX Online's keys. |
| Settings for SSX Online | open | Options of its own for each game played there, such as units or the race display. They stay apart from that game's normal options, which never reach SSX Online. |
| Touch screen controls | open | Buttons and a stick drawn on the screen for games and SSX Online, and menus that work by touch. Needed for Android support later. |

## Waiting for a check

| Item | Notes |
| --- | --- |
| Memory card manager | The card button right of Discord on the main screen (`--memory-cards` opens it). The PS2's two cards, shared by every PS2 game as on the console (`<saves>/PS2 Memory Cards`; SSX 3's older saves are moved there at start-up). It looks like the PS2's browser: the grey room, the card and the room left on the drive it is kept on (in KB, with commas) top left, the chosen save's name in yellow top right, the saves' own 3D icons (drawn with depth) standing free with a glow behind the chosen one, which turns, and the pad's marks bottom right. An opened save fills the room with its icon.sys colours, with Copy to the other card (asks before replacing) and Delete (asks first, Cancel focused). Seen in screenshots with copies of the owner's SSX 3 saves; copying and deleting tested on made-up saves; SSX 3 ran on the shared card. The icons don't play their PS2 animations (only the first shape is used), and nothing stops a copy while a game runs. |
| F11 for full screen | In the launcher, in a game and in SSX Online: windowed to borderless full screen and back, saved as Display > Window mode. Not yet pressed on a real window by the agent (runs are hidden). |
| Launcher styles as XML, and custom styles | Asked for by the owner. A style is a `style.xml` with its pictures, letters and sounds beside it, written by the games' importers or put by the player in `Styles` in the user data folder; Settings > Display lists both. What it leaves out comes from the default look, a damaged one is logged and left out, and changes show while the launcher runs. Read by our own small XML reader (`engine/core/include/ssx/core/xml.h`), so there is no new dependency. The format is in `docs/launcher-styles.md`. Not decided: how mods bring styles (ADR 0004). |
| SSX Tricky style like its loading screen | Asked for by the owner. Yellow ground, hexagons, black strips, world map and riders, placed by the numbers in the game's own drawing code and compared with a screenshot of the running game. |
| Not affiliated with EA | Asked for by the owner: a notice at the bottom of the main screen. |
| Controller popup | A notice at the top of the picture, in the launcher's style, when a controller is connected or disconnected, with its name; up to four at once, each for 3 seconds. In the launcher, over a game and in SSX Online. Controllers there at start-up get none. Seen in screenshots in both styles (`--keys=pad-added`); not with a real controller plugged in. |

## Done

| Item | Notes |
| --- | --- |
| SSX 3 style's snowflakes | They now go as in the game's own menus (its `snowanim` layout): from past the left edge to past the right, each in 1.5 to 5.25 seconds, straight or on a curve, spinning and turning edge-on, across the whole picture on a wide screen too. A style asks for this with two more numbers on its `snow` line. Checked by the owner. |
| Mute launcher background music | Settings > Audio. Stops the music behind the launcher's own screens; its menu sounds and the games' music stay. Checked by the owner. |
