# SSX Online: shared to-do list

A working list for the project owner and the agent, like [the SSX 3 port's](ssx3-port-todo.md) but for SSX Online only.
Open work is at the top, roughly in the order it is planned. Once an item is done it moves to "Waiting for a check", and
once the owner has checked it, to "Done". The plan behind it is ROADMAP Phase 9, the reasons are in
[ADR 0006](adr/0006-ssx-online-engine.md).

## Open

### Courses: visuals

| Item | Status | Notes |
| --- | --- | --- |

### Courses: riding

| Item | Status | Notes |
| --- | --- | --- |
| The three SSX 3 courses without a code | open | In the lobby's list, but Start says they can't be played yet. The owner's list has no code for them. |

### Riders and riding

| Item | Status | Notes |
| --- | --- | --- |
| The rest of the sound | open | The owner tried races: the sounds of the course itself aren't all there. Now there: the places on a course that sound while the camera is in them (waterfalls, flags, birds, wind, machines), by the game's own trigger code and banks, and the crowds' murmur where the course has crowds, louder the nearer (`sound/crowdsys.cpp`, the crowd's bank). Still missing: the crowds' cheers and gasps at tricks and falls (MIDI files, which need the sound library's MIDI player), what the announcer says over the PA, things that sound only once hit, sounds kept in time with a thing's animation (they start once), and the drum loops that take over the song in long jumps. |
| Earning outfits | open | Everything can be worn at once, as SSX Online has no money or shop. Whether it should is to be decided. |
| Two players on one screen | open | The lobby lets a second one join; riding is for one so far. |

### Menus

