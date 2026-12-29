# Outfits

An outfit mod adds outfits **beside** the game's own, for the riders of SSX (2000) and SSX Tricky. The game's outfits stay as they are.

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

## Wearing one

**In the games:** pick the rider, open **Customize Outfit** and press **Circle**. The button is only there if a mod that is on has an outfit for that rider.

**In SSX Online:** switch the mod on in the Workshop's **SSX Online** list too, as it has switches of its own. Then open **Outfits** in the lobby and press **Square**. On the plain outfit screen, mod outfits are listed after the game's.

![The SSX Online list, with outfit mods from two games](images/ssx-online.png)

## If the mod isn't there

A player who doesn't have the mod sees the rider's default outfit, and so does a ghost. Nothing breaks, and it's back once the mod is.

In a party over **Direct Connect**, players can also send each other the pictures of their modded outfits and boards, if both choose to. **Share modded outfits** in the settings of SSX Online can be Off, Ask or On. Nobody checks those pictures, so share only with people you trust.
