#pragma once

// photo_folder, native only: the `pictures` folder beside the saves, as files (docs/native_photos.md).
//
//   pictures/            the photos taken and the pictures received, each with its crates packed inside (photo_crates.h)
//   pictures/album.txt   which photo of the game's album each of the player's own is
//   pictures/deleted/    those deleted in My Photos
//
// Any thread may call these; one at a time has the folder.

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "game/photos/photo_crates.h"

namespace detip::native::photos {

// A PNG of the folder. `content` is the album photo it is, by its content name; empty for one of the folder alone.
struct FolderPicture {
  std::filesystem::path path;
  std::string content;
  bool holds = false;  // whether something is packed in it
};

std::filesystem::path PathOf(std::string_view utf8);
std::string TextOf(const std::filesystem::path& path);

// A photo just taken written to the folder under the name, or the first like it that is free.
bool FolderSave(const std::string& name, std::span<const uint8_t> file);
// The photo saved last is the album's one of this content name. Returns whether it holds something.
bool FolderNameLast(const std::string& content);
// One more crate put into the album photo's picture. False when it has none or the file cannot be written.
bool FolderAdd(const std::string& content, PhotoCrate crate);
// The album photo's picture moved to `deleted`.
void FolderDelete(const std::string& content);
void FolderDelete(const std::filesystem::path& path);
// The album photo's picture, empty when it has none.
std::filesystem::path FolderPathOf(const std::string& content);

// The content names of the album photos that were given a picture, whether or not it is still there.
std::vector<std::string> FolderAlbum();

// Every picture, by name. `album` is the content names the album has now.
std::vector<FolderPicture> FolderLook(const std::vector<std::string>& album);

// A picture's crates; none when it cannot be read or holds none (logged).
std::optional<std::vector<PhotoCrate>> ReadPictureCrates(const std::filesystem::path& path);
// A whole picture file; empty when it is no PNG or too big for a photo.
std::vector<uint8_t> ReadPicture(const std::filesystem::path& path);
// A picture from elsewhere copied into the folder, unless the folder has it already. The name it has there, empty when it
// could not be copied.
std::string FolderKeep(const std::filesystem::path& from, std::span<const uint8_t> file);
// A picture of the folder, by its name there, after something in it was unpacked: only `left` is in it now. Deleted when that is
// nothing.
void FolderUnpacked(const std::string& name, const std::vector<PhotoCrate>& left);

}  // namespace detip::native::photos
