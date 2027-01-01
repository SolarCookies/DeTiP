#pragma once

// What the font cache converters share (fontcacheabc.cpp, fontcachesbm.cpp): where each of their assets is in the
// source. The font cache's files are not in the pack and are named by a short hash, not by their asset: the game finds
// them through its language's meta font list, Beta/vincedata/metafont_<language>.ini, whose euroabc and eurobitmap
// lines name its ABC metrics file and its strike bitmap file (GAME:\Beta\fontcacheabc\02dd2188{1.0},
// GAME:\Beta\fontcachesbm\0e00c188; docs/re/ui.md 7.2). So aid_fontcacheabc_pinata_<language> is the file that
// language's list names as its euroabc, aid_fontcachesbm_pinata_<language> its eurobitmap. (The eaabc and eabitmap
// lines name the same files in every list of this build.)

#include <optional>
#include <string>
#include <string_view>

#include "install/source.h"

namespace detip::install {

// The source path of a font cache asset (Beta/fontcacheabc/02dd2188), from its language's meta font list's `key` line
// ("euroabc" or "eurobitmap"); none, with *why, when the list or the line is not there.
inline std::optional<std::string> FontCacheSource(Source& source, std::string_view asset, std::string_view key, std::string* why) {
  const size_t pinata = asset.find("_pinata_");
  if (pinata == std::string_view::npos) {
    *why = "not a pinata font cache asset";
    return std::nullopt;
  }
  const std::string list = "Beta/vincedata/metafont_" + std::string(asset.substr(pinata + 8)) + ".ini";
  const std::optional<std::vector<uint8_t>> bytes = source.ReadAll(list);
  if (!bytes) {
    *why = list + " is not in the source";
    return std::nullopt;
  }
  const std::string_view text(reinterpret_cast<const char*>(bytes->data()), bytes->size());
  const std::string prefix = std::string(key) + "=GAME:\\";
  for (size_t at = 0; at < text.size();) {
    const size_t end = std::min(text.find_first_of("\r\n", at), text.size());
    const std::string_view line = text.substr(at, end - at);
    at = end + 1;
    if (!line.starts_with(prefix)) continue;
    std::string path(line.substr(prefix.size(), line.find('{') == std::string_view::npos ? std::string_view::npos : line.find('{') - prefix.size()));
    for (char& c : path) {
      if (c == '\\') c = '/';
    }
    return path;
  }
  *why = list + " has no " + std::string(key) + " line";
  return std::nullopt;
}

}  // namespace detip::install
