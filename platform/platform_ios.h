#pragma once

// platform iOS: what the system offers in Objective C alone (platform_ios.mm), on iOS only (docs/native_ios.md).

#include <string_view>

namespace detip::native::platform {

class Window;

// The system's file picker over the window: the iPad's own files, a drive on its port, iCloud. `answer` gets the path of the file
// the player chose, on the thread that pumps events; it can be read, where it is, until the program ends. Not called when they
// chose none.
void IosShowFilePicker(const Window& parent, void (*answer)(std::string_view path));

}  // namespace detip::native::platform
