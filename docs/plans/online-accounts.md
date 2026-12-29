# Signing in to SSX Online

Status: proposed. The owner leans to Discord (26 December) and chose that guests can join by code. There is no server yet; only the screens exist (`launcher/server_screen.h`, shown with `--server-preview`). Before any of it is built it needs an ADR, as it brings in a service, personal data and the first network access to something that isn't a player.

**Another way is proposed** in [ADR 0012](../adr/0012-sign-in-and-profiles.md) (29 December), which waits for the owner's yes: the game waits for Discord's answer on the player's own PC, without a page or code of ours. If it is accepted, "How it goes" below no longer holds, nor "needs no port of its own", nor the picture from Discord.

## What it is for

The official server has to know who somebody is, to keep bans, records and names apart. We don't want to keep passwords.

## Who can do what

| | Guest | Signed in |
| --- | --- | --- |
| Single Event, Direct Connect | yes, without any server | yes |
| Join a party by its code | yes, under the username of SSX Online's menu | yes |
| Quick Match, the open parties, creating a party | no | yes |
| Online leaderboards | no | yes |

## How it goes

1. The launcher asks the server to begin, and gets an address and a short code that lasts a few minutes.
2. It opens the address in the browser (Open in Browser does so again, and is the way on a phone or tablet). On another device the QR code leads to the same place, or the code is put in by hand.
3. The server sends the player to Discord (OAuth2, authorization code), asking for `identify` only. That gives the id, name and picture, and no email.
4. Discord sends them back to the server, which alone holds the application's secret. It looks up or makes our own account and gives the launcher a session token of ours.
5. The launcher keeps that token, apart from the settings file, and never sees Discord's.

So the program holds no secret, which an open-source one couldn't keep, and needs no port of its own on the player's machine. The code for a phone is ours, as Discord documents its own such flow for consoles only. Discord's Social SDK isn't needed; whether its terms go with the GPL wasn't found out.

## What is kept

- Our own account id, with the Discord id linked to it: another service can be linked later without anybody losing records or bans.
- Name, address of the picture, online runs, bans.
- Deleting an account removes all of it but what a ban needs, which the privacy note has to say.

## To be decided

- Who runs the server, where, and what it costs.
- How guests are told apart when one has to be banned.
- Whether those banned from the project's Discord are banned here too.
- Lowest age, and the privacy note (part of the legal review in ROADMAP Phase 9).
