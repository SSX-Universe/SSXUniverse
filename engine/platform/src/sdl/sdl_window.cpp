// SDL3 backend of the platform layer. SDL types must not leak out of this file.
#include "ssx/core/log.h"
#include "ssx/platform/window.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <atomic>
#include <deque>
#include <memory>
#include <mutex>
#include <unordered_map>

#if defined(_WIN32)
#if !defined(NOMINMAX)
#define NOMINMAX
#endif
#if !defined(WIN32_LEAN_AND_MEAN)
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace ssx::platform {
namespace {

bool g_initialised = false;

// SDL's own messages (including SDL_GPU debug-mode validation output) go to our log.
void SDLCALL SdlLogOutput(void*, int, SDL_LogPriority priority, const char* message) {
  switch (priority) {
    case SDL_LOG_PRIORITY_CRITICAL:
    case SDL_LOG_PRIORITY_ERROR: log::Error("[sdl] {}", message); break;
    case SDL_LOG_PRIORITY_WARN: log::Warn("[sdl] {}", message); break;
    case SDL_LOG_PRIORITY_INFO: log::Info("[sdl] {}", message); break;
    default: log::Debug("[sdl] {}", message); break;
  }
}

Key MapKey(SDL_Scancode sc) {
  switch (sc) {
    case SDL_SCANCODE_UP: return Key::Up;
    case SDL_SCANCODE_DOWN: return Key::Down;
    case SDL_SCANCODE_LEFT: return Key::Left;
    case SDL_SCANCODE_RIGHT: return Key::Right;
    case SDL_SCANCODE_RETURN:
    case SDL_SCANCODE_KP_ENTER: return Key::Enter;
    case SDL_SCANCODE_SPACE: return Key::Space;
    case SDL_SCANCODE_AC_BACK:  // Android's Back
    case SDL_SCANCODE_ESCAPE: return Key::Escape;
    case SDL_SCANCODE_TAB: return Key::Tab;
    case SDL_SCANCODE_BACKSPACE: return Key::Backspace;
    case SDL_SCANCODE_0: return Key::Num0;
    case SDL_SCANCODE_LSHIFT: return Key::LeftShift;
    case SDL_SCANCODE_RSHIFT: return Key::RightShift;
    case SDL_SCANCODE_LCTRL: return Key::LeftCtrl;
    case SDL_SCANCODE_RCTRL: return Key::RightCtrl;
    case SDL_SCANCODE_LALT: return Key::LeftAlt;
    case SDL_SCANCODE_RALT: return Key::RightAlt;
    case SDL_SCANCODE_MINUS: return Key::Minus;
    case SDL_SCANCODE_EQUALS: return Key::Equals;
    case SDL_SCANCODE_LEFTBRACKET: return Key::LeftBracket;
    case SDL_SCANCODE_RIGHTBRACKET: return Key::RightBracket;
    case SDL_SCANCODE_SEMICOLON: return Key::Semicolon;
    case SDL_SCANCODE_APOSTROPHE: return Key::Apostrophe;
    case SDL_SCANCODE_COMMA: return Key::Comma;
    case SDL_SCANCODE_PERIOD: return Key::Period;
    case SDL_SCANCODE_SLASH: return Key::Slash;
    case SDL_SCANCODE_BACKSLASH: return Key::Backslash;
    case SDL_SCANCODE_GRAVE: return Key::Backquote;
    case SDL_SCANCODE_INSERT: return Key::Insert;
    case SDL_SCANCODE_DELETE: return Key::Delete;
    case SDL_SCANCODE_HOME: return Key::Home;
    case SDL_SCANCODE_END: return Key::End;
    case SDL_SCANCODE_PAGEUP: return Key::PageUp;
    case SDL_SCANCODE_PAGEDOWN: return Key::PageDown;
    case SDL_SCANCODE_KP_0: return Key::Pad0;
    default: break;
  }
  // SDL's letter, digit and function-key scancodes are contiguous, as are ours.
  if (sc >= SDL_SCANCODE_A && sc <= SDL_SCANCODE_Z) {
    return static_cast<Key>(static_cast<int>(Key::A) + (sc - SDL_SCANCODE_A));
  }
  if (sc >= SDL_SCANCODE_1 && sc <= SDL_SCANCODE_9) {
    return static_cast<Key>(static_cast<int>(Key::Num1) + (sc - SDL_SCANCODE_1));
  }
  if (sc >= SDL_SCANCODE_KP_1 && sc <= SDL_SCANCODE_KP_9) {
    return static_cast<Key>(static_cast<int>(Key::Pad1) + (sc - SDL_SCANCODE_KP_1));
  }
  if (sc >= SDL_SCANCODE_F1 && sc <= SDL_SCANCODE_F12) {
    return static_cast<Key>(static_cast<int>(Key::F1) + (sc - SDL_SCANCODE_F1));
  }
  return Key::Unknown;
}

MouseButton MapMouseButton(Uint8 button) {
  switch (button) {
    case SDL_BUTTON_LEFT: return MouseButton::Left;
    case SDL_BUTTON_MIDDLE: return MouseButton::Middle;
    case SDL_BUTTON_RIGHT: return MouseButton::Right;
    case SDL_BUTTON_X1: return MouseButton::Side1;
    case SDL_BUTTON_X2: return MouseButton::Side2;
    default: return MouseButton::Other;
  }
}

GamepadButton MapGamepadButton(Uint8 button) {
  switch (button) {
    case SDL_GAMEPAD_BUTTON_SOUTH: return GamepadButton::South;
    case SDL_GAMEPAD_BUTTON_EAST: return GamepadButton::East;
    case SDL_GAMEPAD_BUTTON_WEST: return GamepadButton::West;
    case SDL_GAMEPAD_BUTTON_NORTH: return GamepadButton::North;
    case SDL_GAMEPAD_BUTTON_BACK: return GamepadButton::Back;
    case SDL_GAMEPAD_BUTTON_START: return GamepadButton::Start;
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return GamepadButton::LeftShoulder;
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return GamepadButton::RightShoulder;
    case SDL_GAMEPAD_BUTTON_DPAD_UP: return GamepadButton::DPadUp;
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return GamepadButton::DPadDown;
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return GamepadButton::DPadLeft;
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return GamepadButton::DPadRight;
    case SDL_GAMEPAD_BUTTON_GUIDE: return GamepadButton::Guide;
    case SDL_GAMEPAD_BUTTON_LEFT_STICK: return GamepadButton::LeftStick;
    case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return GamepadButton::RightStick;
    default: return GamepadButton::Unknown;
  }
}

GamepadAxis MapGamepadAxis(Uint8 axis) {
  switch (axis) {
    case SDL_GAMEPAD_AXIS_LEFTX: return GamepadAxis::LeftX;
    case SDL_GAMEPAD_AXIS_LEFTY: return GamepadAxis::LeftY;
    case SDL_GAMEPAD_AXIS_RIGHTX: return GamepadAxis::RightX;
    case SDL_GAMEPAD_AXIS_RIGHTY: return GamepadAxis::RightY;
    case SDL_GAMEPAD_AXIS_LEFT_TRIGGER: return GamepadAxis::LeftTrigger;
    case SDL_GAMEPAD_AXIS_RIGHT_TRIGGER: return GamepadAxis::RightTrigger;
    default: return GamepadAxis::Unknown;
  }
}

// Results of open-file dialogs. SDL may call back on another thread, and possibly after the
// window is gone, so the queue is shared and outlives either side.
struct DialogQueue {
  std::mutex mutex;
  std::deque<std::string> results;  // empty string = cancelled or failed
  bool open = false;
};

struct DialogRequest {
  std::shared_ptr<DialogQueue> queue;
  // SDL needs the filters alive until the callback runs.
  std::vector<std::string> names;
  std::vector<std::string> patterns;
  std::vector<SDL_DialogFileFilter> filters;
};

void SDLCALL OnDialogClosed(void* userdata, const char* const* files, int) {
  std::unique_ptr<DialogRequest> request(static_cast<DialogRequest*>(userdata));
  std::vector<std::string> chosen;
  if (!files) log::Error("[sdl] open-file dialog failed: {}", SDL_GetError());
  for (; files && *files; ++files) chosen.emplace_back(*files);
  if (chosen.empty()) chosen.emplace_back();  // cancelled
  std::lock_guard lock(request->queue->mutex);
  for (std::string& path : chosen) request->queue->results.push_back(std::move(path));
  request->queue->open = false;
}

class SdlWindow final : public Window {
public:
  ~SdlWindow() override {
#if defined(_WIN32)
    SDL_SetWindowsMessageHook(nullptr, nullptr);
#endif
    SDL_RemoveEventWatch(OnAppEvent, this);
    for (auto& [id, pad] : gamepads_) SDL_CloseGamepad(pad);
    gamepads_.clear();
    if (window_) SDL_DestroyWindow(window_);
  }

  bool Init(const WindowDesc& desc) {
    SDL_WindowFlags flags = SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if (desc.resizable) flags |= SDL_WINDOW_RESIZABLE;
    if (desc.hidden) flags |= SDL_WINDOW_HIDDEN;
#if defined(__ANDROID__)
    flags |= SDL_WINDOW_FULLSCREEN;  // over the system's bars
#endif
    if (desc.graphicsApi == GraphicsApi::Vulkan) flags |= SDL_WINDOW_VULKAN;
    window_ = SDL_CreateWindow(desc.title.c_str(), desc.width, desc.height, flags);
    if (!window_) {
      log::Error("SDL_CreateWindow failed: {}", SDL_GetError());
      return false;
    }
    SDL_AddEventWatch(OnAppEvent, this);
#if defined(_WIN32)
    SDL_SetWindowsMessageHook(OnMessage, this);
#endif
    return true;
  }

  void GetPixelSize(int& width, int& height) const override {
    SDL_GetWindowSizeInPixels(window_, &width, &height);
  }

  SurfaceInfo GetSurfaceInfo() const override {
    SurfaceInfo info;
    info.sdlWindow = window_;
#if defined(_WIN32)
    const SDL_PropertiesID props = SDL_GetWindowProperties(window_);
    info.kind = SurfaceInfo::Kind::Win32;
    info.handle0 = SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
    info.handle1 = SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WIN32_INSTANCE_POINTER, nullptr);
#else
    // TODO(Phase 2): Xlib, Wayland and Cocoa surfaces for the Linux and macOS ports.
#endif
    return info;
  }

  std::vector<DisplayMode> GetDisplayModes() const override {
    std::vector<DisplayMode> out;
    const SDL_DisplayID display = SDL_GetDisplayForWindow(window_);
    int count = 0;
    SDL_DisplayMode** modes = SDL_GetFullscreenDisplayModes(display, &count);
    if (!modes) return out;
    for (int i = 0; i < count; ++i) {
      const SDL_DisplayMode* m = modes[i];
      const int w = static_cast<int>(static_cast<float>(m->w) * m->pixel_density);
      const int h = static_cast<int>(static_cast<float>(m->h) * m->pixel_density);
      auto it = std::find_if(out.begin(), out.end(), [&](const DisplayMode& d) { return d.width == w && d.height == h; });
      if (it == out.end()) {
        out.push_back({w, h, m->refresh_rate});
      } else {
        it->refreshRate = std::max(it->refreshRate, m->refresh_rate);
      }
    }
    SDL_free(modes);
    std::sort(out.begin(), out.end(), [](const DisplayMode& a, const DisplayMode& b) {
      return a.width != b.width ? a.width > b.width : a.height > b.height;
    });
    return out;
  }

  int GetRefreshRate() const override {
    const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window_));
    return mode ? static_cast<int>(mode->refresh_rate + 0.5f) : 0;
  }

  bool HasFocus() const override { return (SDL_GetWindowFlags(window_) & SDL_WINDOW_INPUT_FOCUS) != 0; }

  void GetDesktopSize(int& width, int& height) const override {
    const SDL_DisplayMode* mode = SDL_GetDesktopDisplayMode(SDL_GetDisplayForWindow(window_));
    width = mode ? static_cast<int>(static_cast<float>(mode->w) * mode->pixel_density) : 0;
    height = mode ? static_cast<int>(static_cast<float>(mode->h) * mode->pixel_density) : 0;
  }

  void SetWindowMode(WindowMode mode, int width, int height) override {
#if defined(__ANDROID__)
    (void)mode, (void)width, (void)height;
    return;  // always the whole screen
#endif
    switch (mode) {
      case WindowMode::Windowed: {
        SDL_SetWindowFullscreen(window_, false);
        // SDL sizes windows in points; convert from the pixel size the caller asked for.
        const float density = std::max(1.0f, SDL_GetWindowPixelDensity(window_));
        SDL_SetWindowSize(window_, static_cast<int>(static_cast<float>(width) / density),
                          static_cast<int>(static_cast<float>(height) / density));
        SDL_SetWindowPosition(window_, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
        break;
      }
      case WindowMode::Borderless:
        SDL_SetWindowFullscreenMode(window_, nullptr);  // nullptr = borderless desktop
        SDL_SetWindowFullscreen(window_, true);
        break;
      case WindowMode::Fullscreen: {
        SDL_DisplayMode closest{};
        if (SDL_GetClosestFullscreenDisplayMode(SDL_GetDisplayForWindow(window_), width, height, 0.0f, true, &closest)) {
          SDL_SetWindowFullscreenMode(window_, &closest);
        } else {
          log::Warn("No fullscreen mode near {}x{}: {}", width, height, SDL_GetError());
          SDL_SetWindowFullscreenMode(window_, nullptr);
        }
        SDL_SetWindowFullscreen(window_, true);
        break;
      }
    }
  }

  void SetTextInput(bool enabled) override {
    if (enabled == textInput_) return;
    textInput_ = enabled;
    if (enabled) SDL_StartTextInput(window_);
    else SDL_StopTextInput(window_);
  }

  void ShowCursor(bool shown) override {
    if (shown == cursorShown_) return;
    cursorShown_ = shown;
    if (shown) SDL_ShowCursor();
    else SDL_HideCursor();
  }

  void SetRumble(u32 gamepadId, float low, float high, double seconds) override {
    const auto it = gamepads_.find(static_cast<SDL_JoystickID>(gamepadId));
    if (it == gamepads_.end()) return;
    const auto level = [](float v) { return static_cast<Uint16>(std::clamp(v, 0.0f, 1.0f) * 65535.0f); };
    SDL_RumbleGamepad(it->second, level(low), level(high), static_cast<Uint32>(seconds * 1000.0));
  }

  bool ShowOpenFileDialog(const std::vector<FileFilter>& filters, bool several) override {
    {
      std::lock_guard lock(dialogs_->mutex);
      if (dialogs_->open) return true;  // one at a time; the open one will still report back
      dialogs_->open = true;
    }
    auto request = std::make_unique<DialogRequest>();
    request->queue = dialogs_;
    request->names.reserve(filters.size());
    request->patterns.reserve(filters.size());
    for (const FileFilter& f : filters) {
      request->names.push_back(f.name);
      request->patterns.push_back(f.extensions);
    }
    for (size_t i = 0; i < filters.size(); ++i) {
      request->filters.push_back({request->names[i].c_str(), request->patterns[i].c_str()});
    }
    DialogRequest* raw = request.release();  // owned by the callback from here on
    SDL_ShowOpenFileDialog(OnDialogClosed, raw, window_, raw->filters.data(), static_cast<int>(raw->filters.size()), nullptr,
                           several);
    return true;
  }

  void PollEvents(std::vector<Event>& out) override {
    {
      std::lock_guard lock(dialogs_->mutex);
      while (!dialogs_->results.empty()) {
        Event ev;
        ev.type = EventType::FileChosen;
        ev.path = std::move(dialogs_->results.front());
        dialogs_->results.pop_front();
        out.push_back(std::move(ev));
      }
    }
    const float density = SDL_GetWindowPixelDensity(window_);
    SDL_Event e;
    SDL_PumpEvents();  // where a phone's app waits while the player is in another
    if (returned_.exchange(false)) {
      Event ev;
      ev.type = EventType::Returned;
      out.push_back(ev);
    }
    while (SDL_PollEvent(&e)) {
      Event ev;
      switch (e.type) {
        case SDL_EVENT_QUIT:
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
          ev.type = EventType::Quit;
          out.push_back(ev);
          break;
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
          ev.type = EventType::WindowResized;
          ev.width = e.window.data1;
          ev.height = e.window.data2;
          out.push_back(ev);
          break;
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
          ev.type = e.type == SDL_EVENT_KEY_DOWN ? EventType::KeyDown : EventType::KeyUp;
          ev.key = MapKey(e.key.scancode);
          ev.repeat = e.key.repeat;
          if (ev.key != Key::Unknown) out.push_back(ev);
          break;
        case SDL_EVENT_MOUSE_MOTION:
          ev.type = EventType::MouseMove;
          ev.x = e.motion.x * density;
          ev.y = e.motion.y * density;
          out.push_back(ev);
          break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
          ev.type = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN ? EventType::MouseButtonDown : EventType::MouseButtonUp;
          ev.mouseButton = MapMouseButton(e.button.button);
          ev.fromTouch = e.button.which == SDL_TOUCH_MOUSEID;
          ev.x = e.button.x * density;
          ev.y = e.button.y * density;
          out.push_back(ev);
          break;
        case SDL_EVENT_FINGER_DOWN:
        case SDL_EVENT_FINGER_MOTION:
        case SDL_EVENT_FINGER_UP:
        case SDL_EVENT_FINGER_CANCELED: {
          int width = 0, height = 0;
          GetPixelSize(width, height);
          ev.type = e.type == SDL_EVENT_FINGER_DOWN ? EventType::TouchDown : e.type == SDL_EVENT_FINGER_MOTION ? EventType::TouchMove : EventType::TouchUp;
          ev.touchId = static_cast<u64>(e.tfinger.fingerID);
          ev.x = e.tfinger.x * static_cast<float>(width);
          ev.y = e.tfinger.y * static_cast<float>(height);
          out.push_back(ev);
          break;
        }
        case SDL_EVENT_MOUSE_WHEEL:
          ev.type = EventType::MouseWheel;
          ev.x = e.wheel.x;
          ev.y = e.wheel.y;
          out.push_back(ev);
          break;
        case SDL_EVENT_GAMEPAD_ADDED: {
          SDL_Gamepad* pad = SDL_OpenGamepad(e.gdevice.which);
          if (pad) {
            gamepads_[e.gdevice.which] = pad;
            ev.type = EventType::GamepadConnected;
            ev.gamepadId = static_cast<u32>(e.gdevice.which);
            const char* name = SDL_GetGamepadName(pad);
            ev.text = name ? name : "";
            log::Info("Gamepad connected: {}", ev.text);
            out.push_back(ev);
          }
          break;
        }
        case SDL_EVENT_GAMEPAD_REMOVED: {
          auto it = gamepads_.find(e.gdevice.which);
          if (it != gamepads_.end()) {
            const char* name = SDL_GetGamepadName(it->second);
            ev.text = name ? name : "";
            log::Info("Gamepad disconnected: {}", ev.text);
            SDL_CloseGamepad(it->second);
            gamepads_.erase(it);
          }
          ev.type = EventType::GamepadDisconnected;
          ev.gamepadId = static_cast<u32>(e.gdevice.which);
          out.push_back(ev);
          break;
        }
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        case SDL_EVENT_GAMEPAD_BUTTON_UP:
          ev.type = e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ? EventType::GamepadButtonDown : EventType::GamepadButtonUp;
          ev.gamepadId = static_cast<u32>(e.gbutton.which);
          ev.gamepadButton = MapGamepadButton(e.gbutton.button);
#if defined(_WIN32)
          controllerUsed_ = SDL_GetTicks();
#endif
          if (ev.gamepadButton != GamepadButton::Unknown) out.push_back(ev);
          break;
        case SDL_EVENT_GAMEPAD_AXIS_MOTION:
          ev.type = EventType::GamepadAxisMotion;
          ev.gamepadId = static_cast<u32>(e.gaxis.which);
          ev.gamepadAxis = MapGamepadAxis(e.gaxis.axis);
          ev.axisValue = static_cast<float>(e.gaxis.value) / 32767.0f;
          if (ev.gamepadAxis != GamepadAxis::Unknown) out.push_back(ev);
          break;
        case SDL_EVENT_TEXT_INPUT:
          if (e.text.text && *e.text.text) {
            ev.type = EventType::TextInput;
            ev.text = e.text.text;
            out.push_back(ev);
          }
          break;
        case SDL_EVENT_DROP_FILE:
          if (e.drop.data) {
            ev.type = EventType::FileDropped;
            ev.path = e.drop.data;
            out.push_back(ev);
          }
          break;
        default:
          break;
      }
    }
  }

private:
  // SDL tells of the app leaving and coming back only this way, never in its queue.
  static bool SDLCALL OnAppEvent(void* self, SDL_Event* event) {
    if (event->type == SDL_EVENT_DID_ENTER_FOREGROUND) static_cast<SdlWindow*>(self)->returned_ = true;
    return true;
  }

#if defined(_WIN32)
  // Steam's desktop layout also types with every controller while the window of a program that Steam didn't start has the
  // focus: Start is Escape, the sticks are the arrows. We hear the controllers ourselves, and know whose each is, so those keys
  // are left out: made by a program, of those that such a layout has, as a controller is in use. Other programs' keys, such as
  // an on-screen keyboard's, stay.
  static bool SDLCALL OnMessage(void* self, MSG* message) {
    if (message->message != WM_KEYDOWN && message->message != WM_SYSKEYDOWN) return true;
    switch (message->wParam) {
      case VK_ESCAPE: case VK_RETURN: case VK_SPACE: case VK_TAB: case VK_BACK: case VK_UP: case VK_DOWN: case VK_LEFT: case VK_RIGHT:
      case VK_PRIOR: case VK_NEXT: case VK_SHIFT: case VK_CONTROL: case VK_MENU: break;
      default: return true;
    }
    INPUT_MESSAGE_SOURCE source{};
    const bool typed = !GetCurrentInputMessageSource(&source) || source.originId != IMO_INJECTED;  // before anything else takes a message
    if (!static_cast<SdlWindow*>(self)->ControllerInUse()) return true;
    log::Detail("Key {:#x} from {} while a controller is in use{}", message->wParam, static_cast<int>(source.originId), typed ? "" : ": left out");
    return typed;
  }

  bool ControllerInUse() {
    constexpr Uint64 kJustNow = 250;  // ms: the key may come after the button was let go
    constexpr Sint16 kPushed = 8000;
    SDL_UpdateGamepads();  // the key may also be here before the button is
    for (const auto& [id, pad] : gamepads_) {
      bool used = false;
      for (int b = 0; b < SDL_GAMEPAD_BUTTON_COUNT; ++b) used = used || SDL_GetGamepadButton(pad, static_cast<SDL_GamepadButton>(b));
      for (int a = 0; a < SDL_GAMEPAD_AXIS_COUNT; ++a) {
        const int at = SDL_GetGamepadAxis(pad, static_cast<SDL_GamepadAxis>(a));
        used = used || at > kPushed || at < -kPushed;
      }
      if (used) controllerUsed_ = SDL_GetTicks();
    }
    return controllerUsed_ && SDL_GetTicks() - controllerUsed_ < kJustNow;
  }
  Uint64 controllerUsed_ = 0;  // SDL_GetTicks then
#endif

  std::atomic<bool> returned_{false};
  SDL_Window* window_ = nullptr;
  bool textInput_ = false;
  bool cursorShown_ = true;
  std::unordered_map<SDL_JoystickID, SDL_Gamepad*> gamepads_;
  std::shared_ptr<DialogQueue> dialogs_ = std::make_shared<DialogQueue>();
};

}  // namespace

