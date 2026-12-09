#pragma once

namespace ssx::platform {

// Opaque description of a window's native presentation surface. The platform
// layer fills it in; render backends turn it into an API-specific surface
// (for example a VkSurfaceKHR). No OS or windowing-library types appear here.
struct SurfaceInfo {
  enum class Kind { None, Win32, Xlib, Wayland, Cocoa, Android };

  Kind kind = Kind::None;
  // Win32:   handle0 = HWND,    handle1 = HINSTANCE
  // Xlib:    handle0 = Display*, handle1 = Window (as integer)
  // Wayland: handle0 = wl_display*, handle1 = wl_surface*
  // Cocoa:   handle0 = CAMetalLayer* (or NSView*)
  void* handle0 = nullptr;
  void* handle1 = nullptr;

  // The SDL window when the platform backend is SDL, for render backends built on SDL
  // (SDL_GPU). Opaque here; only engine/rhi/src/sdlgpu/ may interpret it.
  void* sdlWindow = nullptr;
};

}  // namespace ssx::platform
