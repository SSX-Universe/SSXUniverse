# Plan: SSX 3 runs from unpacked files, without its BIG archives

- **Taken back in part (the owner, 2026-12-28):** installs keep the archives as they are on the disc again (importer version 19). Writing
  9,000 small files made every unpack much longer, and mods won't need it: they lie over the install by the paths inside the
  archives. The game and SSX Online still read folders as well as archives (steps 1 to 4), and `tools/ssx3/unpack_archives.py` makes
  them. Step 5, and "The folders replace the archives" at the end, no longer hold.
- **Status before that:** done (2026-12-24), all six steps: installs hold folders in place of the archives, and the game and SSX Online run
  from them. An install from before is made anew from its kept disc image at the launcher's next start. What wasn't gone
  through is listed under "What step 5 showed".
- **Goal:** every file in SSX 3's BIG archives is a plain file in the install, and the game runs from those, so that a mod
  can replace one texture, model or sound by putting a file in its place, or add new ones beside them.
- **Nothing is converted** (the owner, 2026-12-24). The install keeps the game's own formats, and mods bring modern ones (PNG,
  glTF, OGG, WAV), which the port loads as well. A tool exports originals for those who want to edit them.
- **Belongs to:** step 1 of [ROADMAP](../../ROADMAP.md) Phase 13 and [ADR 0004](../adr/0004-mod-system.md). Loading
  mods over the install, in modern formats, and the export tool come after this and aren't part of it.
