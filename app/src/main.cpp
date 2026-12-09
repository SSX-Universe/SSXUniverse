// SSX Universe entry point. Boots the platform layer, a render device, and the in-engine launcher.
#include "input_mapper.h"
#include "screenshot.h"
#include "ssx/core/log.h"
#include "ssx/games/ssx3/events.h"
#include "ssx/games/ssx3/importer.h"
#include "ssx/games/ssx3/options.h"
#include "ssx/launcher/install_controller.h"
#include "ssx/launcher/launcher_app.h"
#include "ssx/platform/filesystem.h"
#include "ssx/platform/time.h"
#include "ssx/platform/window.h"
#include "ssx/render/canvas.h"
#include "ssx/render/font_atlas.h"
#include "ssx/rhi/device.h"
#include "ssx/ui/context.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <format>
#include <optional>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

using namespace ssx;

namespace {

struct Options {
  rhi::Backend backend = rhi::Backend::SdlGpu;
  std::string gpuDriver;  // overrides the saved Graphics API setting for this run
#ifdef NDEBUG
  bool validation = false;
#else
  bool validation = true;
#endif
  int width = 0;  // 0 = use the saved windowed size
  int height = 0;
  std::string settingsFile;    // empty = user data folder
  bool noSave = false;
  std::string libraryPath;     // empty = <local data>/Library
  std::string installPath;     // offer to install this image at start (like dropping it on the window)
  bool watchDiscs = true;
  bool openOnline = false;     // start on the SSX Online menu
  bool openSingleEvent = false;  // start in the Single Event lobby
  std::optional<launcher::SettingsPage> settingsPage;  // open settings on this page at start
  std::string screenshotPath;  // when set: render, save a PNG, exit
  int screenshotFrame = 40;    // frame to capture, so animations have settled
  int select = -1;             // preselect an entry (testing)
  std::vector<std::string> keys;  // scripted navigation, one per frame (testing)
};

void PrintUsage() {
  std::puts(
      "ssxuniverse [options]\n"
      "  --backend=sdlgpu|null   render backend (default sdlgpu)\n"
      "  --gpu-driver=NAME       vulkan or direct3d12 for this run (default: the saved setting)\n"
      "  --size=WxH              window size for this run (default: the saved setting)\n"
      "  --no-validation         disable the Vulkan validation layer\n"
      "  --settings-file=PATH    read and write settings here instead of the user data folder\n"
      "  --no-save               never write the settings file\n"
      "  --library=PATH          game library folder (default: local app data)\n"
      "  --install=PATH          offer to install this disc image, as if dropped on the window\n"
      "  --no-disc-watch         do not watch the optical drives\n"
      "  --online                start on the SSX Online menu\n"
      "  --single-event          start in the Single Event lobby\n"
      "  --settings=PAGE         open settings at start: graphics, display, audio, controls or games\n"
      "  --screenshot=PATH       render a few frames, save a PNG and exit\n"
      "  --frames=N              frame to capture with --screenshot (default 40)\n"
      "  --select=N              preselect launcher entry N (for testing)\n"
      "  --keys=a,b,c            scripted nav: up,down,left,right,accept,back, or join (Start on a second controller)");
}

bool StartsWith(const std::string& s, const char* prefix, std::string& value) {
  const std::string p(prefix);
  if (s.rfind(p, 0) != 0) return false;
  value = s.substr(p.size());
  return true;
}

bool ParseOptions(int argc, char** argv, Options& opt) {
  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    std::string v;
    if (arg == "--help" || arg == "-h") {
      PrintUsage();
      return false;
    } else if (StartsWith(arg, "--backend=", v)) {
      if (!rhi::ParseBackend(v, opt.backend)) {
        std::fprintf(stderr, "Unknown backend '%s'\n", v.c_str());
        return false;
      }
    } else if (StartsWith(arg, "--size=", v)) {
      if (std::sscanf(v.c_str(), "%dx%d", &opt.width, &opt.height) != 2 || opt.width < 320 || opt.height < 240) {
        std::fprintf(stderr, "Bad --size '%s'\n", v.c_str());
        return false;
      }
    } else if (StartsWith(arg, "--gpu-driver=", v)) {
      opt.gpuDriver = v;
    } else if (arg == "--no-validation") {
      opt.validation = false;
    } else if (StartsWith(arg, "--settings-file=", v)) {
      opt.settingsFile = v;
    } else if (arg == "--no-save") {
      opt.noSave = true;
    } else if (StartsWith(arg, "--library=", v)) {
      opt.libraryPath = v;
    } else if (StartsWith(arg, "--install=", v)) {
      opt.installPath = v;
    } else if (arg == "--online") {
      opt.openOnline = true;
    } else if (arg == "--single-event") {
      opt.openSingleEvent = true;
    } else if (arg == "--no-disc-watch") {
      opt.watchDiscs = false;
    } else if (StartsWith(arg, "--settings=", v)) {
      if (v == "graphics") opt.settingsPage = launcher::SettingsPage::Graphics;
      else if (v == "display") opt.settingsPage = launcher::SettingsPage::Display;
      else if (v == "audio") opt.settingsPage = launcher::SettingsPage::Audio;
      else if (v == "controls") opt.settingsPage = launcher::SettingsPage::Controls;
      else if (v == "games") opt.settingsPage = launcher::SettingsPage::Games;
      else if (v == "mods") opt.settingsPage = launcher::SettingsPage::Mods;
      else {
        std::fprintf(stderr, "Unknown settings page '%s'\n", v.c_str());
        return false;
      }
    } else if (StartsWith(arg, "--screenshot=", v)) {
      opt.screenshotPath = v;
    } else if (StartsWith(arg, "--frames=", v)) {
      opt.screenshotFrame = std::max(1, std::atoi(v.c_str()));
    } else if (StartsWith(arg, "--select=", v)) {
      opt.select = std::atoi(v.c_str());
    } else if (StartsWith(arg, "--keys=", v)) {
      std::stringstream ss(v);
      std::string token;
      while (std::getline(ss, token, ',')) opt.keys.push_back(token);
    } else {
      std::fprintf(stderr, "Unknown option '%s'\n", arg.c_str());
      PrintUsage();
      return false;
    }
  }
  return true;
}

