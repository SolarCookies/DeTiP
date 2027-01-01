#pragma once

// The settings of the machines that are all alike (platform/platform_device.h): the sizes that fit a machine's own screen,
// which take the place of the usual lists for Resolution and Window Size, and its graphics presets, which the launcher offers
// once after the install (app/launcher/launcher_presets.h). A new machine is a new entry in settings_devices.cpp.

#include <cstdint>
#include <span>
#include <string_view>

namespace detip::native::settings {

struct PresetValue {
  std::string_view setting;
  std::string_view value;
};

struct DevicePreset {
  std::string_view name;
  std::string_view about;
  std::span<const PresetValue> values;
};

struct DeviceSettings {
  std::string_view name;
  uint32_t screenWidth;  // in pixels
  uint32_t screenHeight;
  std::span<const std::string_view> resolutionLines;  // "<lines>p", drawn in the screen's own shape
  std::span<const std::string_view> windowSizes;      // as the system measures its windows, the first one the default
  std::span<const DevicePreset> presets;              // empty until some were tried on the machine
};

// This machine's, null for a PC like any other.
const DeviceSettings* settingsDevice();

// Whether every setting of a preset has the preset's value, and all of them set.
bool settingsHasPreset(const DevicePreset& preset);
void settingsApplyPreset(const DevicePreset& preset);

}  // namespace detip::native::settings
