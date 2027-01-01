#pragma once

// platform Android: where the app keeps its files and the player's saves (platform_files.cpp) and the size of its surface (platform_window.cpp), on
// Android only (docs/native_android.md).

#include <cstdint>
#include <filesystem>

namespace detip::native::platform {

// The app's own folder in the shared storage, Android/data/<package>/files, reachable from a PC over USB: it stands for the
// folder the program is in on a PC. The first call unpacks what the program ships with (its data and shaders, in the package
// as assets) into it, when it is not there yet or another build's.
const std::filesystem::path& AndroidProgramFolder();

// games/DeTiP in the shared storage, which stays when the app is uninstalled; made when it is not there. Empty while the player has
// not allowed the app all files, or it could not be made.
std::filesystem::path AndroidSharedFolder();
// Shows the system's page, or on Android 10 its question, on which the player allows it. Returns at once.
void AndroidAskForSharedFolder();

// The surface's height in pixels, its width in the screen's shape; 0 for the screen's own size (DetipSurface.java). The
// window's size follows as a resize.
void AndroidSetSurfaceLines(uint32_t lines);

}  // namespace detip::native::platform
