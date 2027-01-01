# RecompLauncher

[RecompLauncher](https://recomplauncher.com) is a launcher for decompiled and recompiled games. It installs SSX Universe from its releases, sets up the player's games and starts them. What it needs to know is in [`recomplauncher.json`](../recomplauncher.json), by its [developer guide](https://github.com/elripalda/RecompLauncher/blob/main/docs/DEVELOPERS.md).

The file has to be in every release: `tools/release/make_zip.py` puts it beside the program, and `tools/release/make_appimage.py` at the top of the AppImage.

## What is different when it starts the program

All of it goes by `RECOMPLAUNCHER=1`, which it sets. Without that, nothing changes, but for one thing: started by itself with a `recompdata` folder beside it, the program goes on using that, so that nobody loses their games and saves by leaving RecompLauncher. A `Data` folder of our own (with `portable.ini`) goes before it.

- **One folder for everything:** games, saves, settings, mods, logs and the rest go in the folder that `RECOMPLAUNCHER_DATA` names, also where there is a `portable.ini` (`platform::RecompLauncherDataPath`). What can be made again goes in `cache` there (`platform::GetCachePath`). Get folders only from the platform layer, so that this stays so.
- **The sign-in to SSX Online** is in that folder too, and on Linux so is the key it is kept with, which is otherwise in the user's own data. Neither is listed in `saves`, so neither gets into backups or cloud saves: the player signs in again on another computer.
- **No updates of our own:** SSX Universe doesn't look for any, and the version in the corner says who brings them.
- **Quit in the in-game menu ends the program** when it was started with `--play`, rather than going to our launcher. SSX Online and our launcher have entries of their own (`--online`, `--launcher`): the launcher has the Workshop, the memory cards and all settings, and a game started from it goes back to it.
- **No console window** opens for the options it starts us with.

## Setting up a game

It runs the program once without a window for each game, and again after each new release:

```
"SSX Universe.exe" --prepare --disc=ssx3:<the player's image>
```

This is `install::Prepare` (`engine/install/prepare.h`), which uses the same install jobs as the launcher. It prints `progress <0 to 1> <text>`, and `wrong-input <game> <reason>` for a disc that isn't that game's. What is ready stays as it is. What an older importer made is unpacked again from the kept image, so the player's own may be gone (`keeps_copy`). It can be stopped at any time and run again. `Library/ready.txt` is written last.

`--disc=any:<image>` takes a disc of whichever game.

**SSX Online and the launcher have to list an input:** as we have a `prepare` step, RecompLauncher plays nothing that wasn't set up, and it offers no setup for an entry without inputs (its page then only says that the game asks for the copy itself). They share `any`, a disc of any one of the games. It is the only input they list, so it gets the big box of the setup, which wants a file even though `optional` is set; that is there for the release's own page, which asks for the three games' discs and needs no fourth. With the role `update` or `dlc` the box stays empty and the disc is on a second page, which looks broken (tried in 0.95.0-beta.3).

**No disc is asked for when the game is there already,** however it was installed: `into` and `contains` say that the copy is there when the game's `install.cfg` is (for `any`, when `Library/ready.txt` is). `--prepare` then gets that folder in place of a disc. Uninstalling a game in our launcher deletes `ready.txt`, so that RecompLauncher sets each game up again, which takes no time for those that are still there and asks for the disc of the one that isn't. Installing one there writes it.

`into` also has RecompLauncher put a picked disc there, as a link to the player's image or a copy of it, unless there is a file of that `name`. Setting up writes that file before anything can be started, so this only happens where several games' discs are set up in one go. We replace such a file and never write into it, or it would be the player's own image that is written over, and no record bigger than 64 KB is read (`GamesArePreparedOnce`).

An option to try it without RecompLauncher: `--library=<scratch>`.

## When something changes

- **A new game that can be played:** an input, an argument of `prepare` and an entry in `games`. Its ids are our game ids, and they can't change once they are out.
- **A new kind of thing that players make,** in a folder of its own: list it in `saves`, at the end. Its order counts.
- Check the file against `https://recomplauncher.com/schema/recomplauncher.json` with any JSON Schema tool.
- `dumps` stays out until there are values from Redump: never put in those of a copy of our own.
