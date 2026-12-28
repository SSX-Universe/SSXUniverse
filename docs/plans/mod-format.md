# Plan: the mod format

- **Status:** design, being gone through with the owner. Nothing reads it yet.
- **Decided (the owner, 2026-12-28):** a mod has one icon, one regular picture and a JSON file with its details. Its place in the
  Mod List is changed by dragging it. The Mod List comes first, the Workshop's other pages after it.
- **Decided before** ([ADR 0004](../adr/0004-mod-system.md)): a mod is a zip in `Mods/<game id>/` of the user data; its files lie over
  the install, which never changes; no native code; the launcher downloads no mods.
- Everything else here is **proposed**.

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
| `description` | no | Plain text |
| `gameVersions` | no | Such as `["ps2-ntsc-u"]`: the discs it was made for. Without it, all |

What isn't known is ignored, so a later version can add to this. How many files a mod changes is counted, not written down.

This replaces the longer list in ROADMAP Phase 13 for now. Left out until something needs them: `requires`, `conflicts`, `data` and
scripts. `priority` goes, as players drag mods into order, and the 13 categories become the five types.

## files/

By the paths of the install, whatever case they are in. What is in an archive is in a folder with the archive's name without `.BIG`:

| To replace | In the mod |
| --- | --- |
| `DATA/UI/FE_1.SSH` | `files/DATA/UI/FE_1.SSH` |
| `board01.ssh` in `DATA/CHAR/MACTXP.BIG` | `files/DATA/CHAR/MACTXP/board01.ssh` |

First in the games' own formats. PNG, glTF, OGG and WAV follow (ADR 0004), under the same names with their own endings.

## The Mod List

- Numbered from the top. **A mod further down wins** where two change the same file.
- Drop a zip on the window: it is checked, copied to the folder of its game, put at the end of the list, and is off until it is switched on.
  One with an id that is there already asks whether to replace it, and keeps its place and its switch.
- Zips put into the folder by hand are found when the Workshop opens and when the window gets the focus back.
- Remove deletes the zip from the folder.
- The order and which are on are saved in the settings file (`mods.<game id>`). A mod that isn't there any more is left out.
- What is switched or moved holds from the next time the game starts.

## What can be wrong with one

Zips come from strangers, so they are read as untrusted. One with a fault is still listed, with what is wrong with it, and can't be
switched on; it never stops the launcher or a game.

- Paths that lead out of the mod, links, encrypted zips, and two files of the same name in another case are refused.
- `mod.json` is at most 64 KB and a picture at most 4096 pixels a side; what is unpacked is counted as it is, not as the zip says.
- Programs and libraries (`.exe`, `.dll` and such) are never used.

## What it needs

A reader each for zip, JSON and PNG, none of which the project has: miniz (MIT) and stb_image (public domain, from the same
place as the stb parts used now) are the candidates, and a small JSON reader of ours, as only this file needs it.

## Steps

1. Readers, `mod.json`, and tests with damaged and hostile zips.
2. The Mod List with real mods: folder, dropping, switches, order, Remove.
3. SSX 3 uses them (`locate` in `games/ssx3/port/game/filesys_queue.cpp`), then SSX Tricky and SSX (2000).
