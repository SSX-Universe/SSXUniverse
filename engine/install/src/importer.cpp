#include "ssx/install/importer.h"

#include "ssx/install/kept_files.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <format>
#include <vector>

namespace ssx::install {
namespace {

// Rejects anything that could escape the output folder or upset the filesystem.
bool SafeRelativePath(const std::string& path) {
  if (path.empty() || path.front() == '/' || path.find('\\') != std::string::npos || path.find(':') != std::string::npos) {
    return false;
  }
  size_t start = 0;
  while (start <= path.size()) {
    const size_t end = std::min(path.find('/', start), path.size());
    const std::string_view part(path.data() + start, end - start);
    if (part.empty() || part == "." || part == "..") return false;
    start = end + 1;
  }
  return true;
}

}  // namespace

bool ExtractFiles(ImportContext& ctx, const std::function<bool(const vfs::IsoEntry&)>& include) {
  std::vector<const vfs::IsoEntry*> files;
  u64 total = 0;
  for (const vfs::IsoEntry& e : ctx.image.Entries()) {
    if (e.isDirectory || (include && !include(e))) continue;
    if (!SafeRelativePath(e.path)) {
      ctx.error = std::format("The disc contains an unsafe file name ({}).", e.path);
      return false;
    }
    files.push_back(&e);
    total += e.size;
  }

  constexpr size_t kChunk = 8u << 20;
  std::vector<u8> buffer(kChunk);
  u64 done = 0;
  for (const vfs::IsoEntry* e : files) {
    const std::string out = platform::JoinPath(ctx.outputDir, e->path);
    if (ctx.kept) {
      if (ctx.cancel) {
        ctx.error = "Cancelled.";
        return false;
      }
      if (ctx.kept->Keep(e->path, out)) {
        done += e->size;
        if (ctx.progress) ctx.progress(done, total);
        continue;
      }
    }
    platform::FileWriter writer;
    if (!writer.Open(out)) {
      ctx.error = std::format("Could not create {}.", out);
      return false;
    }
    u64 offset = 0;
    while (offset < e->size) {
      if (ctx.cancel) {
        ctx.error = "Cancelled.";
        return false;
      }
      const size_t n = static_cast<size_t>(std::min<u64>(kChunk, e->size - offset));
      if (!ctx.image.ReadFileRange(*e, offset, buffer.data(), n)) {
        ctx.error = std::format("Could not read {} from the disc image.", e->path);
        return false;
      }
      if (!writer.Write(buffer.data(), n)) {
        ctx.error = std::format("Could not write {} (is the drive full?).", out);
        return false;
      }
      offset += n;
      done += n;
      if (ctx.progress) ctx.progress(done, total);
    }
    if (!writer.Close()) {
      ctx.error = std::format("Could not finish writing {}.", out);
      return false;
    }
    if (ctx.kept) ctx.kept->Unpacked(e->path, out);
  }
  if (ctx.progress) ctx.progress(total, total);
  return true;
}

}  // namespace ssx::install
