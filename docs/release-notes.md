# Release notes

What each version brings to players, newest first. The text of a version is also what the launcher shows when it offers it.

## Next

**New**

- **Texture packs made for PCSX2** can be added in the Workshop, as the `.7z` they come in, a zip or a folder, and are used by SSX (2000), SSX Tricky and SSX 3.
- **The Mod List shows which mods change the same things**, and which of them wins. A mod can say which others it needs.
- **Painted clothes in SSX 3 itself.** What you paint in the Outfit Studio is now in Equip Gear too, right after the piece it was made from. You need to own that piece. Boards from the Board Studio are there as well, for every rider, after the game's boards of the same shape.
- **SSX Tricky's level mods are courses of their own.** Press Circle on Select Venue for a wheel with all of them, beside the game's own. Each keeps its own best times and scores. A mod can bring several, each in a folder of its own with a small text file for its name, location, length, picture, loading screen icon, sounds, cameras and more. Level mods added in an earlier version still replace the game's courses: delete and add them again to have them on the wheel.
- **Textures in SSX Online**: mods that change nothing but textures can be switched on in SSX Online's mod list. Only you see them.
- **Chat in the lobby** of Online Play and Direct Connect: press M (Square or X on a controller) or click the box at the top right. Swearing, links, addresses and phone numbers are starred out for everybody. Room settings > Mute a player hides what somebody writes. In Online Play, Room settings > Report a player sends it to whoever runs the server. Settings > Games > SSX Online turns the chat off.
- **Direct Connect takes up to 32 players** (Room settings > Most players), 16 before. Everything goes through the host's connection: for 32 riders it needs to upload about 10 Mbit/s, for 16 about 4 to 5.
- **Knockdown (SSX OG)**, a new kind of event in SSX Online: SSX (2000) has all of it but no menu that leads to it. Shove the others off their boards on the way down; whoever has the most hits, less their own falls, wins. The computer riders go for everybody, and shoves are harder. A clock counts down to its end, when everybody's hits count wherever they are, and a table shows who is just before and after you. It is played as SSX (2000), on any map, with no ghosts or leaderboards.
- **The launcher's own style has menu sounds**, as the games' styles do. They follow Settings > Audio > Sound effects.

**Better, in the games**

- SSX (2000) draws 15 to 20% more frames a second, and about a third more with 64 riders.
- In mirrored races of SSX (2000), forward and back are no longer swapped in the starting gate.
- Texture filtering no longer crashes games on Windows 10.
- Under Wine and Proton, SSX Universe uses Vulkan unless you pick another Graphics API.
- SSX (2000)'s fences no longer come apart where riders hit them.
- World Circuit in SSX (2000) has Restart in the pause menu, and there as on the results it starts the same heat again, no longer the quarter final.

**Better, in SSX Online**

- **Replays of party races on another game's map** no longer drift off, and such a run is no longer called not valid when it is.
- A new best run says so in the corner as you finish, and again once it is on the leaderboards. It is sent at once, no longer only after you leave the race.
- Coming to watch a race that is already on down a whole peak of SSX 3 (All Peak and the like), the mountain is there wherever the riders are, and no longer empty.
- Whoever watches sees how long the others still have once somebody has finished, also when they came after that. The clock stops when who they watch is through, or the race is over.
- A showoff as SSX (2000) against others no longer shows the medal for the points, whatever the place: medals are for riding alone, as in the game, and with others it is the place that counts.
- Computer riders in a party only take the places that the players leave free: a room for 6 never has more than 6 riders.
- Those who look after the server can take control of any room they are in, set its event and settings like a host, give that to another player and take it back (Room settings > Look after this party). Their rooms can have up to 32 players.
- Single Event waits a second at the start, after the loading screen and after a restart, before the countdown begins.
- The kind of event and the game are picked from drop-downs in the lobbies.
- In a vote, Random is right below No vote, and each game's maps have a Random of their own, for any map of that game.
- Watching the others, left and right go through them by place, from first to last.
- Riders no longer start facing backwards further down SSX (2000)'s Pipedream when there are more than two: they line up in front of its gate.
- The leaderboards start each game's maps with the runs played as that game: SSX 3's showed those of the game played last, often none, until Played as was changed. An answer that fails to come no longer puts the server's boards away.
- Played as SSX (2000), riders who are put back on the track of All Peak no longer land kilometres further down.
- The wheels that show how a party's vote went say below them which kind of event it is.
- Riding as in SSX 3, whoever fell past the end of a side route on Gravitude was put back over the same drop for ever. They now come back further up, as in the game.
- Riding as in SSX 3, whoever is put back on the course by the game again within five seconds is put a little further down each time, so that no place can hold you. The reset button doesn't do that, and no longer does with SSX Tricky's and SSX (2000)'s riding on other games' courses either.
- Riding as in SSX Tricky or SSX (2000), a showoff on another game's course no longer shows 0 points for a longer run that finished in time.
- Out of time in a showoff on your own, SSX Tricky's and SSX (2000)'s results say DNF in place of 0 points.
- Races no longer freeze for up to a second and a half as they begin when the games are on a hard disk.

