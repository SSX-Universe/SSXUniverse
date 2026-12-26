// The session that runs a game module (host/src/game_session.cpp), with the made-up module of test_module.cpp.
#include "test_framework.h"

#include "ssx/host/game_session.h"
#include "ssx/host/gfx_player.h"
#include "ssx/rhi/device.h"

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
  CHECK(session.Start(launch));
  for (int i = 0; i < 3000 && !session.Finished(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(10));
  CHECK(session.Finished());
  CHECK_EQ(session.ExitCode(), 0);
  CHECK(session.Stop(5.0));
}
