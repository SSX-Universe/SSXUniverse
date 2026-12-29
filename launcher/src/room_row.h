#pragma once

#include "screen_common.h"
#include "ssx/launcher/event_lobby_screen.h"

namespace ssx::launcher::detail {

// What a list of rooms needs of the installed games; null for what isn't there.
const LobbyMap* FindMap(const LobbyContent& content, const std::string& courseId, EventType type);
const LobbyGame* FindGame(const LobbyContent& content, const std::string& id);

// One room of a list: its map with the picture, the game, the kind of event, whose it is, and how full. In a narrow list the
// rest goes into the second line. True when it was pressed and can be joined.
bool RoomRow(const ScreenFrame& f, const ui::Theme& theme, ui::WidgetId id, const Rect& rect, bool inView, const ListedRoom& room, const LobbyContent& content);

}  // namespace ssx::launcher::detail
