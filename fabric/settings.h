#pragma once

// The mods' settings: what a mod lets the player change, by name, as its scripts add them (rex.cvar). Their values are
// kept in settings.json in the mods folder, which is only written when one is set:
//
//   { "MyMod": { "mymod_speed": 1.5 } }
//
// A setting is found by its name, or by "mods." and its name as old mods write it. Everything here may be called from any
// thread.

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace detip::native::fabric {

// The file the values are kept in, in the mods folder.
inline constexpr const char* kSettingsFile = "settings.json";

enum class SettingType { kBool, kInt32, kInt64, kUint32, kUint64, kNumber, kString };

// The integers of every size are kept as one type; what fits one is checked as it's set.
using SettingValue = std::variant<bool, int64_t, double, std::string>;

struct ModSetting {
  std::string name;
  std::string mod;  // the folder of the mod that added it
  std::string category;
  std::string help;
  SettingType type = SettingType::kBool;
  SettingValue fallback;  // what it is until it's set
  SettingValue value;     // filled in as it's added
};

// Forgets every setting and reads the kept values of the mods in `mods_dir`. Before the mods load.
void OpenSettings(const std::filesystem::path& mods_dir);

// Adds a mod's setting, its value the kept one if that still fits. False with `why` for a bad name or a taken one.
bool AddModSetting(ModSetting setting, std::string* why);

std::optional<SettingValue> GetSetting(std::string_view name);
// Sets it and keeps it in the file. False with `why` for one that isn't there or a value that doesn't fit its type.
bool SetSetting(std::string_view name, const SettingValue& value, std::string* why);

// Every setting, in the order they were added.
std::vector<ModSetting> ModSettings();

// The names of the settings that changed since the last call, each once, in the order they changed.
std::vector<std::string> TakeChangedSettings();

}  // namespace detip::native::fabric
