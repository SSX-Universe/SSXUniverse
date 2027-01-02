# ADR 0004: Mod system shape

- **Status:** Accepted (2026-12-10), changed on 2026-12-24: installs keep the games' own formats, and only mods use modern ones; and on 2027-01-01: the launcher can download mods, from any number of sources. The scripting runtime (Lua 5.4 or Luau) is still to be chosen.
- **Decided by:** project owner.

## Context

Every hosted game should be moddable from the launcher, and modding should be easier than it is for the original games, where mods mean repacking EA BIG archives and re-encoding PS2 textures, models and audio. The launcher already copies each game's disc image into its library and unpacks it there (install pipeline, ROADMAP Phase 5), and Settings has a placeholder Mods page with a tab per game. ROADMAP Phase 13 lists what the system must do; this ADR fixes its shape so the install pipeline and the game shims can be built towards it now.

Two questions decided most of the design:

1. When a mod replaces a texture or model with a PC format (PNG, glTF), does the game convert it back to the original console format, or does the game's shim use the modern format directly?
2. Scripted mods run code. In what?

## Decision

- **Mods are zip files** in a per-game folder, `<user data>/SSX Universe/Mods/<game id>/` (`ssx`, `tricky`, `ssx3`, `ontour`, `blur`, `ssx2012`), next to the library, not inside it, so reinstalling a game never touches its mods. Each zip holds a `mod.json` manifest, an `icon.png`, optional previews, and `files/`, which mirrors the game's unpacked install tree, with modern formats in place of the game's own (`board01.png` where the install has `board01.ssh`).
- **Every mod has a category**, one of: Texture Pack, Replacement, Outfit, Character, Board, Course, Audio, UI, Fix, Gameplay, Script, Utility, Collection (see ROADMAP Phase 13 for what each covers).
- **Installs are the games' own files, not converted** (project owner, 2026-12-24): what is in them stays in its own format (`.ssh`, `.mpf`, `.mus`). Archives such as EA's BIG stay as they are on the disc (project owner, 2026-12-28; before that they became folders, which made unpacking much slower for no gain): a mod's files lie over the install by the paths inside the archives. Nothing can be lost, and an unmodded game plays from what is on its disc. What was tried with folders is in [ssx3-bigless-install.md](../plans/ssx3-bigless-install.md).
- **Mods lie over the install and add to it.** A file in a mod is used instead of the install's file of the same path and name, whatever format either has; one with a new name is added. The install itself never changes. A new item also has to be listed where the game keeps its lists, such as SSX 3's bolt database, which mods add entries to (ROADMAP Phase 13).
- **The originals are exported on request.** A tool writes a texture, model or sound out in the modern format, ready to edit and put in a mod. Only what is asked for is written.
- **Games load mods' modern formats directly.** Beside the game's own formats, its shim loads PNG, glTF 2.0 (`.glb`), OGG Vorbis and WAV itself, and replace the original texture, audio and model handling with modern equivalents, **as long as gameplay is unchanged**. "Gameplay" here means anything that affects how a run plays or is timed: physics, collision, rider and AI behaviour, scoring, event rules, timing. Rendering resolution, texture size, audio quality and load times may change. Converting modded files back into console formats is not required.
- **Scripts use an embedded Lua-family language** (Lua 5.4 or Luau, to be chosen when scripting is scheduled), sandboxed: scripts reach only a game API the shim exposes, never files, the network, the OS or native code. Mods never contain native code. Utility mods that need more than the script API are built into the launcher or a game's shim instead.
- **The launcher can download mods, from any number of sources** (project owner, 2027-01-01; before that it never did). A source is a project that lists mods, such as our own public list or that of another SSX decomp or recomp project, and none of them is special. The official server gathers their lists into one, checks each entry and sends it to the launcher, so a new source needs no new version of SSX Universe. It never has the mods themselves: the launcher downloads each from where its author put it.
  - The server is asked only once the player opens Download mods in the Workshop, with nothing about them, and a mod's own host only once they press Download, or for the picture of a mod in view (project owner, 2027-01-02): that host sees the player's address, as with any picture on a page, and nothing else.
  - Sources with mods for other programs can be listed too (project owner, 2027-01-02), once the launcher has an importer that makes them into ours. Such a list may leave out size and SHA-256, so then only https vouches for the file: an importer takes out nothing but pictures, decoded and packed anew.
  - A mod is known by its source and id. Only https, only the size and SHA-256 that were listed, and only a mod that is the one it was listed as; then it goes through the same checks as a zip that the player adds. It is off until they turn it on.
  - Zips that the player puts in the folder, imports or drops on the window work as before.

## Alternatives considered

- **Installs converted into modern formats** (PNG, FLAC, glTF), as this ADR had it until 2026-12-24. Mods would be edits of files the player already has open to them, but a conversion can lose what the modern format has no place for (the PS2's alpha, shine kept in it, how bones are mirrored), a mistake in one would reach the unmodded game, installs take longer, and FLAC makes audio that is packed with loss already 2.6 times bigger. Exporting gives modders the same files when they ask for them.
- **Convert mods back into the original formats at load** (PNG to palettised, swizzled `.ssh`, and so on). Leaves the game's loaders untouched, but needs exact reverse converters for every format and caps mods at what the console formats allow (palette size, texture size, PS2 alpha range). Rejected in favour of modern formats where gameplay is unaffected.
- **Mods as loose folders** rather than zips. Easier to edit, but harder to share, version and hash. Zips are unpacked into a launcher-managed cache instead, so editing and testing a mod can still work from a folder (a development option; see ROADMAP).
- **Native plugins (DLLs) for utilities and scripts.** Most powerful, but not portable, cannot be sandboxed, and break the rule that a game must not leave state behind between launches.
- **Patches (deltas) against the player's install** instead of replacement files. Keeps original data out of mods entirely, but makes simple mods hard to make and inspect. Kept as an option for large Replacement mods, not the default.

## Consequences

- The install pipeline unpacks archives but converts nothing, so installs hardly grow (SSX 3's by about 0.2 GB at most) and can be checked byte for byte against the disc.
- Modders need the export tool to see and edit what a game has. It isn't built yet; where it goes (the launcher, the owner's SSX Mod Manager or both) is open.
- The exporters are ported from SSX-Library where it already reads a format (ADR 0003), with source files named.
- Each game's shim gains modern loaders (PNG, glTF, OGG Vorbis, WAV) and keeps those for the game's own formats, which work already. What differs between the two, such as alpha, is sorted out in the modern loaders and the exporters. Whether a change affects gameplay is reviewed per change; speedrun integrity (ROADMAP Phase 14) depends on it.
- The content provider each game supplies (ROADMAP Phase 9) resolves files through enabled mods first, so mods and SSX Online's content mixing share one mechanism.
- A scripting dependency (Lua 5.4 or Luau, both MIT) will be added when scripting is built, with its own note in `third_party/README.md`.
- Mods are player content and never part of this repository. Mods may contain player-made art derived from the games (a repainted texture); the launcher warns about files identical to the player's own install, which are original game data.
