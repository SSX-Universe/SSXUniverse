add_library(ssx_launcher STATIC
  src/character_creator.cpp
  src/event_lobby_screen.cpp
  src/game_catalog.cpp
  src/install_controller.cpp
  src/join_screen.cpp
  src/replay_screen.cpp
  src/launcher_app.cpp
  src/leaderboard_screen.cpp
  src/launcher_screen.cpp
  src/memory_card_screen.cpp
  src/mod_download_screen.cpp
  src/mod_downloads.cpp
  src/mod_pictures.cpp
  src/mod_library.cpp
  src/mod_overlap.cpp
  src/online_screen.cpp
  src/outfit_screen.cpp
  src/outfit_studio.cpp
  src/paint_icons.cpp
  src/paint_screen.cpp
  src/paint_sheet.cpp
  src/race_info.cpp
  src/screen_common.cpp
  src/room_row.cpp
  src/server_screen.cpp
  src/settings.cpp
  src/settings_screen.cpp
  src/style.cpp
  src/text_keyboard.cpp
  src/vote_reveal.cpp
  src/workshop_screen.cpp
)
target_include_directories(ssx_launcher PUBLIC include PRIVATE src)
target_link_libraries(ssx_launcher PUBLIC ssx_ui ssx_install)
ssx_target_defaults(ssx_launcher)