- **Looked at:** the owner's SSX Mod Manager
  ([GameSetup.cs](https://github.com/GlitcherOG/SSXModManager/blob/main/ModSystem/GameSetup.cs)), the port's file system,
  and the archives of an NTSC-U install.

## What is in the archives

28 archives with 9,163 entries, 1.76 GB.

| Archives | What | Note |
| --- | --- | --- |
| `CHAR/*TXP.BIG` (11) | 6,651 `.ssh` textures | All RefPack compressed |
| `CHAR/MDLPS2.BIG` | 1,025 `.mpf` models | |
| `CHAR/ANM.BIG` | 2 animation files | Both RefPack compressed |
| `CHAR/RWRDPS2.BIG` | 395 entries: rewards' pictures and models | 11 of them are empty entries called `*.ssh` or `*.mpf` |
| `AUDIO/MUSIC.BIG`, `MUSIC2.BIG` | songs (`.mus`) and their maps (`.mpf`) | Each has an empty `*.bnk` entry |
| `AUDIO/AUDIO.BIG`, `SPEECH.BIG`, `ENGLISH.BIG` | sound banks, crowd, speech | Two of the entries are archives themselves (`headers.big`, `langhead.big`) |
| `SCRIPTS/SCDAT.BIG` | script data | 187 of its 214 entries are archives themselves |
| `SCRIPTS/ANIMDBG.BIG`, `SOUNDDBG.BIG` | animations and sounds of scripts | |
| `UI/CHARPIC.BIG`, `COURSPIC.BIG`, `MAPGFX.BIG` | menu pictures | |
| `WORLDS/BAM.BIG` | the mountain, 5 files | One of them is 109 MB and read in pieces during a race |
| `CONFIG/SLUSOVF.BIG`, `MISSIONS/PLAYBACK.BIG` | online overlay; an empty archive | |

Decompressing the RefPack files takes them from 142 MB to 323 MB, so an install grows by about 0.2 GB.

## What the mod manager does, and what we need of it

It only has the PS2 program, so it changes the program and the data until no path mentions an archive:

| The mod manager | Here |
| --- | --- |
| Makes the program read from the PC (`host:`) instead of the disc | Not needed: the port already reads a folder |
| Writes new paths into the program for riders' icons, music and the loading screen's sound bank | Not needed: the file system answers the old paths |
| Rewrites `.big\|` to `/` in every model and texture path of `BOLTPS2.DAT` | Not needed, for the same reason |
| Rewrites the paths in `MUSIC.INF`, `BANKS.INF` and `CROWD.INF` | Not needed, for the same reason |
| Unpacks riders, models, music and `AUDIO.BIG` | Taken over, for all 28 archives. It leaves speech, scripts, menu pictures, rewards, animations and the mountain packed |
| Leaves out `PAD0.000` and `PAD1.000` | Done already |
| Keeps a clean copy beside the one it changes | Not needed: mods never change the install, and the disc image is kept |

The PS2 game is played this way with its riders, models, music and sounds unpacked, which is a good sign for ours. Its lists for SSX and SSX Tricky (their
courses' archives, which are of another kind, `C0FB`) are a start for those games later. It also tells versions of SSX 3 we
don't know yet apart (two European ones, and a preview).

## How it will work

**The game keeps asking for the same names.** It adds an archive (`FILESYS_addbig`) and then opens `archive.big|member`,
`|member`, or a plain name that is looked for in every added archive. All of that ends in `locate()` in
`games/ssx3/port/game/filesys_queue.cpp`. There, an archive can be a file as now, or a folder of the same name without `.BIG`:

```
DATA/CHAR/MDLPS2.BIG            (one file)     ->  DATA/CHAR/MDLPS2/mac_topa.mpf              (a folder)
data/char/mdlps2.big|mac_topa.mpf              ->  opens that file
```

So nothing changes in the decomp's code, in `BOLTPS2.DAT` or in the `.INF` files. What must stay the same:

- An archive is only searched once added and until removed, and the last one added is searched first. Names in more than
  one archive depend on it.
- Asking whether `x.big` exists is answered yes for a folder `x`. If both are there, the folder is used.
- An archive can't be removed while a file of it is open.
- Upper and lower case, and `/` and `\`, are the same.

**Three things to look after:**

1. **Open files.** `GameFiles` keeps every file it has read open. An install has 161 files now, so that is fine; with thousands
   Windows' C library stops at 512. Keep the most recently used ones open and close the others, never one that is being read.
2. **Names Windows doesn't allow.** The 13 empty entries (`*.ssh`, `*.mpf`, `*.bnk`) can't be files. They hold nothing
   and are left out. A name with `..` or a drive in it is refused, as for files on the disc.
3. **Compressed files.** The game's loaders for them (`ai/rider.cpp`, `fe/feboltfilemanager.cpp`, `FILE_loadpack`) take a file
   that isn't compressed as it is.

**Archives in archives** (`SCDAT.BIG`'s, `headers.big`, `langhead.big`) stay single files at first. The game loads each
whole and looks through it in memory, so it needs them in one piece. They can be put together from loose files later.

## Room for mods later

A mod's files lie over the install by the same paths, and `locate()` looks through the enabled mods first. The three parts below
say what each modern format needs, both in the port's loader for mods and in the export tool. A new file is only used once
something names it: a new jacket also needs its entry in `BOLTPS2.DAT`, which mods add to (ROADMAP Phase 13, step 3).

## PNG textures from mods

A PNG has nowhere to go while textures are in an archive. Afterwards the same lookup finds it when the game asks for the `.ssh`:

```
the install    DATA/CHAR/MACTXP/mac_topa.ssh
a mod          DATA/CHAR/MACTXP/mac_topa.png      (used instead)
```

What that job has to solve:

- An `.ssh` can hold many pictures (`FE_1.SSH`), so it is exported as a folder of PNGs, and a mod may replace only some of them.
- It also holds names and palettes, which go in a small file beside the PNG. A mod's PNG has to work without one.
- Its alpha needs putting right, and the metal in it a picture of its own (below).
- The game asks how big a file is before it loads it, and expects `.ssh` data. The port should take PNGs directly
  (Phase 13, step 5), which larger textures need anyway, rather than turn them back into `.ssh`.

### Alpha and metal (asked for by the owner, for later)

Two things are to be sorted out by the exporter and the loader for PNGs, so that nobody who makes a mod has to know about them:

1. **The PS2's alpha becomes ordinary alpha.** 128 is solid there; in a PNG it has to be 255. Doubling it is right up to
   128. The riders' menu icons go a little over (148 at most in Mac's), which is still solid, so it stops at 255. Today the reader
   (`games/common/src/ea_shape.cpp`) leaves a picture's alpha alone if any of it is over 128, so those come out half see-through
   unless whoever uses them corrects it (`ShapeImage::storedAlpha`). The port's drawing then has to take 255 as solid for PNGs.
2. **Metal gets a picture of its own.** In many textures the alpha doesn't say how see-through a place is, but how much it
   shines: the riders' reflections are added by it. That becomes a second, grey picture beside a solid colour one, for example
   `mac_topa.png` and `mac_topa.metal.png` (the name is a suggestion), and the drawing takes the shine from there.

What the files of an NTSC-U install say about metal (the courses' own textures, in `BAM.BIG`, weren't looked at):

| Textures | Pictures with the metal mark (record 105) |
| --- | --- |
| Riders (`*TXP.BIG`) | 6,636 of 9,654; in Mac's, all the others are menu icons |
| Rewards | 96 of 720 |
| Map pictures, course pictures | 26 of 26, 2 of 17 |
| Crowd (`CRWD.SSH`) | 16 of 16 |

- **Only the riders' textures get a metal picture** (the owner, 2026-12-24: nothing else uses it). Everywhere else the mark is
  ignored and no second picture is made. Their alpha is then either transparency, which stays (the crowd's outline), or unused,
  and the picture becomes solid, as the importer already does with course pictures. The rewards' 8 models are worth a look
  before theirs goes, in case trophies shine.
- **The mark alone isn't enough.** Every texture on Mac's models has it, and the crowd's have it too, whose alpha is likely their
  outline. Riders' see-through parts, such as hair, need theirs as transparency. What it means is up to the material that uses
  the texture, so the exporter has to look at the models' materials, and at how the game draws the rest.
- 125 of the riders' marked ones have the same alpha, 128, everywhere: they need no second picture.
- SSX-Library's `OldShapeHandler.cs` already takes the two apart and puts them together again by the mark (`Metal`,
  `MetalAlpha`), which is where to start from.
- To check: riders, boards, hair and rewards look the same before and after, close up, with reflections on.

## glTF models from mods

Asked for by the owner, for later: riders' models as glTF (`.glb`), exported from the game's `.mpf` and loaded from mods, with
nothing lost that the game uses. Checked
against all 1,025 files (3,534 models) of `MDLPS2.BIG`. The rewards' 8 models weren't looked at, and the courses' are another
format.

**The bones fit.** An `.mpf` holds only the bones that its own part brings (a ponytail its two), or none, as in 2,185 models, and
its vertices mostly go by bones of other files, named as part number and bone number. A `.glb` needs every bone it uses in the
file itself. So the exporter puts the rider's whole skeleton in, and marks which bones the file really owns:

| What glTF needs | What the files have |
| --- | --- |
| A bone has one name | All 70 bones of the 26 parts that have any have names of their own, so a name is enough to find part and number |
| Every bone is there | No vertex goes by a bone that no part has |
| One skeleton | A part has the same bones in every file. The bodies come in only two sets of proportions |
| Parents before children | Always so |
| At most 4 bones for a vertex | At most 3 |
| Weights that add up to 1 | Always exactly 100 percent, never less than 0. As decimals they round back to the same whole numbers |
| Turns and places, no odd scaling | A place and a clean quaternion each |

What a `.glb` has no field for goes in its `extras`, which a program for editing models can keep but nobody has to touch: part
number, which bones animations move (`mChanMask`), how a bone is mirrored when a trick is done the other way round
(`mFlipSourceChanID`, `mFlipQuat`, `mFlipOffsetScale`), the shapes' mirrored partners, and a material's flags, `envN` and alpha.

**The rest:** the levels of detail and the shadow model (3 or 4 models in most files) are meshes named as now (`_H`, `_M`, `_L`,
`_Shdw`; `_NIS` for close-ups); shapes, up to 36 in a model, are morph targets; textures are found by their four-letter names.

**What can't be the same** is the file's bytes: strips of triangles and packets for the PS2's vector unit have no place in glTF
and no use here. What is drawn can be, since the positions, normals and texture places fit in glTF's decimals exactly.

**What to watch for:**

- **A program such as Blender may write the bones' rest poses slightly or quite differently**, and the game's animations
  count on them. So a rider's body keeps the game's own rest poses, whatever the file says, found by name; only a part's own
  bones are read from it. New bones, for new kinds of parts, come later if at all: a rider can't have more than 64
  (each part with shapes counts as one more), and the animations know only the game's.
- Some parts' own bones lie elsewhere in some files (38 cases, such as the backpack in two of one rider's files), so those are read from the file.
- glTF has y up and metres, the game z up and centimetres. One node at the top turns and scales, and the data stays as it is.
- An edited model can have vertices with 4 bones or more; the smallest go and the others are made up to 100.

**How:** the port reads the `.glb` into the meshes it already makes from an `.mpf` (`graphics_char.cpp`), rather than turn it back
into an `.mpf`. SSX-Library's `glftHandler.cs` writes and reads SSX 3 riders already (`SaveSSX3Glft`, `LoadSSX3Glft`) and
is the place to start from, but for editing by hand: it leaves out what goes in `extras` above. A small glTF reader and writer would be
a new dependency, to be chosen then.

**Checked by** turning every file into `.glb` and back and comparing every vertex, weight, bone and shape, then by riders and all
their clothes looking the same up close, the seeded race giving the same "race check" lines, and one model going through Blender.

## OGG and WAV from mods

Asked for by the owner, for later. **The game's own music, speech and sounds stay in the format they have, and mods bring
OGG Vorbis or WAV.** The owner wants nothing lost and nothing blown up (2026-12-24), and only the originals are both: they are
packed with loss already, so packing them again as OGG loses more, while FLAC and WAV keep what is there at 2.6 and 3.7 times
the size. ADR 0004 had FLAC.

What there is, in the five archives of `DATA/AUDIO`:

| | Pieces | Length | Now |
| --- | --- | --- | --- |
| Music (`.mus`), 45 songs | 11,849 | 6.7 hours, 32 or 44.1 kHz, 2 channels, some with 6 | 0.89 GB |
| Speech (`.dat`) | 9,806 | 8.4 hours at 22 kHz | 0.50 GB |
| Banks of short sounds (`.bnk`) | 131 banks, 274 sounds | | 7 MB |

All of the music and speech decodes with the reader we have (`games/common/src/ea_sound.cpp`). In the formats looked at:

| | Music and speech together | |
| --- | --- | --- |
| As it is | 1.4 GB | Exact |
| WAV | 5.1 GB | Exact |
| FLAC | about 3.6 GB | Exact |
| OGG Vorbis, quality 5 | about 0.85 GB | A little more is lost |

WAV is counted; FLAC is worked out from samples of every archive, and OGG from one song and one speech file.

**Why OGG suits mods' music.** The game cuts a song into about 260 pieces, mostly one to three seconds long, and a map (`.mpf`)
says which may follow which, so the music goes with the race. The pieces are joined sample by sample, so a format that adds or drops
a few would click or fall out of time. 30 pieces of a song in a row, and 10 lines of speech, were packed one by one and joined:

- **Vorbis gives back every piece at exactly its length.** The jump at a join is a quarter of the usual step from one
  sample to the next at quality 5, so it should not be heard; nobody has listened yet. Quality 7 makes it smaller still.
- **Opus doesn't fit**: it only knows 48 kHz, and pieces came back a sample too long or short. MP3 adds silence at the ends.

**How:**

- **The install** has the songs (`.mus`, `.mpf`), speech (`.dat`) and banks (`.bnk`) as plain files, byte for byte as on the disc.
- **A mod's song is one `.ogg` or `.wav`** in place of the `.mus`. Alone it plays from start to end and over again. With a map
  beside it as text, with each piece's place in samples, it can go with the race as the game's own do.
- **A mod's speech is a file for each line**, in a folder named after the `.dat`, so that one line can be replaced.
- **A mod's short sounds are `.wav`**: they have to start at once, and 169 of the parts of the game's own loop. WAV has a place for
  loop points, and many programs keep them. What else a bank says (which sounds play together, chance, how loudness goes)
  stays the bank's.
- **To hear or edit an original**, the export tool writes a song, its map, a line or a sound out as `.wav`, exactly as the game plays it.
  Only what is asked for is written, so it costs no space otherwise.
- **In the port**, the game's own sound code stays in charge of what plays when. It takes plain samples (its kind 8) as well as
  EA's, so the port unpacks an `.ogg` ahead of it and hands it those.
- `stb_vorbis` (public domain) can read `.ogg`. Nothing has to write it, so the importer needs no new dependency and an
  install takes no longer.

**Checked by** the audio files being the same as on the disc, a song written out being sample for sample what the reader gives,
and listening to a mod's song with a map (its joins), one without, a line and a looping sound.

## Steps

Each can be checked and pushed alone, and the game works after every one.

1. **The game reads folders as archives.** `locate`, `run_addbig`, `run_delbig` and the open file limit. Installs as
   they are now keep working, so a mix of both is fine. A small tool (`tools/ssx3`) unpacks a copy of an install to test with.
   **Done:** see "What step 1 showed" below. The tool is `tools/ssx3/unpack_archives.py`.
2. **RefPack** is there already (`games/common/src/ea_refpack.cpp`), with tests, damaged data included. **Done.**
   `C0FB` archives can come with the other games.
3. **One reader for both** in `games/common`: "this member of this archive", whether it is a file or a folder.
   **Done:** `EaArchive` (`ssx/games/common/ea_archive.h`). It is opened by the archive's path, finds a file by its name in the
   archive, reads it whole (unpacking RefPack) or in pieces, and prefers the folder. SSX Online uses it. All 9,150
   files of an NTSC-U install read the same through it from the archives and from folders, and so do pieces of those that aren't
   packed.
4. **SSX Online uses that reader. Done.** It opened archives itself in more places than this plan first said: the mountain
   (`world_file.cpp`, `world_stream.cpp`), songs (`song.cpp`), sounds and speech (`sounds.cpp`), and riders' models, textures,
   animations and scenes (`riders.cpp`). Races on four courses, the outfit screen and the gondola are the same from
   archives and from folders, apart from what is chance in both: the song, some spoken lines and the snow thrown up. The importer and the launcher style read the disc image, where the archives stay as they are.
5. **The importer writes folders** instead of archives (version 16), so installs are made anew from the kept disc image at
   the next start. It reads from the image in pieces, shows progress by size, can be cancelled, and checks the free space first.
   **Done:** `UnpackDisc` in `games/ssx3/src/unpack.cpp`. A packed file or an archive that is damaged is kept as it is on the disc,
   with a warning; a name that can't be a file stops the install with an error.
6. **Docs:** what is said here about how it will be, in AGENTS.md as how it is. **Done.**

Next after that, each its own job: mods over the install (enabled mods first, then the install, in the same `locate()`),
the loaders for PNG, glTF, OGG and WAV, the export tool, then the rest of Phase 13.

### What step 1 showed

Run with an NTSC-U install unpacked by the tool (28 archives, 9,150 files, the 13 empty entries left out), against the same
install with its archives:

- All 9,150 files read through the new way are the same, byte for byte, as in the archives (after RefPack).
- Seeded races on three courses (`ARA1`, `BRA2`, `CRA3`), with three riders, are the same in every "race check".
- The menus to a race, Equip Gear and a race on `DBC2` ask for the same files and find the same ones; only which song and which of
  the DJ's lines come up differs, as those are chance. Sound was compared by its level, not by ear.
- The game's loaders take the textures and animations that are no longer compressed.
- Getting into a race takes as long as before (within 0.3 s), with the files in the system's cache, where opening and
  reading one takes about 0.15 ms. The first read of a file can take far longer: 12 ms each was seen, for all riders' textures in a
  row with a build going on beside it. Step 5 has the times with nothing cached.

A name in a folder is found with either kind of slash. In an archive, the game's code tells `/` and `\` apart; nothing that was
asked for in these runs depended on it. 256 files are kept open at most (`GameFiles::kMaxOpen`).

### What step 5 showed

The launcher made an NTSC-U install anew from its disc image, on a hard disk on USB:

- It has the same files as the one the tool made, 9,283 of them. The importer's code wrote each the same, byte for byte, apart from
  the five menu layouts, which the importer changes afterwards; those are the same in the finished install.
- Unpacking takes 154 s instead of 97 s, and the whole of making it anew just under three minutes.
- With the install's files dropped from Windows' cache before every run, a race's tenth second came 28.7 to 30.4 s after the start,
  34.4 s once, on `ARA1` (archives: 29.4 to 30.4 s), and 29.4 and 29.7 s on `CRA3` (28.7 and 29.8 s), three and two runs each.
  The races were the same.
- Frames that stand out, in four such runs of half a minute or more with each: both have some of 100 ms and more while a race loads,
  and single ones of up to half a second at other times (520 ms with archives, 536 ms with folders). While loading, folders have more
  frames of 30 to 60 ms.
- The menus to a race, and a race in SSX Online, run on it without a warning about a file.

Not gone through: rewards, replays, every rider's outfits and saves from before.

## How it is checked

- The seeded race (`quick_race_ai=1`) gives the same "race check" lines packed and unpacked, on several courses.
- Every member read through the new way is the same, byte for byte, as from the archive (after RefPack).
- The menus, all ten riders' outfits, rewards, replays, speech, music and a course's own sounds are gone through once, with
  the log listing any file that was asked for and not found, compared with a run on the archives.
- Loading times and frames that stand out in a race, before and after. Opening many small files costs more than
  reading one big one, most of all with a virus scanner. If it shows, the files of a rider can be opened ahead.
- Install time, on a hard disk too: about 9,300 files instead of 161.
- A replay and a save from before still load.

## Decided

**A folder is called like its archive, without `.BIG`** (`DATA/CHAR/MDLPS2/`; the owner, 2026-12-24). It is tidier for
those who make mods, and the layout the mod manager has for riders and models. No folder or file on the NTSC-U disc has one of
these names already; the importer stops with an error if one ever does.

**The folders replace the archives, and nothing in them is converted** (the owner, 2026-12-24; ADR 0004 is changed to this).
Keeping the archives as well would cost 1.76 GB, and two copies can differ. The disc image is kept anyway.

**Paths inside an archive are kept** (`DATA/AUDIO/MUSIC/data/audio/bep.mus`): long, but exactly what the game asks for, with no
list to keep. **Compressed files are stored unpacked**: nothing is lost by it, and any tool for `.ssh` can open them, for 0.2 GB
more. Both were this plan's suggestions, which step 5 went ahead with; changing either means a new importer version.
