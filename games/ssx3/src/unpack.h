#pragma once

// Unpacks SSX 3's disc for an install: its files, with the BIG archives as folders.
#include "ssx/install/importer.h"

#include <functional>

namespace ssx::games::ssx3 {

// Like install::ExtractFiles, but an archive X.BIG becomes the folder X with the archive's files in it, for mods to
// replace one by one (docs/plans/ssx3-bigless-install.md). Files packed with RefPack are stored unpacked; nothing else about
// them changes. An archive in an archive stays one file, as the game loads those whole.
//
// What is damaged is kept as it is on the disc, with a warning, so that the game gets no less than it did from the disc.
// Fails, with ctx.error set, when a name can't be a file or the disc has something called like a folder already.
bool UnpackDisc(install::ImportContext& ctx, const std::function<bool(const vfs::IsoEntry&)>& include);

}  // namespace ssx::games::ssx3
