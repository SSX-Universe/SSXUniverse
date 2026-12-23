#include "rider_model.h"

#include "bytes.h"
#include "ssx/core/log.h"
#include "ssx/games/common/ea_refpack.h"
#include "ssx/games/common/ea_shape.h"

#include <algorithm>
#include <map>

namespace ssx::online::ssx3 {
namespace {

using online::FigureVertex;
using online::Vec3;

constexpr float kMetres = 0.01f;
constexpr size_t kModelHeader = 0x60, kBone = 0x50;
// What is only worn in close-ups (cRider's RIDER_INIT_AFTER_LOAD).
constexpr std::array<u8, 5> kCloseUpParts{5, 6, 8, 9, 11};

struct Part {
  std::vector<u8> data;
  size_t bones = 0, boneCount = 0;
  size_t groups = 0, groupCount = 0;
  size_t refs = 0, refCount = 0;
  size_t weights = 0, weightCount = 0;
  size_t firstBone = 0;
  size_t shapes = 0, shapeCount = 0, firstShape = 0;
};

std::string Name(const Bytes& d, size_t at, size_t most) {
  std::string name;
  for (size_t i = 0; i < most && d.U8(at + i) != 0; ++i) name.push_back(static_cast<char>(d.U8(at + i)));
  return name;
}

// The console's packets: transfers, with the vertices of one batch after another unpacked from them.
class Packets {
public:
  struct Vertex {
    Vec2 uv;
    u32 matrix = 0;
    Vec3 normal, position;
  };
  struct Batch {
    std::vector<u32> strips;
    std::vector<Vertex> vertices;
  };
  std::vector<Batch> batches;

  Packets(const Bytes& d, size_t at) : d_(d) {
    constexpr int kMostTags = 4096;
    for (int i = 0; i < kMostTags && d.Has(at, 16); ++i) {
      const u32 tag = d.U32(at), size = (tag & 0xFFFF) * 16, kind = tag >> 28 & 7;
      Codes(at + 8, at + 16);
      Codes(at + 16, at + 16 + size);
      at += 16 + size_t{size};
      if (kind != 1) break;  // the last one
    }
    Finish();
  }

private:
  static constexpr u32 kMatrices = 0x11;  // where the first matrix is in the vertex unit's memory, at four rows each
  static u32 Matrix(i32 address) { return address >= static_cast<i32>(kMatrices) ? (static_cast<u32>(address) - kMatrices) / 4 : 0; }

  void Finish() {
    if (started_ && !now_.vertices.empty()) batches.push_back(std::move(now_));
    now_ = {};
    started_ = false;
  }
  void Codes(size_t at, size_t end) {
    end = std::min(end, d_.Size());
    while (at + 4 <= end) {
      const u32 code = d_.U32(at), command = code >> 24 & 0x7F, count = (code >> 16 & 0xFF) != 0 ? code >> 16 & 0xFF : 256;
      at += 4;
      if (command >= 0x60) {
        const u32 parts = (command >> 2 & 3) + 1, bytes = 4u >> (command & 3), size = (parts * bytes * count + 3) & ~3u;
        if (bytes == 0 || (command & 3) == 3) return;
        Unpack(parts, bytes, code & 0x3FF, count, at);
        at += size;
      } else if (command == 0x30 || command == 0x31) {
        at += 16;
      } else if (command == 0x20) {
        at += 4;
      } else if (command == 0x14 || command == 0x15 || command == 0x17) {
        Finish();
      }
    }
  }
  void Unpack(u32 parts, u32 bytes, u32 address, u32 count, size_t at) {
    if (parts == 4 && bytes == 4 && address == 0) {  // a batch begins
      Finish();
      started_ = true;
      const u32 strips = d_.U32(at + 16), vertices = d_.U32(at + 28);
      for (u32 i = 0; i < strips && i + 2 < count; ++i) now_.strips.push_back(d_.U32(at + 32 + size_t{i} * 16));
      now_.vertices.resize(std::min(vertices, 256u));
      return;
    }
    const size_t n = std::min<size_t>(count, now_.vertices.size());
    for (size_t i = 0; i < n; ++i) {
      Vertex& v = now_.vertices[i];
      const size_t e = at + i * parts * bytes;
      if (parts == 4 && bytes == 2) {
        v.uv = Vec2(static_cast<float>(d_.I16(e)) / 4096.0f, static_cast<float>(d_.I16(e + 2)) / 4096.0f);
        v.matrix = Matrix(d_.I16(e + 4));
      } else if (parts == 3 && bytes == 2) {
        v.normal = Vec3{static_cast<float>(d_.I16(e)), static_cast<float>(d_.I16(e + 2)), static_cast<float>(d_.I16(e + 4))} * (1.0f / 32768.0f);
      } else if (parts == 3 && bytes == 4) {
        v.position = d_.V3(e);
      }
    }
  }

