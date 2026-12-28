# Plan: More boards in SSX Online

- **Status:** planned, nothing built. For SSX (2000)'s and SSX Tricky's riders; SSX 3 has no More boards and stays as it is.
- **Asked for** by the owner on 28 December 2026, as the manager session passed it on. What the games do is in
  [mod-format.md](mod-format.md), "Boards"; outfits from mods are in [online-mod-outfits.md](online-mod-outfits.md).
- Built on `workshop`, so it reaches `main` with or after the Workshop.

## What a player gets

- The board list of a rider's outfit screen has More boards: a list for every rider of that game, then Mods, and the boards in each.
- Such a board brings its looks and its type (BX, Freestyle or Alpine: shape, tricks, handling), never its stats.
- The rider's own board stays chosen underneath. They ride it again when they pick one of their own.

## Stats

- SSX Online has nothing to win: every board is open, and is as good as the best of its type that the rider has (`bestOfKind`; the owner's
  decision). So "the best they have available" is the best of that type in the rider's own table.
- **A rider without a board of that type** gets the stats of their best of all, as in the games (the manager session's choice, not the owner's).
  Every SSX Tricky rider has all three types. In SSX (2000) five of the eight lack one, so there a borrowed type can be better than one that
  the rider has only weak boards of. It is never better than their best board.
- Races held against the game (`levelBoards` off) keep the game's own numbers.

## How it is written down

The outfit's text gets a part for the board, before a mod outfit's `+`:

| Text | Board |
|---|---|
| `3-7` | their own seventh, as now |
| `3-7@eddie/3` | Eddie's third |
| `3-7@bx:a.b/checkers` | a mod's, of the type BX |

- A mod's names its type, so whoever doesn't have the mod still rides and sees the right type. They see the rider's own best board of
  it, or the first in the game's order of riders where the rider has none.
- The text comes from others: the type has to be one of the game's three, the rider and number have to exist, and a mod's id is escaped so that
  it can't hold an `@` or `+`. Anything else is the board before the `@`. Stats are never in the text; each machine takes them from its own copy of the game.
- Texts from before mean what they meant, so runs and settings stay as they are.
- **What a mod may do:** an outfit changes pictures only. A board has a picture and picks one of the game's three types, which anybody can
  have without a mod. Neither can bring stats, a shape or a type of its own.

## Ghosts and parties

- A ghost keeps the text, so it has the type, and gives the same run with or without the mod. Its file version goes up, as an older
  launcher would ride the wrong board; older files are still read.
- In a party the text travels as now. `kCompatibility` goes up (30 with outfit sharing, so 31).
- No board's picture is sent: ADR 0010 is about outfits alone. The mod's id and folder name are in the text, as with outfits, and never shown.

## Where it goes

- `Content::SetModBoards`, beside `SetModOutfits`: id, name, a type's id (`BoardType`) and a picture. The shared engine knows no types.
- `app::OnlineOutfits` reads them with `games::common::FindBoards`.
- Each game's `riders.cpp` (text, wardrobe, model and picture) and `riderstats.cpp`. The type goes to the ride apart from the number of
  the board, since tricks and handling go by it and stats by the rider's own.
- `Wardrobe` lists can hold lists, so the plain outfit screen needs little. In the screens taken from the games, Square opens More boards, as
  Circle goes back there; the look comes from `cPortBoardPopup` and `cFE3DStateCustomBoard`.

## Steps

1. The text, the stats and the ride: other riders' boards, chosen on the plain screen. Checks: a run for each game with a borrowed type,
   recorded and ridden again to the last bit; a rider without the type; damaged texts; old ghosts.
2. More boards on SSX (2000)'s and SSX Tricky's own outfit screens.
3. Boards from mods, with the fallback, and a ghost validated with the mod and without it.
4. If the owner wants it: sharing what is painted on them in a party (extends ADR 0010).

## Not part of this

- Boards of one game under a rider of another: their shapes and pictures differ.
- A rider in another game's style of play rides the first board of whoever stands in for them there, whatever they chose. It is so for their
  own boards already, and More boards doesn't change it.
- The riders with a single board (SSX (2000)'s other characters, SSX Tricky's from a cheat): to be looked at in step 1.

## For the owner to decide

- Does the Workshop's SSX Online tab take board mods too? Step 3 needs that.
- May players of a party send each other what is painted on their boards, as with outfits?
