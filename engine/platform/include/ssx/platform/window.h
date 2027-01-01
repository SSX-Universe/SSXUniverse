#pragma once

#include "ssx/platform/event.h"
#include "ssx/platform/surface.h"

#include <memory>
#include <string>
#include <vector>

namespace ssx::platform {

// Which graphics API will present to the window. Some platforms must know this
// when the window is created.
enum class GraphicsApi { None, Vulkan, D3D12, Software };

// A file type offered by an open-file dialog.
struct FileFilter {
  std::string name;        // shown to the player, e.g. "Disc images"
  std::string extensions;  // ';'-separated, without dots, e.g. "iso" or "iso;bin"; "*" for all files
};

struct WindowDesc {
  std::string title = "SSX Universe";
  int width = 1280;
  int height = 720;
  bool resizable = true;
  bool hidden = false;  // never shown and never takes the focus; it can still be rendered to (test runs)
  GraphicsApi graphicsApi = GraphicsApi::None;
};

enum class WindowMode { Windowed, Borderless, Fullscreen };

// A resolution the window's display supports in exclusive fullscreen.
struct DisplayMode {
  int width = 0;
  int height = 0;
  float refreshRate = 0.0f;  // Hz, 0 if unknown
};

// Initialises and shuts down the platform layer. Call Init before creating windows.
// With `verbose` the system library underneath logs all it has to say, such as why a graphics card won't do.
// Without controllers none is opened, read or shaken (test runs, while somebody plays something else).
bool Init(bool verbose = false, bool controllers = true);
void Shutdown();
// Whether controllers are heard while no window of ours has the focus; at first they aren't. Buttons let go always are.
// Cheap to call every frame.
void SetBackgroundControllers(bool on);
// Whether the machine has a touch screen, as far as the system says; one may only be known of once it is touched.
bool HasTouchScreen();

class Window {
public:
  virtual ~Window() = default;

  // Appends pending events to `out`. Mouse positions are reported in pixels.
  virtual void PollEvents(std::vector<Event>& out) = 0;
  virtual void GetPixelSize(int& width, int& height) const = 0;
  virtual SurfaceInfo GetSurfaceInfo() const = 0;

  // Fullscreen modes of the display the window is on, largest first. Duplicate
  // resolutions at different refresh rates are collapsed to the highest rate.
  virtual std::vector<DisplayMode> GetDisplayModes() const = 0;
  // How often the window's display refreshes now, in whole Hz (59.94 gives 60); 0 if unknown.
  virtual int GetRefreshRate() const = 0;
  // Whether it is the one the player is using (it takes the keyboard).
  virtual bool HasFocus() const = 0;
  // Size of the desktop on the window's display, in pixels.
  virtual void GetDesktopSize(int& width, int& height) const = 0;
  // Windowed: `width` x `height` window. Borderless: covers the desktop, size ignored.
  // Fullscreen: exclusive mode closest to `width` x `height`.
  virtual void SetWindowMode(WindowMode mode, int width, int height) = 0;

  // Turns OS text input (and any on-screen keyboard or input method) on or off. While on,
  // typed characters arrive as TextInput events. Cheap to call every frame.
  virtual void SetTextInput(bool enabled) = 0;

  // Whether the mouse's cursor is seen over the window. Cheap to call every frame.
  virtual void ShowCursor(bool shown) = 0;

  // Runs a controller's motors, the strong slow one (`low`) and the weak fast one (`high`), each 0 to 1, until the next
  // call or for `seconds`. Does nothing for a controller without motors or one that is gone.
  virtual void SetRumble(u32 gamepadId, float low, float high, double seconds) = 0;

  // Opens the system's open-file dialog for one file, or `several`, without blocking. The result arrives
  // later as a FileChosen event, one for each file. A request while one is open is ignored. Returns false if
  // this platform has no such dialog; callers must offer another way in that case.
  virtual bool ShowOpenFileDialog(const std::vector<FileFilter>& filters, bool several = false) = 0;

  // Returns nullptr on failure (the reason is logged).
  static std::unique_ptr<Window> Create(const WindowDesc& desc);
};

}  // namespace ssx::platform
