#include "app/launcher/launcher_sources.h"

#include <algorithm>
#include <cctype>
#include <format>

#include "platform/platform_files.h"

namespace detip::native::app::launcher {

namespace {

std::string Lower(std::string text) {
  std::ranges::transform(text, text.begin(), [](unsigned char letter) { return char(std::tolower(letter)); });
  return text;
}

bool IsImage(const std::string& name) {
  const std::string lower = Lower(name);
  return lower.ends_with(".iso") || lower.ends_with(".001");
}

bool IsGameFolder(const std::filesystem::path& folder) {
  return platform::IsDirectory(folder / "Beta" / "packed");
}

}  // namespace

std::vector<FoundSource> FindSources() {
  std::vector<std::filesystem::path> places = {platform::PlayerFolder()};
#if defined(__SWITCH__)
  places.insert(places.end(), {"/switch", "/"});
#endif
  std::vector<FoundSource> found;
  for (const std::filesystem::path& place : places) {
    for (const platform::DirectoryEntry& entry : platform::EnumerateDirectory(place)) {
      const std::filesystem::path path = place / std::filesystem::path(std::u8string(entry.name.begin(), entry.name.end()));
      if (entry.directory ? IsGameFolder(path) : IsImage(entry.name)) {
        found.push_back({path, entry.directory ? std::format("The folder {}", entry.name) : entry.name});
      }
    }
  }
  std::ranges::stable_sort(found, {}, &FoundSource::name);
  return found;
}

}  // namespace detip::native::app::launcher
