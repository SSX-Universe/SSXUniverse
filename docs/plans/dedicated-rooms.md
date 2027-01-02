# Dedicated rooms

A room is an SSX Online party that no player hosts: a program without a window holds it, doesn't ride, and stays when players
come and go. Asked for by the owner (29 December 2026); why, and what else was looked at, is in
[ADR 0013](../adr/0013-dedicated-rooms.md).

One piece of code (`room/`) runs in two programs:

| | Started | Whose |
| --- | --- | --- |
| **The server's** | `ssx-room`, a small program for Linux and Windows, by the official server | The server's; admins control it |
| **Somebody's own** | `"SSX Universe.exe" --room --game ssx3 --most 6 --next vote`, on any PC | The account that is signed in there |

A room keeps to one kind of event on every map, also where that map's game has it for another: `--event` (`race`, which is usual, `slopestyle`,
`mirror-race`, `mirror-slopestyle`, `freeride`, `knockdown` or `time-challenge`). Whoever made the room changes it in Event settings, whoever picks the maps, and an
admin with `event`. What an admin picks with `pick` is of its own kind, for once.

Options, for both: `--game` (`ssx`, `tricky` or `ssx3`: what it begins with), `--most` (riders, 2 to 6 on the server), `--next`
(`vote`, `random`, which picks among the votes, or `pick`: only who controls it), which is for the game and the map both; `--next-game` and `--next-map` set them apart. An own room is on the list, and prints its code;
`--private` keeps it off the list. It ends with Ctrl+C.

An own room is reached straight on its owner's machine where that can be done (`net::RoomDoor`, which stands in for the relay at a UDP port;
`--port` picks it), so its packets don't go through the server, which only lists it. Whoever joins such a room is asked once
whether they want to, as its owner's machine sees their address (Settings > Games > SSX Online > Rooms on players' PCs). If the port
can't be reached from outside, the room goes through the relay like others.

Create Party makes a room too, on the server, which belongs to the player who made it: they pick maps and settings, and it stays when they leave the race.
While they are there the room takes the event and its settings, modifiers and the room's own settings from their game (`Party::Wish`,
from the player whom the line `owner <slot>` names and nobody else), checks each, and tells everybody. What they change during a race
comes after it. With Next game or Next map on "You pick" they choose that in the lobby's usual rows, like a host. Rooms without such a player
(always-open and admins' ones) are set by nobody there. Modifiers count only while both are on "You pick".

## What it does

| | |
| --- | --- |
| Somebody is there | It starts within 3 minutes, with everybody who can |
| Everybody is ready | It starts after 5 seconds. Who was in the last race has to say so anew: leaving one early, with a game that still says ready, doesn't count |
| After a race | At least 15 seconds in the lobby |
| Everybody is through | The race ends 20 seconds later, for all (`Party::kRoomShows`; the owner's number) |
| Somebody comes while a race is on | They can watch it from the lobby, and ride in the next |
| Who made the room, or an admin, presses End Event | The race is over at once, for all |
| It takes too long | It ends at the time limit of the riders' game, however long. Without one, 15 minutes after anybody last got 50 m nearer to the finish; a freeride after 10 minutes |
| Only who controls it picks (`pick`) | It waits until they have |
| Its maps, if nothing else is said | A random one of the votes (`random`) |
| Knockdown | As any game, on any map that is listed for a race or for points |
| Time challenge | As any game, on any map that is listed for a race or for points, without computer riders |
| No votes | A map by chance that everybody has, not the last one, and never a freeride |

- What is picked for it holds for the next event only, in a room that votes. Picked during a race, it comes after it.
- Everything is as in a party that a player hosts, but a room is in no list of riders and records nothing.
- It has no courses, which are game files, so it can't move computer riders. In a room made with Create Party its creator's machine does
  (`Party::MovesComputers`), and once that leaves the race another rider's, which the room picks (`Party::PassComputersOn`). Other rooms have none (the owner's decision).
- A game says itself whether it has a map. A room knows only the lists of courses and the usual choices of each game's events
  (`room/src/maps.cpp`), which the test `RoomsRunThemselves` holds against the games' own.

## Speaking with `ssx-room`

Lines on its input and output. `--version` prints `party <number>`, `online::kPartyVersion`: only the same number plays together.

| To it | |
| --- | --- |
| `ticket <address:port> <connection> <sendKey> <receiveKey>` | First: the host's way into the relay, in hex |
| `pick <course id> <event>` | `race`, `slopestyle`, `mirror-race`, `mirror-slopestyle`, `freeride`, `knockdown` or `time-challenge` |
| `event <event>` | What the room keeps to from then on |
| `owner <slot> <most>` | Who made the room is in it, in that slot of the relay, and moves its computer riders. They can set it to that many players, 6 without the number |
| `keeper <slot> <most>` | An admin took control of the room or gave it to that player: until they leave they have what its owner has. `keeper 0` takes it back. A room that is nobody's is then again as it was started |
| `chat 0`, `chat 1` | The server's own switch, apart from Chat in Room settings, which everybody in the room sees. Off: nothing that players write in the lobby is passed on, whatever their game is, and it isn't sent later either. On is how a room starts. Games are told from party 51 on: the lobby says "Chat is off on this server" and nobody can write |
| `start`, `end` | Begin now with everybody who can; end the race |
| `stop`, or the end of the input | Say goodbye and end |

| From it | |
| --- | --- |
| `ready` | The relay has answered |
| `chat <0 or 1>` | The answer to each such line, once it holds, also before `ready`. A room that says nothing is too old for it |
| `about <course or -> <event or -> <0 or 1> <game>` | On a change, at most once a second; 1: a race is on |
| `settings <most> <0 or 1> <0, 1 or ->` | Once whose room it is has changed one: riders, whether others are let in, and whether it is on the list (`-`: they haven't said) |

What isn't known is left alone. It ends with 0 after `stop`, else with 1 and a few words on standard error, which never say a name,
an address or a key. It writes no log: players' names would be in it.

An own room does the same over the server's web service (`app/src/own_room.cpp`), with the session of the account that is signed
in. The session is only read, so the game can be played at the same time, also in that room.

## Commands for admins

`"SSX Universe.exe" --admin` takes commands for the server, one a line, with the powers of the account that is signed in there: players,
runs, trust and the server's rooms. `help` lists what that account may do. `--admin "<command>"` does one and ends; what can't be undone asks first,
unless `--yes` is given. The server checks every one.

The game's console (the ` key) takes them too, as `admin <command>`; what can't be undone is done after `admin yes`. They and their answers are
shown there alone and never get into the log file, as they have players' names in them.

## Building

`ssx-room` is built with everything else (`<build>/room/ssx-room.exe`). For Linux, `tools/room/build_linux.sh` needs only g++ 13 or
later; the result is one file that needs nothing else. The relay's address has to be given as numbers there: looking up a name would need
the system's libraries.

## Left

- Reading what strangers send is the same code as in the game. It should be fuzzed before a room is open to everybody.
- Choosing the nearest of several servers.
