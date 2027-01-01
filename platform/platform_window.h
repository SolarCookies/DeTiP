#pragma once

// The game's window. The platform layer makes the window and nothing graphical: the renderer makes its own device and
// swapchain from NativeHandle (docs/native_renderer.md, 5.2) and follows size changes through TakeResize.
//
// There is one window. Its events (size, minimise, focus, close) arrive through platform::PumpEvents once a frame. While
// the system sizes or moves it, its own loop holds PumpEvents, and the live resize callback is called from inside it.

#include <cstdint>
#include <filesystem>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

namespace detip::native::platform {

struct WindowDesc {
  std::string title = "DeTiP";
  uint32_t width = 1280;   // the client area, in window coordinates
  uint32_t height = 720;
  bool fullscreen = false;  // borderless at the desktop's size
  bool resizable = true;
  bool hidden = false;      // made hidden, shown later with Show
  // Made for OpenGL (SDL_WINDOW_OPENGL), so a renderer backend may make an OpenGL context on it; Vulkan and Direct3D
  // draw on it as well. Where the system cannot make one (no OpenGL library), the window is made without.
  bool opengl = false;
};


// What the renderer needs to make a swapchain. On Windows `window` is the HWND and `display` the HINSTANCE; on X11
// `window` is the window number and `display` the Display; on Wayland the wl_surface and wl_display; on macOS the
// NSWindow.
struct WindowHandle {
  enum class Type : uint8_t { kNone, kWin32, kX11, kWayland, kCocoa };
  Type type = Type::kNone;
  void* window = nullptr;
  void* display = nullptr;
};

class Window {
 public:
  Window() = default;
  ~Window();
  Window(const Window&) = delete;
  Window& operator=(const Window&) = delete;

  // Makes the window. False (and logged) when it cannot; a second window is refused.
  bool Create(const WindowDesc& desc);
  void Destroy();
  bool IsOpen() const { return window_ != nullptr; }

  void Show();
  void SetTitle(const std::string& title);
  // Sets the client area in window coordinates; ignored while fullscreen.
  void SetSize(uint32_t width, uint32_t height);
  void SetFullscreen(bool fullscreen);
  bool IsFullscreen() const { return fullscreen_; }

  // The client area in window coordinates and in pixels (they differ on a high density display).
  uint32_t Width() const { return width_; }
  uint32_t Height() const { return height_; }
  uint32_t PixelWidth() const { return pixelWidth_; }
  uint32_t PixelHeight() const { return pixelHeight_; }

  bool IsMinimised() const { return minimised_; }
  bool HasFocus() const { return focused_; }
  // The user asked to close the window (its close box, Alt+F4). Also makes platform::QuitRequested true.
  bool CloseRequested() const { return closeRequested_; }

  // True once after the pixel size changed, with the new size: the renderer resizes its swapchain then.
  bool TakeResize(uint32_t& pixelWidth, uint32_t& pixelHeight);

  // The files dropped on the window since the last call, for the thread that pumps events.
  std::vector<std::filesystem::path> TakeDroppedFiles() { return std::exchange(droppedFiles_, {}); }
  // A file as if it was dropped on the window, for a test run.
  void DropFile(std::filesystem::path file) { droppedFiles_.push_back(std::move(file)); }

  // A live resize. While the system runs its own loop to size or move the window (dragging its edge or title bar, or
  // its title bar menu, on Windows), PumpEvents does not return until the loop ends, so the program's frames would
  // stop. The callback is called from inside that loop on each tick of its timer (asked for every 10 ms, which the
  // system's timer makes about 15.6), on the thread that pumps events, with the window's drawable size in pixels (never
  // while minimised). It is called where SDL's own main callbacks run an iteration of the program, outside every lock
  // of SDL's, so it may run a frame of the program when the pump the loop holds was called between two frames. A
  // PumpEvents called from inside it takes the events the loop has queued (the window's new sizes among them) and leaves
  // the system's messages to the loop. Null stops the calls. Windows only: no other system runs such a loop yet.
  using LiveResizeCallback = void (*)(uint32_t pixelWidth, uint32_t pixelHeight, void* user);
  void SetLiveResizeCallback(LiveResizeCallback callback, void* user);

  // For unattended tests: the window's edge dragged until its client area is `width` by `height` (window coordinates)
  // over `milliseconds`, the way a player's drag does it but without the mouse. At the next PumpEvents a size loop is
  // run inside it the way the system runs its own (WM_ENTERSIZEMOVE, the window sized a step at a time with the
  // messages dispatched between steps, WM_EXITSIZEMOVE), so PumpEvents is held and the live resize callback ticks as in
  // a real drag. Ignored while fullscreen or while a drag runs. Windows only; elsewhere the window is just resized.
  void Drag(uint32_t width, uint32_t height, uint32_t milliseconds);

  // The refresh rate of the display the window is on, in Hz; 60 when it cannot be told.
  float DisplayRefreshRate() const;

  WindowHandle NativeHandle() const;

  // The SDL_Window, for the platform layer's own use (input's relative mouse mode, an ImGui backend).
  void* SdlWindow() const { return window_; }

  // The window events and the dropped files platform::PumpEvents hands over. Takes an SDL_Event.
  void HandleEvent(const void* sdlEvent);
  // A message of the system's for the window, before SDL handles it (SDL's Windows message hook), for the live resize
  // and the test drag. False when it was handled here, so SDL drops it. Takes a MSG.
  bool HandleSystemMessage(void* message);

  // The one open window, or null.
  static Window* Main();

 private:
  void RefreshSize();
  void RunDrag();

  void* window_ = nullptr;  // the SDL_Window
  uint32_t width_ = 0;
  uint32_t height_ = 0;
  uint32_t pixelWidth_ = 0;
  uint32_t pixelHeight_ = 0;
  bool fullscreen_ = false;
  bool minimised_ = false;
  bool focused_ = false;
  bool closeRequested_ = false;
  bool resized_ = false;
  std::vector<std::filesystem::path> droppedFiles_;
  // The live resize and the test drag: the pumping thread's own, as the window's messages are handled on it.
  LiveResizeCallback liveResize_ = nullptr;
  void* liveResizeUser_ = nullptr;
  uint32_t dragWidth_ = 0;  // the drag asked for, in window coordinates, started by the next pump
  uint32_t dragHeight_ = 0;
  uint32_t dragMilliseconds_ = 0;
  bool dragging_ = false;
};

// A message box for the player, over `parent` when there is one, with the buttons given (the first the default): the
// index of the one pressed, or -1 when the box could not be shown.
enum class MessageKind : uint8_t { kError, kWarning, kInformation };
int ShowMessage(MessageKind kind, const std::string& title, const std::string& text, std::initializer_list<const char*> buttons, const Window* parent);

// The system's screen saver and display sleep allowed or held off. SDL holds them off from start while a window is
// open; the game asks for this as the console's XEnableScreenSaver.
void SetScreenSaverEnabled(bool enabled);

// The height in pixels of what the window is drawn in, its width in the window's shape, where the system can scale that to
// the screen at no cost to the game; 0 for the screen's own size. The window's size follows as a resize. Android only;
// elsewhere the present scales the frame.
void SetSurfaceLines(uint32_t lines);

}  // namespace detip::native::platform
