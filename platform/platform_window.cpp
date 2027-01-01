#include "platform/platform_window.h"

#include <chrono>
#include <cstring>
#include <vector>

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_messagebox.h>
#include <SDL3/SDL_system.h>
#include <SDL3/SDL_video.h>

#if defined(_WIN32)
#include <windows.h>
#endif

#include "platform/platform_android.h"
#include "platform/platform_log.h"
#if defined(__SWITCH__)
#include "platform/platform_switch.h"
#endif

namespace detip::native::platform {
namespace {

Window* gMainWindow = nullptr;

SDL_Window* AsSdl(void* window) {
  return static_cast<SDL_Window*>(window);
}

#if defined(_WIN32)

// The message that starts a test drag (Window::Drag), posted to the window and taken by the hook in the next pump.
UINT DragMessage() {
  static const UINT message = RegisterWindowMessageW(L"DeTiP.Window.Drag");
  return message;
}

HWND AsHwnd(void* window) {
  return static_cast<HWND>(SDL_GetPointerProperty(SDL_GetWindowProperties(AsSdl(window)), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
}

// SDL's Windows message hook: every message SDL's pump takes, before it is dispatched, and every message for the window
// while the system's size or menu loop runs (dispatched by that loop), before SDL's window procedure handles it. No
// lock of SDL's is held in either.
bool SDLCALL HookSystemMessage(void* user, MSG* message) {
  return static_cast<Window*>(user)->HandleSystemMessage(message);
}

// The thread's messages dispatched one at a time for `time`, waiting for more between them, as a modal loop does. The
// time is checked before each one: a timer whose ticks take longer than its period (a frame run at each) always has
// another due, and in the system's own loop a mouse move comes before it. A quit is posted again for the program's
// own pump to see.
void DispatchMessagesFor(std::chrono::milliseconds time) {
  const std::chrono::steady_clock::time_point until = std::chrono::steady_clock::now() + time;
  for (;;) {
    const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(until - std::chrono::steady_clock::now());
    if (left.count() <= 0) return;
    MSG message;
    if (!PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
      MsgWaitForMultipleObjects(0, nullptr, FALSE, static_cast<DWORD>(left.count()), QS_ALLINPUT);
      continue;
    }
    if (message.message == WM_QUIT) {
      PostQuitMessage(static_cast<int>(message.wParam));
      return;
    }
    TranslateMessage(&message);
    DispatchMessageW(&message);
  }
}

#endif

}  // namespace

Window::~Window() {
  Destroy();
}

Window* Window::Main() {
  return gMainWindow;
}

bool Window::Create(const WindowDesc& desc) {
  if (gMainWindow) {
    LogError("window: there is already a window");
    return false;
  }
  SDL_WindowFlags flags = SDL_WINDOW_HIGH_PIXEL_DENSITY;
  if (desc.resizable) flags |= SDL_WINDOW_RESIZABLE;
  if (desc.hidden) flags |= SDL_WINDOW_HIDDEN;
  SDL_Window* window = SDL_CreateWindow(desc.title.c_str(), static_cast<int>(desc.width), static_cast<int>(desc.height), flags | (desc.opengl ? SDL_WINDOW_OPENGL : 0));
  if (!window && desc.opengl) {
    LogWarn("window: no window for OpenGL ({}), so one without", SDL_GetError());
    window = SDL_CreateWindow(desc.title.c_str(), static_cast<int>(desc.width), static_cast<int>(desc.height), flags);
  }
  if (!window) {
    LogError("window: SDL_CreateWindow failed: {}", SDL_GetError());
    return false;
  }
  window_ = window;
  gMainWindow = this;
#if defined(_WIN32)
  SDL_SetWindowsMessageHook(HookSystemMessage, this);
#endif
  focused_ = (SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS) != 0;
  if (desc.fullscreen) SetFullscreen(true);
  RefreshSize();
  resized_ = false;
  LogInfo("window: {}x{} ({}x{} pixels){}", width_, height_, pixelWidth_, pixelHeight_, fullscreen_ ? ", fullscreen" : "");
  return true;
}

void Window::Destroy() {
  if (!window_) return;
#if defined(_WIN32)
  SDL_SetWindowsMessageHook(nullptr, nullptr);
#endif
  SDL_DestroyWindow(AsSdl(window_));
  window_ = nullptr;
  if (gMainWindow == this) gMainWindow = nullptr;
}

void Window::Show() {
  if (window_) SDL_ShowWindow(AsSdl(window_));
}

void Window::SetTitle(const std::string& title) {
  if (window_) SDL_SetWindowTitle(AsSdl(window_), title.c_str());
}

void Window::SetSize(uint32_t width, uint32_t height) {
  if (window_ && !fullscreen_) SDL_SetWindowSize(AsSdl(window_), static_cast<int>(width), static_cast<int>(height));
}

void Window::SetFullscreen(bool fullscreen) {
  if (!window_) return;
  // A null mode is borderless fullscreen at the desktop's size, which needs no mode change.
  SDL_SetWindowFullscreenMode(AsSdl(window_), nullptr);
  if (SDL_SetWindowFullscreen(AsSdl(window_), fullscreen)) {
    fullscreen_ = fullscreen;
  } else {
    LogWarn("window: fullscreen {} failed: {}", fullscreen ? "on" : "off", SDL_GetError());
  }
}

bool Window::TakeResize(uint32_t& pixelWidth, uint32_t& pixelHeight) {
  if (!resized_) return false;
  resized_ = false;
  pixelWidth = pixelWidth_;
  pixelHeight = pixelHeight_;
  return true;
}

float Window::DisplayRefreshRate() const {
  if (!window_) return 60.0f;
  const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(AsSdl(window_)));
  return mode && mode->refresh_rate > 0.0f ? mode->refresh_rate : 60.0f;
}

WindowHandle Window::NativeHandle() const {
  WindowHandle handle;
  if (!window_) return handle;
  const SDL_PropertiesID properties = SDL_GetWindowProperties(AsSdl(window_));
  const char* driver = SDL_GetCurrentVideoDriver();
  if (!driver) return handle;
  if (std::strcmp(driver, "windows") == 0) {
    handle.type = WindowHandle::Type::kWin32;
    handle.window = SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
    handle.display = SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WIN32_INSTANCE_POINTER, nullptr);
  } else if (std::strcmp(driver, "x11") == 0) {
    handle.type = WindowHandle::Type::kX11;
    handle.window = reinterpret_cast<void*>(static_cast<uintptr_t>(SDL_GetNumberProperty(properties, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0)));
    handle.display = SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, nullptr);
  } else if (std::strcmp(driver, "wayland") == 0) {
    handle.type = WindowHandle::Type::kWayland;
    handle.window = SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, nullptr);
    handle.display = SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER, nullptr);
  } else if (std::strcmp(driver, "cocoa") == 0) {
    handle.type = WindowHandle::Type::kCocoa;
    handle.window = SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr);
  }
  return handle;
}

