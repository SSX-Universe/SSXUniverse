#include "made_characters.h"

#include "ssx/core/log.h"
#include "ssx/launcher/character_creator.h"
#include "ssx/online/made_character.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <format>
#include <sstream>
#include <utility>

namespace ssx::app {
namespace {

constexpr const char* kList = "characters.txt";  // <id> <picture, or -> <recipe> <name to the end of the line>

std::string Id(long long number) { return std::format("{}/rider/{}", online::kMadeGame, number); }

}  // namespace

MadeCharacters::MadeCharacters(std::string folder) : folder_(std::move(folder)) {
  std::vector<u8> text;
  if (!platform::ReadFile(platform::JoinPath(folder_, kList), text)) return;
  std::istringstream lines(std::string(text.begin(), text.end()));
  for (std::string line; std::getline(lines, line);) {
    std::istringstream words(line);
    Made made;
    online::Recipe recipe;
    words >> made.id >> made.picture >> made.recipe;
    std::getline(words >> std::ws, made.name);
    while (!made.name.empty() && static_cast<u8>(made.name.back()) < 0x20) made.name.pop_back();
    if (made.id.empty()) continue;
    if (made.name.empty() || !made.id.starts_with(Id(0).substr(0, Id(0).size() - 1)) || made.picture.find_first_of("/\\:") != std::string::npos || !online::ReadRecipe(made.recipe, recipe)) {
      log::Warn("A character that was made can't be read: {}", line);
      continue;
    }
    if (made.picture == "-") made.picture.clear();
    all_.push_back(std::move(made));
  }
}

const MadeCharacters::Made* MadeCharacters::Find(const std::string& id) const {
  const auto at = std::find_if(all_.begin(), all_.end(), [&](const Made& m) { return m.id == id; });
  return at == all_.end() ? nullptr : &*at;
}

bool MadeCharacters::Write() const {
  std::string text;
  for (const Made& m : all_) text += std::format("{} {} {} {}\n", m.id, m.picture.empty() ? "-" : m.picture, m.recipe, m.name);
  // By way of another file, so that the ones there are aren't lost if this goes wrong.
  const std::string path = platform::JoinPath(folder_, kList);
  return platform::CreateDirectories(folder_) && platform::WriteFile(path, text);
}

std::string MadeCharacters::Keep(Made made, const Image& picture) {
  const std::vector<Made> before = all_;
  const long long now = static_cast<long long>(std::time(nullptr));
  if (made.id.empty()) {
    long long number = now;
    while (Find(Id(number))) ++number;
    made.id = Id(number);
  }
  const auto at = std::find_if(all_.begin(), all_.end(), [&](const Made& m) { return m.id == made.id; });
  const std::string had = at == all_.end() ? std::string() : at->picture;
  made.picture = had;
  // Another name each time, as pictures are kept in memory by it.
  if (!picture.Empty()) {
    std::string name = std::format("{}-{}.tga", made.id.substr(made.id.rfind('/') + 1), now);
    for (int n = 2; platform::PathExists(platform::JoinPath(folder_, name)); ++n) name = std::format("{}-{}-{}.tga", made.id.substr(made.id.rfind('/') + 1), now, n);
    const std::vector<u8> tga = EncodeTga(picture);
    if (platform::CreateDirectories(folder_) && platform::WriteFile(platform::JoinPath(folder_, name), {reinterpret_cast<const char*>(tga.data()), tga.size()})) made.picture = name;
  }
  const std::string id = made.id, now_ = made.picture;
  if (at == all_.end()) all_.push_back(std::move(made));
  else *at = std::move(made);
  if (!Write()) return all_ = before, std::string();
  if (!had.empty() && had != now_) platform::RemovePath(platform::JoinPath(folder_, had));
  return id;
}

bool MadeCharacters::Remove(const std::string& id) {
  const Made* const made = Find(id);
  if (!made) return false;
  const std::vector<Made> before = all_;
  const std::string picture = made->picture;
  std::erase_if(all_, [&](const Made& m) { return m.id == id; });
  if (!Write()) return all_ = before, false;
  if (!picture.empty()) platform::RemovePath(platform::JoinPath(folder_, picture));
  return true;
}

std::string MadeCharacters::PictureOf(const Made& made) const { return made.picture.empty() ? std::string() : platform::JoinPath(folder_, made.picture); }

std::vector<launcher::LobbyCharacter> MadeCharacters::ForLists() const {
  std::vector<launcher::LobbyCharacter> out;
  for (const Made& m : all_) out.push_back({m.name, PictureOf(m), m.id});
  return out;
}

}  // namespace ssx::app
