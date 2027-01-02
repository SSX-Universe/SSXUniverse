# Plan: textures from the Xbox versions

For Install Extras (`GameImporter::Extras`). Found out on 2027-01-02 from the owner's image of SSX Tricky (USA) for the Xbox, with
SSX-Library's `OldShapeHandler`, `TrickyXboxMXF` and `BDHandler` as the guide. SSX 3 and SSX On Tour haven't been looked at.

Built: Install Extras makes the mod from the USA disc (EA-004) in about 12 seconds (`games/tricky/src/xbox_textures.cpp`, `GameImporter::MakeExtra`), with the colours, bump
and gloss maps of riders and boards, the colours and bump maps of the courses, and the menus, loading screens, race display, trick book and crowd (`data/textures`). The bump maps show on snow too. Not yet: the reflection of the screen (`xbox.txt`).

## What is on the disc

Texture files are `.xsh` ("SHPX"), the same container as the PS2's `.ssh` with other kinds of picture: 96 is DXT1, 97 DXT3, 109 BGRA4444,
120 BGR565, 123 eight bits with a palette (42), 125 BGRA. 109, 120 and 123 are in the Xbox's own order (Morton), 125 is in plain rows. The
highest four bits of the header's last number are how many smaller sizes follow. Colours are at full brightness, where the PS2 has
128 for 255 in all of its riders, boards, courses and skies: a mod of format 2 has them as they are. Bump maps have red to the left and green up, where
a mod's have them right and down: converting takes both from 255.

| | Against the PS2 version |
|---|---|
| Riders and boards (`texxbx.big`) | All 319 are there under the same names, twice as wide and high (suits 512, the rest 256) |
| Courses | All 1447, by the same numbers and at the same size; all but a few the same picture |
| Skies | All 275, the same size |
| Light maps (`_l`) | Same places, but made for another sum: the PS2 takes light away (`SsxGfxDraw::lightmap`), the Xbox multiplies. No gain: leave them out |
| Menus | Same size. Those with a controller on them show the Xbox's, and the trick book has other photos: leave both out |
| Bump maps | Only here: `_b.xsh` of each course, and `st_b`, `bt_b`, `hd_b`, `hm_b` in a rider's files |
| Gloss maps | Only here: `st_g`, `bt_g`, `hd_g`, `hm_g`, `bd_g`, 128 wide, in colour |

A few course textures are other pictures, such as the moving water of Alaska. In trees and fences only the colour behind what is see-through differs.

## How the Xbox uses them

From the materials and the shaders in the program:

- **Riders.** A material (`.mxf`) names five textures: colour, one that is never used, bump, gloss, and `envr`. Bump maps are normal maps in
  tangent space (x, y, z as 0 to 255). Light is worked out for each pixel from one direction, `N.L`, over the lamps' light at each vertex. The
  shine at full is `(N.H)^8`, or `^16` in the other of the two shaders, times the gloss map's colour. A material that names `envr`
  (the boots of seven riders and one suit) also reflects **what is on the screen**: the name is only a switch, and the program takes the picture last shown
  (`GetBackBuffer(-1)`) as the texture, found by where the vertex's normal points as seen by the camera (not the bumped one), times the gloss map.
  A second shader, for a whole rider, mixes it over their own colour the more, the brighter the gloss; what turns it on isn't known. Boards have gloss and no bump map: they
  go through the first shader with a flat one, so a whole board turns nearly white where the light comes back. Ours is narrower there
  ([bump-and-gloss.md](bump-and-gloss.md)).
- **Snow.** Each patch names a texture, a bump map and a light map. A texture always has the same bump map, so one can go by its texture.
  The colour times the light map is darkened by how far the bumped surface is turned from the sun. There is no shine in that shader.
- **Models on a course** have neither.

## The mod made from the disc

The owner's decisions (2027-01-02): it is tagged, what only it needs goes by that tag, converting puts everything in the PS2 version's places, and
the light maps wait.

- **The tag is `Xbox`**, and converting gives it, as the PCSX2 packs get theirs. Only pictures of a mod with it get the Xbox's own
  handling: the reflection of the screen, and later its light maps. Everything else in it is as in any mod: `NNNN.png`, `NNNN_b.png` and `NNNN_g.png`
  ([bump-and-gloss.md](bump-and-gloss.md)). `BuildModOverlay` notes it with each picture (`xbox <id>`), so where another mod's
  picture wins, that one is shown without it.
