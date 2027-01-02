#pragma once

#include "ssx/core/types.h"
#include "ssx/core/image.h"
#include "ssx/install/console_disc.h"
#include "ssx/vfs/iso9660.h"

#include <atomic>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace ssx::install {

class KeptFiles;

// One supported release of a game, as found on its disc.
struct KnownVersion {
  std::string versionId;   // folder-safe id, e.g. "ps2-ntsc-u"
  std::string label;       // shown to the player, e.g. "PlayStation 2 · NTSC-U"
  std::string bootSerial;  // PS2: the executable named in SYSTEM.CNF, e.g. "SLUS_207.72"
  std::string volumeId;    // ISO volume label; empty = do not check
  // SHA-1 of known-good full disc images. Empty means no reference dump is recorded yet:
  // such installs still work but are marked as unverified.
  std::vector<std::string> sha1;
};

// What another console's disc of a game has that its PS2 disc doesn't, for who owns that one as well: made into a mod on
// their machine, from their own disc. Or a texture pack that players made for PCSX2, from the file they downloaded.
struct ExtraDisc {
  std::optional<Console> console;  // none: a texture pack
  std::string adds;    // "textures"
  std::string mod;     // the id of the mod that is made of it, by which the launcher knows that it is there
  bool ready = false;  // false: it can't be installed yet, and the launcher doesn't list it
  std::vector<std::string> discs = {};  // the ids (ConsoleDisc::id) of those it can be made from, each read from a real one
  std::vector<std::string> brings = {};  // what it changes in the game, a line each, behind the "i" on its row
};

// What GameImporter::MakeExtra gets.
struct ExtraContext {
  std::string image;  // of the other console's disc: the player's own, only read
  std::string files;  // the installed game's
  // Takes one of the mod's pictures, by its place in it, with white at 255 (docs/plans/mod-format.md); false if it can't be written.
  std::function<bool(const std::string& name, const Image& picture)> put;
  std::function<bool(float)> say;  // hears how far it is, 0 to 1, and says whether to go on
  std::string error;               // for the player
};

// Launcher art an importer may produce in ImportContext::artDir (uncompressed TGA, see
// ssx/core/image.h). All optional; the launcher falls back to text when a file is missing.
inline constexpr const char* kArtLogoFull = "logo_full.tga";    // the game's full logo
inline constexpr const char* kArtLogoBasic = "logo_basic.tga";  // a small, simple version
// Folders of pictures for the event lobby, one TGA per entry, named by a key the game's
// module also gives the launcher (e.g. a course code). Characters' portraits, courses' previews.
inline constexpr const char* kArtCharactersDir = "characters";
inline constexpr const char* kArtCoursesDir = "courses";
// A look for the launcher taken from the game: style.xml with its pictures and sounds (format:
// docs/launcher-styles.md).
inline constexpr const char* kArtStyleDir = "style";

// Everything an importer gets while unpacking. The image is always the launcher's own
// working copy, never the player's original.
struct ImportContext {
  vfs::IsoImage& image;
  std::string outputDir;  // empty folder to fill; the job swaps it into place on success
  const std::atomic<bool>& cancel;
  std::function<void(u64 done, u64 total)> progress;
  std::string error;  // set this when returning false
  // Empty folder for launcher art (kArtLogoFull, ...), swapped into place like outputDir. Art is
  // derived from the player's own disc and stays in their library; failing to make it should
  // not fail the install.
  std::string artDir;
  // What can be taken over from the install that is being replaced (kept_files.h). ExtractFiles sees to it; an importer that
  // unpacks files in a way of its own asks it too. May be null.
  KeptFiles* kept = nullptr;
};

// Per-game install logic. Implementations live under games/<title>/. Bump ImporterVersion()
// whenever Unpack's output changes: existing installs are then rebuilt from their kept
// disc image automatically, without the disc.
class GameImporter {
public:
  virtual ~GameImporter() = default;
  virtual const char* GameId() const = 0;    // matches the launcher's catalog id, e.g. "ssx3"
  virtual const char* GameName() const = 0;  // e.g. "SSX 3"
  virtual const std::vector<KnownVersion>& Versions() const = 0;
  virtual int ImporterVersion() const = 0;
  // Bump this as well when the files that come straight from the disc change, not only what is made or changed afterwards
  // (fonts, layouts, art): otherwise a rebuild keeps those that are the same.
  virtual int UnpackVersion() const { return 1; }
  virtual bool Unpack(ImportContext& ctx) const = 0;
  // Discs of other consoles that Install Extras lists for this game.
  virtual std::vector<ExtraDisc> Extras() const { return {}; }
  // Makes the pictures of the mod for one of those with a console. On a thread of its own; false with ctx.error, or once it is told to stop.
  virtual bool MakeExtra(const ExtraDisc&, ExtraContext& ctx) const { return ctx.error = "It can't be installed yet.", false; }
};

// Copies files from the image into ctx.outputDir, keeping folder structure. `include`
// picks which files (all when empty). Checks names for path tricks, honours cancel and
// reports progress. Returns false with ctx.error set on failure.
bool ExtractFiles(ImportContext& ctx, const std::function<bool(const vfs::IsoEntry&)>& include = {});

}  // namespace ssx::install
