#pragma once

// Reader for SSX 3's world (PS2): DATA/WORLDS/BAM.BIG holds the whole mountain, as an index (bam.sdb) and a stream of
// packed chunks (bam.ssb). The mountain is cut into sections (a course, the stretch between two, a sky), and a
// section's chunks hold its resources: surface patches, models, where they stand, textures and the rest.
//
// Ported from SSX-Library by GlitcherOG (GPL-3.0, third_party/SSX-Library):
//   SSX-Library/FileHandlers/LevelFiles/SSX3PS2/SDBHandler.cs           (the index)
//   SSX-Library/FileHandlers/LevelFiles/SSX3PS2/SSBExtractingHandler.cs (chunks and resources)
#include "ssx/core/types.h"
#include "ssx/games/common/ea_archive.h"

#include <span>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace ssx::online::ssx3 {

enum class WorldResourceType : u8 {
  Material = 0,
  Patch = 1,
  Model = 2,
  Instance = 3,
  ParticleModel = 4,
  ParticleInstance = 5,
  Light = 6,
  Halo = 7,
  Spline = 8,
  Shape = 9,
  LightMap = 10,
  CollideModel = 12,
  Sounds = 13,  // the places that sound (the game's IcePick files)
  Paths = 14,
  WorldPainter = 15,
  Scripts = 16,
  CameraZones = 17,
  SoundBank = 20,  // a section's own sounds (the game's audio bank)
};

struct WorldResource {
  WorldResourceType type;
  u32 id = 0;  // the number others refer to it by: its section in the low byte (textures have none, 255), then its own
  std::vector<u8> data;
};

class WorldFile {
public:
  // Opens BAM.BIG, or the folder that is there in its place, and reads its index.
  bool Open(const std::string& bigPath, std::string* error);
  const std::vector<std::string>& SectionNames() const { return names_; }
  // Reads all of the stream at once and keeps it: for an event that goes through many sections, whose race goes on reading
  // it (world_stream.h). Bit by bit, a hard disk takes several times as long over them. Without it, sections are read from
  // the file.
  bool Hold();
  const std::shared_ptr<const std::vector<u8>>& Held() const { return held_; }
  // Unpacks a section and adds its resources to the end of `out`. With the stream held, several threads may at once.
  bool ReadSection(std::string_view name, std::vector<WorldResource>& out, std::string* error);

private:
  struct Section {
    u32 firstChunk = 0;
    u32 chunkCount = 0;
  };
  struct Chunk {
    u32 resources = 0;
    u64 offset = 0;  // in the stream
  };
  bool ReadStream(u64 at, void* to, size_t size);
  games::common::EaArchive archive_;
  std::shared_ptr<const std::vector<u8>> held_;
  const games::common::EaArchive::File* stream_ = nullptr;  // bam.ssb
  std::vector<std::string> names_;
  std::vector<Section> sections_;
  std::vector<Chunk> chunks_;
};

}  // namespace ssx::online::ssx3
