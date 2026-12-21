# SSX 3's own code in SSX Online

The files in here are copies of the decomp's, at the same paths and with the same names, so that SSX 3 plays in SSX Online the way it does in the game (docs/adr/0006-ssx-online-engine.md). They are not a second implementation: before writing something SSX 3 does, copy the code that does it.

- Copies come from the prepared tree (`build/ssx3/src/game`), which has the port's fixes. They are copies: nothing here is built into the game, and nothing in the game changes because of them.
- Change only what it takes to run here, and mark it `// ONLINE:` where it isn't plain. Keep the original's style, names and comments.
- Everything is in the namespace `ssx::online::ssx3::game`, so that another game's copy can have classes of the same names.
- `common.h`, `outside.h` and `outside.cpp` are ours. They stand in for the parts of the game that are not here: what a copy calls and SSX Online has no use for does nothing, and what it asks of the rest of the game comes from a `cSSXApp` that `../stage.cpp` fills in.
- `fe/hudgraphics.h`, `fe/hudworld.h` and `.cpp` are ours too: the same for the race display, which draws into a list of rectangles. What it shows of missions, slopestyle events, split screen, mail and other players' games was left out of `fe/ovstatehud.cpp`; copy it back when there is something for it to show.
- `visualfx/fxworld.h` and `.cpp` are ours: what the copied effects (`visualfx/`, `render/particle.cpp`) draw goes into a list for the online engine.
- `visualfx/attachedemitterfx` and `boltonfx`: what riders wear that burns, smokes or sparks. The pieces' effects come from the outfit (`cSSXApp::Build[].Bolts`, from `../../outfit.h`) in place of the career's fitted bolts, and what they give off is drawn like the spray.
- `visualfx/splashfx` (the drops on the camera) belongs to the HUD (`../hud.cpp`), which draws it over the picture through `fe/hudgraphics.h`; the riders' side only leaves it where they land and when the lens is wiped (`cSSXApp::Splashes`, `LensWiped`). It takes its random numbers from a stream of its own, never the ride's.
- `ui/` plays the game's screens (`.lui`), without the kinds of widget that no screen here has. `fe/ovstateeventresults.cpp`, the results, was changed by hand: it takes how everybody did from `HUDWorld->Results`, fills in again while others still ride, and offers only what there is to do here.
- `sound/soundworld.h` and `.cpp`, `sound/musicsys.h` and `sound/ssxaudio.h` are ours as well: the rider and the race as the sound system sees them, the sound library it plays through, and its classes in one. Left out, to be copied when there is something to hear: the crowd, speech and the announcer, the sounds of objects and places, other riders, the mixes of the world painter, and the drum loops of long jumps. The ride itself only leaves notes of what it would have told the sound system (`cSoundNotes`), so nothing heard can change it.
- `object/worldrecords.h` and `luno/lunotable.h` are ours: a course's records in the program's own layout, which `../things.cpp` fills in from the checked files, and as much of the script machine as a call needs (`../script_machine.h` runs the programs). `object/` and `wscript/` leave out what nobody can touch or see change, or what the course's clock moves already: several splines at once, sliding and changing textures, avalanches, missions, films, and the sounds, which are only noted.
- Classes whose members the game doesn't all set derive from `cZeroed`, so that the same ride is always the same.
- What the preparation writes into the tree from the player's disc ("provisional retail data") must never be copied here.
- The game's code trusts its files and its course. What it is given is checked first (`../animations.cpp`), never in the copies.
- Code outside this folder uses it through `Stage` (`../stage.h`), one for a race with everybody in it, and turns its centimetres into the online engine's units.

Check a copy against the game with `--online-check-ride` (AGENTS.md).