- **Converting maps it all back to the PS2 version's files**, so that the mod has nothing of the Xbox's formats or names, and the game and the other mods
  need to know nothing of them:

| On the Xbox's disc | In the mod |
| --- | --- |
| A rider's or a board's texture (319 of 319 have theirs) | the same texture's folder in the PS2's archive, `0000.png` |
| `st_b`, `bt_b`, `hd_b`, `hm_b` | `0000_b.png` of that rider's suit, boots, head and headwear, for every outfit |
| `st_g`, `bt_g`, `hd_g`, `hm_g`, `bd_g` | `0000_g.png` in the same way, and of the boards |
| A course's textures, by their numbers, and its sky | the same numbers in the PS2's file |
| A course's bump maps, which its patches name | `NNNN_b.png` of the texture those patches have |
| Materials that name `envr` | `xbox.txt` in the mod: the textures that reflect |
| Light maps | left out |
| Menus | left out where they show the Xbox or its controller |

- **Each picture is held against the PS2's** as it is converted, by what of it can be seen there, and left out if it is another one. On the USA disc no number has moved
  to another picture. 37 course pictures differ, 36 of them only where the PS2's is see-through; picture 101 of Mesablanca is other art and is left out.
- **Screens** (`data/textures`): the same pictures in the same places, less coarsely coloured. White is 255 there and 204 on the PS2 (128 in `hud` and the crowd), which
  `TextureWhite` knows. What stays the PS2's: the sheets with a controller's buttons (`hudgame` 2, `hudtrick` 2, `hud` 2, `fe_1` 2, `loading` 2) and the "Basic controls" picture
  (`splash`), as the Xbox's buttons are others in other places; and 175 of the trick book's 360 photos, as the trick lists differ (`trickdef.dat`) and those show other tricks. The
  particles are left out: the same shapes, stored more coarsely.
- **Coarser ones are left out**: a picture that is no larger than the PS2's and stored in blocks there (DXT1, DXT3) smears edges, where the PS2 has 256 colours of its own for
  each. That is so for the title picture and some other screens, and for nearly all colours of the courses. The three of those
  that are stored whole look the same as the PS2's, so a course's colours are left out altogether (the owner's decision). Its bump maps are made all the same.
- What can be seen through is the PS2's, as some things are cut out differently on the Xbox.
- The names come from the player's own disc and install, compared as it is converted. What has no place on the PS2 is left out with a line in the log, and
  so are pictures that are the same as the PS2's.
- **What reflects:** the boots of Brodi, JP, Kaori, Luther, Mac, Marisol and Moby, and Moby's suit, mostly on the most detailed models. The PS2's
  models mark Moby's suit alone, so it can't go by those: hence the list. On the Xbox only some of the triangles with a texture reflect, and the
  list knows textures, so the gloss map has to keep the rest matt. If it shows where it shouldn't, converting can work out from the
  Xbox's model which part of the picture it is for.
- **Light maps, for now:** the PS2's stay. The Xbox multiplies by its own, where the PS2 takes away and then multiplies, so its
  pictures under the PS2's sum would be wrong. Later the tag switches to the Xbox's sum (the
  owner's decision), and the Xbox's pictures go in as they are. It goes by the light map, not the course: a draw whose light map is such a mod's gets
  another value of `SsxGfxDraw::lightmap`, which multiplies, and any other stays with the PS2's. Mods can't replace light maps
  yet, so that comes first.
- It is made on the player's machine from their disc image, and is for them alone: never shared, nor on any list of mods.

## What we would need

1. **Bigger textures.** There already: a texture mod does it. Riders' alpha is no trouble: only the boots' files have any on either
   disc.
2. **Bump and gloss maps in mods**, `0000_b.png` and `0000_g.png` beside `0000.png`, for every mod: [bump-and-gloss.md](bump-and-gloss.md).
3. **Lighting for each pixel**, in the host: there too.
4. **The reflection of the screen.** The PS2 version reflects a fixed picture of the course (`SPECMAP.SSH`, `SsxGfxSkin::sphere`), which we
   have. For the Xbox's, the last picture shown has to be a texture (`SSX_GFX_PASS_GRAB` makes one), through the gloss map, in place of
   the PS2's on those materials.
5. **The same for snow patches**, with the tangent from the patch itself. Bump maps need their smaller sizes, or snow flickers far away.
6. **A switch** in the game's Graphics options, live as the others.

For the RHI these are two more textures with samplers in the fragment shader, which SDL_GPU has and a CPU rasteriser can do, at a price: it
may leave them out.
