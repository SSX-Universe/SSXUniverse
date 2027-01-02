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

**An engine of its own.** SSX Online runs in `online/`, a library of this project that draws through the renderer and the RHI like the launcher does, in the same window. It does not load, link or include a game's module. Code it needs from a game is copied from that game's source into `online/src/<title>/game/` and changed only where it has to be to run there (see the amendment below). The game's source (the decomp, its prepared tree and `port.patch`) is only read for this, never changed, so nothing done for SSX Online can change or break the normal game.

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

**When connections fail** (29 December 2026, asked for by the owner): whoever loses theirs keeps their place for 45 seconds, rides on meanwhile, and hears what they missed once they are back, also from another address. When the host is gone, the first of the others becomes the host and the race goes on by the same clock. The computer riders go on too (2 January 2027, asked for by the owner): whenever the machine that moves them leaves the race, the host names another that is in it, itself if it rides, and that one puts them on from where they were last. For that the others have to know where to find each other, which only the host does otherwise. The owner had doubts about players' addresses being given to each other, so only those who turn on "Go on if the host leaves" (off at first) are told of each other, and only they go on; for everybody else the party ends with its host, as before. They still send only to the host, never straight to each other: direct connections between players were put aside for the same doubts. Over the internet it depends on the players' routers whether the new host can be reached.

## Alternatives considered

- **Drive the game's own module online**, as a second build of it with online code in (the first plan). The quickest way to SSX 3 races, but another game's course, HUD or physics could not go into it.
- **SSX 3's own lockstep.** Exact contact between riders, but two players, input delayed by the connection, and the same physics code and update rate needed everywhere.
- **Compile the decomp's rider code into the online engine as it is.** No porting, and fixes would carry over, but it brings the game's globals, file formats, animation system and memory layout along, which is the module again.

## Consequences

