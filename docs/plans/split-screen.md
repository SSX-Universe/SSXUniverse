# Split screen in SSX Online, for up to four

Asked for by the owner (28 December 2026). For Single Event. Steps 1 to 5 are done: up to four can ride, on every course and with every game's riding.

## What there is

- The lobby (step 1) has four seats. A guest joins with Start on a controller of their own, picks a character of any game and
  dresses them on the one outfit screen, which meanwhile hears of the host and them alone. What they put on is theirs until they
  leave, and never the host's saved outfits. `AppResult::guests` has their controllers, characters and outfits as an event
  starts. A controller that is unplugged gives up its seat, also during a race.
- Since step 2 `online::Riders` has a camera and a vibration for each rider who is `MovedBy::Player`. `Style::Players` and
  `Content::Players` say how many of one machine a game's riding and its courses are ready for: one, unless they say more.
  The control layout is one for all: guests have the buttons as player 1 set them.
- `app::OnlineView` has the first player as before, so that alone nothing is different, and guests as the first of `others_`
  (`Other::guest`: their controller, script and way along the course).
  `DrawGuest` is for when a game's own race display can't be read.
- `online::CourseRenderer` prepares and draws one view after the other in a frame, over the same meshes, and keeps the fog,
  glow and the like of each by its number. Riders are placed again for each view, which is cheap.
- SSX 3 draws its courses itself (`CoursePicture`), once for each view, and loads the mountain around every player of this
  machine. SSX Tricky and SSX (2000) have the whole course there.
- The games themselves have two views, with a race display for each: SSX (2000) and SSX Tricky one over the other or side by
  side (`cGame::SideBySide`), SSX 3 side by side. None has four on a PS2. So two can look as in the game, and three and four are ours.

## How it would work

**The screen.** Four are quarters, each of the shape of the whole screen, so every game's one-player race display fits as it is,
at half the size. Three have quarters too, with the standings in the fourth. Two are halves, one over the other or
side by side, a setting. The picture area comes from `FitAspect` as ever.

**SSX 3's mountain.** The game's copied code has up to four views (`cGameViewMan`; `Stage::View` has each one's camera), and
loads what is near each of their cameras (`CourseWorld::Focus`). Down a whole peak whoever comes first brings in the next
sections, and with several players none goes again (`CourseWorld::KeepAll`), as somebody may still be on it. So more is there
at once than on a PS2: the world's memory and the game's lists of rails, flags, crowds and collectibles grow as needed. The
weather, fog and light are each view's own, by the section its rider is on; the sky is one for all, that of whoever is
furthest down.

**Sound.** One mix from one `RideSounds`, as the games have it: each player's own board and voice, everybody else by the nearest
camera, and music, announcer and the course's sounds once. A game's banks are read once.

**Pausing.** Anybody's Start pauses for all, and who paused has the menu. A controller that goes away pauses too.

**Finishing.** Who is through sees their place and watches on in their own part; the results come once, over the whole screen,
when all players are through, and player 1 chooses what is next.

**Records and ghosts.** Player 1's time counts as now. Guests' don't, as the board has one name for this machine. No ghosts are saved or
raced: a ghost holds one player's controller, and the others touch them.

## Steps

Each can be tried by itself.

1. **The lobby**: done, 28 December.
2. **Two players on a Tricky or SSX (2000) course**: done, 28 December.
3. **Three and four**, and the setting for two (Settings > Games > SSX Online > Split screen for two): done, 28 December.
   `OnlineView::PartOf` has the parts, `DrawBoard` the fourth quarter.
4. **SSX 3's courses and mountain**, and its riding: its own drawing once a view, and snow under everybody. Done, 28 December.
5. **Race displays, finish, results and pausing** for each: done, 28 December. Every player has the played game's own race display
   (`OnlineView::Seat`), watches on in their own part once they are through, and the results have the whole window when all are.
6. **Sound** for each: done, 28 December. The games' sound code knows the two players of their own split screen, so guests are
   local players with a view there (`RideSounds::SetPlayers`, `SoundMoment::players`), up to four. SSX 3 has each player's own
   sounds from their side, as in its multiplayer, where the halves are left and right: of four, those with the left half on the left. One
   above the other they are in the middle (`SoundMoment::leftAndRight`). The other two games don't. Music and
   mix follow whichever player here is ahead, as in the games, and what all race displays say in one step is heard once.
7. **Speed**: done, 28 December. Three and four players always have the games' own render distance and rider detail, whatever the
   settings say (`OnlineView::SetLook`; the owner's decision). One and two have what is set. Not tried on a slower machine.
8. **Freeride, slopestyle, the map** in a player's own part: done, 28 December. Everybody goes back up by themselves, and nobody's
   end stops a freeride. Each player has a map of the mountain (`OnlineView::Seat::map`), which comes up in their part for whoever
   opened the in-game menu, while the others ride on. The mountain is loaded around each of them: every part sees its own peak's
   sky (`CourseWorld::FindSkies`), avalanches keep to their own section's file (`cAvalanche::m_keepsAll`), and when somebody
   travels, what nobody is near goes (`CourseWorld::LetGo`). While somebody is put somewhere, that part is read at once, so
   the others wait as well; not measured on a hard disk.
9. Later, if wanted: several players of one machine in an online party. That changes what a party sends, as a member is a machine now.

Test runs add players with `--online-rider2=<rider id>` (to `4`), and `--online-ride2=<script>` is how that one rides.

## What may go wrong

- **Speed.** Four views are up to four times the drawing, and SSX 3's course is worked out by its own code for each. Two on
  Garibaldi at 1920x1080 took 1.1 ms of the CPU a picture, against 0.6 ms for one (release build, RTX 4070 Ti),
  and four with five computer riders about 2.5 ms, at 230 to 240 pictures a second. Four on SSX 3's ARA1 (1280x720) held 231
  to 239, with 750 MB in use against 630 MB for one. Peak 1 to its end, with one of three still at the gate, took 1.4 GB.
- Four players and five computer riders, drawn as fast as it goes (1920x1080, release build, same machine), in ms a picture on
  average and in the slowest five seconds: Metro City (`ABC1`) 4.5 and 5.2, where a render distance of Maximum took 6.3 and 8.0
  before it was locked; Peak 1's top 4.9 and 5.7; `EHP3` 6.3 and 6.6, against 1.4 for one player alone; SSX (2000)'s Mesablanca 4.8
  and 5.0; Tricky's Merqury City 2.7 and 2.8. The size of the window made no difference (640x360 to 3840x2160): it is the four views,
  so a slower processor feels it first. Rider detail made none that could be measured here.
- **The games' code kept once.** Copied code that has one of something (SSX 3's `cGameViewMan`, splashes on the camera, the
  race display's state) needs one for each player.
- **How many ride.** Four players and 128 computer riders, in all three games (30 December). As SSX 3 on Snow Jam that made about 20 pictures a
  second in four parts here, where one player with 128 has 60.

## Decided by the owner (28 December)

- With three players the fourth quarter shows the standings.
- Single Event only; online parties not for now.
- Guests' times aren't kept.

Not said yet: how two players share the screen at first. Until then one over the other, with side by side in the settings.