| Item | Status | Notes |
| --- | --- | --- |
| A popup when no games are installed | open | Opening SSX Online without any installed game says so ("No games installed") and how to install one, instead of menus that lead nowhere. |
| F1 opens the settings in the menus | open | F1 does so during a race, but not yet on SSX Online's menus and lobbies. |
| Gravitude's map picture | open | Its picture in the lobby is wrong. The one unpacked from the disc (art/courses/ERA5.tga) looks whole, so it is likely how the lobby shows it. |
| Character and map pictures are cut off | open | The lobby shows SSX 3's riders and courses with bits missing at the edges. They should be shown whole. |
| Visual curtains | open | Asked for by the owner: the sheets a course has that say what behind them can't be seen, so that it isn't drawn (SSX 3's `main/occlude.cpp`). They need to work in SSX Online as in the game. |
| Settings of its own | open | Asked for by the owner, among the per-game settings: render distance, the level of detail of riders, and whether riders' names show through what is in front of them. They are SSX Online's alone, apart from SSX 3's own. |

### Playing together

| Item | Status | Notes |
| --- | --- | --- |
| Finding each other without addresses | open | Parties on the same network could be listed by themselves; over the internet it takes the official server. |
| A username without a keyboard | open | Online Play asks for one, and a controller alone can't type it yet. |
| How well computer riders do | open | Asked for by the owner: settings for the computer riders' difficulty in SSX Online. Single Event has Easy, Medium and Hard ("Opponents ride") so far; more steps or harder ones are to be agreed. |
| Two players of one machine in a party | open | Comes with two players on one screen. |
| Conquer the Mountain online | open | An idea of the owner's. What it needs is to be agreed; SSX 3's own Online menu entry, hidden for now, may become the way in. |
| Map voting | open | Asked for by the owner: players in a party vote for the next course. |
| Peak races don't go on to the next course right | open | Found by the owner in a party: in every peak race, the next course of the peak isn't loaded as it should be. |
| Other players' riding is jumpy | to try | Found by the owner: the guess of where another machine's rider is between their messages is broken, and they jump about. Two causes found and mended, measured over a connection made bad on purpose (`--online-net=150,60,3`): the guess of where they are by now followed the snow down where it falls away, though they flew on, and snapped back up when word came (jumps of up to 3.7 m in a frame, now 0.2 m); and a guest's idea of the host's clock was put right in jumps of 10 to 20 ms, which threw everybody's riders, its own too, forward or back (now gradually). To be tried by the owner over the internet. |
| Drawing compared with the port | open | Found by the owner: a pass over how courses, riders and effects are drawn, against the port's pictures; there are many small differences and things not quite right. |
| Sounds still missing | open | Found by the owner: not every sound plays yet, among them the race display's (HUD), the course's effects, the Super Uber sounds and the announcer. |
| The DJ's music | open | Found by the owner: the music doesn't follow the ride as SSX 3's DJ system does. |
| All Peaks: the next part loads wrongly | open | Found by the owner: going from one part of the mountain to the next in an All Peaks race doesn't load the next one correctly. |
| Freeze at the finish line | open | Found by the owner: crossing the finish line in SSX Online makes the game freeze. |
| Riders' sizes in a party | open | Found by the owner: players' sizes don't seem to be the same on every machine. |
| Riders faster or slower than they should be | open | Found by the owner: some players seem slower than they should be, others faster; something in the riding may be off. |
| Lag spikes in a party | to try | The owner's thought: the network and the drawing run on the same thread, which may be what makes the picture stall. Measured: a party's network work takes 0.015 ms a frame, at most about 1 ms, so it isn't that. The clock's jumps above stalled or hurried this player's own rider, which may have been what was seen. To be tried by the owner. |
| Official server | later | Join codes and no port forwarding, then real sign-in, moderation and anti-cheat. |

### More games

| Item | Status | Notes |
| --- | --- | --- |
| The other SSX games | later | One at a time, once their decomps are ready: courses, riders and outfits first, then the style of play. |

## Waiting for a check

| Item | Notes |
| --- | --- |
| Watching somebody on another course | Found by the owner. After this player's finish on a peak, the world follows the rider watched: when they are on a part of the mountain that isn't loaded, it goes over to the last loaded part that has them, as the game does when a rider gets there. Seen in a party on Peak 1, with the guest held back: the host's world went back up the mountain to where the guest was. |
| Results by time or points | Found by the owner: peak races' results showed the score. The results now go by the event's kind, not the game's mode (a peak race is SSX 3's time challenge): a Race shows times, a Slopestyle points. Seen on Metro-City as both, and on Peak 1. |
| Avalanches | SSX 3's own (`visualfx/avalanche.cpp`, with the manager that updates and draws them, `aivisualeffectsman`): the course's scripts set them off as a rider passes, their pieces tumble down their recorded paths throwing up the game's snow, and the player hears their rumble, louder the nearer and bigger, from the course's own sound bank. Seen on Happiness (ABC1), the only course found to set any off on a scripted ride. Riders meet the pieces as they meet anything that moves on a course; nobody was seen being hit. |
| Sparks from rails and rock | The game's own `cBoardSparkFX`: sparks off the board's edge on rails and on surfaces that spark, flashes while grinding, and chunks thrown up from snow rails, drawn as light on top. Seen on CRA3's first rail. Not compared side by side with the game. |
| Reflections on riders | Riders shine as the game's second pass does: each material mirrors one of the game's ten specular maps (`env0` to `env9` from its effect textures), tinted by the rider's light and added by the texture's alpha; see-through ones by their name record's own amount. Seen working when forced on everywhere; with the game's rule Mac's clothes stay matte, as their textures say. Not compared side by side with the game, and not checked on boards and goggles up close. |
| Peak races and showoffs | Asked for by the owner. Three more maps: Peak 1, Peak 2 and All Peaks, each every section a peak event goes through, loaded at once (7 to 13 seconds). A race goes from the peak's backcountry course to the bottom of Metro City along the hubs' peak race paths; a slopestyle event is the peak's showoff, into R&B or Style Mile (All Peaks' follows the race, as in the game), with the game's limits of 12 and 35 minutes. Riding lines are the game's own. A scripted ride of Peak 1's race reached the finish in 11:57 (the game's goal is 13:20). The sky stays the start's, where the game changes it on the way down. Computer riders weren't tried on them. |
| Slopestyle clock counts down | Asked for by the owner. A slopestyle event on SSX 3's slopestyle, big air, superpipe and backcountry courses lasts as long as the game's single events (90 seconds on R&B, from the game's own table in the player's program); the clock counts down to it, and who hasn't finished then is out. On the race courses, which the game has no limit for, it is 3 minutes for now (`kRaceCourseLimits` in `online/src/ssx3/style.cpp`), to be set course by course as they are tried. |
| Keeping best times | Your ten best runs on each map, for Race (by time) and Slopestyle (by points), are saved with the saves (`online/records.txt`) and shown by the lobby's Leaderboard for the map and event chosen. The best time on the finish screen is the saved one. Everybody's leaderboards wait for SSX Online's services. |
| Hearing the others | Every other rider goes through SSX 3's own sound code as the game's riders who aren't its local human: their board on the snow, landings, wipeouts and grunts, only near the camera. Computer riders say all they did; of players on another machine only lifting off and landing are made out from how they move (no wipeout or grunt sounds for them yet, and their snow is always packed snow). |
| Computer riders in a party | The host chooses how many (Opponents in Event settings, with how well they ride) and rides them; the others get them like players, from the host only, and can bump into them. They are the course's game's characters, picked by chance. Seen in a party of two with two of them. |
| Spectating after the finish | Four seconds after your finish the camera goes by itself to a rider still on the course (the game's own camera, as its replays follow others), on to the next once they are through; Left and Right switch between them. SSX 3's results come up once nobody is riding. Seen against computer riders and another player in a party. |
| A minute to finish once somebody has won | From the first finish on, whoever is still riding has a minute (also against computer riders), then is out and shown as DNF. SSX 3 shows it with its own end-of-race countdown ("Time Left", or "Waiting for players" once you are through), as its online races had it. Every machine works out the end from the same finish time, so nothing more is sent. |
| Predicted movement of other players | While word of another player is late, the guess of where they have got to keeps them as high above the snow as they were and stops them short of walls and solid things, instead of going on in a straight line. Tested on made-up ground; not yet seen over a bad connection. |
| Event types | Race or Slopestyle, on any map, chosen in Event settings (by the host in a party). A slopestyle event goes by trick points: SSX 3 plays it as its own slopestyle, or as superpipe or big air on those courses, with the game's top three on the display and its results by score. Not yet: the game's time limit in slopestyle (checkpoints that add time), and computer riders scored nothing in a short superpipe run. |
| Snow spray | The game's own wake, chunks, clouds, landings, snow on riders, stones and breath, in the colour of the ground they come from (within a few hundredths of the game's at eleven places on two courses), for every rider. Other players' are worked out from what is known of them, so they can differ a little from what those see themselves. Drops of it on the camera and sparks from rails are still missing. |
| Tunnel light on riders | Where a course's scripts say a rider is in a tunnel, the light on them turns to the tunnel's own, and falling snow stops, as fast as in the game. Faint where the place is dark anyway: seen in the cave at the start of the backcountry course DBC2, the only one of five courses ridden where it came up. Not compared side by side with the game. |
| Rails that tip and move | The see-saw rails and logs (Snow Jam has five) tip as you slide along them and ease back, and rails on things that fall move along with them. Tried on one log of Snow Jam; an ordinary rail near one is no longer passed over for it. |
| Boards coming off in hard crashes | Crashing onto bare rock throws the board clear. |
| The camera's course zone | Under the rock overhang on R&B the camera rises to keep clear of it, as in the game. Launch Time's zone asks for the camera that is there anyway. |
| What the ground does | Patches that put riders back, the invisible walls that do, rock to crash on, boosts and each kind of snow, ice and rock were tried on all 17 courses by dropping a rider on up to 60 of each. Triggers no longer flash when hit, and power-ups no longer drown in their own glow. |
| Things that react to riders | Power-ups to pick up, signs and glass that break, things that are knocked over or fall, and the invisible walls that put riders back on the course, all by SSX 3's own objects and scripts. Their sounds come with the rest of the sound. |
| Outfits without a limit | The bar and the limit behind it are gone. Every rider was dressed in as much as goes together in 40 ways: at most 34 of the 64 bones there is room for. |
| How good opponents are | Event settings > Opponents ride: Easy, Medium or Hard, the game's own three. |
| Choosing ubers | Outfits > Ubers: for each of the six grabs that have ubers, the second one can be any that the game sells, as on its own screen; the first is the rider's own. Kept and sent with the outfit. The cheat characters that have ubers of their own do those now. |
| Ubers shown in the outfits menu | The rider beside the list does the uber that is looked at, board and all, again and again, as a button does on the game's own screen. They can be turned and looked at closer as usual. |
| Wind | It pushes players where the game has it blow hard enough: at 40 km/h on parts of one backcountry course of peak 2 (DBC2) and at 14 on one of peak 3 (EBC3). Computer riders don't feel it, as in the game. |
| Sound in races | The countdown and gate, the board on whatever is under it, take-offs and landings, crashes, the riders' grunts, boost, points, ubers, wind in long jumps, and a song from the game's list that suits the event, which grows as you ride and changes at the finish. All from the install, and at the volumes of Settings > Audio. Held against the game by measuring, not by ear: the countdown's beeps are as loud and as far apart. Hitting a wall, tweaks and ubers weren't met on the test rides. Tried by the owner: mostly works, but for the course's own sounds (see The rest of the sound). |
| Riders' light, shadow and track in the snow | Lamps on the course light riders; sun and shade reach them as fast as in the game, in the air too; they throw a shadow and leave a track. Compared with the game by eye. |
| Riders' joltiness | Legs no longer jump on landings, nor boards at take-offs. |
| Racing against the clock | Start puts you at the gate: a countdown, the clock, how far down the course you are, your speed, and your time (always to the thousandth) and best time at the finish, from where A (Enter) races again. Leaning forward at the gate gets you off sooner. Resets put you back on the course where SSX 3 would. All 17 courses were ridden from gate to finish by a simple steering script. Best times are kept until you leave the event. |
| Real SSX 3 riders | The rider picked in the lobby, with their own model, starting outfit and animations from the install: cruising, carving, braking, winding up, jumping, landing, bumps, the ways of crashing and getting up, riding backwards, and hair in the wind, boards that flex and faces that move. Lit by the course as in the game. The ten riders were looked at, the cheat characters not. Compared with the game by eye on Snow Jam. Bumps and crashes now last as long as their animations. |
| Challenge gates are gone from races | The red banners and gates of Conquer the Mountain's challenges stood on the courses; the game puts them away in races. |
| Riding on the snow | Start now puts you on a board. Left stick steers, forward crouches, back brakes, hold A and let go to jump, X boosts, Back resets; on the keyboard W A S D, Space, E and R, and C flies around instead. Moves as SSX 3 does: held against rides recorded in the game on Snow Jam, Gravitude and Perpendiculous, 99% of steps on the snow are within 0.3 cm/s. Not tried with a real controller. |
| Screen tint and glow | Both come from the course's painted areas, as the haze does, and fade from one area to the next at the game's speed. Compared with the game at three starts. |
| Reflections on ice and shiny objects | Seen on the Intimidator's tubes and on Gravitude's and Much-2-Much's ice. Not compared side by side with the game. |
| Flames, smoke and sparks to wear | SSX 3's Special FX pieces can be chosen and burn, smoke and spark in races: the game's emitters on the riders' bones (`visualfx/attachedemitterfx`, `boltonfx`), started by what the outfit wears. Seen with Moby's flaming hands, flaming head and smoking board on Snow Jam. The outfit screen's picture doesn't show them yet. |
| Snow on the camera | The game's drops and ice crystals on the lens (`visualfx/splashfx`), in SSX 3's HUD: heavy snowfall and hard landings near the camera put them there, and being put back wipes them. Seen on Ruthless Ridge (ERA5); not compared side by side with the game. |
| Light halos, sun and lens flares | Lamps, coloured shines and the sun's flares, fading as they go behind something. Compared with the game at three starts. |
| Fog clouds, falling snow and other particles | Cloud banks, snow with its wind, waterfall spray, steam, flames and snow machines. Seen on a few courses; snow and a flame compared with the game. Each player's snowflakes are their own; everything else is the same for all. |
| Snow glints and camera flashes | Both faint and quick, as in the game. Not compared side by side. |
| The big snowflakes are gone from races | They are Conquer the Mountain's pickups; the game takes them out of every other event, and now so do we. They can come back with Conquer the Mountain online. |

