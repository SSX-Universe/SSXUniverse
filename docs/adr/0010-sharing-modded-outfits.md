# ADR 0010: Players of a direct connection can send each other their modded outfits and boards

- **Status:** Accepted (project owner, 2026-12-28), for as long as there is no official server. Meant to be taken out again: see "Taking it out".

## Context

In SSX Online an outfit from a mod is a text that names the mod, and who doesn't have it sees the rider's default outfit. Friends who play
over a direct connection want to see each other's. AGENTS.md rule 8 said that nothing but content ids is ever sent, because an outfit's
pictures are mostly the game's own textures with something painted over them. What arrives also comes from strangers.

## Decision

- Everything here goes for boards from mods as well (project owner, 2026-12-28): what is painted on one is sent with the outfit, as one more
  picture, never a board of a game's. Who doesn't get it sees one of the game's own boards of that type.
  A board from a mod for another game than the rider's is sent the same way, and needs that game to be installed where it is shown.
- Two players of a party over a direct connection can exchange the outfits from mods that they wear, if **both** of them chose to. The
  setting is Off, Ask (the default: each party asks once, with a word on the risk) or On.
- **Only what was painted is sent.** Pixels that are the game's own are left out, and the other machine takes those from its own copy of the
  game. A pixel that is painted over half see-through still has some of the game's in it, and so does a texture that was enlarged with
  another program's filter; that is accepted. Nothing else of a game or of a mod is ever sent: no files, models, sounds or names.
- **What arrives is untrusted.** It is packed pixels in a format of ours, never a PNG. Sizes are checked before anything is
  unpacked, and unpacking stops at them. It stays in memory until the party ends: never on the disk, never in the Mods folder.
- The host passes on what two others send each other, as it does with everything, but doesn't look at it or keep it.

- Of a character that was made in the Workshop, every painted piece is sent, up to the same limits for all of them together.

## Alternatives considered

- **Leaving it out:** friends give each other the mod's zip. Still how it works for whoever says no.
- **Whole pictures, or the mod's zip:** simpler, but sends the game's art, and puts strangers' files on the disk.

## Consequences

- Rule 8 has this one exception. Anything else that is to be sent needs its own decision.
- Nobody checks what the pictures show. Turning the setting off shows everybody's default outfit at once.
- ~~An official server won't use this~~: since 29 December 2026 it does, see below.

## Through the official server

The project owner asked for it on 29 December 2026. It replaces "through the server nothing painted is shared".

- In a party there each game uploads what its player painted, and gets the others' from the server, never from them. The party only
  says that there is something and gives its hash, which the game holds what it got against.
- Both have to be signed in and to share. Whom the server doesn't trust yet is seen in the default outfit (project owner, 29 December 2026:
  "allow it for rooms on public list, maybe we can set a trust level for it"; no trust before 10 finished games). The server decides that alone.
- The server can take pictures off while a party goes on. So the game asks every 30 seconds in the lobby, and after each race, what is still there,
  and shows the default outfit for the rest.
- Room settings > Report a picture sends what somebody painted, as it came, to whoever runs the server, also once they changed or left. This
  machine stops showing it at once.
- **Only pictures.** The server takes nothing but the format in `online/src/outfit_share.cpp`, held to strictly: exact lengths and nothing behind
  them, no colour that isn't painted, no picture without a painted pixel, 256 KB, 16 pictures, 512 a side and 1,048,576 pixels in all. It packs the
  pixels again. The game checks all of it once more, and so it does over a direct connection.
- What a picture shows, no check can tell, nor whether a changed game sent a whole texture of the original.
- The server keeps it in memory, until the player leaves.

## Taking it out

Delete `online/src/outfit_share.cpp` with its header, `app/src/outfit_sharing.*` and `tests/test_outfit_share.cpp`, then whatever no longer
compiles: every other line of it names `OutfitExchange`, `OutfitSharing`, `shareOutfits`, `askSharing` or `ShareOutfits`. What it needed of the
party are the notes (`Party::SendNote`) and `PartyMember::shown`, which is then the same as `outfit`. Raise `kCompatibility`, and restore rule 8.
