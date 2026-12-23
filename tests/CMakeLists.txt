add_executable(ssx_tests
  test_main.cpp
  test_ui_context.cpp
  test_shelf_packer.cpp
  test_canvas.cpp
  test_gfx_player.cpp
  test_launcher.cpp
  test_memory_cards.cpp
  test_net.cpp
  test_online.cpp
  test_party.cpp
  test_images.cpp
  test_older_importers.cpp
  test_install.cpp
  test_settings.cpp
  test_sound.cpp
  test_settings_screen.cpp
  test_ssx3_importer.cpp
  test_ssx3_lui.cpp
)
# show.h is inside SSX 3's library: what its style tells its own display can't be seen from outside.
target_include_directories(ssx_tests PRIVATE . ${CMAKE_SOURCE_DIR}/online/src/ssx3)
target_link_libraries(ssx_tests PRIVATE ssx_launcher ssx_audio ssx_net ssx_host ssx_game_ssx ssx_game_tricky ssx_game_ssx3 ssx_game_ontour ssx_online_ssx3 ssx_online ssx_game_common)
target_compile_definitions(ssx_tests PRIVATE SSX_ASSETS_DIR="${CMAKE_SOURCE_DIR}/assets")
ssx_target_defaults(ssx_tests)

add_test(NAME ssx_tests COMMAND ssx_tests)