bool InjectKey(app::InputMapper& mapper, const std::string& key) {
  if (key == "up") mapper.Inject(app::NavAction::Up);
  else if (key == "down") mapper.Inject(app::NavAction::Down);
  else if (key == "left") mapper.Inject(app::NavAction::Left);
  else if (key == "right") mapper.Inject(app::NavAction::Right);
  else if (key == "accept") mapper.Inject(app::NavAction::Accept);
  else if (key == "back") mapper.Inject(app::NavAction::Cancel);
  else if (key == "join") mapper.InjectJoin();  // Start on a second controller
  else if (key == "guest-left") mapper.InjectGuest(app::NavAction::Left);
  else if (key == "guest-right") mapper.InjectGuest(app::NavAction::Right);
  else if (key == "guest-back") mapper.InjectGuest(app::NavAction::Cancel);
  else if (key == "wheel-up") mapper.InjectWheel(1.0f);
  else if (key == "wheel-down") mapper.InjectWheel(-1.0f);
  else return false;
  return true;
}

render::FontId LoadFont(render::FontAtlas& atlas, const std::string& assetsDir, const char* file) {
  std::vector<u8> bytes;
  const std::string path = platform::JoinPath(platform::JoinPath(assetsDir, "fonts"), file);
  if (!platform::ReadFile(path, bytes)) {
    log::Error("Cannot read font '{}'", path);
    return render::kInvalidFont;
  }
  return atlas.AddFont(file, std::move(bytes));
}