  const Bytes d_;
  Batch now_;
  bool started_ = false;
};

// How far one shape moves the vertices of a batch, whose first in the figure is `first` (the port's apply_morph_block).
void ReadShape(const Bytes& d, size_t at, size_t end, u32 first, u32 vertices, online::FigureShape& out) {
  u32 code = 0;
  size_t p = at + 8;
  for (; p + 4 <= end; p += 4) {
    code = d.U32(p);
    const u32 command = code >> 24 & 0x7F;
    if (command >= 0x60) break;
    if (command == 0x14 || command == 0x15 || command == 0x17) return;  // it moves nothing here
  }
  const u32 command = code >> 24 & 0x7F, number = (code >> 16 & 0xFF) != 0 ? code >> 16 & 0xFF : 256;
  if (p + 4 > end || (command >> 2 & 3) != 3 || (command & 3) == 3) return;
  p += 4;
  const size_t bytes = 4u >> (command & 3);
  const bool whole = (code & 0x4000) != 0;  // no signs
  const auto read = [&](size_t entry, size_t part) -> i32 {
    const size_t from = p + (entry * 4 + part) * bytes;
    if (bytes == 4) return static_cast<i32>(d.U32(from));
    if (bytes == 2) return whole ? static_cast<i32>(d.U16(from)) : d.I16(from);
    return whole ? i32{d.U8(from)} : i32{static_cast<i8>(d.U8(from))};
  };
  const i32 count = std::min(read(0, 0), static_cast<i32>(number) - 1);
  constexpr float kShift = 12800.0f / 32768.0f * kMetres;
  for (i32 i = 1; i <= count && p + (static_cast<size_t>(i) + 1) * 4 * bytes <= end; ++i) {
    const size_t e = static_cast<size_t>(i);
    const u32 vertex = static_cast<u32>(read(e, 3) & 255) / 3;
    if (vertex >= vertices) continue;
    out.shifts.push_back({first + vertex, Vec3{static_cast<float>(read(e, 0)), static_cast<float>(read(e, 1)), static_cast<float>(read(e, 2))} * kShift});
  }
}

// Picks a model out of its file and unpacks it. Without one of that name it is the first, unless it has to be `exactly` it.
bool ReadPart(const ModelFile& file, std::string_view name, bool exactly, u8& id, Part& out) {
  const Bytes d(file.data);
  const size_t count = d.U16(4), headers = d.U16(6), body = d.U32(8);
  if (count == 0 || !d.Has(headers, count * kModelHeader)) return false;
  size_t pick = exactly ? 0 : headers;
  for (size_t i = 0; i < count; ++i) {
    if (Name(d, headers + i * kModelHeader, 16) == name) {
      pick = headers + i * kModelHeader;
      break;
    }
  }
  if (pick == 0) return false;
  const std::span<const u8> packed = d.From(body + size_t{d.U32(pick + 0x10)});
  if (!games::common::RefPackDecompress(packed, out.data)) out.data.assign(packed.begin(), packed.begin() + static_cast<ptrdiff_t>(std::min<size_t>(packed.size(), d.U32(pick + 0x14))));
  id = d.U8(pick + 0x52);
  out.bones = d.U32(pick + 0x18), out.boneCount = d.U16(pick + 0x4A);
  out.groups = d.U32(pick + 0x20), out.groupCount = d.U16(pick + 0x48);
  out.refs = d.U32(pick + 0x30), out.refCount = d.U16(pick + 0x46);
  out.weights = d.U32(pick + 0x34), out.weightCount = d.U16(pick + 0x44);
  out.shapes = d.U32(pick + 0x2C), out.shapeCount = d.U16(pick + 0x50);
  const Bytes own(out.data);
  return own.Has(out.shapes, out.shapeCount * 4) && own.Has(out.bones, out.boneCount * kBone) && own.Has(out.groups, out.groupCount * 20) && own.Has(out.refs, out.refCount * 8) && own.Has(out.weights, out.weightCount * 12);
}

}  // namespace

bool BuildRider(std::span<const ModelFile> models, std::span<const std::vector<u8>> textures, std::span<const std::vector<u8>> shines, RiderModel& out, std::string* error) {
  out = {};
  std::map<u8, Part> parts;  // in the order of their numbers, as their bones are laid out
  for (const ModelFile& file : models) {
    u8 id = 0;
    Part part;
    if (!ReadPart(file, file.name, false, id, part)) {
      log::Warn("SSX 3: a rider's model {} can't be read", file.name);
      continue;
    }
    if (std::find(kCloseUpParts.begin(), kCloseUpParts.end(), id) == kCloseUpParts.end()) parts[id] = std::move(part);
  }
  constexpr size_t kMostVertices = size_t{1} << 20;  // far beyond any rider: a damaged file could go round in circles
  for (const auto& [id, part] : parts) {
    const Bytes d(part.data);
    SkeletonPart to{.id = id};
    for (size_t i = 0; i < part.boneCount; ++i) {
      auto& bone = to.bones.emplace_back();
      std::memcpy(bone.data(), part.data.data() + part.bones + i * kBone, bone.size());
    }
    for (size_t i = 0; i < part.shapeCount; ++i) to.shapes.push_back(d.I32(part.shapes + i * 4));
    out.skeleton.parts.push_back(std::move(to));
  }
  if (!MendSkeleton(out.skeleton, error)) return false;

  size_t total = 0, shapeCount = 0;
  std::vector<Pose> rests;
  for (const SkeletonPart& from : out.skeleton.parts) {
    Part& part = parts[from.id];
    part.firstBone = total, part.firstShape = shapeCount, part.shapeCount = from.shapes.size();
    total += part.boneCount, shapeCount += part.shapeCount;
  }
  for (const SkeletonPart& from : out.skeleton.parts) {
    for (const auto& bone : from.bones) {
      const Bytes d(bone);
      const i32 parent = d.I16(18);
      const Pose rest{Quat{d.F32(48), d.F32(52), d.F32(56), d.F32(60)}.Unit(), d.V3(32)};
      rests.push_back(parent >= 0 ? rests[parts[static_cast<u8>(d.I16(16))].firstBone + static_cast<size_t>(parent)] * rest : rest);
      // The figure is in metres and full size; the bones it is put on carry the rider's own size.
      Pose into = rests.back().Inverse();
      into.place = into.place * kMetres;
      out.figure.intoBones.push_back(ToPlacement(into));
    }
  }

  std::vector<games::common::ShapeImage> shapes;
  for (const std::vector<u8>& file : textures) {
    std::vector<games::common::ShapeImage> read;
    std::string why;
    if (!games::common::ReadShapeFile(file, read, &why)) log::Warn("SSX 3: a rider's texture can't be read: {}", why);
    for (games::common::ShapeImage& shape : read) shapes.push_back(std::move(shape));
  }
  std::vector<games::common::ShapeImage> shineShapes;
  for (const std::vector<u8>& file : shines) {
    std::vector<games::common::ShapeImage> read;
    if (games::common::ReadShapeFile(file, read, nullptr)) std::move(read.begin(), read.end(), std::back_inserter(shineShapes));
  }
  // A figure of these parts, on the skeleton of the finest ones.
  const auto skin = [&](const std::map<u8, Part>& drawnParts, online::Figure& figure) {
    figure.shapes.resize(shapeCount);
    // The character specular maps (cFXLoader: effects 71 to 80, "env0" to "env9", GetCharSpecID).
    std::map<int, i32> shineUsed;
    const auto shine = [&](int n) {
      const auto [found, added] = shineUsed.try_emplace(n, -1);
      if (!added) return found->second;
      const games::common::ShapeImage* shape = games::common::FindShape(shineShapes, std::format("env{}", n));
      if (!shape || shape->image.rgba.empty()) return -1;
      figure.textures.push_back(shape->image);
      return found->second = static_cast<i32>(figure.textures.size() - 1);
    };
    std::map<std::string, i32> used;
    const auto texture = [&](const std::string& name) {
      const auto [found, added] = used.try_emplace(name, -1);
      if (!added) return found->second;
      const games::common::ShapeImage* shape = games::common::FindShape(shapes, name);
      if (!shape || shape->image.rgba.empty()) return -1;
      Image image = shape->image;
      if (shape->storedAlpha) {
        for (size_t i = 3; i < image.rgba.size(); i += 4) image.rgba[i] = static_cast<u8>(std::min(image.rgba[i] * 255 / 128, 255));
      }
      figure.textures.push_back(std::move(image));
      return found->second = static_cast<i32>(figure.textures.size() - 1);
    };

    for (const auto& [id, part] : drawnParts) {
      const Bytes d(part.data);
      size_t ref = 0;
      for (size_t g = 0; g < part.groupCount; ++g) {
        const size_t group = part.groups + g * 20;
        const u32 flags = d.U32(group), tracks = d.U32(group + 12);
        const std::string name = Name(d, size_t{d.U32(group + 4)} * 32, 4);
        online::FigurePart drawn{.texture = texture(name), .seeThrough = name == "alph" || name.starts_with("ea"), .underfoot = id == 1 || id == 2, .firstIndex = static_cast<u32>(figure.indices.size())};
        // Its shine (cPS2GraphicsMan::DrawCharModel's second pass): the specular map the name record's second name
        // ("envN") picks, env0 without one, added by the frame's alpha, which the first pass wrote from the texture's
        // (blend 0x11); a see-through one (flag 0x8000) adds it by the record's own alpha instead (blend 0xC), so not at all
        // without a second name.
        const size_t record = size_t{d.U32(group + 4)} * 32;
        const std::string second = Name(d, record + 16, 4);
        const int n = second.size() == 4 && second.starts_with("env") && second[3] >= '0' && second[3] <= '9' ? second[3] - '0' : 0;
        drawn.shine = shine(n);
        if (drawn.seeThrough) {
          drawn.shinesByAlpha = false;
          const float alpha = d.F32(record + 20);
          drawn.shineBy = second.empty() || !std::isfinite(alpha) ? 0.0f : std::clamp(std::trunc(std::clamp(alpha, 0.0f, 2.0f) * 128.0f) / 128.0f, 0.0f, 1.0f);
        }
        for (u32 t = 0; t < tracks && ref < part.refCount; ++t, ++ref) {
          const size_t track = size_t{d.U32(group + 16)} + size_t{t} * 8, matrices = part.refs + ref * 8;
          const u32 keys = (flags & 1) != 0 ? std::min(d.U32(track + 4), 1u) : (flags & 0x100) != 0 ? d.U32(track + 4) : 0;
          for (u32 k = 0; k < keys && figure.vertices.size() < kMostVertices && d.Has(size_t{d.U32(track)} + size_t{k} * 8, 8); ++k) {
            const size_t key = size_t{d.U32(track)} + size_t{k} * 8, chain = d.U32(key);
            const Packets packets(d, chain);
            // What its shapes do to it comes one after another, if it is in one piece.
            if (packets.batches.size() == 1 && (flags & 1) == 0 && d.U32(key + 4) != 0) {
              size_t block = chain + size_t{d.U32(key + 4)};
              for (size_t s = 0; s < part.shapeCount && d.Has(block, 16); ++s) {
                const size_t end = block + (size_t{d.U16(block)} + 1) * 16;
                ReadShape(d, block, std::min(end, d.Size()), static_cast<u32>(figure.vertices.size()),
                          static_cast<u32>(packets.batches[0].vertices.size()), figure.shapes[part.firstShape + s]);
                block = end;
              }
            }
            for (const Packets::Batch& batch : packets.batches) {
              const u32 first = static_cast<u32>(figure.vertices.size());
              for (const Packets::Vertex& v : batch.vertices) {
                FigureVertex to{.position = v.position * kMetres, .normal = v.normal, .uv = v.uv};
                const u32 blend = v.matrix < d.U32(matrices) ? d.U32(size_t{d.U32(matrices + 4)} + size_t{v.matrix} * 4) : 0;
                const size_t weights = part.weights + size_t{blend} * 12;
                float sum = 0.0f;
                to.shares = {};
                for (size_t i = 0; blend < part.weightCount && i < std::min<size_t>(d.U32(weights), 3); ++i) {
                  const size_t w = size_t{d.U32(weights + 4)} + i * 4;
                  const auto of = parts.find(d.U8(w + 3));
                  const size_t bone = of != parts.end() ? of->second.firstBone + d.U8(w + 2) : 0;
                  to.bones[i] = static_cast<u8>(std::min(bone, total - 1));
                  to.shares[i] = std::max(static_cast<float>(d.I16(w)), 0.0f);
                  sum += to.shares[i];
                }
                if (sum > 0.0f) for (float& share : to.shares) share /= sum;
                else to.shares = {1.0f, 0.0f, 0.0f};
                figure.vertices.push_back(to);
              }
              u32 start = 0;
              for (const u32 length : batch.strips) {
                if (length > batch.vertices.size() - start) break;
                for (u32 i = 2; i < length; ++i) {
                  for (const u32 corner : {i - 2, i - 1, i}) figure.indices.push_back(first + start + corner);
                }
                start += length;
              }
            }
          }
        }
        drawn.indexCount = static_cast<u32>(figure.indices.size()) - drawn.firstIndex;
        if (drawn.indexCount > 0) figure.parts.push_back(drawn);
      }
    }
  };
  skin(parts, out.figure);
  for (size_t farther = 0; farther < std::size(ModelFile{}.simpler); ++farther) {
    std::map<u8, Part> coarse;
    for (const ModelFile& file : models) {
      u8 id = 0;
      Part part;
      if (file.simpler[farther].empty() || !ReadPart(file, file.simpler[farther], true, id, part)) continue;
      const auto finest = parts.find(id);
      if (finest == parts.end()) continue;  // only seen close up, or without bones here
      part.firstShape = finest->second.firstShape;
      part.shapeCount = std::min(part.shapeCount, finest->second.shapeCount);
      coarse[id] = std::move(part);
    }
    online::Figure figure{.intoBones = out.figure.intoBones};
    skin(coarse, figure);
    if (figure.vertices.empty()) break;
    out.simpler.push_back(std::move(figure));
  }
  const size_t shining = std::count_if(out.figure.parts.begin(), out.figure.parts.end(), [](const online::FigurePart& p) { return p.shine >= 0 && p.shineBy > 0.0f; });
  log::Debug("SSX 3: {} of a rider's {} parts shine; {} vertices, {} and {} farther away", shining, out.figure.parts.size(), out.figure.vertices.size(),
             !out.simpler.empty() ? out.simpler[0].vertices.size() : 0, out.simpler.size() > 1 ? out.simpler[1].vertices.size() : 0);
  return true;
}

}  // namespace ssx::online::ssx3
