# Boards

A board mod adds boards **beside** the game's own. Any rider can ride them.

The [Board Studio](The-Studios.md) makes these for you. This page is for making one by hand.

## What goes in the mod

Each board has a folder of its own, and a mod can have as many as you like:

```
mod.json
Boards/
    Checkers/
        board.json
        Board.png
        Icon.png      only for SSX 3, if you want one of your own
```

`board.json` says what it is called and which type it is:

```json
{ "name": "Checkers", "type": "Freestyle" }
```

`name` can have up to 32 letters. In `mod.json`, use `"type": "board"`.

## Types

A board belongs to a type, not to a rider. The type decides its shape and how its picture is laid out.

| Game | Types |
| --- | --- |
| SSX (2000), SSX Tricky | `BX`, `Freestyle`, `Alpine` |
| SSX 3 | `Snowboard`, `Skateboard Deck`, `Surfs Up`, `No Allowance`, `Snowskate`, `SSX 3000` |
| SSX 3, cheat characters | `Cudmore the Cow`, `Bunny San`, `Churchill`, `Gutless`, `Snow Balls`, `Canhuck`, `Far East Myth` |

## The picture

- `Board.png` has both sides in it. For SSX (2000) and SSX Tricky the underside is the left half and the top is the right half.
- SSX 3's types each have a layout of their own. Export one from the Board Studio to see it.
- It can be larger than the game's 128 x 128, up to 4096 x 4096.
- SSX 3 shows a small picture of each board in Equip Gear. It is drawn from your board, unless you add a square `Icon.png`.
- Mind the [brightness](Changing-Game-Files.md#brightness).

## Riding one

**In SSX (2000) and SSX Tricky:** on the board menu, press **Circle** for **More boards**, then pick **Mods**. The other riders' boards are in the same list.

**In SSX Online:** switch the mod on in the Workshop's **SSX Online** list too. In the lobby, open **Outfits**, go to the boards, and choose **More boards** (**Square** on the screens taken from the games), the game, and then **Mods**. Boards from all three games work under any rider.

**In SSX 3:** open **Equip Gear**, then **Boards**. Yours are listed after the game's own boards of the same type, for every rider. You need to own a board of that type: all but `Snowboard` are under **Special**, once you have bought one. Those of the cheat characters are for SSX Online only.

## What a board changes

- Its looks, its shape, and in SSX (2000) and SSX Tricky the way that type rides.
- **Never the numbers.** It is as good as the best board of its type that the rider has, so no mod can be faster than the game's own boards.

## If the mod isn't there

The rider is back on their own board until the mod is on again. In a party, players who don't have the mod see one of the game's boards, unless you [share what you made](Outfits.md#if-the-mod-isnt-there).
