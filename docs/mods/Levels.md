# Levels

New courses for SSX Tricky, beside the game's own. Each course is a folder in the mod's `Levels` folder, with a small text file, `level.json`, that says what it is. One mod can have as many as you like.

```
My Mod.zip
├─ mod.json
└─ Levels/
   └─ Snow Belline/
      ├─ level.json
      ├─ course.png
      ├─ loading.png
      ├─ belline.pbd   belline.ssh   belline.ssf   belline.ltg
      ├─ belline.adl   belline.aip   belline.sop   belline.map
      ├─ belline_L.ssh   belline_sky.pbd   belline_sky.ssh
      ├─ bank.inf
      └─ camera.cml
```

In the game, **Circle** (Mod courses) on Select Venue shows the courses of the mods that are on.

## Everything has a base

A level is built on one of the game's courses, its **base**. Whatever your folder or your `level.json` leaves out is the base's: its files, its texts, its picture, its sounds, its cameras, its medals. So this is already a whole level, a copy of Alaska:

```json
{ "base": "Alaska" }
```

Start from there and add what you change. Don't put in files that you didn't change.

## level.json

```json
{
  "name": "Snow Belline",
  "base": "Elysium Alps",

  "location": "Switzerland",
  "difficulty": "Medium",
  "verticalDrop": "1200 m",
  "length": "3400 m",
  "about": "A sunset run through the pines.",

  "picture": "course.png",
  "loadingIcon": "loading.png",
  "mapMarker": [0.47, 0.35],
  "voidColour": "#4080C0",

  "bank": "bank.inf",
  "camera": "camera.cml",

  "showoff": { "time": 180, "medals": [225000, 150000, 75000] }
}
```

Only `base` has to be there.

| Key | What it is |
| --- | --- |
| `base` | Garibaldi, Snowdream, Elysium Alps, Mesablanca, Merqury City, Aloha Ice Jam, Tokyo Megaplex, Alaska, Untracked or Pipedream |
| `name` | What the course is called in the game |
| `location`, `difficulty`, `verticalDrop`, `length` | The lines on the loading screen. Any text, up to 29 letters each |
| `about` | The text under it on Select Venue |
| `picture` | A PNG for the wheel on Select Venue. `course.png` and `picture.png` are found without this line |
| `loadingIcon` | A PNG for the course's sign on the loading screen, see below. `loading.png` is found without this line |
| `mapMarker` | Where the light on the loading screen's map is: how far across and how far down, from 0 to 1. Or the name of one of the game's courses, for its place |
| `voidColour` | The colour behind everything, where there is no sky or ground: `"#RRGGBB"`, or `[red, green, blue]` from 0 to 255 |
| `bank` | The sounds, see below. `bank.inf` is found without this line |
| `camera` | The cameras, see below. `camera.cml` is found without this line |
| `showoff` | How long a showoff lasts, in seconds (10 to 3600), and the points for gold, silver and bronze |

## The loading screen icon

The game's courses have a sign with their logo on the loading screen, and yours can have one too. The sign is 254 by 79; draw it larger in the same shape, such as **1016 by 316**, for a sharp one. What is see-through in the PNG stays see-through, so it can have round corners, and the game puts its shadow behind it. One of another shape is shown whole, in the middle of that place.

Without an icon the loading screen shows the middle of your `picture`, and without that the base's sign.

## The course's files

They are found by how their names end, so call them what you like:

| Ending | What it is |
| --- | --- |
| `.pbd` | The ground and the things on it |
| `.ssh` | Textures |
| `_L.ssh` | Light on the ground |
| `.ssf` | What things do |
| `.ltg` | Lamps |
| `.adl` | Sounds along the course |
| `.aip`, `.sop` | The paths of a race and of a showoff |
| `.map` | The names of things |
| `_sky.pbd`, `_sky.ssh` | The sky |

Files that belong together, such as a `.pbd` and its `.ssf` and `.map`, have to come from the same export. One of yours with one of the base's can crash the game.

## Sounds: bank.inf

The same lines as a course has in the game's `BANKS.INF`. Those you leave out stay the base's:

```
BANK = "MyTrack.bnk"
SWAP = "Tunnel1.bnk"
```

`MAIN`, `BOARD`, `BANK`, `CROWD`, `AUX` and `TRICKY` are one bank each. `SWAP` can be there several times, and one of yours replaces all of the base's. The banks are the game's, or `.bnk` files in the level's folder. One of yours that is called the same as one of the game's is used in its place on this course, without a `bank.inf`.

## Cameras: camera.cml

A camera file of the game's kind, such as those in the game's `DATA/CAMERA`. It takes the place of the base's: the cameras along the course, those before the start, and those after the finish. What it doesn't have but the game asks for comes from the base's file.

## Good to know

- Each course keeps its own best times and scores, by your mod's `id` and the folder's name. A mod with only one level goes by the `id` alone. Don't change either once people play it.
- A level that can't be used is left out, and the rest of the mod still works. The log says what is wrong with it: Settings > Launcher > Debug log.
- Level mods for SSX Mod Manager are turned into this form when you add them. Courses among a mod's `files` replace the game's instead.
- A level's base is the game's own course, also while another mod replaces that one.
- Mod courses are in Single Event and the other modes outside the World Circuit. They aren't in SSX Online yet.
