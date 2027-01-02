# Release notes

What each version brings to players, newest first. The text of a version is also what the launcher shows when it offers it.

## Next

**New**

- SSX Online: Room settings has **Next game** and **Next map** apart, each picked by the host or the winner, or voted on. So a room can stay with one game while everybody votes on the map, or the other way round.
- SSX Online: **Chat** in Room settings turns the lobby's chat off for everybody in the room.
- SSX Online: the lobby says so when the server has turned chat off.
- **Download mods** has its first mods: the outfits and boards for SSX Tricky from Tricky Hub, made for OpenTricky. They are converted as they are downloaded, bump and gloss maps included. Each shows a picture of what it looks like. Zips of them you already have can be dropped on the window.

**Changed**

- SSX (2000), SSX Tricky, SSX 3 and SSX Online draw the course twice as far by default now (**Render distance** on Far). If you picked another distance yourself, it stays.
- Settings: categories open and close, and stay as you left them.
- Settings opened from a game's menu start on that game. In SSX Online they start on what you can set for the game you ride as.
- Settings has a **Mods** page: each game's mods, to turn on and off (while a game runs too: **Restart to apply** starts it again with them), and a button to the Workshop. The Launcher page has categories too.
- The bar of games in Settings scrolls once there are more than fit, and fades out on the side where it goes on.
- The launcher fits screens that are not wide, such as 4:3, 5:4 or upright ones: everything gets smaller there instead of running into each other. With UI scale at 125%, SSX Online's menu, the lobby and Direct Connect have room for everything.
- SSX Online: End Event asks first, as it ends the event for everybody.
- SSX Online: AI opponents ride on when the player whose PC ran them leaves the race. Another player's PC takes them over from where they are, instead of them showing as DNF.
- SSX Online: votes for the next game and map stay after an event. Nobody has to vote again unless they want something else.
- SSX Online: riding SSX 3's logs and pipes as SSX Tricky or SSX (2000) goes by how thick they are, and riders go round their bends instead of sliding off.

**Fixed**

- SSX Online: as SSX 3, riders slid off the rails of SSX Tricky's and SSX (2000)'s courses in bends.
- SSX Online: the sun's rays on SSX Tricky's courses were twice as strong as in the game, and SSX (2000)'s sun only half as bright. No more than the ten nearest lamps glow at once, as in both games.
- SSX Online: as SSX Tricky or SSX (2000), whoever came to the finish very slowly could be stopped right on the line without having finished.

## 0.0.10

**New**

- **Install Extras**, under the Workshop: installs Bl4ckH4nd's texture packs for SSX (2000), SSX Tricky and SSX 3 from the files you downloaded, and switches them on and off. The **i** beside each says what it adds to the game.
- **Xbox textures for SSX Tricky**, in Install Extras: made into a mod from an image of your own Xbox disc (USA). Riders and boards are twice as sharp, with bump and gloss maps, the snow has relief, and many of the menu pictures have cleaner colours. Where the Xbox's are coarser, as on the courses, the PS2's stay.
- Mods are read straight from their zip, so a game with a mod of thousands of pictures starts in seconds the first time, and takes less space.
- New texture packs for PCSX2 go to the top of the Mod List, so that your other mods show over them.
- Mods: pictures can be painted at normal brightness now, with `"format": 2` in `mod.json`. `--export-textures` writes them that way too. Older mods look as before.
- SSX Online: two new event settings, both on at first. With **Rider collisions** off, riders go through each other and can't punch (a Knockdown always has them). With **Shared collectables** off, everybody has their own multipliers, boosts and snowflakes, and nobody can take them away from you.
- Mods: textures can have bump and gloss maps (`0000_b.png`, `0000_g.png`). In SSX Tricky so far: both on riders and boards, bump maps on the snow too.

**Changed**

- As SSX Tricky and SSX (2000), how far ahead or behind you are at a checkpoint no longer comes up in a race. It is shown in a Time Challenge, against the ghost there.
- SSX Online: Opponents in the event settings are called AI opponents.

**Fixed**

- SSX Online: who finishes and then leaves the party keeps their time or points and their place in the results, instead of showing as DNF or Left.
- Linux: started from Steam, it uses X11, as Steam gives a window on Wayland the desktop's buttons instead of the controller's. Thanks to Noah Baxter.
- Long names of options no longer run into the arrow beside them.

0.0.10 is required for online play.

## 0.0.9 (hotfix)

**Fixed**

- SSX Online no longer crashes after a race as SSX Tricky in which you watched somebody once you had finished.
- Pressing Back on the loading screen no longer takes you out of a party's race at once: it takes a second press.

0.0.9 is required for online play.

## 0.0.8 (hotfix)

**Fixed for RecompLauncher**

- SSX Online can be started from it, and so can our launcher, with the Workshop and the memory cards.
- It only asks for a disc when the game isn't installed there yet.
- Started without RecompLauncher, that copy keeps its games and saves.

