#pragma once

// platform device: whether the program runs on one of the few machines that are all alike, so the program can offer settings
// that were tried on that very machine (game/settings/settings_devices.h). Every other PC is kOther. Never read by a game
// rule, as platform_hardware.h.

#include <cstdint>
#include <optional>
#include <string_view>

namespace detip::native::platform {

enum class Device : uint8_t { kOther, kMacBookNeo, kSteamDeck };

// The machine, asked of the system on the first call.
Device ThisDevice();

// The program behaves as on that machine from here on, to look at its settings on another (--device). Before ThisDevice.
void PretendDevice(Device device);
// "other", "macbook-neo" or "steam-deck".
std::optional<Device> ParseDevice(std::string_view name);

}  // namespace detip::native::platform
