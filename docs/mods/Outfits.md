# Outfits

An outfit mod adds outfits **beside** the game's own, for the riders of SSX (2000) and SSX Tricky, and single pieces of clothing for those of SSX 3. The game's own stay as they are.

The [Outfit Studio](The-Studios.md) makes these for you. This page is for making one by hand.

## What goes in the mod

Each outfit has a folder of its own. A mod can have as many as you like, for different riders of the same game:

```
mod.json
Outfits/
    Comet/
        outfit.json
        Suit.png
    Nova/
        outfit.json
        Suit.png
        Boots.png
```

`outfit.json` says what it is called and who wears it:

```json
{ "name": "Comet", "character": "Mac" }
```

- `name` can have up to 32 letters.
- `character` is the rider's first or full name.

SSX 3 works by the piece: see [SSX 3](#ssx-3).

## The pictures

| Picture | SSX (2000) | SSX Tricky |
| --- | :---: | :---: |
| `Suit.png` | Yes | Yes |
| `Boots.png` | Yes | Yes |
| `Head.png` | Yes | Yes |
| `Headwear.png` | Yes | Yes |
| `Face.png` | Yes | |
| `Hair.png` | Yes | |

- Add only the ones you changed. The rest comes from the outfit the rider has on.
- Each has to be laid out like the game's own texture for that rider. They can be larger.
- Mind the [brightness](Changing-Game-Files.md#brightness).
- An outfit changes only how a rider looks. Their shape, board and abilities stay the same. [Boards](Boards.md) are made on their own.

## SSX 3

Riders of SSX 3 put their outfits together from hundreds of pieces, so here each folder is **one painted piece**: a top, a hat, a pair of boots. A mod can have as many as you like, and players mix them with anything else.

```
Outfits/
    Night Jacket/
        outfit.json
        Piece.png
    Night Beanie/
        outfit.json
        Piece.png
```

```json
{ "name": "Night Jacket", "character": "Mac", "piece": 49 }
```

`piece` is the game's number for the piece it was made from. The [Outfit Studio](The-Studios.md) writes it for you, so make the piece there and change its picture as you like.

- Tops and bottoms share one texture in the game, and so do gloves and boots. In `Piece.png` everything that belongs to the other one is transparent, and only what is solid is painted. So a painted top goes with any bottoms.
- `Icon.png` is optional: the small picture of the piece in the lists of clothes. A square of 256 x 256 with a transparent background fits best. Without it the original piece's icon is shown.
- For any other piece, a picture without transparency shines like the game's own. With it, the transparency says how much each place shines.
- Boards are made in the [Board Studio](Boards.md).

## Wearing one

**In SSX (2000) and SSX Tricky:** pick the rider, open **Customize Outfit** and press **Circle**. The button is only there if a mod that is on has an outfit for that rider. The board is always your own.

**In SSX 3:** open **Equip Gear**. A painted piece is in the same list as the game's own, right after the piece it was made from. You need to own that piece first. In split screen each player picks their own.

**In SSX Online:** switch the mod on in the Workshop's **SSX Online** list too, as it has switches of its own. Then open **Outfits** in the lobby and press **Square**. On the plain outfit screen, mod outfits are listed after the game's. SSX 3's riders have painted pieces in the same lists as the game's, each after the piece it was made from.

![The SSX Online list, with outfit mods from two games](images/ssx-online.png)

## If the mod isn't there

A player who doesn't have the mod sees the rider's default outfit, and so does a ghost. With SSX 3's pieces they see the original piece. Nothing breaks, and it's back once the mod is.

In a party over **Direct Connect**, players can also send each other the pictures of their modded outfits and boards, if both choose to. **Share modded outfits** in the settings of SSX Online can be Off, Ask or On. Nobody checks those pictures, so share only with people you trust.
