// Ported from SSX-Library by GlitcherOG (GPL-3.0); see ea_shape.h for the source files.
#include "ssx/games/common/ea_shape.h"

#include "ssx/games/common/ea_refpack.h"
#include "ssx/games/common/shown_pictures.h"

#include <algorithm>
#include <cstring>
#include <format>

namespace ssx::games::common {
namespace {

// Record types (OldShapeHandler.MatrixType).
constexpr u8 kFourBit = 1;
constexpr u8 kEightBit = 2;
constexpr u8 kFullColor = 5;
constexpr u8 kPalette = 33;
constexpr u8 kMetalAlpha = 105;
constexpr u8 kLongName = 112;
constexpr u8 kUnknown1 = 124;
constexpr u8 kEightBitCompressed = 130;

constexpr u16 kSwizzledFlag = 0x2000;  // "Flags & 8192"

struct Record {
  u8 type = 0;
  u32 size = 0;  // 24-bit size including the 16-byte header, 0 = derive from width/height
  u16 width = 0;
  u16 height = 0;
  u16 flags = 0;
  std::span<const u8> data;
};

u32 ReadU32(std::span<const u8> d, size_t at) {
  return u32(d[at]) | (u32(d[at + 1]) << 8) | (u32(d[at + 2]) << 16) | (u32(d[at + 3]) << 24);
}
u16 ReadU16(std::span<const u8> d, size_t at) { return static_cast<u16>(d[at] | (d[at + 1] << 8)); }

// ByteUtil.Unswizzle8: PS2 GS 8-bit texture swizzle.
std::vector<u8> Unswizzle8(std::span<const u8> buf, u32 width, u32 height) {
  std::vector<u8> out(static_cast<size_t>(width) * height);
  for (u32 y = 0; y < height; ++y) {
    for (u32 x = 0; x < width; ++x) {
      const u32 blockLocation = (y & ~0xFu) * width + (x & ~0xFu) * 2;
      const u32 swapSelector = (((y + 2) >> 2) & 0x1) * 4;
      const u32 posY = (((y & ~3u) >> 1) + (y & 1)) & 0x7;
      const u32 columnLocation = posY * width * 2 + ((x + swapSelector) & 0x7) * 4;
      const u32 byteNum = ((y >> 1) & 1) + ((x >> 2) & 2);
      const size_t id = static_cast<size_t>(blockLocation) + columnLocation + byteNum;
      if (id < buf.size()) out[static_cast<size_t>(y) * width + x] = buf[id];
    }
  }
  return out;
}

// ByteUtil.Unswizzle4bpp: PS2 GS 4-bit texture swizzle. Output is packed, low nibble first.
std::vector<u8> Unswizzle4bpp(std::span<const u8> in, u32 width, u32 height) {
  std::vector<u8> out(static_cast<size_t>(width) * height / 2);
  const u32 pagesHorz = (width + 127) / 128;
  const u32 pagesVert = (height + 127) / 128;
  for (u32 y = 0; y < height; ++y) {
    for (u32 x = 0; x < width; ++x) {
      const u32 index = y * width + x;
      const u32 pageX = x & ~0x7Fu;
      const u32 pageY = y & ~0x7Fu;
      const u32 pageNumber = (pageY / 128) * pagesHorz + (pageX / 128);
      const u32 page32Y = (pageNumber / pagesVert) * 32;
      const u32 page32X = (pageNumber % pagesVert) * 64;
      const u32 pageLocation = page32Y * height * 2 + page32X * 4;
      const u32 locX = x & 0x7F;
      const u32 locY = y & 0x7F;
      const u32 blockLocation = ((locX & ~0x1Fu) >> 1) * height + (locY & ~0xFu) * 2;
      const u32 swapSelector = (((y + 2) >> 2) & 0x1) * 4;
      const u32 posY = (((y & ~3u) >> 1) + (y & 1)) & 0x7;
      const u32 columnLocation = posY * height * 2 + ((x + swapSelector) & 0x7) * 4;
      const u32 byteNum = (x >> 3) & 3;
      const u32 bitsSet = (y >> 1) & 1;
      const size_t pos = static_cast<size_t>(pageLocation) + blockLocation + columnLocation + byteNum;
      if (pos >= in.size() || (index >> 1) >= out.size()) continue;
      const u8 pen = bitsSet ? static_cast<u8>((in[pos] >> 4) & 0xF) : static_cast<u8>(in[pos] & 0xF);
      u8& dst = out[index >> 1];
      dst = (index & 1) ? static_cast<u8>((dst & 0x0F) | (pen << 4)) : static_cast<u8>((dst & 0xF0) | pen);
    }
  }
  return out;
}

// ByteUtil.UnswizzlePalette: the PS2 CLUT stores entries 8-15 and 16-23 of each 32 swapped.
std::vector<u8> UnswizzlePalette(std::span<const u8> pal, u32 colourCount) {
  std::vector<u8> out(static_cast<size_t>(colourCount) * 4);
  for (u32 p = 0; p < colourCount; ++p) {
    const u32 pos = (p & 0xE7) | ((p & 0x08) << 1) | ((p & 0x10) >> 1);
    if (pos >= colourCount || static_cast<size_t>(pos) * 4 + 4 > pal.size()) continue;
    std::memcpy(out.data() + static_cast<size_t>(p) * 4, pal.data() + static_cast<size_t>(pos) * 4, 4);
  }
  return out;
}

// The pixels of an indexed format (kFourBit or kEightBit) in plain order. False if there are too few.
bool Indices(u8 format, u32 w, u32 h, bool swizzled, std::span<const u8> data, std::vector<u8>& indices) {
  const size_t pixels = static_cast<size_t>(w) * h;
  const size_t bytes = format == kEightBit ? pixels : pixels / 2;
  if (data.size() < bytes) return false;
  const std::vector<u8> stored(data.begin(), data.begin() + static_cast<std::ptrdiff_t>(bytes));
  if (format == kEightBit) {
    indices = swizzled ? Unswizzle8(data, w, h) : stored;
  } else {  // 4-bit, two pixels per byte, low nibble first
    const std::vector<u8> packed = swizzled ? Unswizzle4bpp(data, w, h) : stored;
    indices.assign(pixels, 0);
    for (size_t i = 0; i / 2 < packed.size() && i < pixels; ++i) indices[i] = (i & 1) ? (packed[i >> 1] >> 4) : (packed[i >> 1] & 0xF);
  }
  return true;
}

// Those through an RGBA palette in plain order.
bool DecodeIndexed(u8 format, u32 w, u32 h, bool swizzled, std::span<const u8> data, std::span<const u8> palette, Image& img,
                   std::string& error) {
  const size_t pixels = static_cast<size_t>(w) * h;
  const size_t colours = palette.size() / 4;
  std::vector<u8> indices;
  if (!Indices(format, w, h, swizzled, data, indices)) {
    error = "truncated image";
    return false;
  }
  img.width = w;
  img.height = h;
  img.rgba.assign(pixels * 4, 0);
  for (size_t i = 0; i < pixels; ++i) {
    if (indices[i] < colours) std::memcpy(img.rgba.data() + i * 4, palette.data() + static_cast<size_t>(indices[i]) * 4, 4);
  }
  return true;
}

const Record* FindRecord(const std::vector<Record>& records, u8 type) {
  for (const Record& r : records) {
    if (r.type == type) return &r;
  }
  return nullptr;
}

// Decodes one shape from its records (OldShapeHandler.LoadImages, PS2 path).
void DecodeShape(const std::vector<Record>& records, ShapeImage& shape) {
  const Record* matrix = nullptr;
  for (const Record& r : records) {
    if (r.type == kFourBit || r.type == kEightBit || r.type == kFullColor || r.type == kEightBitCompressed) {
      matrix = &r;
      break;
    }
  }
  if (!matrix) {
    shape.error = "no image record";
    return;
  }
  const u32 w = matrix->width;
  const u32 h = matrix->height;
  if (w == 0 || h == 0 || w > 4096 || h > 4096) {
    shape.error = std::format("bad size {}x{}", w, h);
    return;
  }
  if (matrix->type == kEightBitCompressed) {
    shape.error = "RefPack-compressed shapes are not supported yet";
    return;
  }
  const bool swizzled = (matrix->flags & kSwizzledFlag) != 0;
  const size_t pixels = static_cast<size_t>(w) * h;
  Image& img = shape.image;

  if (matrix->type == kFullColor) {
    if (matrix->data.size() < pixels * 4) {
      shape.error = "truncated image";
      return;
    }
    img.width = w;
    img.height = h;
    img.rgba.assign(matrix->data.begin(), matrix->data.begin() + static_cast<std::ptrdiff_t>(pixels * 4));
    shape.storedAlpha = true;
    return;
  }

  // Indexed: palette, optional unswizzle, PS2 alpha (0..0x80) widened to 0..255.
  const Record* paletteRecord = FindRecord(records, kPalette);
  if (!paletteRecord) {
    shape.error = "indexed image without a palette";
    return;
  }
  u32 colours = static_cast<u32>(paletteRecord->width) * paletteRecord->height;
  if (paletteRecord->size != 0) colours = (paletteRecord->size - 16) / 4;
  colours = std::min<u32>(colours, static_cast<u32>(paletteRecord->data.size() / 4));
  std::vector<u8> palette(paletteRecord->data.begin(), paletteRecord->data.begin() + static_cast<std::ptrdiff_t>(colours * 4));
  if (paletteRecord->flags & kSwizzledFlag) palette = UnswizzlePalette(palette, colours);

  shape.storedAlpha = true;
  if (!FindRecord(records, kMetalAlpha)) {  // AlphaFix: only when every alpha is in PS2 range
    bool ps2Alpha = true;
    for (u32 i = 0; i < colours; ++i) {
      if (palette[static_cast<size_t>(i) * 4 + 3] > 0x80) {
        ps2Alpha = false;
        break;
      }
    }
    if (ps2Alpha) {
      shape.storedAlpha = false;
      for (u32 i = 0; i < colours; ++i) {
        u8& a = palette[static_cast<size_t>(i) * 4 + 3];
        a = static_cast<u8>(std::min(255, a * 2));
      }
    }
  }

  std::string error;
  if (!DecodeIndexed(matrix->type, w, h, swizzled, matrix->data, palette, img, error)) shape.error = std::move(error);
}

// The same as it is stored, for ReadRawShapes. `unpacked` holds what had to be unpacked for it.
bool RawFrom(const std::vector<Record>& records, RawShape& shape, std::vector<u8>& unpacked) {
  for (const Record& r : records) {
    const u8 kind = r.type & 0x7F;
    if (kind != kFourBit && kind != kEightBit && kind != kFullColor) continue;
    shape = {.format = kind, .width = r.width, .height = r.height, .swizzled = (r.flags & kSwizzledFlag) != 0, .pixels = r.data, .palette = {}};
    if (r.type != kind) {
      if (!RefPackDecompress(r.data, unpacked)) return false;
      shape.pixels = unpacked;
    }
    const Record* const palette = FindRecord(records, kPalette);
    if (kind != kFullColor && !palette) return false;
    if (palette) shape.palette = palette->data, shape.paletteSwizzled = (palette->flags & kSwizzledFlag) != 0;
    return shape.width > 0 && shape.height > 0 && shape.width <= 4096 && shape.height <= 4096;
  }
  return false;
}

u32 ReadU32BE(std::span<const u8> d, size_t at) {
  return (u32(d[at]) << 24) | (u32(d[at + 1]) << 16) | (u32(d[at + 2]) << 8) | u32(d[at + 3]);
}

// The newer container, "ShpS" (SSX On Tour), NewShapeHandler.cs: a directory of big-endian offsets, sizes and names,
// then each picture's records, each with a 32-byte header (16 for the long name).
constexpr u8 kNewLongName = 111;
constexpr u8 kNewSwizzled = 64;    // Flags2
constexpr u8 kNewCompressed = 2;   // Flags1

bool ReadNewShapeFile(std::span<const u8> d, std::vector<ShapeImage>& out, std::string* error) {
  const auto fail = [&](const char* msg) {
    if (error) *error = msg;
    return false;
  };
  if (d.size() < 16) return fail("truncated ShpS header");
  const u32 count = ReadU32BE(d, 8);
  if (count > 4096) return fail("bad shape count");
  struct Entry {
    std::string name;
    u32 offset, size;
  };
  std::vector<Entry> entries;
  size_t at = 16;
  for (u32 i = 0; i < count; ++i) {
    if (at + 9 > d.size()) return fail("truncated ShpS directory");
    Entry e{{}, ReadU32BE(d, at), ReadU32BE(d, at + 4)};
    at += 8;
    while (at < d.size() && d[at] != 0) e.name.push_back(static_cast<char>(d[at++]));
    ++at;
    entries.push_back(std::move(e));
  }
  struct NewRecord {
    u8 format = 0, flags1 = 0, flags2 = 0;
    u32 width = 0, height = 0;
    std::span<const u8> data;
  };
  for (const Entry& e : entries) {
    ShapeImage shape;
    shape.shortName = e.name;
    if (e.offset >= d.size() || e.size > d.size() - e.offset) {
      shape.error = "bad offset";
      out.push_back(std::move(shape));
      continue;
    }
    std::vector<NewRecord> records;
    size_t pos = e.offset;
    const size_t end = e.offset + e.size;
    while (pos + 16 <= end) {
      NewRecord r;
      r.format = d[pos];
      r.flags1 = d[pos + 1];
      r.flags2 = d[pos + 2];
      const u32 size = ReadU32(d, pos + 4), u2 = ReadU32(d, pos + 8), dataSize = ReadU32(d, pos + 12);
      size_t header = 16, length = u2;
      if (r.format != kNewLongName) {
        if (pos + 32 > end) break;
        r.width = ReadU32(d, pos + 24);
        r.height = ReadU32(d, pos + 28);
        header = 32;
        length = size == 0 ? dataSize : (size >= 32 ? size - 32 : 0);
      }
      if (length > end - pos - header) length = end - pos - header;
      r.data = d.subspan(pos + header, length);
      if (r.format == kNewLongName) {
        const auto name = reinterpret_cast<const char*>(r.data.data());
        shape.longName.assign(name, strnlen(name, r.data.size()));
      } else {
        records.push_back(r);
      }
      if (header + length == 0) break;
      pos += header + length;
    }
    const NewRecord* matrix = nullptr;
    const NewRecord* palette = nullptr;
    for (const NewRecord& r : records) {
      if (!matrix && (r.format == kFourBit || r.format == kEightBit || r.format == kFullColor)) matrix = &r;
      if (!palette && r.format == kPalette) palette = &r;
    }
    if (!matrix) {
      shape.error = "no image record";
      out.push_back(std::move(shape));
      continue;
    }
    std::vector<u8> unpacked;
    std::span<const u8> pixels = matrix->data;
    if (matrix->flags1 & kNewCompressed) {
      if (!RefPackDecompress(matrix->data, unpacked)) {
        shape.error = "bad RefPack data";
        out.push_back(std::move(shape));
        continue;
      }
      pixels = unpacked;
    }
    RawShape raw;
    raw.format = matrix->format;
    raw.width = matrix->width;
    raw.height = matrix->height;
    raw.swizzled = (matrix->flags2 & kNewSwizzled) != 0;
    raw.pixels = pixels;
    std::vector<u8> colours;
    if (matrix->format != kFullColor) {
      if (!palette) {
        shape.error = "indexed image without a palette";
        out.push_back(std::move(shape));
        continue;
      }
      const size_t n = std::min<size_t>(static_cast<size_t>(palette->width) * palette->height, palette->data.size() / 4);
      colours.assign(palette->data.begin(), palette->data.begin() + static_cast<std::ptrdiff_t>(n * 4));
      raw.paletteSwizzled = (palette->flags2 & kNewSwizzled) != 0;
      // AlphaFix: widened only when every alpha is in the console's range, where 128 is opaque.
      bool ps2Alpha = true;
      for (size_t a = 3; a < colours.size(); a += 4) ps2Alpha = ps2Alpha && colours[a] <= 0x80;
      if (ps2Alpha) {
        for (size_t a = 3; a < colours.size(); a += 4) colours[a] = static_cast<u8>(std::min(255, colours[a] * 2));
      } else {
        shape.storedAlpha = true;
      }
      raw.palette = colours;
    } else {
      shape.storedAlpha = true;
    }
    std::string why;
    if (!DecodeRawShape(raw, shape.image, &why)) shape.error = std::move(why);
    out.push_back(std::move(shape));
  }
  return true;
}

using WithRaw = std::function<void(size_t, const RawShape&)>;

bool ReadShapes(std::span<const u8> d, std::vector<ShapeImage>& out, std::string* error, const std::set<size_t>* wanted, const WithRaw* raw);

}  // namespace

bool RawIndices(const RawShape& shape, std::vector<u8>& indices, std::vector<u8>& palette) {
  if ((shape.format != kFourBit && shape.format != kEightBit) || shape.width == 0 || shape.height == 0 || shape.width > 4096 || shape.height > 4096) return false;
  const size_t colours = std::min<size_t>(shape.palette.size() / 4, shape.format == kEightBit ? 256 : 16);
  palette.assign(shape.palette.begin(), shape.palette.begin() + static_cast<std::ptrdiff_t>(colours * 4));
  if (shape.paletteSwizzled) palette = UnswizzlePalette(palette, static_cast<u32>(colours));
  return Indices(shape.format, shape.width, shape.height, shape.swizzled, shape.pixels, indices);
}

void ReadRawShapes(std::span<const u8> data, const WithRaw& with) {
  std::vector<ShapeImage> none;
  if (data.size() >= 4 && std::memcmp(data.data(), "SHPS", 4) == 0) ReadShapes(data, none, nullptr, nullptr, &with);
}

bool ReadShapeFile(std::span<const u8> data, std::vector<ShapeImage>& out, std::string* error, const std::set<size_t>* wanted) {
  return ReadShapes(data, out, error, wanted, nullptr);
}

bool DecodeRawShape(const RawShape& shape, Image& out, std::string* error) {
  const auto fail = [&](std::string why) {
    if (error) *error = std::move(why);
    return false;
  };
  if (shape.width == 0 || shape.height == 0 || shape.width > 4096 || shape.height > 4096) {
    return fail(std::format("bad size {}x{}", shape.width, shape.height));
  }
  const size_t bytes = static_cast<size_t>(shape.width) * shape.height * 4;
  if (shape.format == kFullColor) {
    if (shape.pixels.size() < bytes) return fail("truncated image");
    out.width = shape.width;
    out.height = shape.height;
    out.rgba.assign(shape.pixels.begin(), shape.pixels.begin() + static_cast<std::ptrdiff_t>(bytes));
    return true;
  }
  if (shape.format != kFourBit && shape.format != kEightBit) return fail(std::format("unknown format {}", shape.format));
  const u32 colours = static_cast<u32>(std::min<size_t>(shape.palette.size() / 4, shape.format == kEightBit ? 256 : 16));
  std::vector<u8> palette(shape.palette.begin(), shape.palette.begin() + static_cast<std::ptrdiff_t>(colours * 4));
  if (shape.paletteSwizzled) palette = UnswizzlePalette(palette, colours);
  std::string why;
  return DecodeIndexed(shape.format, shape.width, shape.height, shape.swizzled, shape.pixels, palette, out, why) || fail(std::move(why));
}

namespace {

bool ReadShapes(std::span<const u8> d, std::vector<ShapeImage>& out, std::string* error, const std::set<size_t>* wanted, const WithRaw* raw) {
  out.clear();
  auto fail = [&](const char* msg) {
    if (error) *error = msg;
    return false;
  };
  if (d.size() >= 4 && std::memcmp(d.data(), "ShpS", 4) == 0) return ReadNewShapeFile(d, out, error);
  if (d.size() < 16 || std::memcmp(d.data(), "SHPS", 4) != 0) return fail("not a PS2 shape file (SHPS or ShpS)");
  const u32 count = ReadU32(d, 8);
  if (count > 4096 || 16 + static_cast<size_t>(count) * 8 > d.size()) return fail("bad shape count");

  struct Entry {
    std::string name;
    u32 offset;
  };
  std::vector<Entry> entries;
  for (u32 i = 0; i < count; ++i) {
    const size_t at = 16 + static_cast<size_t>(i) * 8;
    entries.push_back({std::string(reinterpret_cast<const char*>(d.data() + at), 4), ReadU32(d, at + 4)});
  }

  for (size_t i = 0; i < entries.size(); ++i) {
    ShapeImage shape;
    shape.shortName = entries[i].name;
    if (wanted && !wanted->contains(i)) {
      out.push_back(std::move(shape));
      continue;
    }
    const size_t begin = entries[i].offset;
    size_t end = i + 1 < entries.size() ? entries[i + 1].offset : d.size();
    if (begin >= d.size() || end > d.size() || end <= begin) {
      shape.error = "bad offset";
      out.push_back(std::move(shape));
      continue;
    }
    // A group can end with the "Buy ERTS" marker; stop there.
    static const char kEnding[] = "Buy ERTS";
    for (size_t p = begin; p + 8 <= end; ++p) {
      if (std::memcmp(d.data() + p, kEnding, 8) == 0) {
        end = p;
        break;
      }
    }

    std::vector<Record> records;
    size_t pos = begin;
    bool broken = false;
    while (pos + 4 <= end && !broken) {
      Record r;
      r.type = d[pos];
      if (r.type == kLongName) {
        size_t s = pos + 4;
        while (s < end && d[s] != 0) ++s;
        shape.longName.assign(reinterpret_cast<const char*>(d.data() + pos + 4), s - (pos + 4));
        break;  // always last
      }
      r.size = d[pos + 1] | (u32(d[pos + 2]) << 8) | (u32(d[pos + 3]) << 16);
      if (r.type == kUnknown1) {  // opaque table, skipped (aligned to 16)
        if (pos + 8 > end) break;
        const size_t len = static_cast<size_t>(ReadU32(d, pos + 4)) * 8;
        pos = (pos + 8 + len + 15) & ~static_cast<size_t>(15);
        continue;
      }
      if (r.type == 0 || pos + 16 > end) {
        broken = true;
        break;
      }
      r.width = ReadU16(d, pos + 4);
      r.height = ReadU16(d, pos + 6);
      r.flags = ReadU16(d, pos + 12);
      size_t length = r.size >= 16 ? r.size - 16 : 0;
      if (r.size == 0) {
        length = static_cast<size_t>(r.width) * r.height;
        if (r.type == kPalette || r.type == kFullColor) length *= 4;
      }
      if (pos + 16 + length > end) length = end - (pos + 16);  // tolerate a short final record
      r.data = d.subspan(pos + 16, length);
      records.push_back(r);
      if (r.size == 0) break;
      pos += r.size;
    }
    if (raw) {
      RawShape stored;
      std::vector<u8> unpacked;
      if (RawFrom(records, stored, unpacked)) (*raw)(i, stored);
      continue;
    }
    if (broken && records.empty()) shape.error = "unreadable records";
    else DecodeShape(records, shape);
    if (!shape.image.Empty()) ShowDetail(shape.image, shape.storedAlpha);
    out.push_back(std::move(shape));
  }
  return true;
}

}  // namespace

const ShapeImage* FindShape(const std::vector<ShapeImage>& shapes, std::string_view name) {
  for (const ShapeImage& s : shapes) {
    if (s.shortName == name || s.longName == name) return &s;
  }
  return nullptr;
}

}  // namespace ssx::games::common
