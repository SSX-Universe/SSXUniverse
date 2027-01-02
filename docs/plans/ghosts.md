# Ghosts in SSX Online

Asked for by the owner (27 December 2026): race against an earlier run, kept as what its player held and not as a film of it.

## How it works

SSX Online moves its riders in steps of a sixtieth of a second in every game, whatever the frame rate, and all chance in the
riding comes from a seed. So the same input from the same start gives the same run, to the last bit, and a run is an
`online::Ghost` (`online/include/ssx/online/ghost.h`):

- the played game, course, character, outfit, the computer riders, the event's kind, options and seed, and the game's control layout;
- the controller at each step, only written where it changes. Input is rounded to 16 bits before it is ridden by
  (`Quantised`), so that the ghost has exactly what the run had;
- where the board was at every sixth step. A replay that isn't there goes another way, which shows when riding has changed since,
  and the way the run went is still known;
- beside each of those places the rest of how the rider was (`Ghost::Condition`): speed, in the air, on a rail, fallen or being put
  back, points, what they were doing, and a sum over everybody else; and after every single step a sum over the rider
  (`Ghost::SumOf`). Nothing is ridden by these: they are there to find out why a run isn't valid (the owner's request, 28 December);
- the time, the points, when it was and the program's version. No game data, only content ids.

About 45 KB for a minute. The files may be anybody's: they carry a sum against damage, and everything in them is checked.

What moves on a course goes by the count of steps as well now, where it went by the clock since the course showed.

## What keeps a replay the same

- Nothing that reaches a rider may go by the frame rate, the clock, the settings for how races look, or what is heard. Another
  game's course is now told of the camera as it was after the last step, and not of the one the picture was drawn from.
- A new random number in the riding comes from the event's seed (`EventRules::seed`). Every event gets another one each time it
  starts, also after Restart; a party's is the host's. Scripted rides have 1, or `--online-seed=<n>`.
- After changing the riding or a game's courses, runs from before go another way. Then raise that game's number in `kOnlineGames`
  (`app/src/main.cpp`), `riding` for how it is ridden or `courses` for its courses, so that a change to one game's riding leaves
  other games' runs on its courses as they are (the owner's decision): a run keeps the numbers it was ridden under (`online::RideVersions`, in its ghost and its record),
  that of the played game and that of the course's. The leaderboard marks others as "Old version".

## Runs of an old version

