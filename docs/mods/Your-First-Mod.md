# Your First Mod

This makes an outfit for Mac in SSX Tricky by hand. If you only want to paint, the [Outfit Studio](The-Studios.md) does the rest for you.

You need a paint program and a text editor such as Notepad.

## 1. Make the folders

Make a folder called `my-first-mod` anywhere, with this in it:

```
my-first-mod/
    mod.json
    Outfits/
        Comet/
            outfit.json
            Suit.png
```

## 2. Say what the mod is

Put this in `mod.json`, with your own name in it:

```json
{
  "format": 2,
  "id": "yourname.comet",
  "game": "tricky",
  "name": "Comet",
  "author": "Your Name",
  "version": "1.0.0",
  "type": "outfit",
  "description": "A dark suit with bright stripes for Mac."
}
```

## 3. Say who the outfit is for

Put this in `outfit.json`:

```json
{ "name": "Comet", "character": "Mac" }
```

## 4. Add the picture

`Suit.png` is the texture that goes round the rider's body. It has to be laid out like the game's own suit texture for that rider, or the sleeves end up on the legs. Only the suit is in this mod, so Mac keeps the rest of the outfit he has on.

## 5. Zip it

Select **what is inside** `my-first-mod`, right-click and choose **Compress to ZIP file**. Zipping the folder itself works too.

## 6. Try it

1. In SSX Universe, open **Workshop** and go to **Mod List**, then **SSX Tricky**.
2. Drop the zip on the window, or press **Import mods** and pick it.
3. Switch it on. New mods start switched off.
4. Start SSX Tricky, pick Mac and open **Customize Outfit**. Press **Circle** and pick Comet.

![The Mod List with three mods](images/mod-list.png)

## Working on it without zipping each time

Put the folder itself in the game's Mods folder (**Mods folder** in the Mod List opens it), such as `Mods/tricky/my-first-mod`. It works just like a zip, and your changes are there the next time the game starts.

## A picture for the list

Add these beside `mod.json` to make the mod easy to spot. Both can be left out.

| File | Size | Where it shows |
| --- | --- | --- |
| `icon.png` | Square, 256 x 256 | In the list |
| `picture.png` | Wide, 1280 x 720 | Beside the list |
