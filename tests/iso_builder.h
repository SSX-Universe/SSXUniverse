#pragma once

// Builds small synthetic ISO 9660 images for tests. No game data is ever involved.
#include "ssx/core/types.h"

#include <algorithm>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace ssx::test {

struct TestFile {
  std::string dir;   // "" for the root, or a folder path such as "DATA" or "DATA/UI"
  std::string name;  // without ";1"
  std::vector<u8> data;
};

inline std::vector<u8> Bytes(const std::string& s) { return std::vector<u8>(s.begin(), s.end()); }

// The same image as its sectors lie on a CD (a .bin): each with where it starts, its mode and what checks it around it.
inline std::vector<u8> RawSectors(const std::vector<u8>& iso, u8 mode = 2, size_t sectorSize = 2352) {
  std::vector<u8> out;
  for (size_t at = 0; at < iso.size(); at += 2048) {
    std::vector<u8> raw(sectorSize, 0xEE);
    std::fill_n(raw.begin(), 12, u8{0xFF});
    raw[0] = raw[11] = 0, raw[15] = mode;
    std::copy_n(iso.begin() + static_cast<std::ptrdiff_t>(at), std::min<size_t>(2048, iso.size() - at), raw.begin() + (mode == 1 ? 16 : 24));
    out.insert(out.end(), raw.begin(), raw.end());
  }
  return out;
}

inline std::vector<u8> BuildIso(const std::string& volumeId, const std::vector<TestFile>& files) {
  constexpr u32 S = 2048;
  auto put32 = [](u8* p, u32 v) {  // both-endian
    for (int i = 0; i < 4; ++i) p[i] = static_cast<u8>(v >> (8 * i));
    for (int i = 0; i < 4; ++i) p[4 + i] = static_cast<u8>(v >> (8 * (3 - i)));
  };
  auto put16 = [](u8* p, u16 v) {
    p[0] = static_cast<u8>(v);
    p[1] = static_cast<u8>(v >> 8);
    p[2] = static_cast<u8>(v >> 8);
    p[3] = static_cast<u8>(v);
  };
  auto record = [&](std::vector<u8>& dir, u32 lba, u32 size, bool isDir, const std::string& name) {
    const u8 nameLen = static_cast<u8>(name.size());
    u8 len = static_cast<u8>(33 + nameLen);
    if (len % 2) ++len;
    std::vector<u8> r(len, 0);
    r[0] = len;
    put32(&r[2], lba);
    put32(&r[10], size);
    r[25] = isDir ? 2 : 0;
    put16(&r[28], 1);
    r[32] = nameLen;
    std::memcpy(&r[33], name.data(), nameLen);
    dir.insert(dir.end(), r.begin(), r.end());
  };
  auto parentOf = [](const std::string& path) {
    const size_t slash = path.rfind('/');
    return slash == std::string::npos ? std::string() : path.substr(0, slash);
  };
  auto leafOf = [](const std::string& path) {
    const size_t slash = path.rfind('/');
    return slash == std::string::npos ? path : path.substr(slash + 1);
  };

  // Every folder (including the parents of nested ones), parents first.
  std::vector<std::string> dirs;
  for (const TestFile& f : files) {
    std::string path = f.dir;
    std::vector<std::string> chain;
    while (!path.empty()) {
      chain.push_back(path);
      path = parentOf(path);
    }
    for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
      if (std::find(dirs.begin(), dirs.end(), *it) == dirs.end()) dirs.push_back(*it);
    }
  }

  // Sector plan: 16 PVD, 17 terminator, 18 root, then one sector per folder, then files.
  const u32 rootLba = 18;
  std::map<std::string, u32> dirLba;
  dirLba[""] = rootLba;
  u32 next = rootLba + 1;
  for (const std::string& d : dirs) dirLba[d] = next++;
  std::vector<u32> fileLba;
  for (const TestFile& f : files) {
    fileLba.push_back(next);
    next += std::max<u32>(1, (static_cast<u32>(f.data.size()) + S - 1) / S);
  }
  const u32 totalSectors = next;
  std::vector<u8> image(static_cast<size_t>(totalSectors) * S, 0);

  auto buildDir = [&](const std::string& path) {
    std::vector<u8> d;
    record(d, dirLba[path], S, true, std::string(1, '\0'));
    record(d, dirLba[parentOf(path)], S, true, std::string(1, '\1'));
    for (const std::string& sub : dirs) {
      if (parentOf(sub) == path) record(d, dirLba[sub], S, true, leafOf(sub));
    }
    for (size_t i = 0; i < files.size(); ++i) {
      if (files[i].dir == path) record(d, fileLba[i], static_cast<u32>(files[i].data.size()), false, files[i].name + ";1");
    }
    std::memcpy(&image[static_cast<size_t>(dirLba[path]) * S], d.data(), std::min<size_t>(d.size(), S));
  };
  buildDir("");
  for (const std::string& d : dirs) buildDir(d);
  for (size_t i = 0; i < files.size(); ++i) {
    std::copy(files[i].data.begin(), files[i].data.end(), image.begin() + static_cast<std::ptrdiff_t>(fileLba[i]) * S);
  }

  u8* pvd = &image[16 * S];
  pvd[0] = 1;
  std::memcpy(pvd + 1, "CD001", 5);
  pvd[6] = 1;
  std::memset(pvd + 8, ' ', 64);
  std::memcpy(pvd + 8, "PLAYSTATION", 11);
  std::memcpy(pvd + 40, volumeId.data(), std::min<size_t>(volumeId.size(), 32));
  put32(pvd + 80, totalSectors);
  put16(pvd + 128, static_cast<u16>(S));
  std::vector<u8> root;
  record(root, rootLba, S, true, std::string(1, '\0'));
  std::memcpy(pvd + 156, root.data(), 34);

  u8* term = &image[17 * S];
  term[0] = 255;
  std::memcpy(term + 1, "CD001", 5);
  term[6] = 1;
  return image;
}

}  // namespace ssx::test