Asked for by the owner (29 December): they stay on the board, marked, and can still be watched, by where their rider was. The rider is
still ridden by the run's input, so that they turn, jump and do their tricks, but before each step they are put where the run was, as
fast as it was (`Ghost::At`, a curve through the marks; `Riders::Correct`, each game's part of it). The same is done for one that
is raced against, and for a run of this version whose replay gets more than half a metre away, for when nobody raised the number.
The replay says that it goes by the saved positions, and its result is the run's own. Such a run can be raced and watched but not
validated: whether it was honest can't be told any more. The computer riders in it ride anew, so they aren't where they were.

`--online-record-ghost=<file>` writes a finished run of a test ride, `--online-check-ghost=<file>` rides by it, 20 steps a
frame, and logs whether it was the same run.

## Steps

1. **Done:** the moving ground, the file, the recording and the check.
2. **Done:** a ghost is ridden again while the race loads (`OnlineView::Rehearse`, about a second for three minutes), by all that a
   race has but sound and display, and how it moved is kept (`online::GhostTrack`). Then the course is set back, and the ghost is
   drawn see-through and icy blue beside the player, with its time or points over its head, fainter the closer it is. It bumps into nobody,
   breaks nothing and takes nothing. (A second course that lives along with the race was decided against.) One whose replay goes
   more than half a metre another way is led where it was, as "Old ghost". `--online-ghost=<file>` races against one.
3. **Done:** every run that gets onto the leaderboard (the ten best of each course, kind of event and game) keeps its ghost beside the
   records, in `online/ghosts` of the saves (`online::GhostFileName`), and one that drops off loses it. Single Event's Event
   settings have a Ghost row: off, my best, or one of those ten; Settings > Games > SSX Online turns it on and off during an event.
   Against the best, a run that beats it is the ghost of the next race there, without being ridden again. The race display says
   how far off the ghost is (`OnlineView::ToRival`): the time since it was where the player is, or in a slopestyle the
   points it had there, right of the clock; at the finish the whole, until the results come up. `--online-ghost=best` does it in a test run.
4. **Done:** a run on the leaderboards opens a small menu: race its ghost (Single Event's lobby, set to that event), or save it as a
   file for others, which goes into `Ghosts/Exported` of the user data with the player's name in it (the ones in the saves have
   none). Ghosts of others are the `.ghost` files in `Ghosts` (`app::SharedGhosts`); one dropped on the window is copied there.
   The board shows them under Runs: Others', and the lobby's Ghost row after the player's own. Such a file is only believed as
   far as it can be ridden: the time shown in the race is the one that its replay comes to, and one with modifiers isn't raced.
   The board shows what the file says. The menu also has Watch replay, which shows the run as its player saw it, with the
   race display and the sound (`OnlineView::Watch`; `--online-watch=<file>`), and Validate run, which rides it unseen and says
   whether it finishes with the same result (`OnlineView::Validate`; `--online-validate=<file>`). The player is told
   no more than that, as the reason would help who makes runs up (the owner's decision, 28 December). With `--log-details` the log says from which step on, how far off place, speed and direction are at the next mark, what the rider was doing in each, whether the
   computer riders were first, and whether another version made it (`online::GhostCheck`), with both side by side from
   just before that step on. `--online-check-ghost` logs the same. `--install=<file>.ghost` drops one in a test run.
5. Later: online leaderboards that check a run by riding it again. Decided by the owner (29 December):
   - whether runs are sent is a setting of SSX Online, which is asked for after the first event in which a player sets a best of their own;
   - runs against computer riders count;
   - there is one board for all characters, with a filter for one (the Rider drop-down; done for this machine's runs);
   - runs of an old version stay, marked, and are watched by their saved positions (done).

## Online races: started

Asked for by the owner (29 December): ghosts and replays of races in a party. What a machine's own ride takes from the others is
where each of them is at every step (`Riders::Place`), their blows (`Riders::Receive`), who left, and the race's clock. Three ways
to keep that:

| | Keeps | Size, for 3 minutes with 6 riders | What is seen |
|---|---|---|---|
| A. Everybody's ghost | each player's input and marks, handed round after the race | about 0.8 MB | the right way down, but not always the right tricks |
| **B. What arrived** (suggested) | this player's ghost, and what came over the network of the others, with the step at which it came | about 4 to 6 MB | the race as this player had it |
| C. Every step of everybody | the poses, 60 a second | several times B | the same as B |

- A was measured: runs against 5 or 6 computer riders were ridden again without those, led by their marks. The way holds (2 to 6 cm
  off on average, 3 m at most, 0.5 to 2 s for each rider), the tricks don't: 810 points became 1280, 3430 became 2890, and 6980
  became 0. Computer riders have no input to hand round either, and whoever left early hands round nothing.
- B sends nothing more than now. Of one rider come about 21 messages a second of 230 to 300 bytes, so 0.3 to 0.4 MB a minute.
- Races against more than 6 others aren't recorded at this stage, neither as ghosts nor as replays (the owner's decision, 29 December:
  `kMostOpponentsKept` holds for both). With 16 riders it would be 7 to 9 MB for a guest and 13 to 17 MB for the host.
  The others move by the poses that came, so it plays in later versions too.
- With B this player's own ride should come out to the last bit, as `RemoteRider` only goes by what it is told and when. It does (step 2).
  For that nothing but the steps may ask where somebody is, as asking moves what the next guess goes by. And the clock at the start has to be kept.
- What the others' race display shows is only sent once somebody has finished, so watching somebody else in a replay has none before that.
- Such a file has the others' names and outfits in it. What is painted on an outfit (ADR 0010) stays out.
- A run that others got in the way of can be proven only together with what arrived, which the player could have made up. A
  party's runs count on the online leaderboards all the same (the owner, 30 December). An official server that passes the traffic on could
  note a fingerprint of it to check such a run against, which costs it little; the files are about 30 times as big as a solo run's.

Steps:

1. **Done:** this player's own best as a ghost beside a race in a party. It is ridden again while the race loads, as if there were no
   party (`OnlineView::SwapRival`), only they see it, and nothing is sent. It is the best run of Single Event that has a ghost, on the
   same course, as the same game and kind of event; with modifiers there is none. Settings > Games > SSX Online > Ghost turns it off.
2. **Done:** recording (B). `online::Tape` (`replay.h`) has what `Party` heard, each with the step before which it was heard;
   `OnlineView` keeps it with this player's own `Ghost`, which goes on for 5 seconds after everybody is through. `Party::Replay` is
   a party without a network that says the same again at the same steps. The files are in `online/replays` of the saves folder, never
   among the ghosts, so they aren't sent to the leaderboards. Races only and slopestyles, with up to 6 others, that this player
   stayed in to the end.
3. **Done:** Replays, in SSX Online's menu. Left and right move the camera to somebody else at any time. Until then it goes where it
   went in the race. The last ten are kept by themselves (`app::Replays::kLast`), and any of them for good (the folder `Kept`).
   `--online-watch=<file>.replay` shows one in a test run and logs whether it was the same to the last bit; `watch-next@...` in
   `--online-ride` moves the camera on.
4. **Done** (asked for by the owner, 30 December): a run in a party that gets onto the leaderboard keeps its ghost, whether over the server
   or by a direct connection, and it can go to the official server's leaderboards. See below.

## Ghosts of runs in a party

- The ghost says that it was in one (`Ghost::InParty`, file version 6; runs alone are still written as version 5): when in the countdown
  this machine began, and the place at the start. `opponents` has everybody else, players and computer riders.
- **Raced or watched**, it rides alone. Until somebody got in its way it is the same to the last bit; from there on it is led by where it was, like one of
  an old version. Its result is the run's own.
- **To prove it** takes what was heard of the others as well. So beside the ghost of a run that may be sent there is a `.race`: a replay up to the finish,
  without anybody's name (`online::RaceFileName`). It is what the server gets, with the ghost inside, and goes away once it is sent.
  `--online-validate=<file>.race` rides it again unseen, among the others as they were heard. Tried with two players and computer riders, over
  a pretended internet (60 ms, 1% lost): both players' runs come out the same, also that of the one whose machine moved the computer riders, and one
  with two seconds taken off its time is found out.
- A machine that takes the computer riders over during the race notes the step (`Tape::Heard::Kind::Took`), and the replay does the same there.
  SSX Universe up to 0.0.10 can't read such a file.
- About 0.4 MB a minute for each other rider, so some 6 MB for three minutes against five. Above 12 MB (`kLongestRace`) there is none, and the
  ghost goes alone, which can't be proven. None is written with Send best runs off, or without a server.
- What was heard of the others could be made up. The proof is that this input gives this run among them, not that they were there.
- Validate run in the leaderboards' menu has only the ghost, and says that such a run can't be checked by itself.

## Others' ghosts from the server's leaderboards: done

The owner agreed on 29 December that players can get each other's runs. Picking a run on the online leaderboard gets its ghost
(`AccountLink::Fetch`), and it is raced or watched like one from a file. It has to be the run of that row, or it is refused. Those got
last are kept (50, `online/server` in the saves folder). Its texts are a stranger's and are never shown: the name and the day are
the row's. Only runs that the server has checked are on a board, and nobody gets the ghosts of those who hide their runs.

## Limits so far

- A replay has the places, scores and names of the others, but what their race display shows (their meter, their tricks) only from when
  somebody had finished, as it isn't sent before.

- Without the others, a ghost of a run in a party does only roughly the same tricks from where somebody got in its way.
- Single Event takes up to 128 computer riders (`launcher::kMostOpponents`), mostly to see how fast it all is.
- A run against more than 6 others is no ghost and not on the leaderboard, in a party as well (`kMostOpponentsKept`, the owner's
  decision, 29 December); a file with more is refused.
- Only races and slopestyles are recorded; no split screen, no freerides, none that ran out of time.
- File version 6 is of a run in a party. Version 5 has the riding's numbers; runs from before are taken to be of the first. Version 4 can have a board of somebody else's in the outfit's text (online-boards.md). Older files are read as before.
- Ghosts from before 28 December (file version 2 and older) have only the places: they are validated as before, without the reason.
- What a file says of itself can be made up like everything in it. Only riding it again proves a run.
- Runs from before ghosts were kept are on the leaderboard without one.
- Where a ghost has only the places, an old one's points on the way aren't known, so against it a slopestyle shows no gap.
- What is kept of a ghost's poses is thinned out beyond 15 minutes, so a file that claims an hour can't fill the memory, though it may take long to load.
- The board shows the ten best of others for each event; more files than that are there but not listed.
- The system's file dialog isn't used for ghosts (it is for disc images only), so on a phone they have to be put in the folder.
- A phone may work out the riding slightly differently from a PC. Not tried; the check would show it.
