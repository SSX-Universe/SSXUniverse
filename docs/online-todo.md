# SSX Online: shared to-do list

A working list for the project owner and the agent, like [the SSX 3 port's](ssx3-port-todo.md) but for SSX Online only.
Open work is at the top. Once an item is done it moves to "Waiting for a check", and once the owner has checked it, it is
taken out: what was done, and how, is in the commits. The plan behind it is ROADMAP Phase 9, the reasons are in
[ADR 0006](adr/0006-ssx-online-engine.md).

Every part is split by whose work it is:

- **Every game**: the menus, the lobby, parties, the network and the engine. It is done once and all games get it, so it must
  not lean on one game.
- **SSX 3** and **SSX Tricky**: a game's own courses, riders, riding, race display and sound, in `online/src/<title>`. What is
  done for one says nothing about the other. The games' ports have lists of their own: [SSX 3](ssx3-port-todo.md),
  [SSX Tricky](tricky-port-todo.md).

An item whose cause isn't known yet stands under "Every game" until it is found to be one game's.

## Open

### Every game

#### Playing together

| Item | Status | Notes |
| --- | --- | --- |
| Online play with computer riders freezes | open | Found by the owner (23 December): a party's race with computer riders in it crashes. Windows noted it as a freeze ("stopped interacting"), not a crash. Looked for on 24 December and not seen again: parties of two to four with up to eight computer riders on all 17 courses and the three peaks, punches, someone dropping out, the finish and racing again, also with a memory checker, and part of it on the version of that evening. Not tried: a render distance above 1x (the owner has 8x). To find out, when it happens again: a run with `--log` on each machine, and a memory dump (Task Manager > Details) while it is stuck. |
| Freeze at the finish line | open | Found by the owner: crossing the finish line in SSX Online makes the game freeze. Not seen since (21 December): on R&B (ASS1) the finish, the results and each of their choices went on as they should alone, with five computer riders, in a party of two on one machine, in a whole race at normal speed, with sound and in the release build. Seen with SSX 3, whose finish, results and choices are its own code, so it may turn out to belong to it. Still to know: which course and event, whether in a party, and what was pressed. |
| Other players on rails | open | Asked for by the owner (23 December): other players' rail grinding needs the same care as their jumps and landings got, so that it doesn't look odd: getting on, sliding, turning on the rail and leaving it. What is sent is every game's; how a slide goes on until the next word comes is for each game's style to say, as with flights. |
| Riders' sizes in a party | open | Found by the owner: players' sizes don't seem to be the same on every machine. |
| Punches taken on trust | to review | Asked for by the owner (28 December), who left it as it is for now. The puncher's machine says that it hit, and the machine that moves the one who was hit (the host, for computer riders) decides what comes of it. SSX 3's `Stage::Punched` turns down one from too far off, too soon after the last or against a block, and limits its strength, but not one from somebody who wasn't punching, which a changed game could send. It is told who punches (`ElsewherePunches`), so it could, with some room for that word arriving late. What SSX Tricky and SSX (2000) turn down is to be gone through as well. |
| Finding each other without addresses | open | Parties on the same network could be listed by themselves; over the internet it takes the official server, whose screen is there already (Online Play). |
| Official server | later | Join codes and no port forwarding, then real sign-in, moderation and anti-cheat. Its screen is there (26 December, asked for by the owner): SSX Online > Online Play has Quick Match, Create Party (for anybody or by code, most players), Join by Code and the list of open parties by kind of event and game. Until there is a server it says so and leads to Direct Connect. `--server-preview` shows it with made-up parties. A server fills in `launcher::ServerView` (`launcher/server_screen.h`); what the player picks comes as a `ServerResult`, which `LauncherApp::OnServerChoice` only answers with a message so far. Signing in goes through Discord, and guests can only join by code (the owner's choice); the screens for it are in the preview, the plan in `docs/plans/online-accounts.md`. To be agreed: who runs it, and whether friends lists belong here. |

#### Events

| Item | Status | Notes |
| --- | --- | --- |
| Ghosts | started | Asked for by the owner (27 December): race against earlier runs, kept as the player's input. Done: runs are recorded and ridden again exactly, in a file of their own, the leaderboard's runs keep theirs, and Single Event races against the best or a picked one, with the gap on the race display. Single Event only (the owner's decision). The leaderboard races them, saves them as files and shows those of others. Left: online leaderboards that check a run by riding it again, with the server. The plan is [ghosts](plans/ghosts.md). |
| Abilities on the leaderboard | open | Best runs don't say at which level of abilities they were ridden, so one with the most is ranked with one at the least. To be agreed: show it, or rank them apart. |
| Tournament and Speedrun | open | Not for a while: the owner had them taken off SSX Online's menu (26 December). Their names are still in the code; add them to `kOnlineMenu` (`launcher/online_screen.h`) once there is something behind them. |
| More game modes | open | Asked for by the owner (23 December): support for several modes besides Race and Slopestyle, such as hide and seek, a running mode and hot potato. Their rules are to be agreed. |
| Map voting | open | Asked for by the owner: players in a party vote for the next course. |
| How well computer riders do | open | Asked for by the owner: settings for the computer riders' difficulty in SSX Online. Single Event has Easy, Medium and Hard ("Opponents ride") so far; more steps or harder ones are to be agreed. The steps are each game's own list. |
| Split screen for up to four | started | Asked for by the owner (28 December): [plans/split-screen.md](plans/split-screen.md). Up to four can ride a Single Event on every course and with every game's riding, SSX 3's whole peaks too; each has the played game's own race display and sounds, and watches on in their own part after the finish. Three and four always have the games' own render distance and rider detail (7). Freeride and slopestyle work too, with a map of the mountain and a sky for each player (8). Still to do: a try on a slower machine and with real controllers. |

#### Riders and pictures

| Item | Status | Notes |
| --- | --- | --- |
| The camera leaves a pipe | open | Seen on Tokyo Megaplex ridden as SSX 3: high on a pipe's side the game's camera ends up outside it for a moment, and the rider can't be seen. `--online-course=tricky/course/megaple --online-game=ssx3 --online-rider=ssx3/rider/mac --online-opponents=5 --online-ride=race@0-1,follow@0-60000,up@0-60000 --frames=2000` shows it. |
| Riders drawn over effects | open | Found by the owner (24 December): riders show on top of effects that are in front of them. Seen with SSX 3, the only game there is so far; not looked into yet. The engine puts the riders into a picture that the game draws, so it may well meet every game. |
| Player icons all alike | open | Asked for by the owner (23 December): the players' icons should all be of one kind, everybody's a head. |
| Custom characters | open | Asked for by the owner (27 December): players put together a character of their own from every game's characters and outfit pieces, and pick what goes with them across the games, such as tricks and voice lines. To be planned first: how pieces of one game's body fit another's, how one is saved and sent in a party (ids only), and what a player who lacks one of the games sees. |
| Easter egg outfits | open | Asked for by the owner (23 December). Which ones, and of which games, is to be agreed. |
| Earning outfits | open | Everything can be worn at once, as SSX Online has no money or shop. Whether it should is to be decided, for every game alike. |

#### Menus and sound

| Item | Status | Notes |
| --- | --- | --- |
| Maps with their own game's sounds | open | Asked for by the owner (27 December): a map should sound as in the game it is from, whichever game is played on it. In some places the played game's nearest equivalent is heard instead. |
| Settings per game for the lobby's look | open | Asked for by the owner (26 December), as "per game settings on ssx online lobby look": each game gets its own settings for how the SSX Online lobby looks when it is the one that is played. Which settings is to be asked before starting. The lobby in Tricky's style is there now (SSX Tricky, below); this belongs with it. |
| Outfit screens and swapped buttons | open | With "Swap confirm and back buttons" on, both games' outfit screens still show cross for select and circle for back. |
| Frame rate and hitches | partly | SSX 3's drawing code here is behind the port's in places, and its loops run on one thread (`game/port/workers.h`), which matters most on phones; nothing has been measured on Android. The debug log says every 5 seconds where a race's frames spend their time (`app/src/frame_times.h`). |
| Music when tabbing out | open | Found by the owner (23 December): on switching to another window the music stops, and a new song starts. It should go on with the same song, or, with Settings > Audio's mute in the background on, be silent and still be the same song on coming back. Not looked into yet. To check: whether it is only in SSX Online or also in the launcher's menus and in SSX 3 itself. |

### SSX 3

#### Courses

| Item | Status | Notes |
| --- | --- | --- |
| The three SSX 3 courses without a code | open | In the lobby's list, but Start says they can't be played yet. The owner's list has no code for them. |
| The sky down a whole peak | open | It stays the start's, where the game changes it on the way down. |
| Drawing compared with the port | open | Found by the owner: a pass over how courses, riders and effects are drawn, against the port's pictures; there are many small differences and things not quite right. |
| Conquer the Mountain online | open | An idea of the owner's. What it needs is to be agreed; SSX 3's own Online menu entry, hidden for now, may become the way in. |

#### Riders

| Item | Status | Notes |
| --- | --- | --- |
| Riders faster or slower than they should be | open | Found by the owner: some players seem slower than they should be, others faster; something in the riding may be off. |
| Several special effects at once | open | Asked for by the owner (23 December): wearing more than one of SSX 3's Special FX pieces (flames, smoke, sparks) at the same time. |

#### Sound

| Item | Status | Notes |
| --- | --- | --- |
| The DJ's music | open | Found by the owner: the music doesn't follow the ride as SSX 3's DJ system does. The zones that a course paints for it are followed; still missing are the DJ himself and the drum loops that take over the song in long jumps. |
| The last ten seconds | open | In events with a time limit the game ticks them away; SSX Online doesn't yet. |

### SSX Tricky

The plan and what was agreed about it are in [plans/tricky-online.md](plans/tricky-online.md).

| Item | Status | Notes |
| --- | --- | --- |
| Landing sounds | open | Asked for by the owner (27 December): sometimes a landing isn't heard. Not found yet: in 164 landings on Garibaldi, Alaska and Snow Jam every one played its sound. Soft ones, where the board comes down along the slope, are very quiet (22 of 127), by the game's own curve. |
| Its options and modifiers | open | Tricky's own list of event settings and cheats. SSX 3's are the port's for SSX 3 and don't carry over. |
| Riding, tricks and points | partly | The ride from the gate leaves the game's after about 70 steps, not yet known why, and Eddie on Alaska is further off than Mac elsewhere (`--online-check-ride`, in the plan). |
| Riders' faces | open | They don't move while riding: Tricky's own under either game, and SSX 3's in Tricky. |
| Outfits between the games | open | What an SSX 3 outfit burns or smokes with isn't shown in Tricky. Feet don't quite meet the bindings painted on Tricky's boards. What the shiny outfits mirror is always the menu's picture. |
| Small things left out | open | The flights over the course before a race; choosing one of the pause menu's four camera views; the help on how to do an uber; more than 16 riders in the results; the smoke on the outfit screen's stage and that screen's and the lobby's own sounds and music. |

### SSX (2000)

| Item | Status | Notes |
| --- | --- | --- |
| Crashes held against the game | open | SSX (2000)'s riding was held against rides recorded in its port (28 December; how, in [ssx-port.md](plans/ssx-port.md)), and it is the game's own: on the ground half of all steps on Snowdream are within 0.0003 cm/s and 99% within 0.03, in the air the place is the same, on Tokyo Megaplex's rails half are within 0.015 cm. The camera, too: half within 0.2 cm, when the rider given is the one the recording's camera follows (`--online-rider=ssx/rider/zoe` for those there are). Only crashes on Megaplex go further apart (half within 10 cm, some by metres), which wasn't looked into. The check runs no scripts, so Megaplex's wind tunnel and moving ramps differ in it; in a race both work. |
| Into the snow at a gate | open | On Elysium Alps an SSX 3 rider stands partly in the snow at the gate until the race begins. |

### Later games

| Item | Status | Notes |
| --- | --- | --- |
| The other SSX games | later | One at a time, once their decomps are ready: courses, riders and outfits first, then the style of play. |

## Waiting for a check

### Every game

| Item | Notes |
| --- | --- |
| The last event in the lobby | Asked for by the owner (28 December): start an event, close the launcher and open the lobby again. The game, map, character, kind of event and number of opponents are those of the event started last, in Single Event and for a party's host. Difficulty and modifiers start as usual. |
| Announcers on other games' courses | Asked for by the owner (28 December). Each game's announcer now speaks on the other games' courses as on its own: "go", tricks, falls, how the rider is placed and the finish. A course is introduced by name only where the played game has it as well (Snowdream, Elysium Alps, Mesablanca, Merqury City, Tokyo Megaplex, Aloha Ice Jam and Pipedream are in both SSX (2000) and SSX Tricky). Races on Untracked, which the games don't have, get theirs too. No race introduction was recorded for it, but the games had plans: SSX (2000)'s code gives it Aloha Ice Jam's announcer, who is there now with his general introductions and the places, and SSX Tricky has three lines for it in the menus, one of which is said after "Go!". Which lines are played was read from the log, not listened to. |
| Announcers' mistakes | SSX (2000)'s never called the start, on its own courses either; SSX 3's said that a player racing alone against computer riders was first, whatever their place; SSX Tricky's judged a run on another game's course as slow, with many resets and falls. In a freeride nobody is told their place any more. |
| Silent sounds on Untracked | As SSX (2000), the countdown, other riders' boards and more weren't heard there. The game's own sound file for that course leaves them out, as it is only ridden alone there; they come from the file for the other courses now. |
| All sound stopping | Found by the owner. With two games mixed, one's sound code stopped the other's sounds and took its music: in the first race already with a Tricky rider under SSX 3's rules, else when a race was set off again. Each stops only its own now. Played twice in a row both ways, the music goes on. A sound without a place can't silence the mix any more either. |
| Riders' sounds with games mixed | Found by the owner. The same cause. In all mixes the board, jumps, boosts, crashes, wind and speech were compared with the unmixed games. |
| Riders starting inside the mountain | Extra rows behind the start stood level, below the snow on a steep one: on the peaks four of six riders began in the ground, and under Tricky's rules fell for ever. They stand on the snow now. |
| Other players' riding is jumpy | Found by the owner. The guess of where they are between messages, and a guest's idea of the host's clock, no longer jump: on a connection made bad on purpose, 0.2 m in a frame instead of up to 3.7 m. The clock may also have been the lag spikes in a party, as its network work takes at most 1 ms. When word is late, riders stop short of walls. To be tried over the internet. |
| Mirror Race and Mirror Slopestyle | Asked for by the owner (27 December): under Event in the lobby, on every game's courses. The finished picture is mirrored, with what is heard left and right, and the stick and the shoves go the other way round, as in the games' ports; the race display and the names over riders stay readable. Mirrored runs have leaderboards of their own. |
| Freeride | Asked for by the owner (27 December): under Event in the lobby, on every game's courses, alone or in a party. No race, no time limit, no computer riders, no results and no leaderboard; Quit in the in-game menu is the way out. On courses of SSX (2000) and SSX Tricky, whoever gets to the finish fades out as the game does with who is lost, and rides on from the top. On an SSX 3 course the mountain below it is all there, as in Conquer the Mountain: any way may be taken at a station, from All Peaks the whole mountain. Whoever gets to the bottom, or to the end of a course that nothing follows (a slopestyle, a big air, a pipe), is back where they set off. Without its Big Challenges; to choose another peak there is Big Mountain, below. Try the ways at each station, the display, the music, and a party that is spread out. |
| Big Mountain | Asked for by the owner (27 December): a map of SSX 3's that is only listed under Freeride, with every peak, station and course of the mountain on it, from the top of Peak 3 (`ssx3/course/MOUNTAIN`). The in-game menu has Transport and Session points, which open the game's own two screens (`online/src/ssx3/game/fe/ovstatemap.cpp`, read from the player's `OV.LUI` and `MAPGFX`, without goals, locks, medals or prices): a location of any peak, which starts at its first session point, or any session point of the location the player is on. Whoever gets to the bottom has to pick where to go on, as in the game. Every player of a party goes where they like: their own machine has the part of the mountain that they are on. Riders of every game can use it, as the map comes with the course (`online::CourseMap`). Alone, the ride stands still while a map is up; in a party it goes on. In a party another player is only seen riding where this machine has that part of the mountain loaded, or else over the empty shape of it. It shook and its surfaces flickered (27 December): the game's avalanches set the camera again in the middle of a picture, to that of the last step, for all that is drawn after them, on every SSX 3 course; now they get the picture's own. Points are also worked out from the eye instead of the middle of the world, and depth is stored the way round that is exact far away. |
| A popup when no games are installed | Opening SSX Online without an installed game says so and how to install one, on the main screen, and OK goes to the Install button. While one is still being installed it says that instead. |
| A minute to finish once somebody has won | From the first finish on, whoever is still riding has a minute (also against computer riders), then is out and shown as DNF. SSX 3 shows it with its own end-of-race countdown ("Time Left", or "Waiting for players" once you are through), as its online races had it. Every machine works out the end from the same finish time, so nothing more is sent. |
| Outfit screens name the wrong button for going back | Found by the owner: both games' screens show circle now instead of triangle. |
| A username without a keyboard | A controller can type it on a keyboard on the screen now, and Start is Done there. |
| Vibration | Found missing by the owner: the controller shakes with each game's own strengths, for hits, landings and falls, unless Settings > Controls > SSX Online > Vibration is off. Checked by the numbers sent, not with a controller in hand. |
| Lobby sounds | Asked for by the owner: Settings > Audio > Online lobby sounds silences the room. |
| The character's picture in a lobby | Asked for by the owner: it stays beside the map's, also with the room behind it. |
| Lists of special boards | Found by the owner: the board stays in view while going through them. |
| Modifiers of a Single Event | Found by the owner: they no longer carry over into an online lobby, nor back. |
| Cheat characters say less | Asked for by the owner: as in the game they only grunt, and the announcers don't name them. |
| Drop-downs on the leaderboards | Asked for by the owner: whose maps, the event and the game played as are drop-downs, like Online Play's. |

### SSX 3

| Item | Notes |
| --- | --- |
| SSX 3's board trail on the other games' courses | Found by the owner. It was a stand-in of ours, thinner and paler than the game's and starting behind the board. It is the game's own now, from the board on, in the colour of the snow it lies in, and so is the snow that boards throw up there; what is scraped off ice is paler than the ice. |
| Streamers over the whole screen in spins | Found by the owner. They hang in the air where the rider was, and the camera flew right through them. They fade away close to the camera now, in every game. |
| The empty box after a race alone | Found by the owner. The box before the results shows the place as well now, as the game's does, next to the time and a new record. |
| Peak events stutter | Found by the owner. The mountain's next parts are read beside the race instead of inside a step (up to 280 ms before), and the drawing layer shares its work between threads, as the port does, which counts at large render distances. At 8 times the distance the first five seconds can still have one frame of about 40 ms. The race still stood still where a part begins when the disk was slow or busy (0.2 to 1.8 seconds); on a peak the whole mountain file (104 MB) is held in memory during the event now, so no race waits for the disk. The new part's textures go to the graphics card a few a picture while it is loaded ahead, instead of over a hundred at once when it is first seen (60 ms, now about 20). |
| Stutter and a jittering world | Found by the owner. SSX 3's course models and snow were worked out on the CPU and sent to the graphics card again for every picture, up to 320,000 vertices on a peak, so a picture took from 4 to 14 ms. They are kept on the graphics card now, as Tricky's courses are, and a picture only says where they are and how they are lit (`port/graphics_model.cpp`, `graphics_patch.cpp`; snow a rider's shadow lies on, and models whose texture scrolls, still go the CPU's way). With a limit of 240, a ride down Peak 1 went from between 105 and 225 pictures a second to 240 all the way, on the owner's computer. SSX 3's moving things (gates, lifts, signs, the 3D crowd) were drawn where the last step left them, from a camera between two steps, so they shook; they are drawn in between as well (`port/between_steps.h`). A race's frame limit goes by a fixed beat. The normal SSX 3 game still draws its courses the old way. `clock@0-1` in a scripted ride goes by the clock, as a player's does, to measure this. |
| Peak races don't go on to the next course right | Found by the owner, in a party and with computer riders, All Peaks among them. Computer riders and other machines' players no longer use up or set off the places that bring in the mountain's next part. Seen by scripted rides: Peak 1 to the finish, Peak 2 and All Peaks for most of the way. Found by the owner again in jams (27 December): the next part is loaded at one place and goes on at another below it, and who got past the second without touching it fell off the end of the hub over and over, or under Tricky's riding rode on with no course there. It goes on now when they are put back, or after 10 seconds in that part. A jam that doesn't load at all wasn't seen; who gets past the first place and the second still has no next part. |
| Peak races and showoffs | Asked for by the owner. A race and a jam (the game's name for a showoff) down Peak 1, Peak 2 and All Peaks, each its own entry in the map list; choosing one sets the kind of event, and changing the kind goes to the other. Each is every section a peak event goes through, loaded at once (0.9 seconds for Peak 1, 1.7 for All Peaks, and about a second more when the file isn't in the system's memory yet). A race goes from the peak's backcountry course to the bottom of Metro City along the hubs' peak race paths; a slopestyle event is the peak's showoff, into R&B or Style Mile (All Peaks' follows the race, as in the game), with the game's limits of 12 and 35 minutes. Riding lines are the game's own. A scripted ride of Peak 1's race reached the finish in 11:57 (the game's goal is 13:20). The sky stays the start's, where the game changes it on the way down. |
| Peak jams to the finish | Scripted rides finish all three (Peak 1 in 7:02, Peak 2 in 7:00, All Peaks in 25:51). On Peak 2 the course's line went through the fence in front of Style Mile's starting gate; computer riders are led round it now. In events for points, whoever is still riding when it ends keeps their score in the results instead of DNF. |
| Challenge items in peak events | Found by the owner. The challenges only put their things away on the part of the mountain a race began on. Each part does it now as soon as it is loaded. Seen on Metro-City in a Peak 2 race: the big gate is gone. |
| Computer riders down a whole peak | SSX 3 loads only the part of the mountain around the player, and has nobody else in its peak events. Computer riders further back fell through the mountain once their part was gone. Now one whose ground isn't loaded is moved along the course's way at the speed they had, and rides again where there is snow. This is ours, as the game has nothing for it. Seen with five on Peak 1. With a player who stays at the top, one of the five went on to the finish, and the other four got on only slowly about 2.5 km down. The owner saw them get stuck near the end of courses. At the end of Gravitude (ERA5) a peak race has a fence with arrows around the finish area, and the lines computer riders follow went straight through it: they are led round it now (`LeadRound`), as is the course's own way. And one who gets nowhere for ten seconds, such as behind a rock, is moved on in the same manner as those without snow. |
| Watching somebody on another course | Found by the owner. After this player's finish on a peak, the world follows the rider watched: when they are on a part of the mountain that isn't loaded, it goes over to the last loaded part that has them, as the game does when a rider gets there. Seen in a party on Peak 1, with the guest held back: the host's world went back up the mountain to where the guest was. |
| Waiting for the course | As the game does, a race waits when the course around the view, or the next part of the mountain, isn't loaded yet, instead of going on without it. The owner saw a race begin before the course could be seen: the first pictures take the graphics card up to several seconds, and the race, its sound and in a party its clock had begun by then. Now they are made behind the loading screen, and a party only starts once everybody has them. What a larger render distance shows at the start is loaded there too. |
| Course scripts and phone boxes | Found by the owner: not all worked. Metro-City's three phone boxes take riders on now, players in a party too. All scripts of the 17 courses were listed: what no test ride reached belongs to the challenges, but for 16 street lamps beside The Junction's course. If something else doesn't work, say which thing and course. |
| Sounds of the others in a party | Found by the owner: riders on other machines were all but silent. Their machine now says what there is to hear of them (what the board is on and how hard, landings, falls, grunts, boosts, punches, speech), and SSX 3's own sound code plays it, near the camera as in the game. Computer riders also grunt with voices of their own instead of the player's. Everybody in a party needs the new version. Measured, not yet listened to: the same ride with and without it differs only while others are near. |
| Sounds of announcers and riders | Super Uber and a full boost bar were only heard when called by hand in a test, and what riders say when bumped, punched or passed wasn't met on the test rides. |
| Other games' skies over the lobby | Asked for by the owner (25 December): when a map of another game is chosen, the gondola hangs in that map's sky, with its sun if it has one. A game hands out a course's sky alone (`Content::LoadSky`) and `HangIn` (`course_build.h`) puts it around the room. All ten SSX Tricky skies were looked at, from above and below, and have no holes. |
| Event modifiers | Event settings > Modifiers: boost, top speed, acceleration, jumps, rider size, getting up, auto reset and spectral mode. Each kind was raced on Snow Jam. With all of them on at once Ruthless wasn't finished without the reset button. |
| Flames, smoke and sparks to wear | The owner found them not working: the outfit screen showed none. It does now, with all five, and shows the board when that is what burns. |
| Rails that tip and move | The see-saw rails and logs (Snow Jam has five) tip as you slide along them and ease back, and rails on things that fall move along with them. Tried on one log of Snow Jam; an ordinary rail near one is no longer passed over for it. |
| Effects never held beside the game | Sparks from rails and rock, reflections on riders and on ice, tunnel light on riders, snow on the camera, snow glints and camera flashes, fog and other particles: all the game's own code, seen working, but not compared side by side. |

### SSX Tricky

| Item | Notes |
| --- | --- |
| Collisions | Found by the owner to be finicky. They go by the game's own tests now, triangle by triangle and with things' insides and backs, and so do things without a mass. Held against recordings of the port: places after a crash on Aloha half within 74 cm instead of 110, their speeds within 134 cm/s instead of 373. A landing still bounces about 0.84 of the game's, for a reason not known yet. SSX 3's riding on the other games' courses (the owner's reports, 28 December): Snowdream's start put the rider back at the gate, as a wall behind it does that until its script's first 4 s are over, which SSX 3's longer countdown outlasted; that clock now starts with the course's own countdown. And rails wiped riders out, as SSX 3 counts whatever is touched on a rail as hit head-on, while those games' rails run right past signs and posts: such things are now met at the angle they are really hit (`SolidShape::byRails`), and only from their front, as those games do it (`frontOnly`). Beside rails SSX 3's rider now falls where Tricky's doesn't at 0 of 70 places on Garibaldi (4 before) and 2 of 89 on Merqury City (7 before). SSX 3's own courses are as they were. |
| Tokyo Megaplex's metal | Found by the owner, riding it as SSX 3: its pipes and slides are metal now, without snow and grooves. |
| A lobby for SSX (2000) | Asked for by the owner (28 December): a party waits in the bay of the helicopter that brings riders up to Untracked. Only that is taken from the course, with its rotors turning as its script has them, and it hangs in the chosen map's sky, any game's. Its tail, nose and roof go away while the camera is behind them. The rotors are heard from the game's own bank, quietly; the slight sway is ours, as the game has none. Looked at from all sides, on both drivers, with up to six riders of all three games. Not seen between two machines. |
| A lobby in Tricky's style | Asked for by the owner: a party waits in the middle of the ring of screens where Tricky's menus let you choose the course, and looks at the chosen one's film, or at the picture of another game's map. The room is the played game's, so everybody sees the same. Not seen between two machines. Single Event has no room. |
| Time remaining in Tricky | Asked for by the owner. A Showoff on SSX 3's courses ends when SSX 3 has it, and once somebody is through, Tricky's display shows "Time left" and counts the last ten seconds, with beeps and the announcer. |
| Lighting on SSX 3's courses in Tricky | Found by the owner: riders were always in full sun. They have the same light as SSX 3's riders at the same places now. Not seen since: a tunnel of the backcountry. |
| Wind on SSX 3's courses in Tricky | Found by the owner (26 December): nothing told Tricky's riders of it. It pushes them now as it does SSX 3's, by that game's code. As in SSX 3, it only blows hard enough to be felt in the backcountry of Peaks 2 and 3. |
| Tokyo Megaplex: laps, and its wind tunnel under SSX 3 | Found by the owner: riders hung in the shaft. They come out at the top on all three laps now. |
| Turning to meet the landing between games | Found by the owner. SSX 3's riders now turn in the air to Tricky's slopes as they do to their own (4 to 10 degrees off). |
| SSX 3's courses in Tricky | Reported by the owner: they didn't work right. SSX 3's side of its courses runs under Tricky's riding now: gates, boosts, things to break, phone boxes, crowds, sounds, and what happens at the start of a race or showoff. A test rider finishes every course but the peaks. |
| Mixing the games, first round | Asked for by the owner ("things for SSX 3 and SSX Tricky that will make mixing and matching better"). Every course was raced and ridden for points by the other game's rules, 54 runs, none of which crashes any more: by Tricky's on Launch Time a rider who hit something that rolls did. Tricky's riders and computer riders jumped, sped up and were put back in the wrong places on steep SSX 3 courses, as those are measured on the level; now all of them finish. Who is put back before the same gap over and over is put past it. Tricky's courses have their sun with its rays, glowing lamps, falling snow and the lamps that colour the others' light, by either game's rules. More time picked up in a slopestyle is heard in Tricky and shown in SSX 3. Not checked: side by side with the port, or in a party. |
| Tricky's riders' voices under SSX 3's rules | Asked for by the owner. Who isn't in SSX 3 (Eddie, Luther, Seeiah and others) speaks with Tricky's own speech when they fall, bump, pass, jump far or finish. Whoever is in both games keeps SSX 3's. Heard in recordings, not by the owner. |
| Mix Master Mike | Asked for by the owner: Tricky's cheat character is in the list, with his turntable on his back and all his abilities, and rides under either game. The disc has one outfit and one board for him, so there is nothing to choose for him. He has no picture on the disc, and no computer rider takes him. |
| What only showoffs have, in Tricky's races | Reported by the owner (the course's start scripts). Each square of a course (`.ltg`) says which of its things only showoffs have; races don't show them, wake them up or let anybody hit them now (up to 332 on a course, such as the big snowflakes and the showoffs' rails). A race's own script comes before the things' scripts, and what does something as a rider comes near waits for one instead of being over by the start. |
| Hitting things on Tricky's courses | Reported by the owner: it was silent. Everything a rider hits is heard with its own sound now, and fireworks from as far as in the game. Checked on recordings by level, not by ear. |
| Light on the things of Tricky's courses | Reported by the owner: they were lit from the wrong side, as in the port before its fix, which is in here too now. |
| Riders' light on Tricky's courses | Riders went black in the shade on Garibaldi and Mesablanca. The light that the game keeps out of the shade stays now, and which lights reach where comes from the game's own lists (`.ltg`), not from how far away they are. Not held side by side with the game. |
| SSX 3's riders in Tricky | Asked for by the owner. They ride with Tricky's animations, tricks, abilities and voices, in their own size and on their own board; who isn't in Tricky rides as somebody like them. The voices weren't listened to. |
| What happens on its courses | All of the game's script commands run, under either game's riding: things that break, fences, ice, pickups, boosts, rails that switch, crowds, screens, gondolas, and the course's sounds. Not held side by side with the game. |
| Riders | All twelve with every outfit and board, under both games' rules, and Tricky's own screen to dress them. Not held side by side with the game but for Eddie on that screen. |
| Buttons in Tricky | Every button reached the riding as another one, so nobody could jump, boost or grab as they should. Mended. |
| Tricky's camera | The game's own, within 0.03 degrees of recordings of it in half of all steps. |
| Trails, spray and shadows in Tricky | Asked for by the owner: Tricky's own, for whoever rides under Tricky. Not seen yet: the stars of a trick boost. |
| Race display and results | The game's own, from the countdown to the results and their menu. |
| Tree tops of SSX 3 that break silently | | Reported by the owner, under Tricky's riding with computer racers. SSX 3 lets no hit on a thing sound while anybody's does, and a racer up to 100 m ahead counts, even too far off to be heard: in eight races 38 of the player's 125 first hits were silent for that, 8 of them on 30 tops. The player's own hit now only waits for their own last one, whoever's riding it is (`cSSXAudio::CollisionSound`); the normal game still has it as it was. Also fixed: how loud a hit is goes by the rider's speed, which was taken once Tricky had stopped them. Still the game's: DRA4's trees have no sounds of their own, their script plays one when they first break, which nobody hears again after a racer. |
| The world jittering under Tricky | Reported by the owner on SSX 3's courses. Tricky's camera tilts, and how far wasn't evened out between two steps of the ride as its place and direction are, so the sides of the picture jumped by up to 4 pixels (720 high) 60 times a second. It is now, on every course. |
| The orb on Tricky's boost bar | Reported by the owner: it has two sides. It was gone for half of each turn as it spins in the uber time, as what the game draws the other way round was left out. |
| The boost meter's place | Asked for by the owner: it and the fakie sign are back where the original has them, as in the port. |
| Sound and music | The game's own: board, wind, falls, the crowd, the announcer, what riders say, and music that follows the ride. |
| Tricky in a party | Two players and two computer riders finished Pipedream over a poor connection. Not tried: a punch between two players, and two real computers. |

### SSX (2000)

| Item | Notes |
| --- | --- |
| Boards of one kind are equally good | Asked for by the owner (27 December), for SSX Tricky and SSX (2000): any Freestyle, BX or Alpine board of a rider has the stats of that rider's best one of the kind, in races and on the outfit screens. So which one is a matter of looks, and only the kind counts; clothes never did. A rider's only board of a kind keeps its own stats, which in Tricky are often poor. Computer riders get nothing from their boards, as in the games. |
| Outfit screen | Asked for by the owner: an SSX (2000) rider is dressed on the game's own screen, from the disc: icons for OK, board and outfit, their stats and ranking, and the rider and board where the game has them. The trick book is dimmed, as there is none online. The sixteen other riders have it too, with the one outfit and board they have. |
| Outfit screens open at once | Asked for by the owner, for whom SSX (2000)'s took long. It was the hard disk: a dozen files, read after the rider's, and all 138 pictures of the game's menus decoded for one of them. Now rider and screen are read together, only the pictures it shows are decoded, and all of it is read ahead for whoever the player is on in the lobby (`app::OutfitsAhead`), for every game: 1.4 to 2 seconds became 0.06 with nothing in memory. Opened within the first seconds of the lobby it still says Loading. |
| Generic outfit screen | Asked for by the owner: Settings > Games > SSX Online > Outfit screen, for each game, Original or Generic (the launcher's plain list). It goes by whose rider it is, and changes while the screen is open. |
| Speed and trick boost sounds | Pick up a speed boost or a trick boost on a course, playing as SSX (2000) and as SSX Tricky: its sound plays and the announcer says so. Neither game's did. |
| Being put back on the course | Playing as SSX (2000) or SSX Tricky, press reset: everything fades to grey, the race display too, and the rider fades away with it, as in those games. SSX 3's stays white. |
| The board turning round | Playing as SSX (2000), ride backwards, slow down and turn forwards again: the board no longer jumps round for a moment. The game does this itself; SSX Tricky's own fix was taken over. |
| The trail over the board | Playing as SSX (2000), ride over ground that bends, such as up a ramp on Snowdream: the board stays on top of the snow and of its trail. It sank in, which showed the trail. Riders have their shadow on SSX (2000)'s own courses as well, where it was missing. |
| Riders too bright on other games' courses | The owner's report, 28 December. SSX (2000) paints its riders up to 191 and lights them less, SSX Tricky and SSX 3 up to 128 with more light, so its riders were half as bright again on their courses, and theirs too dark on its. Each game now says what its white is (`Content::PaintWhite`), and a rider is painted for the course's, or the waiting room's, when they are read (`online::Repaint`). A game's own riders on its own courses are as before; SSX (2000)'s Mac at Snowdream's gate looks as in the game itself. |
| Fonts and brightness by game | Settings > Games > SSX Online, under "When ... is played": Fonts for each game (Original, Scaled or Vectorized) and Brighter HUD for SSX (2000). They change at once, also during a race, and leave the games' own settings alone. |
| The other sixteen riders | Asked for by the owner: Luther, Anton, Claude, Moses, Guy, Spike, Mike, Ron, Troy, Willy, Polly, Macy, Molly, Chase, Saskia and Ruby are under SSX (2000) in the character list, with their one outfit and board, and ride under any of the three games. They are slower than the eight and don't speak, as in the game, and computer riders can be them. The disc has no portraits of them, so the list shows their first letter. |
| Playing as SSX (2000) | Pick SSX (2000) as the game: riding, tricks, points, camera, computer riders, race display, results, sounds, announcer, voices and music are the game's own, alone, against computer riders and in a party, on all three games' courses. |
| Its eight courses | Asked for by the owner. They can be raced and ridden in slopestyle as SSX 3 or SSX Tricky, with what moves, breaks, cheers and blows on them, rails, pickups and sounds, run by the game's own code. A script finishes every one under both games. Only the starts of Snowdream and Tokyo Megaplex were compared with the game itself, the sounds not by ear, and no party has been on them. The warm-up course isn't listed. |
| Light, flags, fences, ropes | Asked for by the owner (27 December): floodlights light the riders, flags and fences wave and bend, the gondolas on Snowdream hang on ropes, and gondolas and aircraft are on their way from the start. Signs and screens with moving pictures were found to work on every course, in the release build too: which one stood still for the owner isn't known. |
| Laps, checkpoints and scripts under Tricky | Found by the owner. Tokyo Megaplex's laps count as Tricky's own do, and every course's checkpoints show and give their seconds. Glass signs burst into pieces, under either game: the files leave off a number of that command that nothing reads, and it was refused for it. Every script command of the eight courses was held against the game's code. Riders who have fallen are taken along by Megaplex's tube too (not tried in a race). |
| Its eight riders | Bodies, suits and boards, in the lobby, on the outfit screen and in races as SSX 3 or SSX Tricky. Looked at: all eight on Mesablanca under one of the two games. No party has had them. |
