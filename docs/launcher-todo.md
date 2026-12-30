# Launcher: shared to-do list

A working list for the project owner and the agent, like those for [the SSX 3 port](ssx3-port-todo.md), [the SSX Tricky port](tricky-port-todo.md) and
[SSX Online](online-todo.md), for what belongs to the launcher itself. Open work is at the top. Once an item is done it
moves to "Waiting for a check", and once the owner has checked it, it is taken out: what was done, and how, is in the commits.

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
| Launcher styles as XML, and custom styles | Asked for by the owner. A style is a `style.xml` with its pictures, letters and sounds beside it, written by the games' importers or put by the player in `Styles` in the user data folder; Settings > Display lists both. What it leaves out comes from the default look, a damaged one is logged and left out, and changes show while the launcher runs. Read by our own small XML reader (`engine/core/include/ssx/core/xml.h`), so there is no new dependency. The format is in `docs/launcher-styles.md`. Not decided: how mods bring styles (ADR 0004). |
