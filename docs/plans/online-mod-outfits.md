# Plan: outfits from mods in SSX Online

- **Status:** step 2 is built (the owner, 28 December 2026: "build sharing for now ... but make it so we can strip it out later"). Step 3 waits for a
  server.
- **There already** (branch `workshop`, `docs/plans/mod-format.md`, "Outfits and boards in SSX Online"): SSX Online has a list of outfit and board mods of its own,
  SSX (2000)'s and SSX Tricky's riders wear them, and an outfit's text ends with `+<mod id>/<folder>` when one is worn. Only that text
  is saved, sent in a party or kept in a ghost. Who doesn't have the mod sees the rider's default outfit. SSX 3's have
  `^` instead, once for each painted piece (`+` is a piece there), and who doesn't have the mod sees the game's piece.

## What the owner asked for (as the manager session passed it on)

1. Ghosts keep only the basics of an outfit, and the default one is used where the mod is missing.
2. A party over a direct connection asks whether players want to share the mods they wear, with a word on the risk, and there is a
   setting for it. Declined, they are shown in the default outfit. This may be left out again, so it has to come out easily.
3. On the official server only mods that came from official sources are shown.

## Step 1: ghosts

Nothing new to build: a ghost holds the outfit's text, and falls back like everything else. To check once `workshop` is in `main`:

- a run ridden in a mod's outfit, validated and raced with the mod and without it: the same run to the last bit both times, as an outfit
  from a mod may change only pictures, never the board or its abilities (boards from mods: [online-boards.md](online-boards.md));
- the same with a shared ghost file on a machine that never had the mod, and with a damaged ending of the text.

The mod's id and folder name are in a shared ghost file. They are the maker's words, so they are never shown to anybody.

## Step 2: sharing over a direct connection

Built as [ADR 0010](../adr/0010-sharing-modded-outfits.md) has it, which also says how to take it out again.

- **The setting,** "Share modded outfits" on SSX Online's tab: Off, Ask (at first) or On. With Ask, each party asks once, as soon as somebody in it
  wears such an outfit; Don't share has the focus. Two players exchange something only if both share.
- **Asked for, never pushed** (`online::OutfitExchange`): a machine tells what the outfit is (a hash of it) and answers requests for
  pieces, at most 16 KB ahead, so that nothing else waits long behind them. It happens in the lobby alone: what isn't there at the start
  stays the default outfit for that race. A suit recoloured all over takes 10 KB, and at most 4 MB are sent.
- **Only what was painted** (`PackOutfit`), with pictures of up to 512x512; larger ones are made smaller. Nothing is written to the disk.
- Who has the mod sees the outfit from there, also when they said no: then nothing is sent, as before.
- `app::OutfitSharing` puts the pictures together on a thread, and has them shown by a text of its own (`PartyMember::shown`, `1-1+~<hash>`),
  so that two mods with the same name don't get mixed up. They are never in this player's own lists of outfits.

## Step 3: the official server

There is no server yet, and mods have no official source: Download mods in the Workshop only says that it is coming. When there is one:

- **By what the files are, not where they came from.** A note "downloaded from us" beside a mod could be written by anybody and is lost
  when the folder is copied. Instead the official list has each mod's id, version and SHA-256. A mod counts as official when the hash
  of the player's copy is in the list, however they got it.
- **Each machine decides for itself.** The outfit's text travels as now. Whoever has an official copy of that mod sees it, everybody else the
  default outfit. No picture is sent, so nobody can make others see something that isn't in the list.
- The list comes from the server when signing in, and is signed or read over a secure connection only.
- The lobby says so when the player's own outfit won't be seen: "Others here see your default outfit: this mod isn't from the official list."
- **Changes ADR 0004,** which says that the launcher never downloads mods. That, who checks what gets into the list, and how something is taken out
  again belong in the ADR for the server ([online-accounts.md](online-accounts.md)).

## Step 3b: painted outfits and boards through the official server

**Both halves are built** (29 December 2026, ADR 0010) and were tried together on one machine: shared, refused for lack of trust, taken off during a
party, reported. The owner asked for it ("allowing the basic outfit and board textures, ensure protections are in place for it so only real images
get allowed"). It works online once the live server has its half.

- **What is asked:** `POST /v1/parties/{party}/look?slot=<own>&of=<whose pictures>` with the bytes, `DELETE` without `of`, `GET /v1/parties/{party}/looks` for what there is, `POST /v1/parties/{party}/report?of=`, and `GET /v1/parties/{party}/looks/{slot}`.
  `<whose pictures>` is `<game>/rider/<name>`, then `#` and 12 hex digits where the clothes are chosen, then `+<game>` for a board of another game.
  Whoever joins has to be told the party's name (`party`) by the answer to `/v1/join`.
- **The hash** is SHA-256 over the count, and each picture's number, width, height and unpacked bytes.
- **Through the server, never from player to player.** Each game uploads what its player painted for the party they are in; the server checks it, and
  gives it only to who is signed in and in that party. It is kept in memory, and gone when the player leaves.
- **Only pictures:** the format of step 2, held to strictly: exact lengths, nothing left over, a mask of 0 or 1, no colour under a mask of 0, no
  picture without a painted pixel, at most 256 KB, 16 pictures and 1,048,576 pixels. The server packs it again from the pixels. The game checks
  all of it once more, over a direct connection too. Any bytes can be written as pixels; what protects others is that they are only ever drawn.
- **What a picture shows** no check can tell. So the server shows it only for those it trusts, and anybody there can report it (ADR 0010). Who is turned down for that tries again by itself every 30 seconds in the lobby, so it shows soon after they are trusted.
- **Some of a game's picture can be in it** (ADR 0010), and a changed game could send a whole texture, which the server can't recognise.

## For the owner to decide

Is the launcher to download mods, from an official list only? Step 3 needs that, and it can wait for the server.
