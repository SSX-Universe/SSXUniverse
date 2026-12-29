# Dedicated rooms

A room is an SSX Online party that no player hosts: a program without a window holds it, doesn't ride, and stays when players
come and go. Asked for by the owner (29 December 2026); why, and what else was looked at, is in
[ADR 0013](../adr/0013-dedicated-rooms.md).

One piece of code (`room/`) runs in two programs:

| | Started | Whose |
| --- | --- | --- |
| **The server's** | `ssx-room`, a small program for Linux and Windows, by the official server | The server's; admins control it |
| **Somebody's own** | `"SSX Universe.exe" --room --game ssx3 --most 6 --next vote`, on any PC | The account that is signed in there |

Options, for both: `--game` (`ssx`, `tricky` or `ssx3`: what it begins with), `--most` (riders, 2 to 6 on the server), `--next`
(`vote`, `random`, which picks among the votes, or `pick`: only who controls it). An own room is on the list, and prints its code;
`--private` keeps it off the list. It ends with Ctrl+C.

## What it does

| | |
| --- | --- |
| Everybody is ready | It starts after 5 seconds |
| Somebody is ready | It starts after 45 seconds, with those who are |
| After a race | At least 15 seconds in the lobby |
| Everybody is through | The race ends 15 seconds later, for all |
| It takes too long | It ends at the time limit of the riders' game, else after 15 minutes, a freeride after 10 |
| Nobody is ready | It waits |
| No votes | A map by chance that everybody has, not the last one, and never a freeride |

- What is picked for it holds for the next event only, in a room that votes. Picked during a race, it comes after it.
- Everything is as in a party that a player hosts, but a room is in no list of riders, has no computer riders (they need the
  courses, which are game files), and records nothing.
- A game says itself whether it has a map. A room knows only the lists of courses and the usual choices of each game's events
  (`room/src/maps.cpp`), which the test `RoomsRunThemselves` holds against the games' own.

## Speaking with `ssx-room`

Lines on its input and output. `--version` prints `party <number>`, `online::kPartyVersion`: only the same number plays together.

| To it | |
| --- | --- |
| `ticket <address:port> <connection> <sendKey> <receiveKey>` | First: the host's way into the relay, in hex |
| `pick <course id> <event>` | `race`, `slopestyle`, `mirror-race`, `mirror-slopestyle` or `freeride` |
| `start`, `end` | Begin now with everybody who can; end the race |
| `stop`, or the end of the input | Say goodbye and end |

| From it | |
| --- | --- |
| `ready` | The relay has answered |
| `about <course or -> <event or -> <0 or 1> <game>` | On a change, at most once a second; 1: a race is on |

What isn't known is left alone. It ends with 0 after `stop`, else with 1 and a few words on standard error, which never say a name,
an address or a key. It writes no log: players' names would be in it.

An own room does the same over the server's web service (`app/src/own_room.cpp`), with the session of the account that is signed
in. The session is only read, so the game can be played at the same time, also in that room.

## Building

`ssx-room` is built with everything else (`<build>/room/ssx-room.exe`). For Linux, `tools/room/build_linux.sh` needs only g++ 13 or
later; the result is one file that needs nothing else. The relay's address has to be given as numbers there: looking up a name would need
the system's libraries.

## Left

- Controls in the game, for those whom the server gives the power: opening a room, picking, starting, ending, closing.
- Reading what strangers send is the same code as in the game. It should be fuzzed before a room is open to everybody.
- Choosing the nearest of several servers.
