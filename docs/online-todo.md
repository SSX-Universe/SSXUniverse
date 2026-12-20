# SSX Online: shared to-do list

A working list for the project owner and the agent, like [the SSX 3 port's](ssx3-port-todo.md) but for SSX Online only.
Open work is at the top, roughly in the order it is planned. Once an item is done it moves to "Waiting for a check", and
once the owner has checked it, to "Done". The plan behind it is ROADMAP Phase 9, the reasons are in
[ADR 0006](adr/0006-ssx-online-engine.md).

## Open

### Courses: visuals

| Item | Status | Notes |
| --- | --- | --- |
| Objects riders set off | open | What a script does when a rider touches something, such as breaking glass or falling ice. Comes with riding and the event types. |

### Courses: riding

| Item | Status | Notes |
| --- | --- | --- |
| Rails | open | Read from the install along with the riding that uses them. |
| The three SSX 3 courses without a code | open | In the lobby's list, but Start says they can't be played yet. The owner's list has no code for them. |

### Riders and riding

| Item | Status | Notes |
| --- | --- | --- |
| Riders' shadow, board trail and snow spray | open | The game has all three; here riders leave no mark on the snow yet. |
| Choosing an outfit | open | Riders wear what SSX 3 gives them at the start. The rules for wearing pieces together are in; the lobby's Outfits entry still says it is coming. |
| Reflections on riders | open | The shine on boards and goggles, and light from lamps on the course, are left out. |
| Boards coming off in hard crashes | open | Crashing onto rock throws the board clear in the game. Here the rider keeps it. |
| Knocking things over | open | In the game some signs, snowmen and barriers give way, and glass breaks. Here the first stand firm and the second lets riders through. |
| Riders bumping into each other | open | With the other online riders. |
| Rails, handplants and presses | open | |
| Tricks, scoring and boost | open | Spins, flips, grabs and ubers, and the boost they earn. Until then the boost bar is always full. |
| SSX 3's own camera and HUD | open | A plain camera follows for now. |
| Wind and the riders' own abilities | open | The wind pushes human riders on some courses. Every rider still counts as average in ability. |
| Two players on one screen | open | The lobby lets a second one join; riding is for one so far. |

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
| Racing against the clock | Start puts you at the gate: a countdown, the clock, how far down the course you are, your speed, and your time and best time at the finish, from where A (Enter) races again. Leaning forward at the gate gets you off sooner. Resets put you back on the course where SSX 3 would. All 17 courses were ridden from gate to finish by a simple steering script. Best times are kept until you leave the event. |
| Real SSX 3 riders | The rider picked in the lobby, with their own model, starting outfit and animations from the install: cruising, carving, braking, winding up, jumping, landing, bumps, the ways of crashing and getting up, riding backwards, and hair in the wind, boards that flex and faces that move. Lit by the course as in the game. The ten riders were looked at, the cheat characters not. Compared with the game by eye on Snow Jam. Bumps and crashes now last as long as their animations. |
| Solid objects and crashes | Fences, rocks, trees, buildings and gondolas stop you; ramps and bridges that are objects can be ridden. Glancing hits bump, hard ones knock you down (pressing A over and over gets you up sooner, as in the game). Held against rides recorded in the game: nothing is hit here that isn't there. |
| Challenge gates are gone from races | The red banners and gates of Conquer the Mountain's challenges stood on the courses; the game puts them away in races. |
| Riding on the snow | Start now puts you on a board. Left stick steers, forward crouches, back brakes, hold A and let go to jump, X boosts, Back resets, Y flies around instead; on the keyboard W A S D, Space, E, R and C. Moves as SSX 3 does: held against rides recorded in the game on Snow Jam, Gravitude and Perpendiculous, 99% of steps on the snow are within 0.3 cm/s. Not tried with a real controller. |
| SSX 3's 17 coded courses load and draw | SSX Online > Single Event, pick a map, Start. Compared with the game by eye on Snow Jam's start only; flying with a real controller or mouse not tried. |
| Screen tint and glow | Both come from the course's painted areas, as the haze does, and fade from one area to the next at the game's speed. Compared with the game at three starts. |
| Animated textures, moving objects | Sliding textures, moving crowds, searchlights, cable cars and vehicles on their paths, the cables, flags and banners in the wind. The course's own scripts say what does what. Seen working on a few courses; not every object was looked at. |
| Reflections on ice and shiny objects | Seen on the Intimidator's tubes and on Gravitude's and Much-2-Much's ice. Not compared side by side with the game. |
| Light halos, sun and lens flares | Lamps, coloured shines and the sun's flares, fading as they go behind something. Compared with the game at three starts. |
| Fog clouds, falling snow and other particles | Cloud banks, snow with its wind, waterfall spray, steam, flames and snow machines. Seen on a few courses; snow and a flame compared with the game. Each player's snowflakes are their own; everything else is the same for all. |
| Snow glints and camera flashes | Both faint and quick, as in the game. Not compared side by side. |
| The big snowflakes are gone from races | They are Conquer the Mountain's pickups; the game takes them out of every other event, and now so do we. They can come back with Conquer the Mountain online. |
| Faint seam low in the sky | It is in the game's own pictures: where two of them meet on Snow Jam they differ by a few shades. Nothing to fix in the drawing, so it stays. |

## Done

| Item | Notes |
| --- | --- |
| Network layer | Sessions of one host and those who join by address. Tested in memory only, with lost and repeated packets; nothing uses it yet. |
