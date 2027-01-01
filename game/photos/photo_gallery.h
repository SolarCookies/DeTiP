#pragma once

// photo_gallery, native only: the camera's photos as PNG files the player can share (docs/native_photos.md). Each has the
// closed crates seen in it and the pinata captured with it packed inside. The game's own album keeps its JPEG content files
// as it always did; My Photos shows both, and Release puts what a picture holds into the player's hand (photo_release.h), as
// a picture dropped on the window does.
//
// Files are read and written on threads of the gallery's own (photo_folder.h). What they find reaches the game at a frame's
// end only, as an event a recording keeps, so a replay sees the same at the same frame without the files.
//
// The game's thread only.

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "game/photos/photo_crates.h"

namespace detip::native::render {
struct renderTexture_s;
}  // namespace detip::native::render

namespace detip::native::photos {

// The photo in a capture saved to the folder with the crates seen in it. It returns at once; the picture is written once
// its frame is read back.
void photoGallerySave(render::renderTexture_s* capture, const std::vector<avatar::avatarInst_s*>& crates);
// The photo saved last is being saved to the album under this content name.
void photoGalleryNameLast(std::string_view content);
// The pinata captured with an album photo put into its picture too.
void photoGalleryAdd(std::string_view content, PhotoCrate crate);

// A picture of the folder that is no photo of the album, for My Photos: the content name it goes by there and its title.
struct GalleryPicture {
  std::string content;
  std::string title;
};
bool IsFolderPicture(std::string_view content);

// The folder's own pictures, given the album's content names. Null while the folder is looked through:
// to be called again.
const std::vector<GalleryPicture>* photoGalleryLook(const std::vector<std::string>& album);
// A folder picture as the album's content files are laid out: a thumbnail block, the photo's JPEG, then the thumbnail's.
enum class PictureLoad : uint8_t { kLoading, kFailed, kLoaded };
PictureLoad photoGalleryLoad(std::string_view content);
const uint8_t* photoGalleryLoaded(std::string_view content);
void photoGalleryLetGo(std::string_view content);
// My Photos closed: what was looked up and loaded for it is forgotten.
void photoGalleryClose();

// Whether the picture of a photo in My Photos holds something, what it holds released, and the picture deleted.
bool photoGalleryHolds(std::string_view content);
// Whether an album photo has a picture, or had one until it was unpacked: what was captured with it is the picture's to give,
// not the album's.
bool photoGalleryHasPicture(std::string_view content);
void photoGalleryRelease(std::string_view content);
void photoGalleryDelete(std::string_view content);

// Something of a picture unpacked: only `left` is in it now, and with nothing left its file is deleted. `content` is the photo's
// in My Photos, empty for a dropped picture; `file` its name in the folder.
void photoGalleryUnpacked(const std::string& content, const std::string& file, std::vector<PhotoCrate> left);

// The end of each frame, before the recording's (game/replay/replay.h): dropped files taken in and what the threads found
// told to the game.
void photoGalleryFrameEnd();
// The same from a recording.
void photoGalleryPlay(std::string_view event);

// The photos still to be written are, then the threads end.
void photoGalleryShutdown();

}  // namespace detip::native::photos
