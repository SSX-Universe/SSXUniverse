# Plan: the mod format

- **Status:** agreed with the owner on 2026-12-28. The Mod List reads it, and SSX (2000), SSX Tricky and SSX 3 are played with
  the mods that are on. SSX Online uses outfits, boards and textures alone.
- **Decided (the owner, 2026-12-28):** a mod has one icon, one regular picture and a JSON file with its details. Its place in the
  Mod List is changed by dragging it. The Mod List comes first. The Workshop's pages for music, levels and
  textures are hidden until then, and Outfits is to become the place where outfits are made, not chosen.
- **Decided before** ([ADR 0004](../adr/0004-mod-system.md)): a mod is a zip in `Mods/<game id>/` of the user data; its files lie over
  the install, which never changes; no native code; the launcher downloads mods only from listed sources.
- **Decided (the owner, 2026-12-28):** an archive can be a folder with only the files to change, a texture file a folder of numbered
  PNGs, whole ones work as well, and a mod can be a folder instead of a zip while it is being made. Texts are changed by a CSV
  (index, hash, text). Mods made for SSX Mod Manager are converted when they are added; what is for the PCSX2 emulator is left out.
- **Decided (the owner, 2026-12-31):** texture packs made for PCSX2 are taken in as mods of the type `texture`. SSX Online has them too,
  if a mod changes nothing but textures; they are each player's own to see, and nothing about them is sent to others.

## The zip

