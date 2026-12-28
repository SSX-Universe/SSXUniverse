# Plan: outfits from mods in SSX Online

- **Status:** proposed, 28 December 2026. Nothing of steps 2 and 3 is to be built before the owner has agreed.
- **There already** (branch `workshop`, `docs/plans/mod-format.md`, "Outfits in SSX Online"): SSX Online has a list of outfit mods of its own,
  SSX (2000)'s and SSX Tricky's riders wear them, and an outfit's text ends with `+<mod id>/<folder>` when one is worn. Only that text
  is saved, sent in a party or kept in a ghost. Who doesn't have the mod sees the rider's default outfit. SSX 3 has no outfit mods.

## What the owner asked for (as the manager session passed it on)

1. Ghosts keep only the basics of an outfit, and the default one is used where the mod is missing.
2. A party over a direct connection asks whether players want to share the mods they wear, with a word on the risk, and there is a
   setting for it. Declined, they are shown in the default outfit. This may be left out again, so it has to come out easily.
3. On the official server only mods that came from official sources are shown.

## Step 1: ghosts

Nothing new to build: a ghost holds the outfit's text, and falls back like everything else. To check once `workshop` is in `main`:

- a run ridden in a mod's outfit, validated and raced with the mod and without it: the same run to the last bit both times, as an outfit
  from a mod may change only pictures, never the board or its abilities;
- the same with a shared ghost file on a machine that never had the mod, and with a damaged ending of the text.

The mod's id and folder name are in a shared ghost file. They are the maker's words, so they are never shown to anybody.

## Step 2: sharing over a direct connection

**What stands in the way.** AGENTS.md rule 8 says that SSX Online never sends game assets between players, and the ROADMAP (Phase 13) that mod
files are never sent. An outfit's pictures are mostly the game's own textures with something painted over them, so sending them whole
sends the game's art too. This needs the owner's decision, and an ADR that changes those rules, before any code.

| Way | What it means |
| --- | --- |
| **A. Leave it out** (recommended for now) | Friends hand each other the mod's zip, as they get any mod, and then see it on each other already. Nothing to build, no rule changes, nothing from strangers to read |
| **B. Send only what was painted** | What is the same as the game's texture is left out, and the other machine puts the rest over its own copy. Little of the game's art travels, though not none: half see-through paint has some of it in it |
| **C. Send whole pictures** | The simplest to build, and plainly against rule 8 |

If it is to be built, B, like this:

- **One setting,** "Share modded outfits" on SSX Online's tab, off at first. The first time a party over a direct connection has somebody in
  such an outfit, the lobby asks, with No in front: "Players in this party can send you pictures for their outfits, and get yours. They
  come straight from them and nobody has checked them. Only turn this on with people you know." It holds both ways, and two players
  exchange something only if both have it on.
- **Asked for, never pushed.** A machine says what the outfit is (a SHA-256 of its pictures, so that the same id with other pictures isn't
  mixed up) and answers requests for pieces. Whoever lacks it asks for one small piece after the other, so that the messages that
  start a race never wait behind pictures. All of it happens in the lobby; what isn't there at the start stays the default outfit
  for that race.
- **Untrusted.** No PNG crosses the network, only packed pixels, so nobody's PNG reader meets a stranger's file. Only the pictures that
  this rider's outfit has, by number and not by name, at most 512x512 each; the sender makes larger ones smaller. The size is
  worked out from that before anything is unpacked, and unpacking stops there. The hash is checked last.
- **Not kept.** It lies in memory until the party ends: never in the Mods folder, never on the disk, never passed on to a third player.
  A player can be shown in their default outfit from the lobby, for pictures that nobody wants to see.
- **A piece of its own.** One class in `app/` between the party and `Content::SetModOutfits`, one kind of message and one setting, so that taking
  it out again is deleting those. `engine/net` and the games' readers don't change. `kCompatibility` goes up with it.
- **Tests:** pieces that are missing, too long, repeated or out of order, a picture that unpacks to more than it may, a wrong hash, and a
  player who leaves halfway.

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

## For the owner to decide

1. Sharing over a direct connection: leave it out for now (A), or build it (B)?
2. If it is built and somebody declines: are mods that both players have shown all the same, as today? Proposed: yes, as nothing is sent.
3. Is the launcher to download mods, from an official list only? Step 3 needs that, and it can wait for the server.
