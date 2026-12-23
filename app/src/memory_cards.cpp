#include "memory_cards.h"

#include "ssx/games/common/ps2_save.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include "ssx/core/log.h"

#include <algorithm>
#include <format>

namespace ssx::app {
namespace {

// What the PS2's browser called a card's room: 8,000 KB free on an empty 8 MB card (the port's sdk_mc.cpp says the same).
constexpr u64 kCardBytes = 8000ull * 1024ull;

Color FromRgba(u32 rgba) {
  return Color(static_cast<float>(rgba & 0xFFu) / 255.0f, static_cast<float>((rgba >> 8) & 0xFFu) / 255.0f,
               static_cast<float>((rgba >> 16) & 0xFFu) / 255.0f, static_cast<float>((rgba >> 24) & 0xFFu) / 255.0f);
}

launcher::SaveCard ReadCard(const std::string& path, int number) {
  launcher::SaveCard card{std::format("Memory Card (PS2)/{}", number), path, kCardBytes, {}};
  for (const platform::DirectoryEntry& e : platform::ListDirectory(path)) {
    if (!e.isDirectory || e.name.ends_with(".copying")) continue;
    const std::string folder = platform::JoinPath(path, e.name);
    std::optional<games::common::Ps2Save> save = games::common::ReadPs2Save(folder);
    if (!save) continue;
    launcher::SavedGame g{folder, save->folder, save->title, save->bytes, save->modifiedUnix, {}, nullptr};
    for (size_t k = 0; k < 4; ++k) g.background[k] = FromRgba(save->background[k]);
    if (save->icon) {
      auto model = std::make_shared<launcher::SaveIconModel>();
      model->texture = std::move(save->icon->texture);
      for (const games::common::Ps2IconVertex& v : save->icon->triangles)
        model->corners.push_back({v.x, v.y, v.z, v.u, v.v, FromRgba(v.rgba)});
      g.icon = std::move(model);
    }
    card.saves.push_back(std::move(g));
  }
  std::sort(card.saves.begin(), card.saves.end(), [](const auto& a, const auto& b) { return a.folder < b.folder; });
  return card;
}

}  // namespace

std::vector<launcher::SaveShelf> GatherMemoryCards(const std::string& savesRoot) {
  const std::string dir = platform::JoinPath(savesRoot, kPs2MemoryCards);
  launcher::SaveShelf shelf{"PlayStation 2", {}};
  for (int k = 0; k < 2; ++k) shelf.cards.push_back(ReadCard(platform::JoinPath(dir, std::format("mc{}", k)), k + 1));
  return {std::move(shelf)};
}

void MoveSavesToSharedCards(const std::string& savesRoot) {
  const std::string shared = platform::JoinPath(savesRoot, kPs2MemoryCards);
  for (const platform::DirectoryEntry& game : platform::ListDirectory(savesRoot)) {
    if (!game.isDirectory || game.name == kPs2MemoryCards) continue;
    for (int k = 0; k < 2; ++k) {
      const std::string card = std::format("mc{}", k);
      const std::string from = platform::JoinPath(platform::JoinPath(savesRoot, game.name), card);
      for (const platform::DirectoryEntry& save : platform::ListDirectory(from)) {
        if (!save.isDirectory) continue;
        const std::string to = platform::JoinPath(platform::JoinPath(shared, card), save.name);
        if (platform::PathExists(to)) {
          log::Warn("Memory cards: {} is on the shared card already; the one in {} stays there", save.name, from);
          continue;
        }
        platform::CreateDirectories(platform::JoinPath(shared, card));
        if (platform::RenamePath(platform::JoinPath(from, save.name), to)) log::Info("Memory cards: moved {} onto the shared {}", save.name, card);
        else log::Warn("Memory cards: could not move {} from {}", save.name, from);
      }
      platform::RemoveEmptyDirectory(from);
    }
  }
}

}  // namespace ssx::app
