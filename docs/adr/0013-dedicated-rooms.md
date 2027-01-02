# ADR 0013: Rooms that no player hosts

- Status: accepted (the owner, 29 December 2026)
- Builds on [ADR 0006](0006-ssx-online-engine.md) and [ADR 0012](0012-sign-in-and-profiles.md)

## Context

On the official server a party's packets go through a relay, and only its host passes on what each rider does. So what one guest does goes
to the server, to the host, back to the server and to the others. The party also ends with its host, and hangs on their connection.

## Decision

- **A host that doesn't ride.** A party can be held by a program instead of a player (`online::PartyRoom::server`). It speaks as any host
  does, so neither the relay nor the packets of a race change. It isn't shown as a rider, decides by itself when an event starts and
  ends, and gets each game's time limit from the riders' machines, as it has no games.
- **One piece of code, two programs**: `ssx-room` for the server, and `--room` of the game's own program, for a room of the player's own.
  A new version of the game is a new version of the room.
- **The party code is a library of its own** (`ssx_party`), without graphics, sound or game files, and so is what it needs of the platform
  layer (`ssx_udp`). It builds for Linux with g++ alone.
- `ssx-room` never talks to the web service. Whoever starts it gives it the ticket and hands on the orders, by lines.

- **Changed on 30 December (the owner):** a room of one's own runs on its owner's PC and is reached there directly, so that the
  server only lists it. This is the one exception to "no direct connections between players": the owner chose to open it, and whoever
  joins is asked first, once. The server has the rooms that players make with Create Party.

## Alternatives considered

- **The relay copies one packet to several players**, with a player as the host: as short a way, but the party still ends with its host.
- **The party's rules a second time, in the server**: they change with nearly every version, and would drift apart.
- **The whole game without a picture**: could have computer riders and check the riding, but needs game files on the server.
- **Direct connections between players**: show strangers each other's address. Decided against before.

## Consequences

- For two players nothing gets faster; from three on, what a guest does reaches the others with one trip through the server and not two.
- It doesn't check anybody's riding.
- The party number went up to 42, and to 43 with the changes below.
- A room has no games, so computer riders in it are moved by the machine of the player who made it. When that one leaves, the room has another rider's machine take them over (2 January 2027).
- Headers of the party must not bring in graphics, sound or files again, or `ssx-room` no longer builds.
