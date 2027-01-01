#pragma once

// What a component's properties say, as its functions read them.

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>
#include <variant>

#include "fabric/content/content.h"
#include "game/asset/asset.h"

namespace detip::native::modding::avatars {

using ComponentValues = std::map<std::string, fabric::content::PropertyValue>;

// A property's value, or none of its type's.
template <typename T>
T ValueOf(const ComponentValues& values, const char* name) {
  const auto found = values.find(name);
  const T* const value = found != values.end() ? std::get_if<T>(&found->second) : nullptr;
  return value != nullptr ? *value : T{};
}

inline float FloatOf(const ComponentValues& values, const char* name) {
  return static_cast<float>(ValueOf<double>(values, name));
}

// The aid of an asset of the game's by its whole name or the part after its kind's prefix ("aid_model_"). Throws for one
// the game doesn't have.
inline void AidOf(const std::string& name, std::string_view prefix, uint8_t* aid) {
  const std::string whole = name.starts_with("aid_") ? name : std::string(prefix) + name;
  asset::statsCommonGetStatsAidFromTag(whole.c_str(), aid);
  if (asset::LoadAid(aid) == 0 || asset::assetDbExists(aid) == 0) {
    throw std::runtime_error(std::format("the game has no {}", whole));
  }
}

// "#RRGGBB" as red, green and blue from 0 to 1. Throws for anything else.
inline std::array<float, 3> ColourOf(const std::string& text) {
  if (text.size() != 7 || text[0] != '#' || text.find_first_not_of("0123456789abcdefABCDEF", 1) != std::string::npos) {
    throw std::runtime_error(std::format("\"{}\" isn't a colour (\"#RRGGBB\")", text));
  }
  const unsigned long value = std::strtoul(text.c_str() + 1, nullptr, 16);
  const auto channel = [value](int shift) { return static_cast<float>(value >> shift & 0xFF) / 255.0f; };
  return {channel(16), channel(8), channel(0)};
}

}  // namespace detip::native::modding::avatars
