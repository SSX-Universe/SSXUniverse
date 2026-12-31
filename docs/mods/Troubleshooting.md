# When Something Doesn't Work

| What you see | What to check |
| --- | --- |
| The mod can't be added | Is `mod.json` at the top of the zip, or in the one folder at its top? Is it really `mod.json`, not `mod.json.txt`? |
| It is listed but can't be switched on | The panel beside the list says what is wrong, often a missing comma or quote in `mod.json` |
| It is on, but nothing changed | Start the game again. Check the path under `files`, and whether a mod further down changes the same thing |
| One picture is missing | Its number has to be one that the texture file has, counted from `0000`, and it has to be a real PNG, not a renamed JPG |
| **Mod Outfits** isn't on the outfit screen | Is the mod on, and is `character` the name of the rider you picked? |
| A board isn't under **More boards** | Is the mod on? Is `type` in `board.json` one of [that game's types](Boards.md#types), and is there a `Board.png`? In SSX 3 yours are in **Equip Gear**, after the game's boards of the same type, and you need to own one of those |
| A painted piece isn't in SSX 3's **Equip Gear** | You need to own the piece it was made from |
| **Mod courses** isn't on Select Venue | Is the mod on, and is the course in a [`Levels`](Levels.md) folder with a `level.json`? One in `files` replaces the game's course instead. The World Circuit has only the game's courses |
| A course crashes the game | Files that belong together have to come from the same export: see [the course's files](Levels.md#the-courses-files) |
| **Overridden** or **Overlaps** in the list | Other mods change the same things: see [Order](The-Mod-List.md#order) |
| Its colours are too bright | The games' white is darker than a PNG's: see [Brightness](Changing-Game-Files.md#brightness) |
| An outfit or a board isn't in SSX Online | Switch the mod on in the **SSX Online** list too |
| "SSX Online only takes textures, outfits and boards" | The mod changes something else too, or has a level. Put the outfits, boards or textures in a mod of their own |
| The first start takes long | Mods are being made ready: large pictures are packed, for one. This is done again only when you change something about your mods |

## Finding out more

Switch on **Settings > Launcher > Debug log** and start the game again. The file in the `Logs` folder names each part of a mod that was left out, and why. The key `` ` ``, below Esc on most keyboards, shows the latest of it over the game.

## Limits

- Pictures: up to 4096 pixels a side. A mod's `icon.png` and `picture.png` can have up to 8 MB
- Courses: as many as you like
- `mod.json`, `level.json` and the like: up to 64 KB
- Programs and libraries (`.exe`, `.dll`) in a mod are never used
- Encrypted zips, and paths that lead out of the mod, are refused
