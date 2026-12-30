# SSX 3 port: shared to-do list

A working list for the project owner and the agent: everything asked for while bringing SSX 3 up in the launcher,
and where each stands. Open work is at the top. Once an item is done it moves to "Waiting for an in-game check",
and once checked in the game it is taken out: what was done, and how, is in the commits. SSX Online and the launcher have lists of their own: [online-todo.md](online-todo.md), [launcher-todo.md](launcher-todo.md).

## Open

### Bugs

None known.

### Improvements and new features

| Area | Item | Status | Notes |
| --- | --- | --- | --- |
| Settings | Load entire mountain, Quick transport loading, Debug menu | open | Asked for as options. They were listed without doing anything, so they are left out of the settings until the port has them. |
| Controls | Vibration strength, and a toggle for it | open | Asked for by the owner: a setting for how strong the vibration is, together with switching it on and off. For now there is only an on/off setting for each player (Settings > Controls > SSX 3). |
| Controls | Keyboard: key names in the game, and the mouse | open | Left from the PC controls: the game's screens still show a controller's buttons, not the keys, and the mouse does nothing in the game. |
| Saving | Auto saving | open | Asked for by the owner: save the player's progress without going through the save menu. When it saves (after an event, on leaving the game) is still to be agreed. |
| Mods | Run from unpacked files, without BIG archives | taken back | Installs held folders in place of the archives from 24 to 28 December, when the owner had it taken back: unpacking took far longer for little gain. The game still reads folders too. The plan and what was measured are in [plans/ssx3-bigless-install.md](plans/ssx3-bigless-install.md). |
| Mods | Textures' PS2 alpha put right, and metal in a picture of its own | open | Asked for by the owner, for later, in the loader for mods' PNG textures and the export tool; the game's own files stay as they are. 128 becomes 255 for solid, and where a texture's alpha says how much it shines, that goes into a second picture. What the files hold is in [plans/ssx3-bigless-install.md](plans/ssx3-bigless-install.md#alpha-and-metal-asked-for-by-the-owner-for-later). |
| Mods | Riders' models as glTF, from mods and exported | open | Asked for by the owner, for later; the game's own stay `.mpf`. With nothing lost that the game uses. The bones fit: checked against all of the game's rider models. What to watch for is in [plans/ssx3-bigless-install.md](plans/ssx3-bigless-install.md#gltf-models-from-mods). |
| Mods | Mods' music and speech as OGG, short sounds as WAV | open | Asked for by the owner, for later. The game's own audio stays as it is, so that nothing is lost and nothing gets bigger; a tool writes any of it out as WAV to edit. In [plans/ssx3-bigless-install.md](plans/ssx3-bigless-install.md#ogg-and-wav-from-mods). |
| Mods | Bolt outfits saved so that added items don't change them | open | Asked for by the owner, for mod support: a saved outfit must stay the same when mods put more items in the list. Not looked at yet; if the save holds list positions, it needs a lasting id per item, and old saves carried over. |

### Performance and memory

| Area | Item | Status | Notes |
| --- | --- | --- | --- |
| Memory | The game's other fixed limits should size themselves | open | Asked for by the owner as a project rule (AGENTS.md 8b). Done for sound. Left, all raised by hand for races of 128 riders: the game heap (1,200 MB set aside whole; only what is touched takes real memory, but it is never given back), the 16,000-entry texture table, the texture memory model's 4,000 blocks, the shadow slots, and the arrays of 128 riders. |
| Performance | Look each model's decoded strips up once, not on every draw | open | Small win: about 10% of the game's main thread (decode_chain's table and the strip recount in draw_chain, graphics_model.cpp). |
| Memory | Consider a well-known allocator | open | Suggested by the owner. The game's heap is the port's own first-fit allocator over a fixed 192 MB (port/game/dynamicmem_native.cpp); mimalloc (MIT) could replace it over the same address space, as the game's references are 32-bit offsets into it. It wouldn't have caught the leak or the overrun found on 2026-12-19 (the memory check does that), but it resists fragmentation and has no fixed size. |
| Memory | Check the memory code for what modern functions should replace | open | Asked for by the owner: ports are native, not the PS2's code kept alive. As done in SSX (2000) (`games/ssx/port/game/memory_native.cpp`, `core/arena.cpp`). To look at: `cMemBlockMan`'s pools of fixed-size blocks, the first-fit heap of a fixed size (the row above), and the game's own copy and fill routines. |

### Testing and tools

| Area | Item | Status | Notes |
| --- | --- | --- | --- |
| Testing | Two races at different frame rates can't be compared exactly | open | Test races repeat exactly at one rate (quick_race_ai); across rates the physics steps differ, so contacts send riders different ways. |

## Later (agreed to wait)

Nothing at the moment.

## Waiting for an in-game check

Done and built; to be taken out once seen working in the game.

Nothing at the moment.
