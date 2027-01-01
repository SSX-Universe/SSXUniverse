#include "ssx/launcher/game_catalog.h"

namespace ssx::launcher {

std::vector<GameEntry> CreateDefaultCatalog() {
  std::vector<GameEntry> games;
  auto add = [&](const char* id, const char* name, int year, bool started = false) {
    GameEntry e;
    e.id = id;
    e.name = name;
    e.year = year;
    e.started = started;
    games.push_back(std::move(e));
  };
  add("ssx", "SSX (2000)", 2000, true);
  add("tricky", "SSX Tricky", 2001, true);
  add("ssx3", "SSX 3", 2003, true);
  add("ontour", "SSX On Tour", 2005);
  add("blur", "SSX Blur", 2007);
  add("ssx2012", "SSX (2012)", 2012);

  GameEntry online;
  online.id = "online";
  online.name = "SSX Online";
  online.kind = EntryKind::Online;
  online.state = InstallState::Installed;
  online.versionLabel = "Preview";  // menus only until the hosted games can run
  games.push_back(std::move(online));

  GameEntry workshop;
  workshop.id = "workshop";
  workshop.name = "Workshop";
  workshop.kind = EntryKind::Workshop;
  workshop.state = InstallState::Installed;
  games.push_back(std::move(workshop));

  GameEntry extras;
  extras.id = "extras";
  extras.name = "Install Extras";
  extras.kind = EntryKind::Extras;
  extras.state = InstallState::Installed;
  games.push_back(std::move(extras));
  return games;
}

}  // namespace ssx::launcher
