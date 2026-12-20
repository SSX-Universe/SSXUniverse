# ADR 0006: SSX Online has its own engine

- **Status:** Accepted for the route (2026-12-20): an engine of its own, SSX 3 first, rider state over the network, joining by address first. The details below are proposed by the implementer and up for review.
- **Decided by:** project owner (route), proposed by the implementer (details).

## Context

In SSX Online the players choose the game (its physics, HUD and style of play), the map, the outfits and the event type separately, and in the end from any of the SSX games. Two roadmap decisions were open: what runs such a mixed session, and how it is kept together over the network.

What there is to build from:

- SSX 3 is the only game with source (about 18,500 lines for its riders' physics, controls, tricks and computer riders). Other games' physics can be borrowed only once they have decomps.
- SSX 3's own online mode sends button presses between two machines that must simulate identically. It is part of the game's race code and cannot take another game's course or rider.
- The normal SSX 3 game should change as little as possible for this.

## Decision

**An engine of its own.** SSX Online runs in `online/`, a library of this project that draws through the renderer and the RHI like the launcher does, in the same window. It does not load, link or include a game's module. Code it needs from a game is ported: rewritten in this project's C++ on the online engine's own types, with the source files it came from named in a header comment, as with SSX-Library (ADR 0003). The game's source (the decomp, its prepared tree and `port.patch`) is only read for this, never changed, so nothing done for SSX Online can change or break the normal game.

**A game joins in two ways**, both from its own folder, `online/src/<title>/` (the owner's choice: it is apart from that game's port in `games/<title>/`):

| Part | What it gives | SSX 3 |
|------|---------------|-------|
| Content | Reads the game's installed courses, riders and outfits into the online engine's types | from the player's install |
| Style | How it plays: physics, controls, tricks, scoring, camera, HUD | ported from the decomp |

The engine only sees these through interfaces, and names no game. No game is its default: rules, controls and numbers that are one game's are that game's to bring. A style never sees a game's file formats, and content never knows which style rides it: that separation is what makes mixing possible later. Game, map and event type are chosen for the whole event; outfits for each player.

**SSX 3 only, for now.** No registry, conversion table or option is built for another game until there is one to use it. What has to be right from the start, because changing it later would touch everything, is:

- no console or SSX 3 types, units or ids in `online/`. Its units are metres, seconds and radians, with z up;
- content is named by stable ids with the game in them (`ssx3/course/<code>`), never by index;
- everything a style needs to know about a course (surfaces, rails, paths, resets) is in the course type, not looked up in the game's files.

**Ported physics is checked against the original.** A test-only option in the port layer (`games/ssx3/port`), off by default, records a ride in the hosted game: its inputs and the rider's movement. The same inputs on the same course in the online engine must give the same ride within a stated tolerance. A style's step at 1/60 s is the reference; it may run at other rates.

**Network: each machine simulates its own riders** and sends their state (position, movement, pose, tricks) to the others, which draw them slightly in the past, smoothed. A player's own rider never waits for the network, and machines need neither the same frame rate nor identical arithmetic. Contact between two players' riders is settled by the one who is hit. The host decides the event: start, results, computer riders.

**Connections** (`engine/net`): one player hosts and the others join by address, over UDP, with the host passing messages on. The session sits on a transport interface, so a server with join codes can replace the direct connection without changes above it. There is no account, and nothing is sent to anyone but the session's players. Course and outfit ids are sent, never their contents.

## Alternatives considered

- **Drive the game's own module online**, as a second build of it with online code in (the first plan). The quickest way to SSX 3 races, but another game's course, HUD or physics could not go into it.
- **SSX 3's own lockstep.** Exact contact between riders, but two players, input delayed by the connection, and the same physics code and update rate needed everywhere.
- **Compile the decomp's rider code into the online engine as it is.** No porting, and fixes would carry over, but it brings the game's globals, file formats, animation system and memory layout along, which is the module again.

## Consequences

- More work before the first online race than with the module: the course, its drawing, the riders and the physics each have to be ported.
- Fixes to SSX 3's physics in the decomp do not reach the online engine by themselves. The check against the original is what shows when they differ.
- Cheating is possible, as each machine is trusted about its own riders. That is accepted for games between people who know each other; a public server needs an answer first.
- Joining over the internet needs a forwarded port on the host's side or a VPN, until there is a server.
- The decomp has no licence file. Its owner, who is this project's owner, needs to state one compatible with GPL-3.0 before ported code is published (see `third_party/README.md`).
