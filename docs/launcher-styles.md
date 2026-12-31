# Launcher styles

A launcher style is a folder with a file named `style.xml` and the pictures, letters and sounds it names. It changes how every screen of the launcher looks and sounds. A game's installer may make one from the player's own disc (SSX, SSX Tricky, SSX 3 and SSX On Tour do), and you can make your own.

## Making your own

1. Make a folder for it in `Styles`, in the launcher's data folder: `Styles/My style/`. Settings > Launcher shows where `Styles` is (beside the program in `Data`, for a portable copy).
2. Put a `style.xml` in it. The quickest start is a copy of a game's: `<library>/<game>/<version>/art/style/`. Don't edit that one itself, as it is made again whenever the game's files are.
3. Pick it at Settings > Launcher > Launcher style. ("Last game played" there takes the style of the game you started last instead, or the launcher's own if that game has none. On the main screen it then shows the look of the game you are on, until you go elsewhere without playing it.)

The launcher looks at the style's files about once a second, so a change shows as soon as it is saved, pictures and sounds included.

What a style leaves out comes from the launcher's own look, so this is a whole one:

```xml
<style name="Red">
  <color name="accent" value="E03030"/>
</style>
```

A mistake never stops the launcher. A part that can't be used is left out, and one that can't be read at all isn't listed (or stays as it was, if you were editing it); the log says which line is wrong. Don't share a style that holds a game's pictures or sounds: those are the publisher's.

## The file

`<style name="...">` is the outermost element. The name is what the settings show; without one it is the folder's. Files are named without a folder and stand beside `style.xml`. Colours are `RRGGBB` or, with how opaque they are, `RRGGBBAA`.

### `<color name="" value=""/>`

| Name | What it colours |
|------|-----------------|
| `accent`, `accent-text` | Filled buttons, marks and headings, and the text on a filled button |
| `text`, `text-dim` | Text on the pages |
| `main-text`, `main-text-dim`, `main-accent` | The main screen's name, details and line for the chosen game, which stand right on the background. Left out: `text`, `text-dim` and `accent` |
| `ink` | Plates, lines and icons, at various strengths |
| `bar`, `bar-text`, `bar-text-dim` | The bar down the left |
| `page` | Laid over the background behind a page of rows or text |
| `panel` | Dialogs and pop-ups |
| `menu-bar`, `menu-page` | The menu over a running game: its bar and the page beside it |
| `focus-fill`, `focus-text` | The chosen row's fill and text. Without `focus-fill` it has a ring instead |

### `<shape roundness=""/>`

How round corners are: 0 is square, 1 the launcher's own, 2 the most.

### `<background>`

What is behind every screen, drawn in the order it is written. Places and sizes are for a picture 1080 high; its width depends on the screen (1920 for 16:9).

- `<stop at="" color=""/>`: the ground, one colour that fades into the next from the left (`at="0"`) to the right (`at="1"`). One stop gives a plain colour, none the launcher's own ground.
- `<picture file=""/>`: a TGA picture (24 or 32 bit, uncompressed).
- `<fill/>`: a plain rectangle.
- `<snow file=""/>`: flakes over it all.

Pictures and fills have these attributes:

| Attribute | Meaning |
|-----------|---------|
| `color` | The fill's colour, or what the picture is tinted with. White if left out |
| `x`, `y`, `width`, `height` | Where it is. A width or height of `fill` goes on to the edge of the screen |
| `from` | `right`, `bottom` or `right bottom`: `x` or `y` counts from that edge, so it is usually below 0 |
| `margin` | How far short of the edge a `fill` stops |
| `front` | `yes`: over the bar down the left, not behind it |
| `to-y`, `seconds` | It goes up and down between `y` and `to-y`, there and back in that time |
| `tile` | Pictures only: repeated from left to right, each this wide |
| `flip` | Pictures only: `yes` turns it upside down |

Snow has `count` (up to 200), `size`, and `alpha` (0 to 1). With `cross-min` and `cross-max`, the flakes don't fall but cross the screen from left to right, spinning, in between that many seconds.

### `<font>`

`<font file="" cap-height="" baseline="" size="" width="">` holds a sheet of letters, a TGA whose alpha is the letters' shapes. `cap-height` is how tall a capital is on it and `baseline` how far below the top of a line the letters stand, both in its pixels. `size` and `width` are next to the launcher's own letters, 1 being the same. In it is one `<glyph code="" x="" y="" w="" h="" dx="" dy="" advance=""/>` for each letter: its Unicode number, its box on the sheet, where that goes from the pen and the top of the line, and how far the pen moves on. Letters that aren't there come from the launcher's own font.

### `<sound for="" file="" gain=""/>` and `<music file="" gain=""/>`

WAV files (16-bit PCM). `for` is `move`, `change`, `accept` or `back`. Music repeats while no game is running. `gain` is how loud: 1 as in the file, up to 2. A style without sounds is silent: those of the launcher's own look stay with that look.
