#pragma once

// The defaults that differ between a PC, a phone and an iPad. A phone's are chosen for the least one the game is meant to run on, a
// Galaxy A16 5G (4 GB of memory, a Mali-G68), by measuring a garden on it (docs/native_android.md); a faster phone can
// turn each up on the settings screen. An iPad's stand between the two until one has been measured (docs/native_ios.md).

#include <string_view>

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

namespace detip::native::settings {

struct PlatformDefaults {
  bool isPhone;  // a phone or a tablet
  bool isFullscreen;
  std::string_view resolution;
  std::string_view grassLayers;
  std::string_view shadowResolution;
  std::string_view furLayers;
  bool hasDepthOfField;
  bool hasBloom;
  bool hasStreamedAssets;
};

inline constexpr PlatformDefaults kPcDefaults = {.isPhone = false, .isFullscreen = false, .resolution = "auto", .grassLayers = "12", .shadowResolution = "1x", .furLayers = "16", .hasDepthOfField = true, .hasBloom = true, .hasStreamedAssets = false};
inline constexpr PlatformDefaults kPhoneDefaults = {.isPhone = true, .isFullscreen = true, .resolution = "540p", .grassLayers = "4", .shadowResolution = "0.5x", .furLayers = "8", .hasDepthOfField = false, .hasBloom = true, .hasStreamedAssets = true};
inline constexpr PlatformDefaults kPadDefaults = {.isPhone = true, .isFullscreen = true, .resolution = "720p", .grassLayers = "8", .shadowResolution = "1x", .furLayers = "12", .hasDepthOfField = false, .hasBloom = true, .hasStreamedAssets = true};

#if defined(__APPLE__) && TARGET_OS_IPHONE
inline constexpr PlatformDefaults kDefaults = kPadDefaults;
#elif defined(__ANDROID__)
inline constexpr PlatformDefaults kDefaults = kPhoneDefaults;
#else
inline constexpr PlatformDefaults kDefaults = kPcDefaults;
#endif

}  // namespace detip::native::settings
