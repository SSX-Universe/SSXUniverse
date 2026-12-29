# Plan: More boards in SSX Online

- **Status:** built: other riders' boards, those of the other games, mods' boards, and sharing those in a party. Not tried between two computers.
- **Asked for** by the owner on 28 December 2026, as the manager session passed it on. What the games do is in
  [mod-format.md](mod-format.md), "Boards". Boards of any game under any game's rider were asked for the same day; outfits from mods are in [online-mod-outfits.md](online-mod-outfits.md).
- Built on `workshop`, so it reaches `main` with or after the Workshop.

## What a player gets

- The board list of a rider's outfit screen has More boards: the installed games, SSX (2000), SSX Tricky and SSX 3, the rider's own among them
  (the owner's order). In each are its riders and their boards, and then Mods, with the boards that mods have for that game.
- The riders include those with a single board: SSX (2000)'s other sixteen, SSX Tricky's Mix Master Mike and Mallora (whose board has the type of
  Elise's first), and SSX 3's hidden characters, except the North West Legend, who rides on his feet.
- A board of another game keeps its own shape and pictures. SSX 3's boards have no type: under a rider of the others such a board rides as the
  rider's own one underneath does. SSX 3's riders ride every board alike, as they do their own.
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
| `3-7@bx=tricky/eddie/3` | SSX Tricky's Eddie's third, which is a BX |
| `3-7@=ssx3/mac/202` | SSX 3's Mac's, by the number of the piece in the game's table; without a type |
| `3-7@bx=tricky/bx:a.b/checkers` | a mod's for SSX Tricky, under a rider of another game |
| `+564-458@=tricky/eddie/3` | the same for an SSX 3 rider, after what they wear |

- A mod's and another game's name the type, so whoever doesn't have the mod or that game still rides and sees the right type. They see the rider's own best board of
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
- What is painted on a mod's board is sent like what is painted on an outfit, under the same setting and in the same piece (ADR 0010; the owner's
  decision). The mod's id and folder name are in the text, as with outfits, and never shown.

## Where it goes

- `Content::SetModBoards`, beside `SetModOutfits`: id, name, a type's id (`BoardType`) and a picture. The shared engine knows no types.
- `Content::Boards` and `LoadRiderBoard`: what a game has for riders of any game. `Content::SetBoardGames`, from the app, says whose there are.
  `Character::otherBoard` is the one somebody chose, and `RideOtherBoard` (`course.cpp`, `StandOnBoard` in `board.cpp`) puts it under them, in place of
  the board that their own game gave them. SSX 3's riders leave their bindings, models of their own, with their own game's boards. Its surfboards, skateboard
  decks and snowskates are kept where the others have the bindings, with a speck in the board's place: `BuildRider` takes them for the board then. All its
  riders have the same models, but for the surfboard, which the goofy ones have the other way round (`LiesGoofy`).
- `ModBoardsForOthers` lists a game's boards from mods for the others, by `Content::BoardTypes`. SSX 3's go through
  `LoadModBoard`: a type is a shape there, and what they ride as is up to the rider.
- `online/src/more_boards.cpp`: the lists and the texts, for all three games.
- `app::OnlineOutfits` reads mods' with `games::common::FindBoards`.
- Each game's `riders.cpp` (text, wardrobe, model and picture) and `riderstats.cpp`. The type goes to the ride apart from the number of
  the board, since tricks and handling go by it and stats by the rider's own.
- `Wardrobe` lists can hold lists, so the plain outfit screen needs little. In the screens taken from the games, Square opens More boards, as
  Circle goes back there; the look comes from `cPortBoardPopup` and `cFE3DStateCustomBoard`.

## Steps

All done; what was checked is in the commits.

1. The text, the stats and the ride: other riders' boards, chosen on the plain screen. Checks: a run for each game with a borrowed type,
   recorded and ridden again to the last bit; a rider without the type; damaged texts; old ghosts.
2. More boards on SSX (2000)'s and SSX Tricky's own outfit screens.
3. Boards from mods, with the fallback, and a ghost validated with the mod and without it.
4. Boards of the other games.
5. Sharing what is painted on them in a party (extends ADR 0010).

## Not part of this

- A rider in another game's style of play rides the first board of whoever stands in for them there, whatever they chose. It is so for their
  own boards already, and More boards doesn't change it. What the board looks like is always what they chose.

## Decided by the owner

- The Workshop's SSX Online tab takes board mods too.
- Players of a party can send each other what is painted on their boards, under the setting for outfits.
