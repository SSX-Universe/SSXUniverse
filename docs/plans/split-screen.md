# Split screen in SSX Online, for up to four

Asked for by the owner (28 December 2026). For Single Event. Step 1 is done; nobody but player 1 rides yet.

## What there is

- The lobby (step 1) has four seats. A guest joins with Start on a controller of their own, picks a character of any game and
  dresses them on the one outfit screen, which meanwhile hears of the host and them alone. What they put on is theirs until they
  leave, and never the host's saved outfits. `AppResult::guests` has their controllers, characters and outfits as an event
  starts; the app only logs them so far, and the lobby says so. A controller that is unplugged gives up its seat, also during a race.
- `online::Riders` already takes an input for each rider and knows several as `MovedBy::Player`. What is there once: the camera,
  its shaking and "next camera", the control layout and the vibration (`Watch`, `NextCamera`, `SetControlLayout`, `Rumble`).
- `app::OnlineView` is written around rider 0 throughout: one camera, race display, set of sounds, input, finish and results.
- `online::CourseRenderer` prepares and draws one view a frame. Its meshes and textures can be shared; its fog, glow, snowfall,
  cables and riders' meshes are of one camera.
- SSX 3 draws its courses itself (`CoursePicture`) and loads the mountain around rider 0 only. SSX Tricky and SSX (2000)
  have the whole course there.
- The games themselves have two views, with a race display for each: SSX (2000) and SSX Tricky one over the other or side by
  side (`cGame::SideBySide`), SSX 3 side by side. None has four on a PS2. So two can look as in the game, and three and four are ours.

## How it would work

**The screen.** Four are quarters, each of the shape of the whole screen, so every game's one-player race display fits as it is,
at half the size. Three have quarters too, with the standings in the fourth. Two are halves, one over the other or
side by side, a setting. The picture area comes from `FitAspect` as ever.

**Players.** What `OnlineView` keeps for its player goes into a `LocalPlayer` (controller, layout, camera, display, race, results,
what is watched), of which there are one to four; the race, the course and everybody's riders stay one. One player must come out
the same as now to the last bit: ghosts and `--online-check-ride` hold that.

**The style of play.** `Riders` gets those five for a given player rather than the first. In each game's stage that is a camera
and a controller mapping for each: the games' own code has them by view already.

**The renderer.** What is of a camera goes into a `CourseView`, one for each player, over shared meshes and textures. Riders'
bones are worked out once. SSX 3's `CoursePicture` draws once for each view.

**SSX 3's mountain.** The game loads what is near one camera (`CourseWorld::Focus`), on a single course too, and down a whole
peak only the sections the first player has got to. With more players it has to be there under everybody: all of the event's
sections kept, and each player's surroundings loaded. How much memory and time that takes is to be found out first in step 4.
Until it is there, the way computer riders are carried where there is no snow (`Stage::Carry`) is nothing for a player.

**Sound.** One mix, as the games have it: each player's own board and voice from their own `RideSounds`, everybody else by the
nearest camera, and music, announcer and the course's sounds once. Four sets of a game's banks shouldn't be read four times.

**Pausing.** Anybody's Start pauses for all, and who paused has the menu. A controller that goes away pauses too.

**Finishing.** Who is through sees their place and watches on in their own part; the results come once, over the whole screen,
when all players are through, and player 1 chooses what is next.

**Records and ghosts.** Player 1's time counts as now. Guests' don't, as the board has one name for this machine. No ghosts are saved or
raced: a ghost holds one player's controller, and the others touch them.

## Steps

Each can be tried by itself.

1. **The lobby**: done, 28 December.
2. **Two players on a Tricky or SSX (2000) course**: `LocalPlayer`, `CourseView`, a camera and a controller each, in the style of the
   game that is played. The biggest step. Looks right, with one set of sounds.
3. **Three and four**, and the setting for two.
4. **SSX 3's courses and mountain**: its own drawing once a view, and snow under everybody.
5. **Race displays, finish, results and pausing** for each.
6. **Sound** for each.
7. **Speed**: measured with four on the heaviest courses. Rider detail and how far one sees can go by the size of a part.
8. **Freeride, slopestyle, the map** in a player's own part.
9. Later, if wanted: several players of one machine in an online party. That changes what a party sends, as a member is a machine now.

Test runs need a script for each player (`--online-ride2=` to `4`) and a `--online-players=N`, or none of it can be tried
without four controllers.

## What may go wrong

- **Speed.** Four views are up to four times the drawing, and SSX 3's course is worked out by its own code for each. Not measured yet; step 2 will say.
- **The games' code kept once.** Copied code that has one of something (SSX 3's `cGameViewMan`, splashes on the camera, the
  race display's state) needs one for each player.
- **How many ride.** SSX 3's riding takes 16, so four players and the most opponents fit there; the other two are to be checked.

## Decided by the owner (28 December)

- With three players the fourth quarter shows the standings.
- Single Event only; online parties not for now.
- Guests' times aren't kept.

Not said yet: how two players share the screen at first. Until then one over the other, with side by side in the settings.