**New**

- **Field of view** for SSX (2000), SSX Tricky, SSX 3 and SSX Online, a slider for each on Settings > Games. It changes while you play.
- **Download mods** in the Workshop: a list of mods by game and kind, which the launcher downloads, checks and adds for you. It starts out empty: the first mods come soon, without an update.
- Online Play has a button for the SSX Universe Discord.
- After a crash there is a log of it in the `Logs` folder, also with Debug log off.

**Better, in SSX Online**

- Boards and outfits from another game should no longer turn into noise now and then.
- Time Challenges have no score, trick points or point sounds any more. As SSX 3, the time to beat no longer covers anything, and as SSX Tricky, the clock shows while there is no time to beat yet.
- Watching somebody on an SSX 3 peak is smooth where one part of the mountain leads to the next, and the music, the colours, the sky, the weather and the sounds go by where they are.
- As SSX 3, a combo that is still on as you cross the finish counts.
- The name over a ghost is smaller.
- The lobby no longer shows the split-screen places behind it while Chat is off.
- Guests can join a room in Online Play by its code, without signing in. They can read the chat but have to sign in to write, and the lobby shows who is a guest.

0.0.8 is required for online play.

## 0.0.7

**New**

- **SSX Universe for Linux and the Steam Deck**, as one AppImage for Ubuntu 22.04 and newer systems. It updates itself like the Windows version. Thanks to boziroland, who did much of the work.
- **Time Challenge**, a new event in SSX Online for every game and map, alone or in a room. Beat your best time or a ghost's, starting with a full boost meter. Times share the Race leaderboards.
- **Knockdown can be played as SSX Tricky and SSX 3** too, not only as SSX (2000).
- **RecompLauncher support:** it can install SSX Universe, set up SSX, SSX Tricky and SSX 3 from your own disc images, start them and keep everything up to date. Nothing changes if you don't use it.
- **Brightness, sharpening and 90 FPS** in the settings. Brightness is one setting for every game and SSX Online.
- **Clear a game's kept disc image** to save space, on Settings > Games. You can still play the game.

**Better, in the launcher and games**

- Borderless is the usual window mode, and the launcher takes on the style of the game you played last, unless you've chosen otherwise.
- One press in the menus no longer counts twice.
- The mouse cursor is hidden while you play.
- SSX 3 no longer puts the same character in a race twice.

**Better, in SSX Online**

- Loading screens say which event you're playing, and whether it's mirrored.
- You can delete your own runs on the leaderboards, result and ghost. It asks first, and if you are signed in, the run goes from the online leaderboard too.
- In Single Event, the ghost is picked from a drop-down.
- Fallen trees and other rails on SSX 3's maps, such as Happiness, are as easy to grind as SSX Tricky as they are in SSX 3.
- Older runs as SSX Tricky or SSX (2000) on other games' maps are marked with their version.
- In split screen, the other players' sticks and D-pads no longer change their character in the lobby. Square (or X) still opens the character list.
- Online Play tells you when your version is too old for it.

0.0.7 is required for online play.

## 0.0.6

**New**

- **Texture packs made for PCSX2** can be added in the Workshop as they come, for SSX (2000), SSX Tricky and SSX 3.
- **Level mods for SSX Tricky** get a wheel of their own: press Circle on Select Venue. Each course keeps its own best times and scores. Add older level mods again to get them on it.
- **Painted clothes and boards in SSX 3 itself**, in Equip Gear. You need to own the piece, or a board of that type.
- **Texture mods in SSX Online.** Only you see them.
- **The Mod List shows which mods clash**, and which of them wins.
- **Knockdown**, a new event in SSX Online from SSX (2000): shove the others off their boards. Most hits, less your own falls, wins.
- **Chat in the lobby** of Online Play and Direct Connect: press M, or Square on a controller. Swearing and links are starred out. In Room settings you can mute a player, or report one in Online Play. It isn't private: whoever runs the server could read it.
- **Menu sounds** in the launcher's own style.

**Better, in the games**

- SSX (2000) draws 15 to 20% more frames a second. Its fences no longer come apart, and World Circuit has Restart in the pause menu.
- Texture filtering no longer crashes games on Windows 10.
- Under Wine and Proton, Vulkan is used unless you pick another Graphics API.

**Better, in SSX Online**

- A new best run says so at the finish, and is sent at once.
- Computer riders only take the places that players leave free.
- Those who watch see how long the others still have, and left and right go through the riders by place.
- The kind of event and the game are picked from drop-downs, and a vote can be Random for one game's maps.
- Riders no longer get stuck where they are put back on the course, or face backwards on SSX (2000)'s Pipedream.
- The leaderboards open on the right game's runs.
- Showoffs on other games' courses no longer end with 0 points.
- Replays of party races on another game's map no longer drift from what happened.
- Races no longer freeze as they begin when the games are on a hard disk.

0.0.6 is required for online play.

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
