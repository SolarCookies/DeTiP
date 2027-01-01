#pragma once

// render screenshots, native only: pictures of the game's frame saved at given times, for tests and for looking at a run
// whose window is hidden (the program's --screenshots option, app/main.cpp). Each is the renderer's front image, the
// game's whole frame (the scene, the post effects and the UI, without our own overlay), read back from the GPU and
// written as <folder>/<second>.png.

#include <cstdint>
#include <filesystem>
#include <string_view>

namespace detip::native::render {

class Renderer;

// The pictures to take, "<folder>:<second>,<second>,..." (split at the last colon, so the folder may have a drive). The
// seconds count from this call, which the program makes as it starts, as the log's times do. "<second>x<count>" takes
// that many frames in a row from the second, as <folder>/<second>_<nn>.png, to compare frames close together.
// "f<frame>" takes the main loop's frame of that number as a recording counts them (game/replay/replay.h), as
// <folder>/f<frame>.png: the same frame of a recorded run and of its replays, to compare them. "<folder>:" alone takes
// only what a route's shot steps ask for. False when it does not read as that.
bool renderScreenshotsConfigure(std::string_view spec);

// A thumbnail of the next frame handed over, scaled down to width by height and written as a PNG to `file` (the
// replay's checkpoints). Like the screenshots it is the game's frame without the program's overlay.
void renderScreenshotsRequestThumbnail(const std::filesystem::path& file, uint32_t width, uint32_t height);

// Asks the renderer for the next picture once its time has come; called with every frame handed over, on the game's
// thread. The picture is read back after that frame and written by a writer thread; a route's shot steps
// (platform_input_script.h) take <name>.png in the same folder.
void renderScreenshotsTick(Renderer& renderer);

// At the program's end, once the renderer stopped: waits until every picture read back is written, and logs how many
// were. A file that is there is whole: each is written under a name of its own and renamed when done.
void renderScreenshotsFinish();

}  // namespace detip::native::render
