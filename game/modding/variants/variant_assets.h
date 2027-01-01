#pragma once

// The three asset kinds of a mod's custom variant (docs/native_fabric_variants.md 2), declared to the fabric so its files
// load as they did in the old build, checked, and kept for the game: a pattern, a palette and a requirement (variant_read.h
// says what each holds).

#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "game/modding/variants/variant_read.h"

namespace detip::native::modding::variants {

inline constexpr std::string_view kPatternType = "TiP/PinataPattern";
inline constexpr std::string_view kPaletteType = "TiP/PinataPalette";
inline constexpr std::string_view kRequirementType = "TiP/VariantRequirement";

// What the loaded mods hold of the three kinds: only what passed its checks.
struct VariantAssets {
  std::map<std::string, Pattern> patterns;  // by lower case path
  std::map<std::string, Palette> palettes;
  std::vector<Requirement> requirements;    // in load order, so of two for one look the last is worn

  const Pattern* FindPattern(std::string_view path) const;
  const Palette* FindPalette(std::string_view path) const;
  const Requirement* FindRequirement(std::string_view path) const;
};

// Declares the kinds. Before the mods are read (modding_features.h, declare).
void VariantAssetsDeclare();
// Reads what loaded, once the mods are (modding_features.h, makeAssets). Main thread.
void VariantAssetsRead();
// What VariantAssetsRead read, empty before it and without mods. Any thread: it does not change after.
const VariantAssets& LoadedVariantAssets();

}  // namespace detip::native::modding::variants