## 0.0.5

**New**

- **Make your own characters (beta)** in the Workshop: start from a rider, swap the head, top, hands, legs and feet with those of riders from all three games, paint each piece, and ride as them in SSX Online. They ride exactly like the rider you started from. Runs with them don't go on the leaderboards, and some pieces don't meet perfectly yet.
- **SSX 3's DJ** is on the radio in SSX Online: he opens events, says which song plays, on every game's maps, and talks at the lodges in a freeride. DJ speech, on SSX Online's page of the settings, turns him off.
- **The games' loading screens** in SSX Online: you see that of the game you play as.
- **Running man**, a modifier for SSX (2000) in SSX Online: everybody runs, with the board on their back.
- **Up to 128 opponents** in Single Event. With more than 6 the run isn't kept.
- The lobbies say when a run won't leave a ghost or go on the leaderboards, and why.
- **Stick sensitivity** under Settings > Controls, for every game and SSX Online. 133% is what PCSX2 has.
- In split screen the other players can open the character window with Square and the outfit screen with Triangle.
- **F3 twice** shows everything about each frame: how evenly they come and what the time goes on.

**Better, in SSX Online**

- Races begin smoothly: the loading screen stays for at least three seconds while everything for the start is made ready.
- After a party's vote, the wheel for the game turns first, then the one for the map.
- SSX 3's music follows the ride as in the game: drum loops take over in long jumps, and it no longer gets stuck in one part of a song.
- Big races run faster, above all as SSX 3 and in split screen, and places from the tenth on fit on every race display.
- A replay or ghost from an older version says which one it is from.

**Fixed, in SSX Online**

- As SSX (2000) and SSX Tricky, a flip together with a spin works as in the games: on the d-pad the rider finishes the 360 by themselves once you let go, and on the stick it is no longer slower than on the PS2.
- The starting gate was silent as SSX Tricky or SSX (2000) on other games' maps, and forward and back were swapped in it in mirrored events.
- In the backcountry their riders sit in the snow before the start, instead of waiting in a gate that isn't there.
- Because of these, some best runs as those two games are marked as from an older version.
- Replays of parties from older versions showed 0:00.00 as your finish time.
- The pictures of SSX Tricky's characters were squashed on the leaderboards.

**Changed**

- The window that offers an update scrolls, so all of what is new can be read.
- Everybody in a party needs the same version, so update together.

## 0.0.4

**New**

- **Modifiers for SSX Tricky and SSX (2000)** in SSX Online: boost that never runs out or none at all, no top speed, floaty jumps, and riders from tiny to giant. They are under Event settings, and runs with them don't go on the leaderboard.
- **A new icon** for the program.

**Better, in SSX Online**

- SSX 3's riders can do handplants on SSX Tricky's and SSX (2000)'s maps, on every rail that can be ridden.
- Riders of SSX (2000) and SSX Tricky keep their type of board (BX, Freestyle or Alpine) when you play them in the other game, extra riders included.
- Once everybody in a party has loaded, the course shows for a second before the start.

**Fixed, in SSX Online**

- The boost pads on SSX (2000)'s Tokyo Megaplex work, whichever game you play it as.
- Riders' feet stay on boards from the other games.
- SSX 3's smaller and larger riders no longer look squashed or stretched in the lobby.

**Good to know**

- **Everybody in a party needs 0.0.4.** It can't join parties of 0.0.3, or the other way round.
- **Modifiers in a party** count while the host picks the next map, not with a vote or when the winner picks.
- **Some of your earlier runs** in SSX Online are marked as of an old version, as the riding changed: those as SSX Tricky or SSX (2000), those on their maps, and those as SSX 3 on them. They stay on your leaderboard.
- **Online Play isn't open yet.** It is in the menu, and says that the official server is offline. Direct Connect works as before.

## 0.0.3

**New**

