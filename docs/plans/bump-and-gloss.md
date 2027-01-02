# Bump and gloss maps in mods

Built so far: step 1 below, so mods can have them in all three games, and they show on riders and boards in SSX Tricky. The rest is a plan. The names are the owner's (2027-01-02), and so is that every mod can have these maps, not only what is made from
the Xbox versions' discs ([xbox-textures.md](xbox-textures.md), where they come from). Which textures are replaced, and how, stays as in
[mod-format.md](mod-format.md).

## In a mod

Beside the picture of a texture, with the same name and an ending:

```
files/DATA/CHAR/MACTXP/board01/0000.png      the picture, as today
files/DATA/CHAR/MACTXP/board01/0000_b.png    its bump map
files/DATA/CHAR/MACTXP/board01/0000_g.png    its gloss map
```

- **It is the same everywhere a PNG goes today:** in texture files and archives as folders, SSX 3's numbered course textures
  (`BAM/textures/0123_b.png`), outfits (`Suit_b.png`, `Suit_g.png`), pieces (`Piece_b.png`), boards (`Board_g.png`) and level folders.
- **Each is optional.** A `_b` or `_g` without the picture goes over the game's own, so a mod can add bumps and change no colours.
- **Any size** up to 4096, each its own: they are fitted over the same place as the picture.
- **`_b` is a normal map**, the bluish kind that Blender, Substance and the like export, and not a grey height map: red is to the right,
  green **down** (as for DirectX; the Xbox's maps have both the other way round, which converting turns), blue out of the surface. Flat is 128, 128, 255.
- **`_g` is how much and in which colour it shines**: black is matt, white shines in the light's own colour. Its alpha isn't used.
- On SSX 3's riders and boards the picture's alpha says how much they shine. That stays so, and a `_g` takes its place.
- Nothing new in `mod.json` for them. A version from before this doesn't know the names: it adds the files to the
  archive, where the game never looks for them.

### Several mods

Mods go by their order, picture by picture, as now, with one rule more: **a mod's picture takes the maps of the mods above it away**, as
those were made for other art. Its own `_b` and `_g` stay, and so do those of a mod further down. So a mod of only bumps goes under the
texture mod that it is for. The same goes for a whole texture file or archive in a mod.

Texture packs made for PCSX2 have no such maps, but their pictures are the game's own art in more detail, so they leave other mods' maps alone.

## How it gets to the screen

The game never hears of the maps. They go with the texture, so what draws needs no second or third texture to name:

1. **`BuildModOverlay`**: `PictureNumber` reads the endings too. A texture with any of the three gets the mark that one with a picture has now. Its list
   (`files.txt`) has a `bump <id> ...` and a `gloss <id> ...` line after the `picture` line, whose path may be empty then: an `own` line has the
   pixels that the mark went over, for the port to put back.
2. **The port** (`set_mod_picture`) fills in two more paths of `SsxGfxTextureCommand`, `bump` and `gloss`. That goes for all three games at once.
3. **The host** reads them as it does pictures (`PictureLoader`) and packs large ones ahead (BC7), with the smaller sizes of a bump map made as
   directions and not as colours. It binds them by itself wherever that texture is `texture0`. Until they are there, and for every texture
   without, all is drawn exactly as today, by today's shader.
4. **Memory:** they share what pictures get now. Where it isn't enough, maps are halved before pictures are.

### Light

The bump needs light for each pixel, so the host's shaders work out what they do for each vertex now once more for each pixel:

- **The way the texture lies** on the surface is found in the pixel shader, from how place and texture coordinates change from one pixel to
  the next. So no mesh needs more in it, and what goes through the CPU near the camera can have the same as the rest.
- **Riders and boards** have all else already: `SsxGfxSkin` has the turned normals and the lights (`lamps` in SSX (2000) and SSX
  Tricky, `light` in SSX 3). New is one matrix a frame, from the screen back to where the lights are, for where the eye is.
- **The relief and the shine** go by the strongest lamp alone, as the Xbox has one direction; the others light the smooth surface.
- **The shine** is the Xbox's, `(N.H)^8` times the gloss map times that lamp, which counts as no more than full. Without a bump map it is
  half of `(N.H)^32`: with nothing to break it up, the wide one covers all of a flat board and washes its picture out. SSX 3's `light` has no single direction: the strongest is taken from it.
- **Snow and course models** have their light worked out ahead (light maps, vertex colours), which a bump can't take apart. There
  the port names one direction, the sun's, and the bump makes that light more or less by how far it turns the surface to or from it
  (`SsxGfxDraw::relief`, `host/shaders/game_relief.hlsl`). SSX Tricky's snow has this: the sun is the course's brightest light from one
  direction, and the shade is the Xbox's, `(0.6, 0.6, 0.7)`: bluer. What a smooth surface would lose by it is made up for, so the snow stays as bright. At 2560x1440 it
  takes about 0.05 ms of a frame. Its course models don't have it yet: the Xbox has no maps for them, and those next to the camera are lit on the CPU.
- **Reflections** that a game has (SSX Tricky's sphere map) go through the gloss map where there is one, as on the Xbox.
- Flat things, such as menus, the race display and effects, show the picture alone: what isn't lit has no maps.

For the RHI these are two more textures with samplers for the fragment shader. SDL_GPU has them; a CPU rasteriser can do the same, with the
differences taken over its triangle, or leave the maps out, as the picture is right without them.

**SSX Online** shows mods' pictures as `Image::detail`. The maps go there beside it, for riders in its own shaders; SSX 3's course is drawn by
the host's `GfxPlayer` and has them from there. They change looks alone, so a mod with them stays one that SSX Online takes, and nothing is sent.

**Only with such a mod:** a texture without maps is drawn by the same shader as ever (`host/shaders/game_maps.hlsl` is used for no other). A switch, Graphics >
Bump and gloss maps, on at first, for all games and while one runs, is still to come.

## In which order

1. The names in `BuildModOverlay`, the list, the host API and the loader, and riders and boards in SSX Tricky, which has the Xbox's maps to compare with.
2. Riders and boards in SSX 3 and SSX (2000): the same shader, their own lights.
3. Snow and course models in all three.
4. SSX Online.
5. The studios show the maps of a picture that has them, and take them in; `docs/mods` gets a page with an example.

After each: pictures with and without, on Vulkan and Direct3D 12, and the time of a frame with maps on everything and with none, which mustn't change.

The mod made from the Xbox's disc is then an ordinary one with `_b` and `_g` files. Its snow goes by patches, which always have
the same bump map with a texture, so it fits these names as well. What is its own is the reflection of the screen, which isn't part of this.