## Done

| Item | Notes |
| --- | --- |
| Riders' abilities | Event settings > Players' abilities: Better on higher peaks (as it is until it is changed), which gives players what the game gives computer riders, levels 1, 4 and 7 on the three peaks, or one level from 1 (beginner) to 11 (the best) for everybody. A line under the settings says what the choice in focus does. |
| Opponents in Single Event | Event settings > Opponents, up to five, who are somebody else each time: they start from the gates beside you and ride with the game's own computer riders' code, with the place on the HUD and everybody's times at the finish. All of them reached the finish of all 17 courses in a test, at about the pace of a recorded race of the game on Snow Jam. |
| Games' settings stay with the games | Settings > Games options (Show times with milliseconds was the one that came through) no longer do anything in SSX Online, whether you race alone or together. |
| Points, trick names and ubers | The rest of SSX 3's HUD for a race: points as a trick goes on and as they fly up to the total, stars, the trick's name, combos, bonuses, style calls such as STALLED!, what a crash throws away, the recovery meter, the Off Limits and monster trick banners. A full boost bar lights the meter up for 20 seconds: a tweak (X or E with a grab) is then an uber, and each one landed lights a letter of UBER SUPER; with all of them boost lasts for a minute. Getting up from a crash is on X (E) now, as the game has it, not A. Asking to be put back costs most of the boost, as there. Ported from the decomp and compared with pictures of the game. Landing an uber was tested in code, not seen on a course: no scripted ride managed it. The list of controls at the start of a race is gone. |
| SSX 3's 17 coded courses load and draw | SSX Online > Single Event, pick a map, Start. Compared with the game by eye on Snow Jam's start only; flying with a real controller or mouse not tried. |
| Animated textures, moving objects | Sliding textures, moving crowds, searchlights, cable cars and vehicles on their paths, the cables, flags and banners in the wind. The course's own scripts say what does what. Seen working on a few courses; not every object was looked at. |
| Faint seam low in the sky | It is in the game's own pictures: where two of them meet on Snow Jam they differ by a few shades. Nothing to fix in the drawing, so it stays. |
| Choosing an outfit | The lobby's Outfits row opens SSX 3's equipment screen: its lists, names, pictures and rules, with the rider standing there and the board spinning. What is chosen is saved for each rider, worn in races and seen by the others in a party. Cheat characters have no other clothes and say so. |
| SSX 3's own results screen | After the finish come the game's own screens: the place and the time, then the standings with Return to lobby, Restart and Quit (back to the SSX Online menu), alone, with computer riders and in a party, where the rest fills in as they arrive and the host restarts. Left out of the game's menu: Next event, Replay and Records. |
| Bumping and punching | Riders push each other apart, hard hits knock down, and the attack buttons (a shoulder or trigger while riding, both sides together to block) punch, all by the game's own code. A knockdown fills the boost bar. In a party, too: tried with two players on one machine, where a punch was felt once by the one it hit. Not tried over a real network, where the delay may show. |
| Playing together | SSX Online > Online Play: one hosts, the others join by the address the host's lobby shows (a name of a machine works too), up to eight. The host picks the game and map, everybody their rider, the others press Ready, the host Start. All start at the same moment; you see the others ride with their names over them, your place, them on the course bar, and everybody's times at the finish, from where the host can start again. Quit in the menu goes back to the lobby; when the host quits, the race ends for all. The menu doesn't stop a shared race. Somebody who joins during a race is in the next one. Anybody without the game or map is told so; only names of content are sent. The first time you host, Windows may ask whether to allow it on the network. Over the internet the host needs UDP port 27020 forwarded, or a VPN. Tried with two and three copies on one machine, not between machines, and by script. |
| Riding, tricks, animation, points and camera are SSX 3's own code | No longer rewritten: copied from the decomp and changed only where needed, so it should feel like the game. Held against a race recorded in the game on Snow Jam, half of all steps on the snow are the same to a thousandth of a centimetre per second. Comes with what was missing: handplants, board presses, grinds on rails, taunts and cheers, getting put back when stuck, ubers that take the feet off the board, and no more stances that change by themselves. Every course was raced to the finish by script. Handplants and board presses weren't seen in a test, and none of it was tried with a real controller. |
| No more uber hints | The line about which buttons make an uber is gone. |
| The race display is SSX 3's own code too | Copied from the decomp instead of rewritten, with the places and sizes of everything read from the player's own copy of the game. It also brings the soundtrack pop-up (EA RADIO BIG: song, artist and album) that slides in at the start of a race, unless music is turned down to nothing. The clock and everything else is now gone at the finish, as in the game, but for the banner and the time. Looked at on Snow Jam. |
| A menu in races | Start, Esc, F1 or the Guide button pauses the race, its sound with it, under the same menu a game has: Resume, Restart, Settings (which apply at once) and Quit. Start again, or Back, goes on. Tried by script and screenshot, not with a controller. |
| Races sound by SSX 3's own code too | Copied from the decomp instead of rewritten: which sound goes with what, how loud, and how the song follows the ride. New to hear: the song starts with its calm part during the countdown and picks up at GO, as in the game, and boost, points and the boost bar sound as the game has them. Measured against the earlier version on Snow Jam (the board, wind and gate are as loud as they were), not by ear. |
| SSX 3's own HUD and menus | With SSX 3 as the event's game, the race shows the game's own clock, countdown, GO, boost meter, speed, distance bar and finish banner, made from the install's pictures and letters and placed as the game places them, wide screens included. SSX Online's menus, their sounds and music and the loading screen follow Settings > Display > Launcher style. Compared with the game side by side on Snow Jam. |
| Rails and tricks | Jump onto a rail to slide it: the left stick keeps your balance, the D-pad turns you across it or spins you, the right stick (Y and H) presses on the nose or tail, A jumps off. Turns and presses were seen working on a rail of R&B, while boosting too. Pressing the right stick in no longer switches to the flying camera in the middle of a trick. Hold the D-pad while winding up a jump, or press it in the air, to spin and flip; the left stick tilts; shoulders and triggers, alone or together, make the 15 grabs, with X held for a tweak (keyboard: arrow keys, I K O L, E). Landing badly or with a hand on the board knocks you down. What you land fills the boost bar, which now starts empty and which boosting uses up; doing the same trick again earns less. Ported from the decomp. Tried by script on real rails of three courses, not held against a recording, and not with a real controller. |
| Solid objects and crashes | Fences, rocks, trees, buildings and gondolas stop you; ramps and bridges that are objects can be ridden. Glancing hits bump, hard ones knock you down (pressing X over and over gets you up sooner, as in the game). Held against rides recorded in the game: nothing is hit here that isn't there. |
| Network layer | Sessions of one host and those who join by address. Tested in memory, with lost and repeated packets. Online Play uses it. |
