// The Switch's own on-screen keyboard (platform_switch.h).

#include <switch.h>

#include "platform/platform_log.h"
#include "platform/platform_switch.h"

namespace detip::native::platform {

std::optional<std::string> SwitchAskKeyboard(const SwitchKeyboardText& request) {
  SwkbdConfig keyboard;
  if (const Result result = swkbdCreate(&keyboard, 0); R_FAILED(result)) {
    LogWarn("guide: the system's keyboard could not be opened (0x{:X})", result);
    return std::nullopt;
  }
  if (request.masked) {
    swkbdConfigMakePresetPassword(&keyboard);
  } else {
    swkbdConfigMakePresetDefault(&keyboard);
  }
  swkbdConfigSetReturnButtonFlag(&keyboard, 0);
  swkbdConfigSetHeaderText(&keyboard, request.title.c_str());
  swkbdConfigSetSubText(&keyboard, request.description.c_str());
  swkbdConfigSetInitialText(&keyboard, request.text.c_str());
  swkbdConfigSetStringLenMax(&keyboard, request.maxLength);
  std::string typed(static_cast<size_t>(request.maxLength) * 4 + 1, '\0');  // UTF-8's longest characters and the end
  const Result result = swkbdShow(&keyboard, typed.data(), typed.size());
  swkbdClose(&keyboard);
  if (R_FAILED(result)) {
    return std::nullopt;  // the player backed out
  }
  typed.resize(typed.find('\0'));
  return typed;
}

}  // namespace detip::native::platform