void Window::HandleEvent(const void* sdlEvent) {
  const SDL_Event& event = *static_cast<const SDL_Event*>(sdlEvent);
  if (event.type == SDL_EVENT_DROP_FILE) {
    if (event.drop.data) droppedFiles_.emplace_back(reinterpret_cast<const char8_t*>(event.drop.data));
    return;
  }
  if (!window_ || event.window.windowID != SDL_GetWindowID(AsSdl(window_))) return;
  switch (event.type) {
    case SDL_EVENT_WINDOW_RESIZED:
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED: RefreshSize(); break;
    case SDL_EVENT_WINDOW_MINIMIZED: minimised_ = true; break;
    case SDL_EVENT_WINDOW_RESTORED:
    case SDL_EVENT_WINDOW_MAXIMIZED: minimised_ = false; break;
    case SDL_EVENT_WINDOW_FOCUS_GAINED: focused_ = true; break;
    case SDL_EVENT_WINDOW_FOCUS_LOST: focused_ = false; break;
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED: closeRequested_ = true; break;
    case SDL_EVENT_WINDOW_ENTER_FULLSCREEN: fullscreen_ = true; break;
    case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN: fullscreen_ = false; break;
    default: break;
  }
}

void Window::SetLiveResizeCallback(LiveResizeCallback callback, void* user) {
  liveResize_ = callback;
  liveResizeUser_ = user;
}

void Window::Drag(uint32_t width, uint32_t height, uint32_t milliseconds) {
  if (!window_ || fullscreen_ || dragging_) return;
#if defined(_WIN32)
  dragWidth_ = width;
  dragHeight_ = height;
  dragMilliseconds_ = milliseconds;
  PostMessageW(AsHwnd(window_), DragMessage(), 0, 0);
#else
  (void)milliseconds;
  SetSize(width, height);
#endif
}

bool Window::HandleSystemMessage(void* message) {
#if defined(_WIN32)
  const MSG& msg = *static_cast<const MSG*>(message);
  if (!window_ || msg.hwnd != AsHwnd(window_)) return true;
  if (msg.message == DragMessage()) {
    if (!dragging_) RunDrag();
    return false;
  }
  // The only timer SDL sets on the window is its live resize timer, set while the system's size or menu loop runs
  // (WM_ENTERSIZEMOVE, WM_ENTERMENULOOP) and killed as it ends. SDL's own handling of the tick follows this hook.
  if (msg.message != WM_TIMER || !liveResize_ || (SDL_GetWindowFlags(AsSdl(window_)) & SDL_WINDOW_MINIMIZED)) return true;
  int pixelWidth = 0;
  int pixelHeight = 0;
  SDL_GetWindowSizeInPixels(AsSdl(window_), &pixelWidth, &pixelHeight);
  if (pixelWidth > 0 && pixelHeight > 0) liveResize_(static_cast<uint32_t>(pixelWidth), static_cast<uint32_t>(pixelHeight), liveResizeUser_);
#else
  (void)message;
#endif
  return true;
}

