#pragma once

// The names of the mod system: what a mod's folder and its assets may be called, and the paths made of them
// ("MyMod/Garden/Rock": the mod's folder, the folders of its content folder, the asset). Names compare ignoring case.

#include <filesystem>
#include <string>
#include <string_view>

namespace detip::native::fabric {

std::string Lower(std::string_view text);
bool Same(std::string_view a, std::string_view b);
// Whether `path` is `base` or inside it.
bool Within(std::string_view path, std::string_view base);

// Whether a name can name a mod's content, a folder or an asset: letters, digits and _, starting with a letter, at most
// 64 characters. False with `why`.
bool ValidName(std::string_view name, std::string* why = nullptr);
// Whether every part of a path is a valid name.
bool ValidPath(std::string_view path, std::string* why = nullptr);

// The parts of a path: the mod ("MyMod"), the folder ("MyMod/Garden"), the last name ("Rock") and the path inside the
// mod ("Garden/Rock", empty for the mod itself).
std::string_view ModOf(std::string_view path);
std::string_view FolderOf(std::string_view path);
std::string_view NameOf(std::string_view path);
std::string_view InsideMod(std::string_view path);

// A file's path as UTF-8 text with forward slashes, and back. Never throws, whatever characters the name has.
std::string Utf8(const std::filesystem::path& path);
std::filesystem::path PathOf(std::string_view utf8);

}  // namespace detip::native::fabric
