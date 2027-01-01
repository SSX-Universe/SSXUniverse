# ADR 0012: Signing in to SSX Online with Discord, and profiles of our own

- **Status:** Accepted (project owner, 2026-12-29). Step 1 below is built; steps 3 and 4 each wait for a yes of their own.

## Context

The official server has to tell players apart, for leaderboards, names and bans, and we don't want to keep passwords. The owner leans to
Discord. Until now the program only contacts the players of a party, and the update server, which it tells nothing about the player. An
account brings in a service of somebody else's, personal data, and something secret to keep on the player's PC. The plan so far
(`docs/plans/online-accounts.md`) went through a page of our server with a short code; the server's side has since been built and tried
another way.

## Decision

- **Signing in is only for the official server.** Single Event, split screen, Direct Connect and this machine's own leaderboards
  never need it, and work without any server. Nothing is contacted for an account before the player presses Sign in or has signed in earlier. Opening Online Play asks the server whether it is on, also for who isn't signed in, with nothing about them (the owner's decision, 30 December): its owner can switch online play off, and the screen then says that the server is offline. Entering SSX Online asks whoever isn't signed in, once while the program runs, whether to sign in or continue offline.
- **The game waits for Discord's answer on the player's own PC.** It opens Discord's page in the browser, asking for the id and name only
  (`identify`), and waits on `127.0.0.1` for one answer, for at most 5 minutes. Other machines can't reach that. The
  answer counts only with the random `state` this sign-in was started with. Its code is worth nothing without the PKCE verifier, which only
  the game and our server see. The server trades it, has Discord's token revoked, and gives the game a session of ours.
- **So the program does open a port for that time**, which the plan had ruled out. It takes one small request at a time, with limits on
  its size and time, reads nothing from it but `state`, `code` and `error`, and closes when it has the answer or is cancelled.
- **The game opens only `https://discord.com/oauth2/authorize`**, whatever the server says; in a test run one on `127.0.0.1` too. It holds no secret of
  the application's and never sees a password.
- **The session is kept apart from the settings**, protected by Windows for this user (DPAPI), and is never logged. On Linux it is
  encrypted with a key in a file that only this user may read, together with the machine's number: not with the desktop's keyring, which
  isn't there in every session and may ask for a password. Unlike DPAPI this doesn't help against who has the whole disk,
  unless that is encrypted. The key is always in the user's own data folder, also a portable copy's: that may be on a stick that knows no users.
  A portable copy on another PC has to sign in again. It is sent only to our server, over HTTPS, and never after a redirect. When the
  server says that it ended, the game forgets it and says so.
- **Profiles are ours:** a name, a favourite rider and board (content ids), their runs, and since when. No free text and no pictures from anywhere,
  so nothing has to be looked over and no player's game contacts Discord for another's.
- **The player can** change the name (once in 30 days), hide their runs, sign out here or everywhere, get their data as a file, and delete the
  account.
- **What the server sends is untrusted** like anything from a network: sizes, texts and ids are checked before use.
- Sockets, web requests, the browser and the protected storage are in `engine/platform` only; none of them runs on the thread that draws.

## Alternatives considered

- **A page of our server and a short code** (the plan so far): works from any device, but somebody can be talked into approving another
  person's sign-in, so everybody has to compare codes. It also needs pages on the website, which the owner doesn't want for this.
- **Discord's Social SDK:** closed code beside a GPL program, and far more than is needed.
- **Accounts with passwords:** what we don't want to look after.
- **The desktop's keyring for the session on Linux:** it would protect it on a stolen disk as well, but see above, and it would be one more dependency.

## Consequences

- AGENTS.md has to say that the official server may be contacted once the player has signed in, and what is sent.
- The launcher's screens change: choosing a name, profile, account, banned, and failed or took too long are new, and the text that a picture comes
  from Discord goes, as do the code and the QR picture, which have no use this way (the owner agreed).
- Who loses their Discord account loses this one, until a second way to sign in can be linked. Accounts have an id of ours for that.
- A program on the same PC, run by the same user, could read the session as it can read anything else of theirs. Signing out everywhere ends it.

## Order

1. In the game, against a stand-in for Discord on one machine: signing in, the name, profile and account screens. Versions for players have the address since 0.0.3, where online play is switched off. **Built** (`app/src/account_link.h`, `launcher/server_screen.h`, `--server`).
2. The online leaderboards under real accounts. **Built**, against a server on one machine: they are read while the player looks at them. Best runs of Single Event are sent only once the player, asked once they are signed in (or after their first best run since), has said yes (Settings > Games > SSX Online > Send best runs). Out of reach or signed out, the leaderboards are this machine's own.
   Parties there as well, with a list, codes and the relay: **built**, against the same.
3. The real Discord, once the owner has registered an application there and read its terms, and there is a privacy note. Signing in with it from the game **works** (tried by the owner on 29 December 2026, against a server on one machine).
4. Live, for invited testers and then for everybody, each with the owner's yes.

**Builds for testers** (29 December 2026, the owner's decision) sign in at a server of their own, apart from the one for players: `SSX_DEV_BUILD=ON`
with that server's address in `SSX_SERVER`. They say "dev" beside the version, keep everything in folders of their own ("SSX Universe Dev"; a
portable one in `Data` beside it, so it needs a folder of its own), and get their updates from an address, key and channel of their own (ADR 0011).
That server lets in only who is invited: anybody else is shown their Discord ID, to copy and hand on, and it has no guests. **Built**, against one on one machine.
Each such build has a key of its own (`SSX_BUILD_KEY`, 64 small hex digits), sent with every question as `X-Ssx-Build`, and that server answers only the
newest build: the others show "Incorrect version" and which one is needed, stay signed in, and finish the party they are in. The key keeps old
builds out, not somebody who takes a build apart. It is never logged, shown or kept in a repository. Such a build may be made without an
address for updates and handed out by hand.

Names stated by the server in a party come later, and raise `kCompatibility`.

## Open

- **Android:** the system can stop the game while the browser is in front, so an address that opens the app may be better. Not tried. Nothing here rules it out.
- **The lowest age** (13 suggested) and the privacy note.
- Whether Discord takes any port on `127.0.0.1`, and a PKCE sign-in without the application's secret, shows only with the real application.