- More work before the first online race than with the module: the course, its drawing, the riders and the physics each have to be ported.
- Fixes to SSX 3's physics in the decomp do not reach the online engine by themselves. The check against the original is what shows when they differ.
- Cheating is possible, as each machine is trusted about its own riders. That is accepted for games between people who know each other; a public server needs an answer first.
- Joining over the internet needs a forwarded port on the host's side or a VPN, until there is a server.
- The decomp is GPL-3.0, like this project, so its code can be ported and copied here (its owner, who is this project's owner, added the licence in December 2026; see `third_party/README.md`).

## Amendment: copy, don't rewrite (2026-12-20, project owner)

At first each part of SSX 3 was rewritten on the online engine's own types. The result was close but did not feel the same, and each difference had to be found by hand. The owner decided that SSX 3's systems in SSX Online are to be the game's own code, copied and changed only as needed: its camera first, then riding, controls and tricks, animation, scoring, HUD and sound. What was rewritten stays only until its copy replaces it.

- A copy keeps the original's path, names and style, in a namespace and library of its own (`online/src/ssx3/game/README.md`). It still doesn't load, link or include the game's module, and the game's source still isn't changed for it.
- The rest of the engine stays as decided: neutral types, no console units, and games that plug in through `Content` and `Style`. Copied code meets them only in small classes of ours.

## Amendment: a game loads and draws its own courses (2026-12-21, project owner)

SSX 3's courses in SSX Online were read into the engine's `Course` all at once and drawn by the engine's own course renderer. That loaded whole peaks at a time, showed parts of the mountain the game never has loaded together, and ran well below the port's frame rate. The owner decided that a course is loaded and drawn by its game's own code, as the riders, HUD and sound already are.

- For SSX 3 that is the game's section manager and world cache (`main/sectionman`, `world/`: what each location loads, and pages of it streamed around the camera) and its drawing (`main/gamerender`: the frustum and occlusion tests, patches tessellated by `render/beziercache`, models), copied into `online/src/ssx3/game/` like the rest. The port's own drawing layer (`games/ssx3/port/game/graphics_*`), which turns those draws into commands for the RHI, is ours and is copied too.
- Proposed by the implementer: the engine asks the course's game to draw it into a picture of its own, colour and depth (`online::CoursePicture`, `course_picture.h`), which the course renderer puts under the riders, effects and the HUD, turning its depth into the renderer's (the `course_shot` shader writes `SV_Depth`; a CPU rasteriser does the same per pixel). What a style needs to know about the course (ground, rails, paths) still comes to it as the engine's neutral types.
- As built, the picture comes from the style's riders (`Riders::Picture`), because SSX 3's world is loaded by its stage, which belongs to the style: a course played with another game's style is drawn by the engine's renderer. SSX 3's picture is the game's frame of commands (`SsxGfxFrame`, ADR 0005) played by the host's frame player (`host::GfxPlayer`, which hands out its picture and depth for this), so the drawing is the port's, unchanged.
- The engine's own course renderer stays for courses whose game doesn't draw itself, until there is none.

## Amendment: courses under another game's rules (2026-12-25, project owner)

The owner asked for SSX Tricky's courses to be ridden with SSX 3 as the game, for more games to be able to join later, and for each game to have an interface of its own for how it handles other games' courses and characters.

- Content and style are now from two games in one event. The course's game reads it into `online::Course`, knowing nothing of who will ride it; the game that is played gets it through `Style::AdaptCourse` before anybody sees it, and puts in what is its own to bring (for SSX 3: riders' shadows, snowflakes, glints; `online/src/ssx3/guests.cpp`). `Style::AdaptCharacter` is the same for characters (SSX Tricky's is `online/src/tricky/guest_riders.cpp`; it also has a short list of whom somebody unknown to it rides like, which can lack anybody). Neither depends on another game, so with N games there are N of these, not N times N.
- SSX Tricky's files are read by copies of the game's own code (`online/src/tricky/game`, from the decomp, as for SSX 3), behind checks of ours, since that code trusts what it reads. Its 32-bit references need memory at addresses that fit: two gigabytes of addresses are reserved, of which only what a course needs is used.
- Such a course is drawn by the engine's renderer, as the amendment above allows. The alternative, each content drawing its own course, would keep a game's drawing exact under any style, but needs every game's renderer to run without its race; it stays possible behind `CoursePicture`.
- A character says what its bones are in terms that hold for anybody (`Character::anatomy`: hips, left forearm, board and so on, how large they are, which foot is in front). The game that is played moves them with its own animations: SSX 3 gives its own skeleton the character's measures and hands the skin over to it (`PutOnBones`). The alternative, playing the character's own game's animations on SSX 3's ride, was left out: the ride asks for poses, grabs and falls by SSX 3's names, which other games don't have. Where they only stand (the outfit screen, the lobby) their own game's animations are played, and an outfit stays a text that only their game reads.
- What riders set off on a course belongs to the course's game, but `Riders::Things` is the style's. Under another game's style the course's game runs its own scripts (`online::CourseLife`, which `CourseDetails::NewLife` makes): each machine steps it from where all riders are, it moves and hides `Course::things` and parts of the `Ground`, and what it gives a rider comes as a neutral `LifeGift` that the style turns into what its game has for that. Its sounds are the course's too (`CourseSounds`). A game that draws its courses itself still does so then (`CourseLife::Picture`), from where the engine says it is looked at (`CourseLife::Look`). How the course's light gets to a rider (`CourseLife::Lit`) and how long an event on it lasts (`CourseDetails::TimeLimit`) are asked of the course's game in the same way, where the played one can't know.

## Amendment: a character's game can bring its own outfit screen (2026-12-25, project owner)

SSX Online's menus follow the Launcher style setting, never a game, unless Settings > Launcher > Match online game is on (asked for by the owner on 2026-12-28; on at first since 2026-12-31, the owner's decision). The owner asked for one exception: a SSX Tricky character is dressed on a screen that looks like Tricky's. The same day they asked for SSX 3's own for its characters.

- A game's content may have an `online::DressingRoom` (`dressing_room.h`): a stage as an `online::Course`, if it has one, its camera, who stands on it and in what light, and the menu as `HudQuad`s with the places that can be pressed. Which game does is its own affair; one without it keeps the launcher's screen, and so does one whose files can't be read.
- SSX 3's has no stage: its menu is the game's (`game/fe/festatecharequip.cpp`, played from the player's `FE.LUI`), with the character as a picture between two of its layers (`DressingRoom::Layer`). Its lists have six rows and scroll; a row that is out of sight is still a place to go to (`Spot::shown`).
- Who stands in a menu or a waiting room may have a finer figure than the one they ride with (`Standing::Finer`, `LoadStanding`): SSX 3's have another head with eyes of their own, and other hands.
- The launcher still owns the screen: what is open, what is chosen, going back and the controller are its code for both looks (`OutfitScreen::UpdateOwn`), and it names no game. The app draws the stage under it (`app/src/dressing_stage.cpp`).
- The alternative, more settings in the launcher's style files, could give the colours and letters but not the stage, the cameras or the layout.
