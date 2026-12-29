# Signing in to SSX Online

Status: decided in [ADR 0012](../adr/0012-sign-in-and-profiles.md) (29 December), which says how it goes and why. The owner chose Discord, and that guests can join by code. The game's side is built and tried against a stand-in for Discord on one machine; versions for players have the server's address since 0.0.3, which says that online play is offline.

## What it is for

The official server has to know who somebody is, to keep bans, records and names apart. We don't want to keep passwords.

## Who can do what

| | Guest | Signed in |
| --- | --- | --- |
| Single Event, Direct Connect | yes, without any server | yes |
| Join a party by its code | yes, under the username they set when continuing offline, or on Direct Connect | yes |
| Quick Match, the open parties, creating a party | no | yes |
| Online leaderboards | no | yes |

## In the game

- `app::AccountLink` (`app/src/account_link.h`) does the asking, on a thread of its own, and the launcher's `ServerScreen` shows what it says (`ServerAccount`).
- The session is kept in `account.dat` of the user data folder, for this user of this PC alone (`platform::Protect`), and never in the settings or the log.
- To try it: `--server=http://127.0.0.1:<port>` with a server that has a stand-in for Discord. Builds for players don't take that option.
- A build's own server is `SSX_SERVER` (CMake, https only); none, and there is no Online Play. A build for testers (`SSX_DEV_BUILD`, ADR 0012) has theirs, where only the invited get in and there are no guests (`ServerView::guests`).
- A test run with `--background` only logs the page it would open.

### Nobody there

Asked for by the owner, so that who has gone away doesn't cost the server anything. `app::IdleWatch` (`app/src/idle_watch.h`): 10 minutes without a press, a stick or the mouse, on whatever screen, and the player leaves their party there, with "Still there?" for the last minute; loading doesn't count. Not in Direct Connect or a direct room, and not a host by the old way while others are in their party, as it would end for them. The list of open parties isn't asked for either until something is touched. `--online-idle=<seconds>` makes it shorter to try it.

## What is kept

- Our own account id, with the Discord id linked to it: another service can be linked later without anybody losing records or bans.
- Name, favourite rider and board, online runs, bans.
- Deleting an account removes all of it but what a ban needs, which the privacy note has to say.

## To be decided

- Who runs the server, where, and what it costs.
- How guests are told apart when one has to be banned.
- Whether those banned from the project's Discord are banned here too.
- Lowest age, and the privacy note (part of the legal review in ROADMAP Phase 9).
