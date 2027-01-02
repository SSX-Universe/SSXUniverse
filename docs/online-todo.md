# SSX Online: shared to-do list

A working list for the project owner and the agent, like [the SSX 3 port's](ssx3-port-todo.md) but for SSX Online only.
Open work is at the top. What is done is taken out: what was done, and how, is in the commits, and what it brought to players
in the [release notes](release-notes.md). What is done but was never tried in earnest stands under "Still to be tried". The
plan behind it is ROADMAP Phase 9, the reasons are in [ADR 0006](adr/0006-ssx-online-engine.md).

Every part is split by whose work it is:

- **Every game**: the menus, the lobby, parties, the network and the engine. It is done once and all games get it, so it must
  not lean on one game.
- **SSX 3**, **SSX Tricky** and **SSX (2000)**: a game's own courses, riders, riding, race display and sound, in
  `online/src/<title>`. What is done for one says nothing about the others. The games' ports have lists of their own:
  [SSX 3](ssx3-port-todo.md), [SSX Tricky](tricky-port-todo.md), [SSX (2000)](ssx-port-todo.md).

An item whose cause isn't known yet stands under "Every game" until it is found to be one game's.

Reviewed on 31 December 2026, against the code of 0.0.5.

## Open

### Every game

#### Faults

| Item | Notes |
| --- | --- |
| The camera leaves a pipe | Seen on Tokyo Megaplex ridden as SSX 3, and again on 31 December: high on a pipe's side the game's camera ends up outside it for a moment, and the rider can't be seen. `--online-course=tricky/course/megaple --online-game=ssx3 --online-rider=ssx3/rider/mac --online-opponents=5 --online-ride=race@0-1,follow@0-60000,up@0-60000 --frames=2000` shows it. |
| Outfit screens and swapped buttons | With "Swap confirm and back buttons" on and Button prompts on Original, the games' own outfit screens still show cross for select and circle for back, as those pictures are the games'. With any other choice of prompts they are right. |
| Into the snow at a gate | On Elysium Alps an SSX 3 rider stands partly in the snow at the gate until the race begins (seen again on 31 December). |
| Halos are too strong | Reported by the owner (2 January 2027): lights' halos on SSX Tricky's courses are much stronger here than in the game itself, and probably on SSX (2000)'s as well. Compare with the ports; see also "Effects the shared renderer draws" under SSX (2000). |
| Laps for standing about | On Tokyo Megaplex as SSX Tricky, a rider who set off right at the finish and hardly moved there was given a lap a second and finished after 13 s. Found with `--online-start=8.26,-41.99,-468.39,68.9` and `--online-ride=down@0-60000`; it isn't known whether it can happen in a race from the gate. |
| SSX 3 riding falls off other games' rails | Reported by the owner (2 January 2027): ridden as SSX 3, riders easily fall off SSX Tricky's and SSX (2000)'s rails while boosting, for no reason that can be seen. |
| SSX Tricky and SSX (2000) riding on SSX 3's rails | Asked for by the owner (2 January 2027): it has to take the thickness of SSX 3's rails into account. |

#### To build

| Item | Notes |
| --- | --- |
| Votes that stay | Asked for by the owner (2 January 2027): keep everybody's votes for the next game and map after an event, instead of starting over without any. |
| Time challenges on the server | Live since 0.0.7. SSX 3 also has one against a single rival, which isn't here. |
| A room's name for guests | In a room that the server runs, a guest sees "Server room" in the lobby instead of the name the room was given, as the server tells them only the code. |
| Delete run: say that it can't be sent again | The question (`LauncherApp::OpenDeleteRun`) says that it can't be undone, but not that the server refuses that run from then on. |
| A run that rides differently since 0.0.6 | One of 110 on the server: Aloha as SSX (2000), slopestyle, run 9d99d00c562bb82e, from 148.3 s. The riding number was left alone. Find what changed. |
| Maps with their own game's sounds | Asked for by the owner (27 December): a map should sound as in the game it is from, whichever game is played on it. In some places the played game's nearest equivalent is heard instead. |
| Settings per game for the lobby's look | Asked for by the owner (26 December). Which settings is to be asked before starting. |
| Player icons all alike | Asked for by the owner (23 December): the players' icons should all be of one kind, everybody's a head. The disc has no pictures of SSX (2000)'s sixteen extra riders, whose first letter is shown. |
| How well computer riders do | Asked for by the owner: more steps than Easy, Medium and Hard, or harder ones; to be agreed. |
| Abilities on the leaderboard | Best runs don't say at which level of abilities they were ridden. The most is the usual since 29 December, so older times were mostly ridden with less. To be agreed: show it, or rank them apart. |
| More game modes | Asked for by the owner (23 December): such as hide and seek, a running mode and hot potato. Their rules are to be agreed. |
| Easter egg outfits | Asked for by the owner (23 December). Which ones, and of which games, is to be agreed. |
| Earning outfits | Everything can be worn at once, as there is no money or shop. Whether there should be is to be decided, for every game alike. |
| Tournament and Speedrun | Not for a while: the owner had them taken off the menu (26 December). Add them to `kOnlineMenu` (`launcher/online_screen.h`) once there is something behind them. |
| Frame rate on slow machines | SSX 3's drawing code here is behind the port's in places, and its loops run on one thread (`game/port/workers.h`), which matters most on phones; nothing has been measured on Android. The debug log says where a race's frames spend their time (`app/src/frame_times.h`). |

#### Online play and the server

| Item | Notes |
| --- | --- |
| Rooms on the live server | Online play has been on since 31 December, with rooms for 0.0.4 and 0.0.5. To try with 0.0.5: one race and one showoff room, that both keep to their kind of event, and a run that reaches the leaderboard. |
| Left out of the server's side | A new code for a party, other players' profiles, signing in on Android, and official mods. A server nearer to the players would do more against the delay than anything in the game. |
| Punches taken on trust | To review; the owner left it as it is (28 December). The puncher's machine says that it hit, and that of the one who was hit decides what comes of it. Each game turns down hits from too far off, too hard or too many, but none asks whether the other one was punching at all, which a changed game could make up. SSX 3's is told who punches (`ElsewherePunches`), so it could. |
| Runs beside riders of a missing game | How large and how strong somebody else is counts when they touch, and a machine without their game can't know it. A party run from there comes out "not valid" on one that has all the games. Before the server checks such runs, the race file has to say who was only a stand-in, or players tell each other those numbers. |
| Runs with custom characters | Not kept for the leaderboards for now, nor those of anybody who rode beside one (the owner's decision, 30 December). |
| Steadier online play | Left as ideas: taking the computer riders over sooner than after 45 seconds when their player's PC drops out without a word, coming back after the program was closed, and riders far off told of less often. Put aside by the owner: direct connections between players, who would learn each other's address. |

### SSX 3

| Item | Notes |
| --- | --- |
| Drawing compared with the port | Found by the owner: a pass over how courses, riders and effects are drawn, against the port's pictures; there are many small differences. |
| Several special effects at once | Asked for by the owner (23 December): wearing more than one of the Special FX pieces (flames, smoke, sparks) at the same time. |
| The last ten seconds | In events with a time limit the game ticks them away; SSX Online doesn't yet. |
| Conquer the Mountain online | An idea of the owner's. What it needs is to be agreed. |

### SSX Tricky

The plan and what was agreed about it are in [plans/tricky-online.md](plans/tricky-online.md).

| Item | Notes |
| --- | --- |
| Landing sounds | Reported by the owner (27 December): sometimes a landing isn't heard. In 164 landings on three courses every one played its sound; soft ones, along the slope, are very quiet by the game's own curve. |
| Rail riding | Asked for by the owner (2 January 2027): SSX Tricky's rail physics need going over as a whole. Hold them against the port. |
| Riding against the game | The ride from the gate leaves the game's after about 70 steps, not yet known why, Eddie on Alaska is further off than Mac elsewhere, and a landing after a crash bounces about 0.84 of the game's (`--online-check-ride`, in the plan). |
| Faces under the other games | They move when Tricky is played, but not those of its riders under SSX 3's rules. |
| Outfits between the games | What an SSX 3 outfit burns or smokes with isn't shown in Tricky. What the shiny outfits mirror is always the menu's picture. |
| Small things left out | The flights over the course before a race; choosing one of the pause menu's four camera views; the help on how to do an uber; more than 16 riders in the results; the smoke on the outfit screen's stage and that screen's and the lobby's own sounds and music. |

### SSX (2000)

| Item | Notes |
| --- | --- |
| Crashes held against the game | The riding is the game's own to thousandths of a cm/s ([ssx-online-2000.md](plans/ssx-online-2000.md)). Only crashes on Tokyo Megaplex go further apart (half within 10 cm, some by metres), which wasn't looked into. |
| Effects the shared renderer draws | Falling snow spread as the PS2's program left it, and lights' halos and the sun's glare getting smaller as they are hidden, as the port has them now. |
| Snowfall on Untracked | For the owner to say: the game rolls for it, with a chance of 30 %. Should it always snow there? |

### Later games

One at a time, once their decomps are ready: courses, riders and outfits first, then the style of play.

## Still to be tried

Done and tested here, but only on one machine or by a script. Everything else that waited for a check was taken out on 31 December,
as the owner thinks that most of it is sorted; the list as it was is in the commit before.

| Item | What to try |
| --- | --- |
| Parties, what is left | More than two PCs work (the owner, 31 December). Not known yet: a party of machines that have different games, and going on after the host leaves, with the new host behind a router. |
| Painted outfits and boards, directly | They work through the live server (the owner, 31 December). Not known yet: over a direct connection between two computers. |
| Rooms on one's own computer | The list of public rooms between two PCs on one network, and a room's port through a real router. |
| Chat | Between two real PCs, and what people get past the filter. Reports of it (Room settings > Report a player) worked against a server on this machine, not yet with the live one, which needs its new version first. |
| Split screen | Three and four players with real controllers, and on a slower machine. |
| Sound, by ear | Held against the games by their logs and levels only: the DJ, the announcers on other games' courses, other riders in a party, SSX (2000)'s and Tricky's courses. |
| Vibration | Checked by the numbers sent, not with a controller in hand. |
| Side by side with the games | SSX 3's effects, Tricky's riders and courses, and SSX (2000)'s courses but for two starts. |