bool Init(bool verbose, bool controllers) {
  if (g_initialised) return true;
  SDL_SetLogOutputFunction(SdlLogOutput, nullptr);
  if (verbose) {
    SDL_SetLogPriorities(SDL_LOG_PRIORITY_DEBUG);
    SDL_SetLogPriority(SDL_LOG_CATEGORY_INPUT, SDL_LOG_PRIORITY_INFO);  // it lists controllers by their serial numbers
  }
#if defined(__ANDROID__)
  SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");  // to us, as Escape, instead of closing the app
  SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
#elif defined(__linux__)
  // Steam Input doesn't always switch to the gamepad layout for Wayland windows.
  if (std::getenv("SteamGameId")) SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "x11,wayland");
#endif
  if (!SDL_Init(controllers ? SDL_INIT_VIDEO | SDL_INIT_GAMEPAD : SDL_INIT_VIDEO)) {
    log::Error("SDL_Init failed: {}", SDL_GetError());
    return false;
  }
  g_initialised = true;
  log::Debug("Video: {}, {}", SDL_GetCurrentVideoDriver() ? SDL_GetCurrentVideoDriver() : "none", controllers ? "gamepads ready" : "no gamepads");
  int displays = 0;
  if (SDL_DisplayID* const ids = SDL_GetDisplays(&displays)) {
    for (int i = 0; i < displays; ++i) {
      if (const SDL_DisplayMode* mode = SDL_GetDesktopDisplayMode(ids[i])) log::Debug("Display {}: {}x{} at {:.0f} Hz, scaled {:.2f}", i + 1, mode->w, mode->h, mode->refresh_rate, SDL_GetDisplayContentScale(ids[i]));
    }
    SDL_free(ids);
  }
  return true;
}

void Shutdown() {
  if (!g_initialised) return;
  SDL_Quit();
  g_initialised = false;
}

void SetBackgroundControllers(bool on) {
  static bool was = false;
  if (on == was) return;
  was = on;
  SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, on ? "1" : "0");  // SDL looks at it whenever it changes
}

bool HasTouchScreen() {
#if defined(_WIN32)
  // SDL knows of one only once it was touched. A pen tablet counts as a touch point, but not as one of these.
  if (GetSystemMetrics(SM_DIGITIZER) & (NID_INTEGRATED_TOUCH | NID_EXTERNAL_TOUCH)) return true;
#endif
  int count = 0;
  SDL_TouchID* ids = SDL_GetTouchDevices(&count);
  SDL_free(ids);
  return ids && count > 0;
}

std::unique_ptr<Window> Window::Create(const WindowDesc& desc) {
  auto window = std::make_unique<SdlWindow>();
  if (!window->Init(desc)) return nullptr;
  return window;
}

}  // namespace ssx::platform
