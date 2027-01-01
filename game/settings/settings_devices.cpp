#include "game/settings/settings_devices.h"

#include <algorithm>

#include "game/settings/settings.h"
#include "platform/platform_device.h"

namespace detip::native::settings {

namespace {

// The MacBook Neo: 2408 x 1506 at 60 Hz, which macOS counts as 1204 x 753 points, the unit of a window's size.
constexpr std::string_view kNeoLines[] = {"540p", "720p", "800p", "900p", "1080p", "1200p", "1506p"};
constexpr std::string_view kNeoWindows[] = {"1088x680", "960x600", "800x500"};
// Its 60 frames a second come from v-sync: a limit of the same 60 beside it would now and then miss a refresh.
constexpr PresetValue kNeoSmooth[] = {{kFullscreen, "true"}, {kResolution, "720p"}, {kAspectRatio, "auto"}, {kAntiAliasing, "smaa"}, {kVsync, "true"}, {kFrameLimit, "unlimited"}};
constexpr PresetValue kNeoSharp[] = {{kFullscreen, "true"}, {kResolution, "auto"}, {kAspectRatio, "auto"}, {kAntiAliasing, "off"}, {kVsync, "true"}, {kFrameLimit, "30"}};
constexpr DevicePreset kNeoPresets[] = {
    {"Smooth", "Aims for 60 frames a second. The game is drawn at 1152 x 720 with SMAA to soften the edges, and scaled up to fill the screen.", kNeoSmooth},
    {"Sharp", "A steady 30 frames a second. The game is drawn at the screen's full 2408 x 1506, sharp enough to do without SMAA.", kNeoSharp},
};

// The Steam Deck: 1280 x 800. Its presets wait for the game to be measured on one.
constexpr std::string_view kDeckLines[] = {"540p", "600p", "720p", "800p"};
constexpr std::string_view kDeckWindows[] = {"1120x700", "960x600", "800x500"};

constexpr DeviceSettings kMacBookNeo = {.name = "MacBook Neo", .screenWidth = 2408, .screenHeight = 1506, .resolutionLines = kNeoLines, .windowSizes = kNeoWindows, .presets = kNeoPresets};
constexpr DeviceSettings kSteamDeck = {.name = "Steam Deck", .screenWidth = 1280, .screenHeight = 800, .resolutionLines = kDeckLines, .windowSizes = kDeckWindows, .presets = {}};

}  // namespace

const DeviceSettings* settingsDevice() {
  switch (platform::ThisDevice()) {
    case platform::Device::kMacBookNeo:
      return &kMacBookNeo;
    case platform::Device::kSteamDeck:
      return &kSteamDeck;
    case platform::Device::kOther:
      break;
  }
  return nullptr;
}

bool settingsHasPreset(const DevicePreset& preset) {
  return std::ranges::all_of(preset.values, [](const PresetValue& value) { return settingsText(value.setting) == value.value; });
}

void settingsApplyPreset(const DevicePreset& preset) {
  for (const PresetValue& value : preset.values) {
    settingsSet(value.setting, value.value);
  }
}

}  // namespace detip::native::settings
