# What SSX 3's port reads its files with. It is built as in the game's module, as C++17.
add_library(ssx_test_ssx3_files OBJECT ${CMAKE_SOURCE_DIR}/games/ssx3/port/vfs/game_files.cpp)
target_compile_features(ssx_test_ssx3_files PRIVATE cxx_std_17)
set_target_properties(ssx_test_ssx3_files PROPERTIES CXX_STANDARD 17)
target_compile_definitions(ssx_test_ssx3_files PRIVATE _CRT_SECURE_NO_WARNINGS)

add_executable(ssx_tests
  test_made_character.cpp
  test_main.cpp
  test_account.cpp
  test_ui_context.cpp
  test_log.cpp
  test_xml.cpp
  test_ea_archive.cpp
  test_shelf_packer.cpp
  test_canvas.cpp
  test_game_session.cpp
  test_http.cpp
  test_same_math.cpp
  test_secret.cpp
  test_gfx_player.cpp
  test_launcher.cpp
  test_memory_cards.cpp
  test_mods.cpp
  test_net.cpp
  test_online.cpp
  test_online_riders.cpp
  test_online_ssx.cpp
  test_online_ssx3_things.cpp
  test_online_ssx_race.cpp
  test_online_tricky.cpp
  test_online_tricky_ride.cpp
  test_party.cpp
  test_images.cpp
  test_input.cpp
  test_older_importers.cpp
  test_outfit_share.cpp
  test_install.cpp
  test_settings.cpp
  test_sound.cpp
  test_settings_screen.cpp
  test_button_prompts.cpp
  test_console.cpp
  test_discord.cpp
  test_ssx3_files.cpp
  test_ssx3_importer.cpp
  test_ssx3_lui.cpp
  test_touch_controls.cpp
  test_update.cpp
  ${CMAKE_SOURCE_DIR}/app/src/account_link.cpp
  ${CMAKE_SOURCE_DIR}/app/src/button_prompts.cpp
  ${CMAKE_SOURCE_DIR}/app/src/chat_reports.cpp
  ${CMAKE_SOURCE_DIR}/app/src/console.cpp
  ${CMAKE_SOURCE_DIR}/app/src/discord_status.cpp
  ${CMAKE_SOURCE_DIR}/app/src/input_mapper.cpp
  ${CMAKE_SOURCE_DIR}/app/src/pad_tracker.cpp
  ${CMAKE_SOURCE_DIR}/app/src/touch_controls.cpp
)
# show.h is inside SSX 3's library: what its style tells its own display can't be seen from outside.
target_include_directories(ssx_tests PRIVATE . ${CMAKE_SOURCE_DIR}/games/ssx3/port ${CMAKE_SOURCE_DIR}/online/src/ssx3)
target_link_libraries(ssx_tests PRIVATE ssx_test_ssx3_files ssx_room ssx_launcher ssx_audio ssx_net ssx_host ssx_game_ssx ssx_game_tricky ssx_game_ssx3 ssx_game_ontour ssx_online_ssx3 ssx_online_ssx ssx_online_tricky ssx_online ssx_game_common ssx_stb)
target_compile_definitions(ssx_tests PRIVATE SSX_ASSETS_DIR="${CMAKE_SOURCE_DIR}/assets")
# The same for what is inside SSX Tricky's; its folders have names that SSX 3's have too, so only that file sees them.
set_source_files_properties(test_online_ssx3_things.cpp PROPERTIES INCLUDE_DIRECTORIES "${CMAKE_SOURCE_DIR}/online/src/ssx3/game")
set_source_files_properties(test_online_ssx.cpp PROPERTIES INCLUDE_DIRECTORIES "${CMAKE_SOURCE_DIR}/online/src/ssx;${CMAKE_SOURCE_DIR}/online/src/ssx/game")
set_source_files_properties(test_online_ssx_race.cpp PROPERTIES INCLUDE_DIRECTORIES "${CMAKE_SOURCE_DIR}/online/src/ssx/ride;${CMAKE_SOURCE_DIR}/online/src/ssx/game")
set_source_files_properties(test_online_tricky.cpp PROPERTIES INCLUDE_DIRECTORIES "${CMAKE_SOURCE_DIR}/online/src/tricky;${CMAKE_SOURCE_DIR}/online/src/tricky/game")
set_source_files_properties(test_online_tricky_ride.cpp PROPERTIES INCLUDE_DIRECTORIES "${CMAKE_SOURCE_DIR}/online/src/tricky/ride;${CMAKE_SOURCE_DIR}/online/src/tricky/game")
# How SSX 3's module keeps its memory and ends its threads where Windows doesn't do it.
if(NOT WIN32)
  target_sources(ssx_tests PRIVATE test_ssx3_heap.cpp test_ssx3_threads.cpp
    ${CMAKE_SOURCE_DIR}/games/ssx3/port/core/sys_alloc.cpp ${CMAKE_SOURCE_DIR}/games/ssx3/port/core/threads.cpp)
endif()
ssx_target_defaults(ssx_tests)

# A game module made up for test_game_session.cpp, which loads it as the launcher loads a game's.
add_library(ssx_test_module MODULE test_module.cpp)
target_include_directories(ssx_test_module PRIVATE ${CMAKE_SOURCE_DIR}/host/include)
ssx_target_defaults(ssx_test_module)
add_dependencies(ssx_tests ssx_test_module)
target_compile_definitions(ssx_tests PRIVATE SSX_TEST_MODULE="$<TARGET_FILE:ssx_test_module>")

add_test(NAME ssx_tests COMMAND ssx_tests)
