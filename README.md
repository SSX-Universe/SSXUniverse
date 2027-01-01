<p align="center">
  <img src="docs/images/banner.svg" alt="SSX Universe. One launcher for the SSX games, built into the engine." width="100%">
</p>

<p align="center">
  <a href="https://ssxuniverse.com"><img src="docs/images/button-website.svg" alt="Website" height="44"></a>
  <a href="https://discord.gg/vxpH7uenwR"><img src="docs/images/button-discord.svg" alt="Discord" height="44"></a>
  <a href="docs/mods/README.md"><img src="docs/images/button-modding.svg" alt="Modding guide" height="44"></a>
</p>

<p align="center">
  <a href="https://recomplauncher.com"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>
</p>

SSX Universe plays the PlayStation 2 SSX games natively on your PC, from your own discs. Pick a game, press Play, and it starts in the same window, with sharp graphics, wide screens and high frame rates. **SSX Online** brings their courses and riders together in one place, to race alone or with others.

> [!NOTE]
> **SSX (2000), SSX Tricky, SSX 3 and SSX Online can be played now, on Windows and Linux.** They are still being improved. [Download the latest version](https://github.com/SSX-Universe/SSXUniverse/releases/latest): from then on the launcher offers updates itself. No game content is included. You need your own copy of each game.

- **Windows:** unpack the zip into a folder of its own and start `SSX Universe.exe`.
- **Linux and the Steam Deck:** put the `.AppImage` in a folder of its own, allow it to run (Properties > Permissions, or `chmod +x`) and start it. It needs a 64-bit PC with Ubuntu 22.04 or something as new, and a Vulkan driver.

![The launcher in the look of SSX 3, with three games installed](docs/images/launcher.png)

## The games

| Game | Year | Play | SSX Online |
| --- | :---: | --- | --- |
| **SSX** | 2000 | Playable, still being finished | Courses, riders and its own way of riding |
| **SSX Tricky** | 2001 | Playable, still being finished | Courses, riders and its own way of riding |
| **SSX 3** | 2003 | Playable, the furthest along | Courses, whole peaks, riders and its own way of riding |
| SSX On Tour | 2005 | Planned | |
| SSX Blur | 2007 | Planned | |
| SSX | 2012 | Planned | |

They aren't emulated: each runs as native code built from a decompilation of the original. What is still missing in each is listed for [SSX (2000)](docs/ssx-port-todo.md), [SSX Tricky](docs/tricky-port-todo.md) and [SSX 3](docs/ssx3-port-todo.md).

## What it does

- **Sharper and smoother.** The games are drawn at your screen's resolution and update up to 240 times a second, with menus and race displays that fill wide screens. Prefer the original look? Set it back to 4:3.
- **Your controls.** Change every button and key, for each game. Pick the button pictures you want to see, from PlayStation, Xbox, Switch and GameCube to the keyboard. See [Controls](docs/controls.md).
- **Settings while you play.** F1 or your controller's Guide button pauses the game for settings, cheats, or to quit back to the launcher.
- **Works with a controller throughout**, and with keyboard and mouse.
- **Launcher styles.** The menus can take on the look of each game, made from your own disc, or [one you write yourself](docs/launcher-styles.md).
- **Memory cards.** See the saves on your PS2 memory cards, 3D icons included.

## SSX Online

Take a rider from one game down a course from another: riders bring their own game's way of riding, tricks and scoring with them. You can use everything from the games you have installed.

- **Race, Slopestyle, Freeride or Knockdown**, against up to 128 computer riders, or a **Time Challenge** against your best time.
- **Up to four players on one screen.**
- **Direct Connect** to host a party or join one by address. It has mostly been tried on one PC, so tell us how it goes over the internet.
- **Online Play** on the official server: find a party, create your own, or join a friend's by its code. Finding and creating parties needs you to sign in with Discord.
- **Leaderboards**, with ghosts to race against and share. Your best runs go on the server's only if you say so.

Everybody in a party needs the same version. What is left to do is in [the to-do list](docs/online-todo.md).

![A party of five in the lobby, with riders from all three games](docs/images/party-lobby.png)

## Mods

The **Workshop** adds mods to your games without changing the installed files, so you can always switch them off. It has four pages:

- **Mod List:** add mods, switch them on and put them in order. Mods made for SSX Mod Manager work too.
- **Outfit Studio:** paint outfits for the riders of SSX (2000) and SSX Tricky, and single pieces of clothing for SSX 3's.
- **Board Studio:** paint boards for all three games, down to SSX 3's surfboards and skateboard decks.
- **Characters (beta):** make your own rider for SSX Online from pieces of the riders of all your games, and choose how tall and wide they are.

![A board made in the Board Studio](docs/mods/images/board-studio.png)

Everything you make is a mod that you can share, and wear or ride in SSX Online. The [modding guide](docs/mods/README.md) shows how.

## Adding your games

Choose **Install** on a game, then insert its disc, pick a disc image (`.iso`, or the `.bin` or `.cue` of a CD), or drop one on the window. SSX Universe copies and unpacks it, and Install becomes Play. Your original is never changed.

These versions are supported so far, all PlayStation 2, NTSC-U:

| Game | On the disc |
| --- | --- |
| SSX (2000) | `SLUS-20095` |
| SSX Tricky | `SLUS-20326` |
| SSX 3 | `SLUS-20772` |

<details>
<summary><b>Where things are kept</b></summary>

- Games: `%LOCALAPPDATA%\SSX Universe\Library`
- Settings: `%APPDATA%\SSX Universe\Launcher\settings.cfg`, a text file that you can edit
- **Portable:** with a file named `portable.ini` beside the program, everything is in `Data` beside it instead. Downloads after 0.0.2 come with one, the AppImage included
- **From [RecompLauncher](https://recomplauncher.com):** everything is in `recompdata`, in the folder it installed SSX Universe to. It brings new versions itself

</details>

<details>
<summary><b>Something went wrong?</b></summary>

Turn on **Settings > Launcher > Debug log**, make it happen again, and send us the newest file from **Log files**, just below. After a crash there is a `crash_` file there even with Debug log off. It says what your PC is, what happened, and where a crash was. The <kbd>`</kbd> key, left of 1, shows the same on the screen. For a log without the launcher's settings, run `"SSX Universe.exe" --log`; the file is in `Logs`, in the folder with your settings (`Data\Logs` in a portable copy). Add `--log-details` for more. [Discord](https://discord.gg/vxpH7uenwR) is the best place to ask.

</details>

## Building it

You need Windows, Visual Studio with C++, and the [Vulkan SDK](https://vulkan.lunarg.com/). In an x64 Native Tools prompt:

```powershell
git submodule update --init
cmake --preset windows-msvc-debug
cmake --build --preset windows-msvc-debug
& "build\windows-msvc-debug\app\SSX Universe.exe"
```

This builds the launcher and SSX Online. On Linux it takes Clang, CMake and Ninja; the commands are in [AGENTS.md](AGENTS.md#commands). The games themselves also need LLVM and the sources of their decompilations, which are kept apart from this repository; [AGENTS.md](AGENTS.md) has the steps, the tests and all options for test runs.

## For contributors

| Page | What it covers |
| --- | --- |
| [How it is built](docs/architecture.md) | The design, the platforms and where everything is |
| [AGENTS.md](AGENTS.md) | The rules for working on it, for people and AI agents alike. Read it first |
| [ROADMAP.md](ROADMAP.md) | What is planned |
| [Decisions](docs/adr/) | Why things are the way they are |

You can help without writing code, too: play, and tell us what differs from the originals.

## Legal

SSX Universe is an unofficial fan project. It is not affiliated with, endorsed by or sponsored by Electronic Arts Inc. SSX and related names are trademarks of Electronic Arts Inc.

It contains no game content and never downloads any. You need your own legally obtained copy of each game, and it doesn't get around copy protection.

The code is under the [GNU General Public License v3.0](LICENSE). Some of the code that reads the games' files comes from [SSX-Library](https://github.com/GlitcherOG/SSX-Library), also GPL-3.0.
