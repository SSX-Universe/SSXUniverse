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

A mod that brings the ground of **one** course (its `.pbd`) doesn't replace the game's course: it is added beside it. In Single Event and the other modes outside the World Circuit, **Circle** (Mod courses) on Select Venue shows the courses of the mods that are on, and Circle again the game's own. The list of the next venues, after a race, has the same button.

- What the mod has for that course's archive is only used while its course is ridden. Everything else in the mod is used all the time.
- The course goes by the mod's `name`, and shows its `picture.png`, or `icon.png` without one.
- It has best times and scores of its own. The game's records, medals and what they open are left alone.
- A mod that changes the ground of several courses replaces them, as before.
- To say more about the course, such as its location and length, or to bring several courses in one mod, make it a [level](Levels.md).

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

The games keep the colours of riders and boards darker than a PNG usually does. A picture in a mod is used as it is, so one that looks right in your paint program is too bright in the game. White on them is:

| SSX (2000) | SSX Tricky | SSX 3 |
| :---: | :---: | :---: |
| 191 | 128 | 128 |

Scale your colours down to that. The [studios](The-Studios.md) do it for you. For other textures, compare with the original: `--export-textures=<folder>` writes all of the installed games' as PNGs, as bright as a mod needs them.

### See-through parts

Alpha 0 is invisible and 255 is solid. SSX 3's riders and boards are different: there, alpha is how much they **shine**, and 0 is matt. Keep the alpha of the original.

## Texts

A `.csv` file with the name of the game's `.LOC` file changes its texts. Each line is `index,hash,text`. Put in only the lines you change, and save it as **UTF-8**. The hash can be left empty where the game's file has none:

```csv
index,hash,text
12,,Drop In
```

## SSX 3's songs

`MUSIC.add.inf` has a `[name]` and its lines, as in the game's `MUSIC.INF`. A song that is there already is replaced and a new one is added. `PLAYLIST.add.inf` does the same for the playlist. The songs themselves go in `files/DATA/AUDIO/MUSIC/`.

## Not possible yet

- SSX 3's light maps
- Models, sounds and music in modern formats: they have to be in the game's own
