#include "memory_cards.h"

#include "ssx/games/common/ps2_save.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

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

std::vector<launcher::SaveShelf> GatherMemoryCards(const std::string& savesRoot, const std::vector<launcher::GameEntry>& games) {
  std::vector<launcher::SaveShelf> shelves;
  for (const launcher::GameEntry& game : games) {
    if (game.kind != launcher::EntryKind::Game) continue;
    const std::string dir = platform::JoinPath(savesRoot, game.id);
    if (game.state != launcher::InstallState::Installed && !platform::PathExists(dir)) continue;
    launcher::SaveShelf shelf{game.name, {}};
    for (int k = 0; k < 2; ++k) shelf.cards.push_back(ReadCard(platform::JoinPath(dir, std::format("mc{}", k)), k + 1));
    shelves.push_back(std::move(shelf));
  }
  return shelves;
}

}  // namespace ssx::app
