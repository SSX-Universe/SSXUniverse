# The mod.json File

Every mod needs a `mod.json`. It is the only file a mod must have.

```json
{
  "format": 2,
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

| Line | Needed | What to put |
| --- | :---: | --- |
| `format` | Yes | `2`. Older mods have `1`: their pictures have to be [as dark as the game's](Changing-Game-Files.md#brightness). Needs a version after 0.0.9 |
| `id` | Yes | Small letters, digits, `.` and `-`, starting with your name. **Never change it:** the same id with another version is an update |
| `game` | Yes | `ssx` for SSX (2000), `tricky` or `ssx3`. One mod is for one game |
| `name` | Yes | The name people see |
| `author` | No | You, and whoever helped |
| `version` | No | Such as `1.0.0`. Raise it with each update |
| `type` | No | `outfit`, `board`, `music`, `level`, `texture` or `other` |
| `tags` | No | Up to 8 short words, each up to 20 letters. `PCSX2 Texture Pack` is for packs that SSX Universe converted: don't use it for your own |
| `description` | No | A sentence or two |
| `requires` | No | The ids of other mods it doesn't work without, such as `["powderhound.sky"]`. The Mod List says when one is missing or off |
| `gameVersions` | No | Which discs it was made for, such as `["ps2-ntsc-u"]`. Leave it out for all |

This is how it looks in the list:

![Name, author, version, tags and description beside the list](images/mod-list.png)

## Easy mistakes

- Every line but the last ends with a comma.
- Text goes in straight quotes: `"like this"`. Word processors turn them into curly ones, so use a plain text editor.
- Windows may hide the ending of a file. If the mod isn't recognised, check that the file isn't called `mod.json.txt`.
