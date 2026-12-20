# SSX 3's own code in SSX Online

The files in here are copies of the decomp's, at the same paths and with the same names, so that SSX 3 plays in SSX Online the way it does in the game (docs/adr/0006-ssx-online-engine.md). They are not a second implementation: before writing something SSX 3 does, copy the code that does it.

- Copies come from the prepared tree (`build/ssx3/src/game`), which has the port's fixes. They are copies: nothing here is built into the game, and nothing in the game changes because of them.
- Change only what it takes to run here, and mark it `// ONLINE:` where it isn't plain. Keep the original's style, names and comments.
- Everything is in the namespace `ssx::online::ssx3::game`, so that another game's copy can have classes of the same names.
- `common.h` and `ai/rider.h` are ours. They stand in for the parts of the game that are not here.
- What the preparation writes into the tree from the player's disc ("provisional retail data") must never be copied here.
- Code outside this folder talks to it through small classes such as `RideCamera` (`../ride_camera.h`), in the online engine's units.

Check a copy against the game with `--online-check-ride` (AGENTS.md).
