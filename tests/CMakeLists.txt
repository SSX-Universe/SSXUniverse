add_executable(ssx_tests
  test_main.cpp
  test_ui_context.cpp
  test_shelf_packer.cpp
  test_canvas.cpp
  test_gfx_player.cpp
  test_launcher.cpp
  test_net.cpp
  test_online.cpp
  test_images.cpp
  test_install.cpp
  test_settings.cpp
  test_sound.cpp
  test_settings_screen.cpp
  test_ssx3_importer.cpp
  test_ssx3_lui.cpp
)
# scoring.h is inside the game's library: what tricks are worth can't be seen well enough from outside.
target_include_directories(ssx_tests PRIVATE . ${CMAKE_SOURCE_DIR}/games/ssx3/online/src)
target_link_libraries(ssx_tests PRIVATE ssx_launcher ssx_audio ssx_net ssx_host ssx_game_ssx3 ssx_game_ssx3_online ssx_online ssx_game_common)
target_compile_definitions(ssx_tests PRIVATE SSX_ASSETS_DIR="${CMAKE_SOURCE_DIR}/assets")
ssx_target_defaults(ssx_tests)

add_test(NAME ssx_tests COMMAND ssx_tests)