```
mod.json       its details; the only file it must have
icon.png       square, 256x256: in the list
picture.png    wide, 1280x720: beside the list
files/...      what it changes, by the paths of the install
Outfits/...    outfits of its own for the riders of SSX (2000) and SSX Tricky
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

| Field | Needed | What it is |
| --- | --- | --- |
| `format` | yes | 2, or 1 for one whose pictures are as bright as the game's own (below). A mod with a higher one says that it needs a newer SSX Universe |
| `id` | yes | Small letters, digits, `.` and `-`, the author's name first. Never changes: the same id with another version is an update |
| `game` | yes | `ssx`, `tricky`, `ssx3`, `ontour`, `blur` or `ssx2012`. One mod is for one game |
| `name` | yes | As it is shown |
| `author` | no | Several in one line, as they are to be shown |
| `version` | no | Shown, and compared with one that is added over it |
| `type` | no | `outfit`, `board`, `music`, `level`, `texture` or `other` (the default): the word in the list, and later its page in the Workshop |
| `tags` | no | What it does, in words of its maker's own: up to 8, each up to 20 letters. Shown beside the list |
| `description` | no | Plain text |
| `requires` | no | The ids of other mods that it doesn't work without, such as `["powderhound.sky"]`: up to 16. The list says when one is missing or off |
| `gameVersions` | no | Such as `["ps2-ntsc-u"]`: the discs it was made for. Without it, all |

What isn't known is ignored, so a later version can add to this. A comma after the last item does no harm. How many files a mod changes is counted, not written down.

This replaces the longer list in ROADMAP Phase 13 for now. Left out until something needs them: `conflicts` (the list finds those by itself, below), `data` and
scripts. `priority` goes, as players drag mods into order, and the 13 categories become the six types.

## files/

By the paths of the install, whatever case they are in. A file there replaces the game's, or is added if the game has none.

| To change | In the mod |
| --- | --- |
| A file | `files/DATA/UI/FE_1.SSH` |
| A whole archive | `files/DATA/CHAR/MACTXP.BIG` |
| `board01.ssh` in it, and nothing else | `files/DATA/CHAR/MACTXP/board01.ssh` |
| The first picture of a texture file | `files/DATA/TEXTURES/HUD/0000.png` |
| The third picture of one in an archive | `files/DATA/CHAR/MACTXP/board01/0002.png` |
| Some texts of `FEAMER.LOC` | `files/DATA/LOCALE/FEAMER.csv` |
| A texture of SSX 3's courses | `files/DATA/WORLDS/BAM/textures/0000.png` |
| SSX 3's songs or playlist, by adding to them | `files/DATA/CONFIG/MUSIC.add.inf`, `PLAYLIST.add.inf` |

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
- **Texts:** lines of `index,hash,text`, in UTF-8, as any spreadsheet saves them; only those that change are needed. The index is the
  text's place as SSX-Library counts it; where a file has hashes (SSX 3) the hash picks the text if the line has one. A line
  that says what the disc does changes nothing. `--export-text=<folder>` writes all texts of the installed games as such files.
- **Songs:** in `MUSIC.add.inf`, a `[name]` with its lines as in the game's `MUSIC.INF`. One that is there is replaced, a new one goes before
  `[charsel]`, where the songs for races end. The songs' own files go in `files/DATA/AUDIO/MUSIC/`, wherever the game has them:
  a file that is in `MUSIC2.BIG` is changed there, a new one goes in both (the same for any archive with a second half).
- A file under the whole path that it has in an archive (`files/DATA/MODELS/aloha.pbd`) goes into every archive that has it.
- **SSX 3's courses** share one set of textures, in `BAM.BIG`, each with a number of its own (the same that SSX-Library gives them):
  `files/DATA/WORLDS/BAM/textures/0000.png` to `0787.png`. One that is replaced is so on every course that uses it. Their light maps
  can't be replaced yet.
- **Which number is which:** `--export-textures=<folder>` writes the textures of all installed games as PNGs, by the paths that a mod
  has them under. It takes a few minutes for all three.
- **How bright:** in a mod of format 2, pictures are as in any paint program: white is 255, and so is solid. The games have many of their own
  darker, to be lit beyond that (`TextureWhite` in `games/<title>/textures.h`, by the folder: 128, 191, or 204 in SSX Tricky's screens); the list says so of a
  picture (`dim`) and the host's shader makes up for it, so none of its detail is lost. What is worn is copied at the game's brightness
  first (`WornFolder`), as the studios, SSX Online and sharing have it so. Format 1, which the studios and the Mod Manager's conversion still
  write, and texture packs for PCSX2 are used as they are.
- **Bump and gloss maps:** `0000_b.png` and `0000_g.png` beside a picture ([bump-and-gloss.md](bump-and-gloss.md)).
- **Large pictures** may be used for everything: from 512x512 up they are packed for the graphics card (BC7, a quarter of the size, with
  the smaller sizes made ahead) once, the first time a game starts with them. 121 pictures of 4096x4096, all of Garibaldi, took
  43 seconds and then 2.3 GB of graphics memory, at 60 frames a second and starting as quickly as without. For that their sides have
  to be powers of two (512, 1024, 2048, 4096); others are used as they are, which takes four times the memory. Together they get at
  most half of the card's memory, and where that isn't enough they are shown at half their size or less, never below the
  game's own. The originals stay as they are; what is packed can be deleted and is made again.
- **Not yet:** SSX On Tour's newer texture files ("ShpS") take only the game's own format. glTF, OGG and WAV are to follow (ADR 0004).
- What can't be used (a picture of a number that isn't there, a PNG that is none) is left out and noted in the log (`--log`).

### How it gets into the game

When a game starts, `app::ModsAhead` looks into each zip that is on, once, and keeps what it found in `Mod Cache/<game id>/` of the local data
folder. What is stored in the zip as it is (not compressed) in `files/` is read from the zip itself; what is compressed there is unpacked into one file (`files.bin`,
with the list `files.txt`), as thousands of small files take a slow disk minutes. Outfits, boards and levels, a few files each, are unpacked as they were. Then
`games::common::BuildModOverlay` works out what they change together: a list of files made of pieces, of the install, the mods and
one file of its own (`changed.bin`: archive tables, and texture files that had to be packed again). The install itself never changes. It is kept until a mod,
their order or the install changes. The game's module gets that list through the host API (`mod_list`) and reads the pieces as if they
were one file (`port/vfs/game_files.cpp`). A picture with a PNG has a mark in its first pixels, by which the drawing code knows to ask the
host for the PNG instead (`SsxGfxTextureCommand::picture`), so the game itself never sees another size. SSX 3's course textures get theirs
as they come in, by their numbers (`portWorldTexture`). The host reads the pictures on threads of its own
(`host/src/picture_loader.h`) and shows the game's own texture until one is there. `ModsAhead` packs the large ones into
`Mod Cache/<game id>/pictures/` (`ssx/core/packed_image.h`).

## The Mod List

- Numbered from the top. **A mod further down wins** where two change the same file.
- Drop a zip, or a mod's folder, on the window, or pick them with Import mods (several at once; for a folder its `mod.json` or
  `ModInfo.json`): each is checked, copied to the folder of its game, put at the end of the list, and is off until it is switched on.
  One with an id that is there already asks whether to replace it, and keeps its place and its switch.
- Square (West; M on a keyboard) picks up the mod that has the focus, up and down move it, Confirm or Square puts it down, Back puts it back.
- **Mods that change the same things** (the owner, 2026-12-31) are marked while they are on: **Overlaps**, or **Overridden** if others win in all that one changes.
  Beside the list stands which ones, in how many things, and who wins; for a mod that is off, how it would be. It is compared as finely as mods can be used
  together, by the names in them (`launcher/mod_overlap.h`): files, those of an archive, single pictures, texts and songs. A texture pack's
  pictures are looked up in the game first (`PlacesOf`), while the list is shown already. Not found: a file that lies beside the archives that have
  it, against the same one in such an archive. It never stops anybody from switching both on.
- **Needs a mod**: one that it `requires` is off or isn't there.
- Zips put into the folder by hand are found while the Workshop is open.
- Remove deletes the zip from the folder.
- The order and which are on are saved in the settings file (`mods.ssx3 = +id, -id`, `+` for on). A mod that isn't there any more is left out.
- What is switched or moved holds from the next time the game starts.

## Texture packs made for PCSX2

`games::common::ConvertTexturePack` (`games/common/src/texture_pack.cpp`) makes a mod of a `.7z`, zip or folder with
`<serial>/replacements/<hashes>.dds` or `.png` in it, for the serials of the versions we know. The pictures keep PCSX2's names
(XXH3 of the texture's indices and of its palette, then its format and size) and lie in our zip undeflated under `replacements/`, so
that they are read where they are and never unpacked. That folder is only read of a mod with the tag `PCSX2 Texture Pack`, which converting gives it: it is not a
part of the mod format (the owner, 2026-12-31), whose textures go by their place in the game. Three packs are known by
their SHA-256 and get their proper names; any other has that of its file.

Which of the game's textures they are for takes looking into each of them, so it is worked out once, in the background as soon as
the launcher sees the pack (`ModLibrary::Place`, `PlacePack` in `app/src/mod_files.cpp`), and kept in the mod cache as
`<game id>.<hash>.pack`: a line for each texture with its archive, file and number, and where in the zip its picture is. SSX Online
reads a course's pictures while the race goes on (`games::common::DetailLater`), and waits for them on its loading screen for 5
seconds at most. What has to be known of each picture for it, its size and colour, is in the zip as `replacements.txt`, which converting writes:
without that list the pictures themselves are read, which can take minutes.

Which texture of the game each is for is worked out as it is used: `IndexTextures` reads every texture of the install once (a second to
ten, kept in `Mod Cache/<game>.textures`) and works out what PCSX2 would call it (`texture_name.h`). One that has the right pixels under other
colours, as the emulator sees a texture while it is tinted or faded, is taken if its mean colour is near. What is for the emulator's own
films and screens fits nothing and is left alone. Nor does a pack cover what other mods bring: a texture file that one before it has changed
is left as that has it (`Builder::Untouched`), as it would be in the emulator, which goes by what is in a texture.

In SSX Online a mod is in the list only if everything in it is outfits, boards or textures (`WorkshopMod::onlyLooks`, worked out from its
files, never from what it says of itself). Its pictures come as `Image::detail` beside the game's own, by what the game's picture looks like
(`shown_pictures.h`), and only what draws looks at them: the ride, ghosts and what is sent stay the same.

Measured on 2026-12-31 (Ryzen 7 7700X, RTX 4070 Ti, 1920x1080, the packs on a hard disk) with 4x packs of 386 MB to 1 GB: adding one
takes 13 to 47 s, the first start with it about a second more once the disk has been read, later ones nothing. Frames a second with and
without: SSX 3 1223 and 1236, SSX (2000) 427 and 431; in SSX Online, SSX 3 1124 and 1105, SSX (2000) 641 and 653, Tricky 1050 and 1107.
SSX Online reads a course in 1 to 2 s instead of 0.1 the first time.

## From SSX Mod Manager

`games::common::ConvertManagerMod` (`games/common/src/manager_mod.cpp`) makes one of ours of a zip or folder with a `ModInfo.json` as it is added.
The original stays as it is. Without `ModInstructions.txt` its files lie over the unpacked game; with it, inserting files, texts, textures,
songs and playlists become the folders and files above. Left out: `PCSX2Patch.txt`, `PCSX2 Textures`, and zips, texts and programs
beside the mod's files. Refused: one with nothing but that, or a step that copies or deletes the game's own files. Tried with 30 mods
for SSX Tricky and SSX 3: 26 convert and run, 4 only have things for PCSX2.

Such mods were tried on a PS2 or an emulator, where reading at a wrong address does no harm. The ports take what was found so far:
materials with a number for no animation other than -1, paths with fewer pieces than they say, songs that aren't in the list, and
tables that name files by where they lie unpacked.

## What can be wrong with one

Zips come from strangers, so they are read as untrusted. One with a fault is still listed, with what is wrong with it, and can't be
switched on; it never stops the launcher or a game.

- Paths that lead out of the mod, links, encrypted zips, and two files of the same name in another case are refused.
- `mod.json` is at most 64 KB and a picture at most 4096 pixels a side; what is unpacked is counted as it is, not as the zip says.
- Programs and libraries (`.exe`, `.dll` and such) are never used.

## What it needs

`vfs::ZipReader`, over the inflate of miniz (`third_party/miniz`, the copy that SDL brings); `platform::DecodePng`, by SDL; and a small
JSON reader of ours, `ssx/core/json.h`. `launcher/mod_library.h` puts them together.

## Outfits

An outfit that a game lists beside its own, for a rider of SSX (2000) or SSX Tricky. A mod can have any number of them, each in a folder
of its own (the names in any case):

```
Outfits/Star/outfit.json    { "name": "Star", "character": "Mac" }
Outfits/Star/Suit.png       and what else is changed
```

- `character` is the rider's first or full name, or the letters their files begin with. `name` is what the game lists, up to 32 letters.
- The pictures: `Suit`, `Boots`, `Head` and `Headwear`, and in SSX (2000) `Face` and `Hair`. They can be called as the game calls them as well
  (`mac1_suit.png`). What isn't there is as in the outfit of the game's that they have on, whose shape the new one always has.
- An outfit that can't be used is left out with a line in the log, and the mod's others still work.
- In the game: Customize Outfit, then Circle. The button is only there when a mod that is on has an outfit for that rider. What each player
  has on is kept in `mod_outfits.txt` of the game's saves by the mod's id and the folder's name; the game's own save files never hear of it,
  and without the mod the rider has on the game's own again.
- `BuildModOverlay` gives each picture a texture file of its own in `TEXPS2.BIG` (`mod<n>_suit.ssh`), and the module puts those names in
  the place of the game's (`games/common/port/mod_outfits.h`).

### In SSX 3

Its riders choose each of hundreds of pieces, so an outfit is one of those, painted (the owner, 2026-12-29: whole outfits were tried and taken out).
`outfit.json` has `piece`, the game's number for the one it goes over (`BoltID`), and there is one picture, `Piece.png`.

- **In SSX 3 itself** they are in the lists of Equip Gear, each after the piece it goes over (the owner's choice, 2026-12-31). Who doesn't own that
  piece doesn't see them, and the shop is as it was. Only the two players wear them, each their own, never computer riders. What each has on is kept
  in `mod_items.txt` of the game's saves (player, rider * 100000 + piece, id); the game's own saves only know the piece, which the rider has on
  without the mod. No file of the game changes: `BuildModOverlay` writes `item` lines into its list, the port puts copies of the
  piece's record into the list (`games/ssx3/port/game/mod_items.cpp`), and the host lays the paint over the texture, or over a texture
  pack's picture for it (`SsxGfxTextureCommand::layers`).
- **What shares a texture.** Tops and bottoms are on one sheet, and gloves and boots on another, one file for each pair. Where one ends isn't
  in the files, so `PlacesOf` (`online/src/ssx3/riders.cpp`) works it out from up to 6x6 of those: what is the piece's changes with it, the rest
  with the other. Checked by eye for all ten riders. The Studio cuts the picture to that, and it is laid over the sheet as far as it is opaque.
- A picture for a piece with a file of its own takes the whole place, and may have its own alpha, which says how it shines. Without any
  it gets the game's.
- `Icon.png`, if there is one, is the piece's picture in the lists of clothes (colours up to 255, transparent behind it), in place of the
  original's. The studio's Capture draws it from the painted places of the figure (`app/src/piece_icon.cpp`). It is never sent to anybody.
- The piece itself is put on by the game's rules, so who hasn't the mod sees that. One painted piece can be over each at a time.
- An outfit's text ends with `^<mod>/<folder>` for each that is worn.

**Pieces with more of their own (planned, asked for by the owner on 2026-12-31).** Models of their own, described by a JSON file as the game's
bolt table (`BOLTPS2.DAT`) describes its pieces. What is there now is made for it:

- An item is a whole record of that table (`tCharBolt`: models, texture, icon, weight, effect, name), copied from a piece of the game's with what
  the mod has of its own put in. So far that is the name; the JSON's other fields go in at the same place (`port_add_mod_items`).
- In the list, an `item` line is followed by any number of `has <what>` lines, now `paint` and `icon`. A port ignores what it doesn't know.
- Such a piece still names one of the game's: that one's rules (what goes with what), place in the menus and ownership hold for it, and the saves
  and those without the mod have that one. A save has room for the 525 pieces of each rider and no more, so ones that stand for themselves
  would need `mod_items.txt` to keep whether they are owned and on as well.
- Left to do: the places that read a worn piece's record from the table have to ask for the item's (`cRider::getEquippedBolts`,
  `cFERider::loadModels`, `updateModelsLoad` and `loadTextures`), models as mods bring them have to be turned into the game's MPF files, and SSX Online
  (`Clothes` in `online/src/ssx3/outfit.cpp`) has to do the same.

## Boards

A board, each in a folder of its own like an outfit (the names in any case):

```
Boards/Checkers/board.json    { "name": "Checkers", "type": "Freestyle" }
Boards/Checkers/Board.png
```

- `type` is `BX`, `Freestyle` or `Alpine`. Each has a shape that all riders share, and its picture is laid out for that: the base on the
  left half, the top on the right, with the bindings where the type has them. So a board belongs to a type and not to a rider.
- For SSX 3 a type is one of the models its boards have: `Snowboard`, `Skateboard Deck`, `Surfs Up`, `No Allowance`, `Snowskate`, `SSX 3000`,
  or that of a cheat character with one of their own: `Cudmore the Cow`, `Bunny San`, `Churchill`, `Gutless`, `Snow Balls`, `Canhuck` or `Far East Myth`
  (`kBoardModels`), each with a layout of its own. How much a place
  shines is in the opacity of its pictures; a `Board.png` without any gets the game's.
- `Board.png` can be of any size up to 4096 pixels a side (the games' own are 128 x 128), with the colours in the game's own range as
  in any mod.
- **Decided (the owner, 2026-12-28):** Circle on a game's board menu opens More boards: a list of every rider and then Mods, and in each its
  boards. A rider's are all there, won or not, for anybody to ride.
- Such a board brings its looks and its type, with that type's shape and way of riding, and never its stats: those are of the best board
  of the type that the rider has won, or of their best of all while they have none of it (`port_board_like`, `ps2/more_boards.h`). They
  are worked out as they are needed, so they get better as the rider wins boards.
- What a player chose is kept per rider in `boards.txt` of the game's saves, by name, and never in the game's own save: that keeps the
  rider's own board, which they ride again while a mod is off, or when they pick one of their own.
- SSX 3 itself has them in the lists of Equip Gear like painted pieces of clothing (`port/game/mod_items.cpp`), every rider the same ones: after
  the last board of that model that the player owns, as a version of the one it is worn over, or of the first. Those of cheat characters are for
  SSX Online alone, as they can't be dressed. The small picture in the lists is an `Icon.png` in the folder, or drawn from the board
  (`OutfitRules::drawIcon`, `DrawBoardIcon`).
- SSX Online has them too, with the boards of every game: [online-boards.md](online-boards.md).

## Courses of their own

In SSX Tricky, a mod can bring courses beside the game's (the owner, 2026-12-31), but only from a `Levels` folder.

- **The `Levels` folder** (the owner, 2026-12-31; `docs/mods/Levels.md` describes it for players): a folder for each course with its files
  by any name and a `level.json`. Whatever that leaves out is the base course's (the owner's rule). `FindLevels` reads them by what the
  game can have (`LevelRules`, from `LevelRulesOf` in `app/src/mod_files.cpp`), and a `course` in the list then has `detail` lines, and
  `swap` lines for the sound banks that are its own while it is ridden. Mods for SSX Mod Manager are converted to it. Bank lists and
  camera files are checked before the game gets them (`games/tricky/src/levels.cpp`); the course's own files are not.
- **In the game**: Select Venue has a second wheel, which a button swaps to (the owner's design), so that it goes round however many there
  are, and so has the list of the next venues after a race. The World Circuit has only the game's own, as its medals open the game's courses. Mods' courses are always open.
- **The files** (`games/common/src/mod_overlay.cpp`): what the level's folder has goes into a copy of its base's archive, listed as `course`
  (`games/common/port/mod_files.h`), and the port reads that copy in place of the archive while the course is ridden. Mods that change the
  game's own course are in the copy too, but not one that has another course in its place. Courses among a mod's `files` only replace
  the game's, with no menu of their own, and SSX Online won't have those (the owner, 2026-12-31).
- **Pictures**: the level's own, or for a mod's only level the mod's `picture.png`, else its icon, cut to the shape of the wheel's screens and of the loading screen's.
- **Records** are in `mod_courses.txt` of the game's saves, by the mod's id, and the level's folder where a mod has several. The memory card hears nothing of these courses, so a replay
  saved to it from one plays on the game's course that it was made from.
- **Not yet**: SSX Online (Single Event first, then parties, where everybody needs the mod; never on the leaderboards), and the other games.

## Outfits and boards in SSX Online

- **Decided (the owner, 2026-12-28):** the Mod List has a tab for SSX Online, which lists the mods of every game that bring outfits or boards, and
  since 2026-12-31 textures. A mod that changes anything else of a game is never taken there. It has switches and an order of its own (`mods.online` in the settings); the
  mods stay in their games' folders, and are removed in their games' lists.
- On the launcher's plain outfit screen they stand after the game's own. The screens taken from the games have a list for them as the
  games do (`Wardrobe::kMods`), opened with Square, as Circle goes back there: each is put on as it comes up, and Back takes it off again.
- An outfit's text ends with `+<mod id>/<folder>` then (`1-7+a.b/star`), which is all
  that is saved, sent in a party or kept in a ghost. Who doesn't have the mod sees the rider's default outfit.
- `app::OnlineOutfits` reads them, and `Content::SetModOutfits` gives them to their game's riders.
- Players of a party over a direct connection can send each other what is painted on theirs, if both want to
  ([ADR 0010](../adr/0010-sharing-modded-outfits.md)). Still to come: on the official server, only mods that were downloaded from official
  sources are shown ([online-mod-outfits.md](online-mod-outfits.md)).

- **Filters**, over the list: all of the game's mods or those of one kind (`type`), and only those that are on or off. A mod switched under On or Off
  stays until the filter changes. A mod moved past another one trades places with it in the whole order.
- Mods are listed here alone: the two studios have only what one can be made for (the owner's decision).

## The Outfit Studio

The Workshop's second page. Create outfit on one of SSX (2000)'s or SSX Tricky's riders opens it (`launcher/outfit_studio.h`,
`app/src/outfit_studio.h`); for SSX 3's riders it
asks for a piece first (Choose a piece, the outfit screen without boards). The choice is kept in `clothes.txt`, and what was painted in a folder for
each piece. It can be put in a new mod or one that is there (`launcher::AddToMod`), so a mod can hold any number.

- On the left the pictures of what they wear unless something else is chosen (outfit 1), then the outfit's name and Finalize outfit; on
  the right the rider in them. The board isn't part of it and isn't shown: boards are made on their own (the owner's decision; The Board Studio).
- Pressing a picture opens it to be painted on (`launcher/paint_screen.h`; what can be done to it and undone is `launcher/paint_sheet.h`):
  brush, eraser (which brings back the game's own), blend (runs colours into each other), fill, transform, zoom, undo, and twice the size for finer strokes. The buttons
  have pictures on them (`launcher/src/paint_icons.h`), and say what they do when pointed at. The colour is a button that opens the wheel, its
  three numbers, some colours to begin with and picking one from the picture. The rider
  beside it has it on as it is painted. Open image puts a PNG in its place, Export image writes a new file in the rider's `Exported` folder
  and opens that, and Save image makes it the player's own for that texture. Painting leaves the alpha alone, as games keep how much something shines in it. With a
  controller or the keys, Accept on the picture takes hold of a pen, and Back lets go of it.
- It has layers: the background, which is the picture itself with the alpha the game keeps things in, and any number over it that are see-through
  until painted on, each with an opacity, hidden or shown, moved, merged down or deleted. The eraser makes those see-through again. Open image
  puts a picture on the layer that is chosen: in place of the background, or in the middle of another. What is saved, exported and
  made into a mod has them all in one; they are kept beside it in `Layers/<texture>/`, and are there the next time unless the picture was
  changed elsewhere since.
- Transform moves, sizes, turns and flips what is on the chosen layer, by a box around it (a corner keeps its shape, an edge doesn't)
  or by its rows and buttons; the background stays where it is. The layer keeps what it was before (`PaintSheet::Layer::source`) until it is
  painted on or the picture is closed, so doing it again and again loses nothing.
- Dropping a PNG on the window gives it to the texture with the focus, or puts it on what is being painted. Export in the list writes the game's as a PNG
  to paint on. They lie in `Outfits/<game>/<rider>/` of the user data (`Suit.png`, `Boots.png`), and what is there is on the rider, at once
  whenever it is saved. Reset renames the file to `... (before).png`: nothing the player painted is deleted.
- All of these pictures have their colours from 0 to 255, as anywhere else. The games' own stop at 128 in SSX Tricky and at 191 in SSX
  (2000) (`Content::PaintWhite`), and so do textures in a mod: Finalize brings them down to that. `colours.txt` in the rider's folder says
  that they are; without it they are from before this, and are changed once. `--export-textures` writes white as 255 too.
- Finalize takes two pictures, each with a camera of its own (`app::Framed`): all of the rider, and for the icon the piece, the head and
  chest, or the board aslant. It writes the changed pictures as a mod of the type `outfit`,
  in `Outfits/<its name>/`, adds it like any other and switches it on, last in the list. The same name again asks
  whether to replace it.
- Only the riders that a player of the game itself can choose are listed.

## The Board Studio

The Workshop's third page: the same studio and painter as for outfits, for one of a game's types of boards in place of a rider.

- The types and their boards come from the game's content (`Content::BoardTypes`, `LoadBoard`). The cards
  show what each looks like (`app/src/board_pictures.h`), and the studio both sides at once, the base on the left as in the picture
  (`online/board.h`).
- One begins with a board of the game's: in SSX Tricky the Uberboard, which is bare metal with the bindings of its type; in SSX (2000),
  where there is none like it, the first board of the first rider who starts with that type; in SSX 3 the first rider's first with that model.
- Board shape, a switch beside the painter's tools, shows the picture as wide and as long as it lies on the board
  (`StudioSource::SheetShape`, measured from the model), as games keep it in a square. Brushes are round there then.
- What is painted lies in `Boards/<game>/<type>/Board.png` of the user data. Finalize board writes a mod of the type `board`
  and switches it on. SSX Online's list has it too, switched on.

## Steps

1. Done: readers, `mod.json`, and tests with damaged and hostile zips.
2. Done: the Mod List with real mods: folder, dropping, switches, order, Remove.
3. Done: all three games use them, and SSX Mod Manager's are converted.
4. Done: packs of large textures, and those of SSX 3's courses.
5. Done: the Outfit Studio for SSX (2000) and SSX Tricky.
6. Done: the Board Studio for all three, and boards in the format. And boards in the games, with More boards.
