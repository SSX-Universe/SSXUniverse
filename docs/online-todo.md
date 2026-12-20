# SSX Online: shared to-do list

A working list for the project owner and the agent, like [the SSX 3 port's](ssx3-port-todo.md) but for SSX Online only.
Open work is at the top, roughly in the order it is planned. Once an item is done it moves to "Waiting for a check", and
once the owner has checked it, to "Done". The plan behind it is ROADMAP Phase 9, the reasons are in
[ADR 0006](adr/0006-ssx-online-engine.md).

## Open

### Courses: visuals

| Item | Status | Notes |
| --- | --- | --- |
| Animated textures | in progress | Scrolling and flipping ones (screens, lights, water). The course's scripts say which. |
| Moving objects, and those scripts bring in | in progress | Objects the race itself sets off come with the event types. |
| Reflections on ice and shiny objects | in progress | |
| Light halos | in progress | |
| Fog clouds, falling snow and other particles | in progress | |

### Courses: riding

| Item | Status | Notes |
| --- | --- | --- |
| Rails, paths, surface kinds, resets and the finish | open | Read from the install along with the riding that uses them. |
| The three SSX 3 courses without a code | open | In the lobby's list, but Start says they can't be played yet. The owner's list has no code for them. |

### Riders and riding

| Item | Status | Notes |
| --- | --- | --- |
| SSX 3 riders and outfits | open | Model, skeleton and animations from the install. |
| SSX 3 style | open | Riding, controls, tricks, scoring, camera and HUD, ported from the decomp and checked against rides recorded in the hosted game. |

### Playing together

| Item | Status | Notes |
| --- | --- | --- |
| Online riders | open | Each machine sends its own riders' state, the others show them smoothed; contact between players. |
| Host and join from the Online Play lobby | open | By address first: name, choices, ready-up, countdown, results, someone leaving. The network layer under it is done. |
| Content check | open | Every player must have what the event uses installed. No game data is ever sent. |
| Event types | open | Race first, then the others SSX 3 has. |
| Conquer the Mountain online | open | An idea of the owner's. What it needs is to be agreed; SSX 3's own Online menu entry, hidden for now, may become the way in. |
| Official server | later | Join codes and no port forwarding, then real sign-in, moderation and anti-cheat. |

### More games

| Item | Status | Notes |
| --- | --- | --- |
| The other SSX games | later | One at a time, once their decomps are ready: courses, riders and outfits first, then the style of play. |

## Waiting for a check

| Item | Notes |
| --- | --- |
| SSX 3's 17 coded courses load and draw | SSX Online > Single Event, pick a map, Start. Only to fly around so far. Compared with the game by eye on Snow Jam's start only; flying with a real controller or mouse not tried. |
| Screen tint and glow | Both come from the course's painted areas, as the haze does, and fade from one area to the next at the game's speed. |
| Faint seam low in the sky | It is in the game's own pictures: where two of them meet on Snow Jam they differ by a few shades. Nothing to fix in the drawing, so it stays. |

## Done

| Item | Notes |
| --- | --- |
| Network layer | Sessions of one host and those who join by address. Tested in memory only, with lost and repeated packets; nothing uses it yet. |
