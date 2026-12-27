# Launcher: shared to-do list

A working list for the project owner and the agent, like those for [the SSX 3 port](ssx3-port-todo.md), [the SSX Tricky port](tricky-port-todo.md) and
[SSX Online](online-todo.md), for what belongs to the launcher itself. Open work is at the top. Once an item is done it
moves to "Waiting for a check", and once the owner has checked it, to "Done".

## Open

### Bugs

| Item | Status | Notes |
| --- | --- | --- |
| Menu controls with a controller | needs details | Reported as not right. Which screen and which controller isn't known yet, nor what it does instead. |
| SSX Online without an installed game | open | Nothing may go wrong when no SSX 3 disc or image has been installed, or its files have gone since: say what is missing before an event or a party starts, also to somebody who joins without the host's game. The "No games installed" popup is on [the SSX Online list](online-todo.md). |

### Improvements and new features

| Item | Status | Notes |
| --- | --- | --- |
| Install SSX, SSX Tricky and SSX On Tour (PS2) | in progress | Asked for by the owner. NTSC-U of each installs from an ISO, the BIN/CUE of a CD (SSX (2000) was one) or a disc (`games/ssx`, `games/tricky`, `games/ontour`, serials read from the owner's discs), with logos and a first launcher style cut from the disc; the styles' colours are by eye. Still to do: other NTSC versions (Greatest Hits, Japan), On Tour's logo placed from the screen's own layout (`pressstart.geo`) instead of by eye, menu sounds, music and fonts in their styles. The games stay hidden until U is pressed, as nothing plays them yet. |
| Memory cards: saves between the PC port and a real PS2 | open | Asked for by the owner. Export a port's save to what a PS2 can read (a memory card image or a save file that PS2 tools copy onto a card) and import one made on a PS2 into the port's card folder. Which file kinds (such as .psu, .max or a whole .ps2 card image) is still to be decided. The save's own data stays as the game wrote it; only how it is packed changes. |
| Polish the vectorized fonts | open | Asked for by the owner. The letters traced from the discs' fonts (`games/common/src/letter_trace.cpp`) are clean, but not perfect. Known: #, * and @ are rough in some fonts; in SSX Tricky's menu font the tail of the Q lies mostly inside it, f and t are slightly angular, and the accented letters aren't traced at all (é, ñ, ä: about 10 pixels high); SSX (2000)'s à and ®; the opening quotation marks. The tiny SMLFONT comes out worse than Scaled and is left out. Also to look at: the installers' extra time (3 to 6 seconds a font), and a letter's way of tracing picked by itself instead of by eye. |
| Settings for SSX Online | open | Options of its own for each game played there, such as units or the race display. They stay apart from that game's normal options, which never reach SSX Online. |
| Touch screen controls | open | Buttons and a stick drawn on the screen for games and SSX Online, and menus that work by touch. Needed for Android support later. |

## Waiting for a check

| Item | Notes |
| --- | --- |
| Game resolution matches the display | Asked for by the owner. Settings > Graphics > Game resolution starts on Match display: a game is drawn at the smallest whole multiple of its own size that has all the pixels it is shown in, up to 8x, and follows the window. Settings from before that say 3x, which everybody had at first, become Match display. |
| F12 for a screenshot | Asked for by the owner. Saves what is on the screen, in the launcher, in a game and in SSX Online, as a PNG named after the game and the time, and says so at the top. They go in `Pictures` in the user data folder, with photo mode's; Settings > Launcher > Pictures opens it. Tried with made-up presses only. |
| Custom control bindings for SSX Online | Asked for by the owner. Settings > Controls > SSX Online has Controller buttons and Keys and mouse buttons for each game that is played there, apart from what that game itself is set to. They change at once, and the prompts at the results follow. Start and Escape stay the menu's. Tried with made-up presses only, not with a controller in hand. |
| Vector fonts | Asked for by the owner. While a game installs, its letters are traced from the disc into a real font (installs from before do it by themselves at the next start). Settings > Games > Fonts, and for each game in SSX Online: Original, Scaled or Vectorized, which is how it is at first; it changes at once. The launcher styles' letters are drawn from them as well. |
| The launcher's music changes with its style | Reported by the owner. The songs of the other styles are read ahead on a thread of their own, and one fades over into the next, which goes on from where it was: 0.3 seconds after the press instead of 1.2, without a gap. |
| Settings sorted anew | Asked for by the owner. Games comes first, then Display, Graphics, Audio, Controls and Launcher (its style, scale, music and version). Every row says what it does, a dot marks what was changed, each page resets what is on it after a second press, and the games' pages have the same order and names. New: Graphics > Game resolution. Gone until they do something: Mods, and SSX 3's three options without an effect. |
| Custom controller buttons for the games | Asked for by the owner. Settings > Controls > a game: Control layout is Original, Pro or Custom, for each player, and Controller buttons shows what it does. Changing a button makes it Custom, built on the layout it was. The games' prompts show the moved button. Tried with made-up presses only, not with a controller in hand. |
| Setting to show the version | Asked for by the owner: Settings > Launcher > Show version. `--label` runs still show it. |
| Memory card manager | The card button right of Discord on the main screen (`--memory-cards` opens it). The PS2's two cards, shared by every PS2 game as on the console (`<saves>/PS2 Memory Cards`; SSX 3's older saves are moved there at start-up, and a game gets a folder of its own beside it only once it writes something else). It looks like the PS2's browser: the grey room, the card and the room left on the drive it is kept on (in KB, with commas) top left, the chosen save's name in yellow top right, the saves' own 3D icons (drawn with depth) standing free with a glow behind the chosen one, which turns, and the pad's marks bottom right. An opened save fills the room with its icon.sys colours, with Copy to the other card (asks before replacing) and Delete (asks first, Cancel focused). More saves than fit scroll, LB and RB change the card, and Back at the bottom right can be tapped or clicked (tried in tests, not on a phone). Seen in screenshots with copies of the owner's SSX 3 saves; copying and deleting tested on made-up saves; SSX 3 ran on the shared card. The icons play their own animations (SSX Tricky's board flexes; SSX 3's icon has only one shape), and those that a save names for copying and deleting are used where they are other files, which neither game's are. What shows a copy (a second icon flies into the other card) or a delete (it spins away) is the launcher's own, not the PS2's; the files are done with before it starts, and any button skips it. The X at the top right is for the mouse and touch. Nothing stops a copy while a game runs. |
| F11 for full screen | In the launcher, in a game and in SSX Online: windowed to borderless full screen and back, saved as Display > Window mode. Not yet pressed on a real window by the agent (runs are hidden). |
| Launcher styles as XML, and custom styles | Asked for by the owner. A style is a `style.xml` with its pictures, letters and sounds beside it, written by the games' importers or put by the player in `Styles` in the user data folder; Settings > Display lists both. What it leaves out comes from the default look, a damaged one is logged and left out, and changes show while the launcher runs. Read by our own small XML reader (`engine/core/include/ssx/core/xml.h`), so there is no new dependency. The format is in `docs/launcher-styles.md`. Not decided: how mods bring styles (ADR 0004). |
| SSX Tricky style like its loading screen | Asked for by the owner. Yellow ground, hexagons, black strips, world map and riders, placed by the numbers in the game's own drawing code and compared with a screenshot of the running game. |
| Launcher style that follows the last game | Asked for by the owner: "Last game played" at Settings > Launcher > Launcher style. The launcher takes the look of the game started last and keeps it at the next start; one without a style gives the launcher's own. SSX Online doesn't count, as its menus follow the setting. On the main screen the selected game shows its look at once, not one that the mouse only passes over (0.15 seconds, the music with it), and it goes back to the last game's on any other screen or on an entry without a look of its own. The list starts on the last game. |
| Not affiliated with EA | Asked for by the owner: a notice at the bottom of the main screen. |
| Controller popup | A notice at the top of the picture, in the launcher's style, when a controller is connected or disconnected, with its name; up to four at once, each for 3 seconds. In the launcher, over a game and in SSX Online. Controllers there at start-up get none. Seen in screenshots in both styles (`--keys=pad-added`); not with a real controller plugged in. |

## Done

| Item | Notes |
| --- | --- |
| SSX 3 style's snowflakes | They now go as in the game's own menus (its `snowanim` layout): from past the left edge to past the right, each in 1.5 to 5.25 seconds, straight or on a curve, spinning and turning edge-on, across the whole picture on a wide screen too. A style asks for this with two more numbers on its `snow` line. Checked by the owner. |
| Mute launcher background music | Settings > Launcher > Launcher music. Stops the music behind the launcher's own screens; its menu sounds and the games' music stay. Checked by the owner. |
