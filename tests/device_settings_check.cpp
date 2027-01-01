// device_settings_check <machine>: the entries of game/settings/settings_devices.cpp (docs/native_settings.md, Machines with
// settings of their own) against the settings themselves: every size fits the machine's screen, and a preset once applied is what
// the settings then say, so none of its values is one they refuse.
//
// The settings are made once, for one machine, so ctest runs the check for each.

#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <string_view>

#include "game/render/render_size.h"
#include "game/settings/settings.h"
#include "game/settings/settings_devices.h"
#include "platform/platform_device.h"

using namespace detip::native;

namespace {

int g_failures = 0;

void Check(bool holds, std::string_view what, std::string_view value) {
  if (!holds) {
    ++g_failures;
    std::printf("FAILED: %.*s: %.*s\n", int(what.size()), what.data(), int(value.size()), value.data());
  }
}

void CheckSizes(const settings::DeviceSettings& device) {
  for (const std::string_view size : device.windowSizes) {
    uint32_t width = 0, height = 0;
    Check(settings::settingsParseSize(size, &width, &height) && width <= device.screenWidth && height <= device.screenHeight, "the window size does not fit the screen", size);
  }
  for (const std::string_view lines : device.resolutionLines) {
    settings::settingsSet(settings::kResolution, lines);
    Check(settings::settingsText(settings::kResolution) == lines, "the resolution is refused", lines);
    const render::RenderSize size = render::RenderSizeFor(device.screenWidth, device.screenHeight, {.height = uint32_t(std::stoul(std::string(lines)))});
    Check(size.width <= device.screenWidth && size.height <= device.screenHeight, "the resolution is larger than the screen", lines);
  }
}

void CheckPresets(const settings::DeviceSettings& device) {
  for (const settings::DevicePreset& preset : device.presets) {
    settings::settingsApplyPreset(preset);
    for (const settings::PresetValue& value : preset.values) {
      Check(settings::settingsText(value.setting) == value.value, "the preset's setting is refused", value.setting);
    }
    Check(settings::settingsHasPreset(preset), "the preset is not in use once applied", preset.name);
  }
}

}  // namespace

int main(int argc, char** argv) {
  const std::optional<platform::Device> machine = argc == 2 ? platform::ParseDevice(argv[1]) : std::nullopt;
  if (!machine) {
    std::printf("device_settings_check macbook-neo|steam-deck\n");
    return 2;
  }
  platform::PretendDevice(*machine);
  const settings::DeviceSettings* const device = settings::settingsDevice();
  if (device == nullptr) {
    std::printf("FAILED: %s has no settings of its own\n", argv[1]);
    return 1;
  }
  CheckSizes(*device);
  CheckPresets(*device);
  std::printf("device_settings_check: %s, %zu resolutions, %zu window sizes, %zu presets, %d failures\n", argv[1], device->resolutionLines.size(), device->windowSizes.size(), device->presets.size(), g_failures);
  return g_failures == 0 ? 0 : 1;
}
