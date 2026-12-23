# ADR 0004: Mod system shape

- **Status:** Accepted (2026-12-10). The scripting runtime (Lua 5.4 or Luau) is still to be chosen.
- **Decided by:** project owner.

## Context

Every hosted game should be moddable from the launcher, and modding should be easier than it is for the original games, where mods mean repacking EA BIG archives and re-encoding PS2 textures, models and audio. The launcher already copies each game's disc image into its library and unpacks it there (install pipeline, ROADMAP Phase 5), and Settings has a placeholder Mods page with a tab per game. ROADMAP Phase 13 lists what the system must do; this ADR fixes its shape so the install pipeline and the game shims can be built towards it now.

Two questions decided most of the design:

1. When a mod replaces a texture or model with a PC format (PNG, glTF), does the game convert it back to the original console format, or does the game's shim use the modern format directly?
2. Scripted mods run code. In what?

## Decision

- **Mods are zip files** in a per-game folder, `<user data>/SSX Universe/Mods/<game id>/` (`ssx`, `tricky`, `ssx3`, `ontour`, `blur`, `ssx2012`), next to the library, not inside it, so reinstalling a game never touches its mods. Each zip holds a `mod.json` manifest, an `icon.png`, optional previews, and `files/`, which mirrors the game's unpacked install tree.
- **Every mod has a category**, one of: Texture Pack, Replacement, Outfit, Character, Board, Course, Audio, UI, Fix, Gameplay, Script, Utility, Collection (see ROADMAP Phase 13 for what each covers).
- **Installs are fully unpacked into modern formats** in an `unpacked/` folder beside `files/`: BIG archives expanded into folders, `.ssh` textures to PNG, audio to FLAC, models to glTF 2.0 (`.glb`). That makes the common mods plain file swaps.
  - Changed for SSX 3 on 2026-12-24 (project owner): its audio stays in the game's own format, not FLAC, as it is packed with loss already: FLAC would only make it bigger, and OGG would lose more. Mods bring OGG Vorbis or WAV. Folders are named after their archive without `.BIG`. See [the plan](../plans/ssx3-bigless-install.md).
- **Games may use modern formats and systems directly.** A game's shim may load PNG, FLAC and glTF itself, and replace the original texture, audio and model handling with modern equivalents, **as long as gameplay is unchanged**. "Gameplay" here means anything that affects how a run plays or is timed: physics, collision, rider and AI behaviour, scoring, event rules, timing. Rendering resolution, texture size, audio quality and load times may change. Converting modded files back into console formats is not required.
- **Scripts use an embedded Lua-family language** (Lua 5.4 or Luau, to be chosen when scripting is scheduled), sandboxed: scripts reach only a game API the shim exposes, never files, the network, the OS or native code. Mods never contain native code. Utility mods that need more than the script API are built into the launcher or a game's shim instead.
- **The launcher never downloads mods.** It installs zips the player puts in the folder (or drops on the window). A mod browser is out of scope.

## Alternatives considered

- **Convert mods back into the original formats at load** (PNG to palettised, swizzled `.ssh`, and so on). Leaves the game's loaders untouched, but needs exact reverse converters for every format and caps mods at what the console formats allow (palette size, texture size, PS2 alpha range). Rejected in favour of modern formats where gameplay is unaffected.
- **Mods as loose folders** rather than zips. Easier to edit, but harder to share, version and hash. Zips are unpacked into a launcher-managed cache instead, so editing and testing a mod can still work from a folder (a development option; see ROADMAP).
- **Native plugins (DLLs) for utilities and scripts.** Most powerful, but not portable, cannot be sandboxed, and break the rule that a game must not leave state behind between launches.
- **Patches (deltas) against the player's install** instead of replacement files. Keeps original data out of mods entirely, but makes simple mods hard to make and inspect. Kept as an option for large Replacement mods, not the default.

## Consequences

- The install pipeline grows a conversion stage per title, and installs get larger. A Settings > Games option may defer the full unpack until the first mod is enabled.
- Converters are ported from SSX-Library where it already reads a format (ADR 0003), with source files named.
- Each game's shim gains modern loaders (PNG, FLAC, glTF) and can drop the console-specific decoding it would otherwise need. Whether a change affects gameplay is reviewed per change; speedrun integrity (ROADMAP Phase 14) depends on it.
- The content provider each game supplies (ROADMAP Phase 9) resolves files through enabled mods first, so mods and SSX Online's content mixing share one mechanism.
- A scripting dependency (Lua 5.4 or Luau, both MIT) will be added when scripting is built, with its own note in `third_party/README.md`.
- Mods are player content and never part of this repository. Mods may contain player-made art derived from the games (a repainted texture); the launcher warns about files identical to the player's own install, which are original game data.
