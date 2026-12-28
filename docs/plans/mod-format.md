# Plan: the mod format

- **Status:** agreed with the owner on 2026-12-28. The Mod List reads it, and SSX (2000), SSX Tricky and SSX 3 are played with
  the mods that are on. SSX Online doesn't use them yet.
- **Decided (the owner, 2026-12-28):** a mod has one icon, one regular picture and a JSON file with its details. Its place in the
  Mod List is changed by dragging it. The Mod List comes first, the Workshop's other pages after it.
- **Decided before** ([ADR 0004](../adr/0004-mod-system.md)): a mod is a zip in `Mods/<game id>/` of the user data; its files lie over
  the install, which never changes; no native code; the launcher downloads no mods.
- **Decided (the owner, 2026-12-28):** an archive can be a folder with only the files to change, a texture file a folder of numbered
  PNGs, whole ones work as well, and a mod can be a folder instead of a zip while it is being made.

## The zip

```
mod.json       its details; the only file it must have
icon.png       square, 256x256: in the list
picture.png    wide, 1280x720: beside the list
files/...      what it changes, by the paths of the install
```

- The two pictures always have these names, so `mod.json` doesn't mention them. Either may be left out: one stands in for the other,
  and without both the list shows the first letter of the name. Other sizes are fitted in whole, never cropped.
- A zip whose files are all in one folder (what Windows makes of "Compress to ZIP file" on a folder) is read as if they weren't.

## As a folder

For who makes a mod: the same things in a folder of its own, `Mods/<game id>/<any name>/`, with `mod.json` right in it. It is used where
it is, so a change is there the next time the game starts. The Mod List marks it as a folder and opens it rather than deleting it.
If a zip and a folder have the same id, the folder is used.

## mod.json

```json
{
  "format": 1,
  "id": "powderhound.sharp-boards",
  "game": "ssx3",
  "name": "Sharp Boards",
  "author": "PowderHound",
  "version": "2.1.0",
  "type": "texture",
  "tags": ["Boards", "HD"],
  "description": "Every board redrawn at four times the size."
}
```

| Field | Needed | What it is |
| --- | --- | --- |
| `format` | yes | Of this file: 1. A mod with a higher one says that it needs a newer SSX Universe |
| `id` | yes | Small letters, digits, `.` and `-`, the author's name first. Never changes: the same id with another version is an update |
| `game` | yes | `ssx`, `tricky`, `ssx3`, `ontour`, `blur` or `ssx2012`. One mod is for one game |
| `name` | yes | As it is shown |
| `author` | no | Several in one line, as they are to be shown |
| `version` | no | Shown, and compared with one that is added over it |
| `type` | no | `outfit`, `music`, `level`, `texture` or `other` (the default): the word in the list, and later its page in the Workshop |
| `tags` | no | What it does, in words of its maker's own: up to 8, each up to 20 letters. Shown beside the list |
| `description` | no | Plain text |
| `gameVersions` | no | Such as `["ps2-ntsc-u"]`: the discs it was made for. Without it, all |

What isn't known is ignored, so a later version can add to this. A comma after the last item does no harm. How many files a mod changes is counted, not written down.

This replaces the longer list in ROADMAP Phase 13 for now. Left out until something needs them: `requires`, `conflicts`, `data` and
scripts. `priority` goes, as players drag mods into order, and the 13 categories become the five types.

## files/

By the paths of the install, whatever case they are in. A file there replaces the game's, or is added if the game has none.

| To change | In the mod |
| --- | --- |
| A file | `files/DATA/UI/FE_1.SSH` |
| A whole archive | `files/DATA/CHAR/MACTXP.BIG` |
| `board01.ssh` in it, and nothing else | `files/DATA/CHAR/MACTXP/board01.ssh` |
| The first picture of a texture file | `files/DATA/TEXTURES/HUD/0000.png` |
| The third picture of one in an archive | `files/DATA/CHAR/MACTXP/board01/0002.png` |

- **Archives as folders:** the folder has the archive's name, with or without `.BIG`. What the archive doesn't have is added to it.
  Where its names are whole paths (`data/models/snow.ssh` in SSX Tricky's `DATA/MODELS/SNOW.BIG`), the last part of one is enough:
  `files/DATA/MODELS/SNOW/snow.ssh`.
- **Texture files as folders:** the folder has the texture file's name, with or without `.SSH`, and `NNNN.png` stands for its picture of
  that number, counted from `0000`. Those left out stay the game's.
- **Both together:** with `MACTXP.BIG` and `MACTXP/` in one mod, what is in the folder goes into the mod's own archive. The same goes for
  a texture file and its folder. Between mods, the one further down wins, file by file and picture by picture.
- **PNGs** can be of any size up to 4096 pixels a side, also other than the game's picture, which they are fitted over whole. Alpha 255
  is solid. On SSX 3's riders and boards the alpha isn't how solid they are but how much they shine: 0 is matt, so keep that of the
  original picture.
- **Not yet:** SSX 3's courses keep their textures in files of another kind, which take only the games' own formats, and SSX On Tour's
  newer texture files ("ShpS") don't either. glTF, OGG and WAV are to follow (ADR 0004).
- What can't be used (a picture of a number that isn't there, a PNG that is none) is left out and noted in the log (`--log`).

### How it gets into the game

When a game starts, `app::ModsAhead` unpacks each zip that is on once into `Mod Cache/<game id>/` of the local data folder, and
`games::common::BuildModOverlay` works out what they change together: a list of files made of pieces, of the install, the mods and
one file of its own (`changed.bin`: archive tables, and texture files that had to be packed again). The install itself never changes. It is kept until a mod,
their order or the install changes. The game's module gets that list through the host API (`mod_list`) and reads the pieces as if they
were one file (`port/vfs/game_files.cpp`). A picture with a PNG has a mark in its first pixels, by which the drawing code knows to ask the
host for the PNG instead (`mod_picture`), so the game itself never sees another size.

## The Mod List

- Numbered from the top. **A mod further down wins** where two change the same file.
- Drop a zip, or a mod's folder, on the window: it is checked, copied to the folder of its game, put at the end of the list, and is off until it is switched on.
  One with an id that is there already asks whether to replace it, and keeps its place and its switch.
- Zips put into the folder by hand are found while the Workshop is open.
- Remove deletes the zip from the folder.
- The order and which are on are saved in the settings file (`mods.ssx3 = +id, -id`, `+` for on). A mod that isn't there any more is left out.
- What is switched or moved holds from the next time the game starts.

## What can be wrong with one

Zips come from strangers, so they are read as untrusted. One with a fault is still listed, with what is wrong with it, and can't be
switched on; it never stops the launcher or a game.

- Paths that lead out of the mod, links, encrypted zips, and two files of the same name in another case are refused.
- `mod.json` is at most 64 KB and a picture at most 4096 pixels a side; what is unpacked is counted as it is, not as the zip says.
- Programs and libraries (`.exe`, `.dll` and such) are never used.

## What it needs

`vfs::ZipReader`, over the inflate of miniz (`third_party/miniz`, the copy that SDL brings); `platform::DecodePng`, by SDL; and a small
JSON reader of ours, `ssx/core/json.h`. `launcher/mod_library.h` puts them together.

## Steps

1. Done: readers, `mod.json`, and tests with damaged and hostile zips.
2. Done: the Mod List with real mods: folder, dropping, switches, order, Remove.
3. SSX 3 uses them (`locate` in `games/ssx3/port/game/filesys_queue.cpp`), then SSX Tricky and SSX (2000).