// Sleeps until `frameStart + 1/limit`. Sleeps coarsely, then yields for the last millisecond.
void LimitFrameRate(double frameStart, int limit) {
  if (limit <= 0) return;
  const double target = frameStart + 1.0 / static_cast<double>(limit);
  for (;;) {
    const double remaining = target - platform::NowSeconds();
    if (remaining <= 0.0) return;
    if (remaining > 0.002) {
      std::this_thread::sleep_for(std::chrono::duration<double>(remaining - 0.001));
    } else {
      std::this_thread::yield();
    }
  }
}

int Run(const Options& opt) {
  // --- Settings ---
  std::string settingsPath = opt.settingsFile;
  if (settingsPath.empty()) {
    const std::string dataDir = platform::GetUserDataPath();
    if (!dataDir.empty()) settingsPath = platform::JoinPath(dataDir, "settings.cfg");
  }
  launcher::Settings settings;
  if (!settingsPath.empty() && launcher::LoadSettingsFile(settingsPath, settings)) {
    log::Info("Settings loaded from {}", settingsPath);
  }

  // --- Window ---
  platform::WindowDesc windowDesc;
  windowDesc.title = "SSX Universe";
  windowDesc.width = opt.width > 0 ? opt.width : settings.display.width;
  windowDesc.height = opt.height > 0 ? opt.height : settings.display.height;
  windowDesc.graphicsApi = platform::GraphicsApi::None;  // SDL_GPU sets the window up itself
  std::unique_ptr<platform::Window> window = platform::Window::Create(windowDesc);
  if (!window) return 1;
  if (settings.display.mode != platform::WindowMode::Windowed && opt.width == 0) {
    window->SetWindowMode(settings.display.mode, settings.display.width, settings.display.height);
  }

  int pixelW = 0, pixelH = 0;
  window->GetPixelSize(pixelW, pixelH);

  // --- Device ---
  rhi::DeviceDesc deviceDesc;
  deviceDesc.backend = opt.backend;
  deviceDesc.surface = window->GetSurfaceInfo();
  deviceDesc.width = static_cast<u32>(pixelW);
  deviceDesc.height = static_cast<u32>(pixelH);
  deviceDesc.enableValidation = opt.validation;
  deviceDesc.vsync = settings.graphics.vsync;
  deviceDesc.gpuDriver = opt.gpuDriver.empty() ? settings.graphics.gpuDriver : opt.gpuDriver;
  std::unique_ptr<rhi::Device> device = rhi::CreateDevice(deviceDesc);
  if (!device && !deviceDesc.gpuDriver.empty()) {
    // The chosen Graphics API is not available on this machine: let SDL pick one.
    log::Warn("Graphics API '{}' is not available; trying the automatic choice", deviceDesc.gpuDriver);
    deviceDesc.gpuDriver.clear();
    device = rhi::CreateDevice(deviceDesc);
  }
  if (!device) return 1;
  log::Info("Backend: {} on {}", rhi::BackendName(device->GetBackend()), device->GetAdapterName());

  const std::string base = platform::GetBasePath();
  const std::string assetsDir = platform::JoinPath(base, "assets");

  // Declared in dependency order so they are destroyed in reverse: launcher, canvas, fonts, device, window.
  render::FontAtlas fonts(*device);
  ui::Theme theme;
  theme.fontRegular = LoadFont(fonts, assetsDir, "BarlowCondensed-Regular.ttf");
  theme.fontSemiBold = LoadFont(fonts, assetsDir, "BarlowCondensed-SemiBold.ttf");
  theme.fontBold = LoadFont(fonts, assetsDir, "BarlowCondensed-Bold.ttf");
  if (theme.fontRegular == render::kInvalidFont || theme.fontSemiBold == render::kInvalidFont ||
      theme.fontBold == render::kInvalidFont) {
    return 1;
  }

  render::Canvas canvas(*device, fonts);
  if (!canvas.Init(platform::JoinPath(base, "shaders"))) return 1;

  launcher::SettingsEnvironment env;
  if (device->GetBackend() == rhi::Backend::SdlGpu) {
    env.renderer = std::format("{}  \xC2\xB7  {}", launcher::GpuDriverLabel(device->GetDriverName()), device->GetAdapterName());
    env.gpuDrivers = rhi::AvailableGpuDrivers();
  } else {
    env.renderer = device->GetAdapterName();
  }
  env.displayModes = window->GetDisplayModes();
  window->GetDesktopSize(env.desktopWidth, env.desktopHeight);

  // Game library and installs. Each hosted game contributes its importer.
  std::string libraryPath = opt.libraryPath;
  if (libraryPath.empty()) libraryPath = platform::JoinPath(platform::GetLocalDataPath(), "Library");
  launcher::InstallController installer(libraryPath, {&games::ssx3::Importer()});
  installer.Start(opt.watchDiscs);

  launcher::LauncherApp app(launcher::CreateDefaultCatalog(), theme, settings, std::move(env),
                            opt.noSave ? std::string() : settingsPath, &installer);
  // What each game module offers for events (until the host API carries this).
  {
    launcher::GameEventLists ssx3{"ssx3", {}, {}};
    for (const games::ssx3::EventCourse& course : games::ssx3::EventCourses()) {
      ssx3.maps.push_back({course.name, std::format("Peak {}  \xC2\xB7  {}",course.peak, games::ssx3::CourseTypeName(course.type)),
                            *course.code ? std::format("{}/{}.tga", install::kArtCoursesDir, course.code) : std::string()});
    }
    for (const games::ssx3::EventCharacter& character : games::ssx3::EventCharacters()) {
      ssx3.characters.push_back(
          {character.name, *character.artKey ? std::format("{}/{}.tga", install::kArtCharactersDir, character.artKey) : std::string()});
    }
    app.SetEventLists({std::move(ssx3)});

    launcher::GameOptionList ssx3Options{"ssx3", {}};
    for (const games::ssx3::Option& o : games::ssx3::Options()) {
      launcher::GameOption option{o.key, o.label, o.defaultValue, {}, o.defaultChoice};
      for (const games::ssx3::OptionChoice& choice : o.choices) option.choices.push_back({choice.id, choice.label});
      ssx3Options.options.push_back(std::move(option));
    }
    app.SetGameOptions({std::move(ssx3Options)});
  }
  if (!opt.installPath.empty()) app.OnFileDropped(opt.installPath);
  if (opt.select >= 0) app.Main().Select(opt.select);
  if (opt.settingsPage) app.OpenSettings(*opt.settingsPage);
  if (opt.openOnline) app.OpenOnline();
  if (opt.openSingleEvent) app.OpenSingleEvent();

  ui::Context uiContext;
  app::InputMapper input;
  input.SetControls(settings.controls);
  launcher::Settings applied = settings;  // what the window, device and input currently use
  std::vector<platform::Event> events;

  bool running = true;
  int frame = 0;
  double last = platform::NowSeconds();
  int exitCode = 0;

  while (running) {
    const double frameStart = platform::NowSeconds();
    const float dt = static_cast<float>(std::min(frameStart - last, 0.1));
    last = frameStart;

    input.SetClaimedSources(app.ClaimedSources());
    input.BeginFrame();
    events.clear();
    window->PollEvents(events);
    for (const platform::Event& e : events) {
      if (e.type == platform::EventType::Quit) running = false;
      else if (e.type == platform::EventType::FileDropped) app.OnFileDropped(e.path);
      else if (e.type == platform::EventType::FileChosen) app.OnFileChosen(e.path);
      else if (!opt.keys.empty() && (e.type == platform::EventType::MouseMove || e.type == platform::EventType::MouseButtonDown ||
                                     e.type == platform::EventType::MouseButtonUp ||
                                     e.type == platform::EventType::MouseWheel)) {
        // Scripted runs (--keys) ignore the real mouse so a cursor over the window can't move focus.
      } else input.OnEvent(e);
    }
    input.Update(dt);
    // Scripted input starts after a few frames so the first layout exists to navigate.
    if (frame >= 3 && static_cast<size_t>(frame - 3) < opt.keys.size()) {
      if (!InjectKey(input, opt.keys[static_cast<size_t>(frame - 3)])) {
        log::Warn("Unknown scripted key '{}'", opt.keys[static_cast<size_t>(frame - 3)]);
      }
    }

    window->GetPixelSize(pixelW, pixelH);
    device->Resize(static_cast<u32>(pixelW), static_cast<u32>(pixelH));

    // Ask before BeginFrame: a backend may need to render the captured frame differently.
    const bool capture = !opt.screenshotPath.empty() && frame == opt.screenshotFrame;
    if (capture) device->CaptureNextFrame();

    rhi::CommandList* cl = device->BeginFrame();
    if (!cl) {
      std::this_thread::sleep_for(std::chrono::milliseconds(16));  // minimised or rebuilding the swapchain
      continue;
    }

    u32 bw = 0, bh = 0;
    device->GetBackbufferSize(bw, bh);
    // The picture fills the window, or a centred area of the chosen aspect ratio with black
    // bars around it (Display > Aspect ratio).
    const Rect view = FitAspect(static_cast<float>(bw), static_cast<float>(bh),
                                launcher::AspectRatioValue(app.GetSettings().display.aspectRatio));
    const float uiScale = static_cast<float>(app.GetSettings().graphics.uiScale) / 100.0f;
    const float scale = view.h / 1080.0f * uiScale;

    ui::InputFrame frameInput = input.Frame();
    frameInput.mousePos = frameInput.mousePos - Vec2(view.x, view.y);  // into the picture's coordinates

    canvas.Begin(view.w, view.h);
    uiContext.BeginFrame(frameInput, {view.w, view.h}, scale, dt);
    const launcher::AppResult result = app.Update(uiContext, canvas);
    uiContext.EndFrame();
    window->SetTextInput(uiContext.TextInputActive());

    canvas.Upload(*cl);  // uploads must come before the render pass
    cl->BeginRenderingBackbuffer({0.0f, 0.0f, 0.0f, 1.0f});  // black bars outside the picture
    canvas.Draw(*cl, Vec2(view.x, view.y));
    cl->EndRendering();

    device->EndFrame();

    if (capture) {
      rhi::ImageData image;
      if (!device->TakeCapturedFrame(image) || !app::WritePng(opt.screenshotPath, image)) {
        log::Error("Screenshot failed: {}", device->GetBackend() == rhi::Backend::Null ? "the null backend renders nothing" : "no frame was captured or the PNG could not be written");
        exitCode = 1;
      } else {
        log::Info("Saved screenshot {} ({}x{})", opt.screenshotPath, image.width, image.height);
      }
      running = false;
    }

    // Apply settings the player changed this frame.
    const launcher::Settings& current = app.GetSettings();
    if (!(current == applied)) {
      if (!(current.display == applied.display)) {
        window->SetWindowMode(current.display.mode, current.display.width, current.display.height);
      }
      if (current.graphics.vsync != applied.graphics.vsync) device->SetVSync(current.graphics.vsync);
      if (!(current.controls == applied.controls)) input.SetControls(current.controls);
      applied = current;
    }

    switch (result.action) {
      case launcher::AppAction::Quit: running = false; break;
      case launcher::AppAction::Play:
        log::Info("Play requested: {} (not implemented yet)", app.Main().Entries()[static_cast<size_t>(result.entryIndex)].name);
        break;
      case launcher::AppAction::BrowseForImage:
        if (!window->ShowOpenFileDialog({{"Disc images (.iso)", "iso"}, {"All files", "*"}})) app.OnFilePickerUnavailable();
        break;
      case launcher::AppAction::None: break;
    }

    ++frame;
    LimitFrameRate(frameStart, opt.backend == rhi::Backend::Null ? 60 : current.graphics.frameLimit);
  }

  app.SaveIfChanged();
  return exitCode;
}

}  // namespace

int main(int argc, char** argv) {
  Options opt;
  if (!ParseOptions(argc, argv, opt)) return 2;
  if (!platform::Init()) return 1;
  const int code = Run(opt);
  platform::Shutdown();
  return code;
}
