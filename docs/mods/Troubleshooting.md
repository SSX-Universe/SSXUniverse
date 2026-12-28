# When Something Doesn't Work

| What you see | What to check |
| --- | --- |
| The mod can't be added | Is `mod.json` at the top of the zip, or in the one folder at its top? Is it really `mod.json`, not `mod.json.txt`? |
| It is listed but can't be switched on | The panel beside the list says what is wrong, often a missing comma or quote in `mod.json` |
| It is on, but nothing changed | Start the game again. Check the path under `files`, and whether a mod further down changes the same thing |
| One picture is missing | Its number has to be one that the texture file has, counted from `0000`, and it has to be a real PNG, not a renamed JPG |
| **Mod Outfits** isn't on the outfit screen | Is the mod on, and is `character` the name of the rider you picked? |
| An outfit or a board isn't in SSX Online | Switch the mod on in the **SSX Online** list too |
| "SSX Online only takes outfit and board mods" | The mod has a `files` folder. Put the outfits or boards in a mod of their own |
| The first start takes long | Large pictures are being packed. This is done once |

## Finding out more

Start SSX Universe with `--log`. It writes a file in its `Logs` folder that names each part of a mod that was left out, and why.

## Limits

- Pictures: up to 4096 pixels a side
- `mod.json`: up to 64 KB
- Programs and libraries (`.exe`, `.dll`) in a mod are never used
- Encrypted zips, and paths that lead out of the mod, are refused