- **SSX 3 clothes.** The Workshop's Outfit Studio now paints them too, one piece at a time: a top, a hat, a pair of boots. Each can have its own icon, picked from a file or captured from the piece. One mod can hold as many as you like. They show in SSX Online, not yet in SSX 3 itself.
- **Discord activity.** While Discord runs, your profile there shows the game, the map and the event you play. Settings > Launcher > Discord activity turns it off.
- **Texture filtering** (Settings > Graphics) keeps snow, ice and signs sharp further away, up to 16x, in every game and SSX Online. It is off at first.
- **Debug log** (Settings > Launcher) writes a log file that you can send when something goes wrong, with a button to its folder.
- **The ` key** opens a console with the log, over the launcher or a game, where commands can be typed. `help` lists them.
- **SSX Online**
  - **Race info.** Pausing shows the map, the event, the game and how everybody is doing. Hold Tab, or press the right stick in, to see it while you ride.
  - **Room settings.** In a party's lobby: how many can play (up to 16), whether new players are let in, who picks the next game and map (the host, the winner or a vote, whose outcome two reels show while the race loads), and how long the others have once somebody has finished. Hosting 16 takes about 5 Mbit/s of upload.
  - **Public rooms.** Turn on Public in Room settings, and others on your network find the room under Direct Connect without typing an address.
  - **Watch a race that is on.** Join a party in the middle of a race and press Watch in the lobby. Left and right go to another rider.
  - **Replays.** Your last ten races with others can be watched again, with the camera on any of the riders. Keep the ones you like for good. Races with more than 6 others aren't recorded.
  - **Your ghost in a party.** Your best run of Single Event on the same map rides beside you. Only you see it. Settings > Games > SSX Online > Ghost turns it off.
  - **Runs in a party count.** Your best ones go on your leaderboard and keep a ghost, except in races with more than 6 others.
  - **For hosts:** End Event takes everybody back to the lobby, and a party can start before everybody is ready.
  - **Your username** is now set on the Direct Connect screen.

**Better**

- **SSX (2000)'s effects** are closer to the PS2's: trails of sparks, falling snow, the light around lamps and the sun's glare.
- **SSX Tricky's effects** are as strong as on the PS2: fireworks, sparks and clouds. Trick boost stars no longer run out in races with many riders.
- **SSX Online:** other riders no longer jump about or sink into the snow over the internet, and split screen shows a beam of light where the other players are as SSX Tricky or SSX (2000).
- **No console window** opens with the launcher any more, unless it is started with options.

**Fixed, in SSX Online**

- The camera leaned the wrong way on slopes as SSX Tricky or SSX (2000), as if the world tilted.
- As SSX Tricky, riders with full abilities had more than their own most. Your earlier runs as SSX Tricky are marked as of an old version.
- The outfit screens of SSX Tricky and SSX (2000) show the stats your rider has in the event.
- Finish times were up to 0.01 seconds apart between the race and the leaderboard.
- Other riders' board trails faded out as SSX (2000), and annoyed riders had no exclamation mark as SSX Tricky.
- Boards showed through start gates, gates opened late for riders of another game, and riders stood in each other on SSX Tricky's Pipedream.

**Good to know**

- **Online Play isn't open yet.** It is in the menu, and says that the official server is offline. Direct Connect works as before.
- **Everybody in a party needs 0.0.3.** It can't join parties of 0.0.2, or the other way round.
- **The download is portable now:** it comes with a `portable.ini`, so games, saves and settings go in `Data` beside the program. An update inside the launcher leaves this as you have it. If you unpack the download over a copy that has no `portable.ini`, leave that file out, or the launcher won't look where your games and saves are.

## 0.0.2

**New**

- **SSX Universe updates itself.** The main screen says when there is a new version, and nothing is downloaded before you press Update.
- **Up to 128 riders** in a single race of SSX (2000) and SSX Tricky (Settings > Games).
- **SSX Tricky's saved replays play.**
- **SSX Online**
  - Checkpoints give their extra seconds in every game, on every course.
  - Whoever runs out of time in a showoff or slopestyle hasn't finished, and SSX 3's race courses give more time for slopestyle.
  - Players start with full abilities in every game.
  - Other players stay on the rails that they ride.
  - Parties need less of your connection, and other riders are shown closer to where they are.
  - A bad connection shows by the player's name. Whoever loses theirs keeps their place for 45 seconds.
  - The race can go on when the host leaves, for players who turn on "Go on if the host leaves". They are told each other's network addresses, so it is off at first.
  - Leaderboards go by game, mode and map, with a button to your own best. Runs from an old version are marked.

**Fixed, in SSX Online**

- Races as SSX (2000) and SSX Tricky no longer freeze because of their sound.
- Punches work between players in SSX (2000) and SSX Tricky.
- A rider you watch no longer seems to have finished before they have.
- SSX 3's boost trails stay on the board in a jump, and its finish shows the points in slopestyle.

**Good to know**

- **From 0.0.1 this one is by hand:** unpack the zip over your old folder. Your `Data` folder stays as it is, with your games, saves and settings. From here on the launcher does it for you.
- **Everybody in a party needs 0.0.2.** It doesn't play online with 0.0.1.