void Window::RunDrag() {
#if defined(_WIN32)
  // A player's drag moves the mouse about once a frame, and the system's loop sizes the window at each move.
  constexpr std::chrono::milliseconds kStep{16};
  const HWND hwnd = AsHwnd(window_);
  RECT client = {};
  RECT outer = {};
  GetClientRect(hwnd, &client);
  GetWindowRect(hwnd, &outer);
  // Win32 sizes the window in pixels; the drag's size is in window coordinates, as SetSize's is.
  const double scale = width_ != 0 ? static_cast<double>(pixelWidth_) / width_ : 1.0;
  const int borderWidth = (outer.right - outer.left) - (client.right - client.left);
  const int borderHeight = (outer.bottom - outer.top) - (client.bottom - client.top);
  const int fromWidth = client.right - client.left;
  const int fromHeight = client.bottom - client.top;
  const int toWidth = static_cast<int>(dragWidth_ * scale + 0.5);
  const int toHeight = static_cast<int>(dragHeight_ * scale + 0.5);
  LogInfo("window: dragged from {} by {} to {} by {} pixels over {} ms (a test drag)", fromWidth, fromHeight, toWidth, toHeight, dragMilliseconds_);
  dragging_ = true;
  SendMessageW(hwnd, WM_ENTERSIZEMOVE, 0, 0);
  const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
  for (bool last = false; !last;) {
    const double elapsed = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    const double along = dragMilliseconds_ != 0 && elapsed < dragMilliseconds_ ? elapsed / dragMilliseconds_ : 1.0;
    last = along >= 1.0;
    const int width = fromWidth + static_cast<int>((toWidth - fromWidth) * along);
    const int height = fromHeight + static_cast<int>((toHeight - fromHeight) * along);
    SetWindowPos(hwnd, nullptr, 0, 0, width + borderWidth, height + borderHeight, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    DispatchMessagesFor(kStep);
  }
  SendMessageW(hwnd, WM_EXITSIZEMOVE, 0, 0);
  dragging_ = false;
#endif
}

void Window::RefreshSize() {
  int width = 0;
  int height = 0;
  int pixelWidth = 0;
  int pixelHeight = 0;
  SDL_GetWindowSize(AsSdl(window_), &width, &height);
  SDL_GetWindowSizeInPixels(AsSdl(window_), &pixelWidth, &pixelHeight);
  width_ = static_cast<uint32_t>(width);
  height_ = static_cast<uint32_t>(height);
  if (static_cast<uint32_t>(pixelWidth) != pixelWidth_ || static_cast<uint32_t>(pixelHeight) != pixelHeight_) resized_ = true;
  pixelWidth_ = static_cast<uint32_t>(pixelWidth);
  pixelHeight_ = static_cast<uint32_t>(pixelHeight);
}

int ShowMessage(MessageKind kind, const std::string& title, const std::string& text, std::initializer_list<const char*> buttons, const Window* parent) {
  std::vector<SDL_MessageBoxButtonData> data;
  int id = 0;
  for (const char* label : buttons) {
    const SDL_MessageBoxButtonFlags flags = id == 0 ? SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT | SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT : 0;
    data.push_back({flags, id++, label});
  }
  SDL_MessageBoxData box = {};
  box.flags = kind == MessageKind::kError ? SDL_MESSAGEBOX_ERROR : kind == MessageKind::kWarning ? SDL_MESSAGEBOX_WARNING : SDL_MESSAGEBOX_INFORMATION;
  box.window = parent ? AsSdl(parent->SdlWindow()) : nullptr;
  box.title = title.c_str();
  box.message = text.c_str();
  box.numbuttons = static_cast<int>(data.size());
  box.buttons = data.data();
  int pressed = -1;
  if (!SDL_ShowMessageBox(&box, &pressed)) {
    LogWarn("window: a message box could not be shown: {}", SDL_GetError());
    return -1;
  }
  return pressed;
}

void SetScreenSaverEnabled(bool enabled) {
#if defined(__SWITCH__)
  SwitchSetAutoSleep(enabled);  // SDL's part for the console has nothing for it
#endif
  if (enabled) {
    SDL_EnableScreenSaver();
  } else {
    SDL_DisableScreenSaver();
  }
}

void SetSurfaceLines([[maybe_unused]] uint32_t lines) {
#if defined(__ANDROID__)
  AndroidSetSurfaceLines(lines);
#endif
}

}  // namespace detip::native::platform
