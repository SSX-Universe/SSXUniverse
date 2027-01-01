# Changing Game Files

What a mod changes goes in a folder called `files`, by the same path the file has in the installed game. Capital and small letters don't matter.

## What goes where

| To change | Put in the mod |
| --- | --- |
| A file | `files/DATA/UI/FE_1.SSH` |
| A whole archive | `files/DATA/CHAR/MACTXP.BIG` |
| One file in an archive | `files/DATA/CHAR/MACTXP/board01.ssh` |
| The first picture of a texture file | `files/DATA/TEXTURES/HUD/0000.png` |
| The third picture of a texture file in an archive | `files/DATA/CHAR/MACTXP/board01/0002.png` |
| Some texts of `FEAMER.LOC` | `files/DATA/LOCALE/FEAMER.csv` |
| A texture of SSX 3's courses | `files/DATA/WORLDS/BAM/textures/0000.png` |
| SSX 3's songs or playlist | `files/DATA/CONFIG/MUSIC.add.inf` and `PLAYLIST.add.inf` |

A file that the game doesn't have is added to it.

## Archives are folders

The games keep many files inside `.BIG` archives. You don't have to pack one: make a folder with the archive's name and put in it only what you changed. The rest stays the game's, and two mods can change different things in the same archive.

```
files/DATA/CHAR/MACTXP.BIG              the whole archive
files/DATA/CHAR/MACTXP/board01.ssh      one file in it, which is better
```

## Courses in SSX Tricky

A course's files in here **replace** the game's course: it keeps its place, name and picture in the menus, and its records. If two mods replace the same course, the one further down the Mod List wins. SSX Online doesn't use them.

To add a course beside the game's, with a name, a picture and records of its own, make it a [level](Levels.md).

## Texture files are folders too

A `.SSH` file holds one or more pictures. Make a folder with its name and put PNGs in it, numbered from `0000`. Leave out the ones you didn't change.

```
files/DATA/TEXTURES/HUD/0000.png        the first picture
files/DATA/TEXTURES/HUD/0003.png        the fourth
```

### Sizes

- A picture can be larger than the game's, up to **4096 x 4096**. It is fitted over the same place.
- Best for large ones: sides of **512, 1024, 2048 or 4096**. They are then packed for the graphics card and take a quarter of the memory. This is done once, the first time the game starts with the mod, and can take a while with many of them.
- If there isn't enough graphics memory, large pictures are shown smaller, but never below the game's own.

### Brightness

Paint as you would for anything else: white is 255. The games keep many of their textures darker than that, and SSX Universe makes up for it while drawing.

This needs `"format": 2` in your [mod.json](The-mod.json-File.md). In a mod with `"format": 1`, pictures are used as they are, so white on riders and boards has to be 191 in SSX (2000), and 128 in SSX Tricky and SSX 3.

To start from the game's own pictures, start SSX Universe with `--export-textures=<folder>`. It writes the textures of all installed games as PNGs, ready for a mod of format 2.

### See-through parts

Alpha 0 is invisible and 255 is solid. SSX 3's riders and boards are different: there, alpha is how much they **shine**, and 0 is matt. Keep the alpha of the original.

### Bump and gloss maps

A picture can have two more beside it, with the same name and an ending:

```
files/DATA/CHAR/TEXPS2/eddie1_suit/0000.png      the picture
files/DATA/CHAR/TEXPS2/eddie1_suit/0000_b.png    its bump map
files/DATA/CHAR/TEXPS2/eddie1_suit/0000_g.png    its gloss map
```

- **`_b`** is a normal map, the bluish kind. Red is to the right and green is **down** (many programs call that DirectX). Flat is `128, 128, 255`.
- **`_g`** is where it shines, and in which colour. Black is matt.
- You can leave out any of the three. Without the picture, the maps go over the game's own.
- They can be of any size up to 4096 x 4096, each its own.
- For now they show on riders and boards in **SSX Tricky**.
- If a mod further down the list replaces the picture, your maps for it are left out too: they were made for other art.

## Texts

A `.csv` file with the name of the game's `.LOC` file changes its texts. Each line is `index,hash,text`. Put in only the lines you change, and save it as **UTF-8**. The hash can be left empty where the game's file has none:

```csv
index,hash,text
12,,Drop In
```

To find a text's number, start SSX Universe with `--export-text=<folder>`. It writes all of the installed games' texts as such tables.

## SSX 3's songs

`MUSIC.add.inf` has a `[name]` and its lines, as in the game's `MUSIC.INF`. A song that is there already is replaced and a new one is added. `PLAYLIST.add.inf` does the same for the playlist. The songs themselves go in `files/DATA/AUDIO/MUSIC/`.

## Not possible yet

- SSX 3's light maps
- Models, sounds and music in modern formats: they have to be in the game's own
