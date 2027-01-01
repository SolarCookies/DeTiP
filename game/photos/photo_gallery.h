#pragma once

// photo_gallery, native only: the camera's photos as PNG files the player can share, in the `pictures` folder beside the
// saves (docs/native_photos.md). The game's own album keeps its JPEG content files as it always did.
//
//   pictures/                   every photo taken, its visible crates packed inside it (photo_crates.h)
//   pictures/received/          photos from others: their crates are delivered to the post office
//   pictures/received/opened/   those whose crates were delivered
//
// A photo dropped on the game's window is copied to `received`. Files are read and written on a thread of the gallery's own.

#include <vector>

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::render {
struct renderTexture_s;
}  // namespace detip::native::render

namespace detip::native::photos {

// The photo in a capture saved to the folder with the crates seen in it. It returns at once; the picture is written once
// its frame is read back.
void photoGallerySave(render::renderTexture_s* capture, const std::vector<avatar::avatarInst_s*>& crates);

// Each app tick: dropped files taken in, and the crates of received photos delivered while the player's own garden is in
// play. Not in a recorded or replayed run, whose frames must not hang on what a folder holds.
void photoGalleryTick();

// The photos still to be written are, then the thread ends.
void photoGalleryShutdown();

}  // namespace detip::native::photos
