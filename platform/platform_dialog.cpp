#include "platform/platform_dialog.h"

#include <array>
#include <mutex>
#include <string_view>
#include <utility>

#include <SDL3/SDL_dialog.h>
#include <SDL3/SDL_error.h>

#include "platform/platform_log.h"
#include "platform/platform_window.h"

#if defined(SDL_PLATFORM_IOS)
#include "platform/platform_ios.h"
#endif

namespace detip::native::platform {

namespace {

// What the dialogs answer, which on some systems comes on a thread of their own.
std::mutex gMutex;
std::optional<std::filesystem::path> gChosen;

// The filters of the open dialog, which SDL reads until it has closed.
std::string gKind;
std::string gExtension;
std::array<SDL_DialogFileFilter, 2> gFilters;

void TakeAnswer(std::string_view chosen) {
  std::lock_guard lock(gMutex);
  gChosen = std::filesystem::path(std::u8string(chosen.begin(), chosen.end()));
}

void SDLCALL OnAnswer(void*, const char* const* files, int) {
  if (!files) {
    LogWarn("platform: the file dialog could not be shown: {}", SDL_GetError());
    return;
  }
  if (!files[0]) return;  // closed without a choice
  TakeAnswer(files[0]);
}

}  // namespace

bool HasFileDialog() {
#if defined(__SWITCH__)
  return false;
#else
  return true;
#endif
}

bool HasFolderDialog() {
#if defined(__SWITCH__) || defined(SDL_PLATFORM_ANDROID) || defined(SDL_PLATFORM_IOS)
  return false;
#else
  return true;
#endif
}

#if defined(SDL_PLATFORM_IOS)

void ShowFileDialog(const Window& parent, const std::string&, const std::string&) {
  IosShowFilePicker(parent, TakeAnswer);
}

#else

void ShowFileDialog(const Window& parent, const std::string& kind, const std::string& extension) {
  gKind = kind;
  gExtension = extension;
  gFilters = {{{gKind.c_str(), gExtension.c_str()}, {"All files", "*"}}};
#if defined(SDL_PLATFORM_ANDROID)
  const int filters = 0;  // Android goes by a file's type, and has none for a disc image
#else
  const int filters = static_cast<int>(gFilters.size());
#endif
  SDL_ShowOpenFileDialog(OnAnswer, nullptr, static_cast<SDL_Window*>(parent.SdlWindow()), gFilters.data(), filters, nullptr, false);
}

#endif

void ShowFolderDialog(const Window& parent) {
  SDL_ShowOpenFolderDialog(OnAnswer, nullptr, static_cast<SDL_Window*>(parent.SdlWindow()), nullptr, false);
}

std::optional<std::filesystem::path> TakeChosenPath() {
  std::lock_guard lock(gMutex);
  return std::exchange(gChosen, std::nullopt);
}

}  // namespace detip::native::platform
