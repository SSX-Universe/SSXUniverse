// The session that runs a game module (host/src/game_session.cpp), with the made-up module of test_module.cpp.
#include "test_framework.h"

#include "ssx/host/game_session.h"
#include "ssx/host/gfx_player.h"
#include "ssx/rhi/device.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <memory>
#include <thread>

using namespace ssx;

SSX_TEST(GameThreadsReadTheirOptionsAtOnce) {
  rhi::DeviceDesc desc;
  desc.backend = rhi::Backend::Null;
  desc.width = 640;
  desc.height = 480;
  const std::unique_ptr<rhi::Device> device = rhi::CreateDevice(desc);
  host::GfxPlayer player(*device);
  host::GameSession session(player);
  host::GameLaunch launch;
  launch.modulePath = SSX_TEST_MODULE;
  launch.saveDir = (std::filesystem::temp_directory_path() / "ssx_test_session" / "").string();
  launch.options = {{"a", "aaa"}, {"b", "bbbbbbbbbbbb"}, {"c", "c"}};
  session.SetTimingsWanted(true);
  CHECK(session.Start(launch));
  for (int i = 0; i < 3000 && !session.Finished(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(10));
  CHECK(session.Finished());
  CHECK_EQ(session.ExitCode(), 0);
  CHECK_EQ(session.Activity(), std::string("Race on nothing"));
  const std::vector<host::GameSession::Timing> timings = session.TakeTimings();
  CHECK_EQ(timings.size(), size_t{2});
  CHECK(timings.size() == 2 && timings[0].name == "update" && timings[0].ms == 2.5 && timings[0].times == 2 && !timings[0].inside && timings[1].name == "?" && timings[1].inside);
  CHECK(session.TakeTimings().empty());
  CHECK(session.Stop(5.0));
}

SSX_TEST(GameHearsOfOtherButtonPictures) {
  rhi::DeviceDesc desc;
  desc.backend = rhi::Backend::Null;
  desc.width = 640;
  desc.height = 480;
  const std::unique_ptr<rhi::Device> device = rhi::CreateDevice(desc);
  host::GfxPlayer player(*device);
  host::GameSession session(player);
  session.SetButtonPainter([](int button, u32 width, u32 height, u8* rgba) {
    if (button != SSX_BUTTON_START) return false;
    std::fill(rgba, rgba + static_cast<size_t>(width) * height * 4, u8{7});
    return true;
  });
  host::GameLaunch launch;
  launch.modulePath = SSX_TEST_MODULE;
  launch.saveDir = (std::filesystem::temp_directory_path() / "ssx_test_session" / "").string();
  launch.args = {"buttons"};
  CHECK(session.Start(launch));
  // The module waits for the player to go back to the game's own.
  std::this_thread::sleep_for(std::chrono::milliseconds(50));
  session.SetButtonPainter({});
  for (int i = 0; i < 1000 && !session.Finished(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(10));
  CHECK(session.Finished());
  CHECK_EQ(session.ExitCode(), 0);
  CHECK(session.Stop(5.0));
}
