#include "fabric/settings.h"

#include <algorithm>
#include <fstream>
#include <limits>
#include <mutex>

#include <nlohmann/json.hpp>

#include "fabric/names.h"
#include "fabric/report.h"

namespace detip::native::fabric {
namespace {

// What old mods put before a setting's name to say it's a mod's.
constexpr std::string_view kOldScope = "mods.";

struct Store {
  std::mutex mutex;
  std::filesystem::path file;
  std::vector<ModSetting> settings;
  // The file's values: an object of each mod's by its folder, those of mods that didn't load too.
  nlohmann::json kept = nlohmann::json::object();
  std::vector<std::string> changed;
};

Store& Get() {
  static auto* store = new Store();
  return *store;
}

ModSetting* Find(Store& store, std::string_view name) {
  if (name.starts_with(kOldScope)) name.remove_prefix(kOldScope.size());
  const auto found = std::find_if(store.settings.begin(), store.settings.end(), [name](const ModSetting& setting) { return Same(setting.name, name); });
  return found != store.settings.end() ? &*found : nullptr;
}

template <typename T>
bool Holds(int64_t value) { return value >= static_cast<int64_t>(std::numeric_limits<T>::min()) && value <= static_cast<int64_t>(std::numeric_limits<T>::max()); }

// A value as a setting of `type` keeps it; none when it doesn't fit. A whole number does for a number and the other way
// round, as Lua tells them apart and a player doesn't.
std::optional<SettingValue> Fitted(SettingType type, const SettingValue& value) {
  const auto whole = [&value]() -> std::optional<int64_t> {
    if (const int64_t* held = std::get_if<int64_t>(&value)) return *held;
    const double* number = std::get_if<double>(&value);
    // 2 to the 53rd: beyond it a double no longer tells whole numbers apart.
    if (number && std::abs(*number) <= 9007199254740992.0 && *number == static_cast<double>(static_cast<int64_t>(*number))) return static_cast<int64_t>(*number);
    return std::nullopt;
  };
  switch (type) {
    case SettingType::kBool: return std::holds_alternative<bool>(value) ? std::optional(value) : std::nullopt;
    case SettingType::kString: return std::holds_alternative<std::string>(value) ? std::optional(value) : std::nullopt;
    case SettingType::kNumber:
      if (const int64_t* held = std::get_if<int64_t>(&value)) return SettingValue(static_cast<double>(*held));
      return std::holds_alternative<double>(value) ? std::optional(value) : std::nullopt;
    case SettingType::kInt32:
    case SettingType::kInt64:
    case SettingType::kUint32:
    case SettingType::kUint64: break;
  }
  const std::optional<int64_t> held = whole();
  if (!held) return std::nullopt;
  const bool fits = type == SettingType::kInt32 ? Holds<int32_t>(*held) : type == SettingType::kUint32 ? Holds<uint32_t>(*held) : type == SettingType::kUint64 ? *held >= 0 : true;
  return fits ? std::optional<SettingValue>(*held) : std::nullopt;
}

std::optional<SettingValue> FromJson(const nlohmann::json& value) {
  if (value.is_boolean()) return SettingValue(value.get<bool>());
  if (value.is_number_integer()) return SettingValue(value.get<int64_t>());
  if (value.is_number()) return SettingValue(value.get<double>());
  if (value.is_string()) return SettingValue(value.get<std::string>());
  return std::nullopt;
}

nlohmann::json ToJson(const SettingValue& value) {
  return std::visit([](const auto& held) { return nlohmann::json(held); }, value);
}

bool Fail(std::string* why, std::string reason) {
  if (why) *why = std::move(reason);
  return false;
}

}  // namespace

void OpenSettings(const std::filesystem::path& mods_dir) {
  Store& store = Get();
  std::lock_guard lock(store.mutex);
  store.file = mods_dir / kSettingsFile;
  store.settings.clear();
  store.changed.clear();
  store.kept = nlohmann::json::object();
  std::ifstream in(store.file, std::ios::binary);
  if (!in) return;
  store.kept = nlohmann::json::parse(in, nullptr, false);
  if (store.kept.is_object()) return;
  store.kept = nlohmann::json::object();
  GameWarn("{} isn't a JSON object, so every mod's settings are their defaults", Utf8(store.file));
}

bool AddModSetting(ModSetting setting, std::string* why) {
  if (std::string reason; !ValidName(setting.name, &reason)) return Fail(why, std::move(reason));
  const std::optional<SettingValue> fallback = Fitted(setting.type, setting.fallback);
  if (!fallback) return Fail(why, "its default doesn't fit its type");
  setting.fallback = *fallback;
  setting.value = *fallback;
  Store& store = Get();
  std::lock_guard lock(store.mutex);
  if (const ModSetting* taken = Find(store, setting.name)) return Fail(why, "the mod " + taken->mod + " has a setting of this name");
  if (const auto mod = store.kept.find(setting.mod); mod != store.kept.end() && mod->is_object()) {
    if (const auto kept = mod->find(setting.name); kept != mod->end()) {
      const std::optional<SettingValue> value = FromJson(*kept);
      const std::optional<SettingValue> fitted = value ? Fitted(setting.type, *value) : std::nullopt;
      if (fitted) setting.value = *fitted;
      else Warn(setting.mod, {}, "the value kept for {} doesn't fit it any more, so it's its default", setting.name);
    }
  }
  store.settings.push_back(std::move(setting));
  return true;
}

std::optional<SettingValue> GetSetting(std::string_view name) {
  Store& store = Get();
  std::lock_guard lock(store.mutex);
  const ModSetting* setting = Find(store, name);
  return setting ? std::optional(setting->value) : std::nullopt;
}

bool SetSetting(std::string_view name, const SettingValue& value, std::string* why) {
  Store& store = Get();
  std::lock_guard lock(store.mutex);
  ModSetting* setting = Find(store, name);
  if (!setting) return Fail(why, "no mod has a setting of this name");
  const std::optional<SettingValue> fitted = Fitted(setting->type, value);
  if (!fitted) return Fail(why, "the value doesn't fit its type");
  if (setting->value == *fitted) return true;
  setting->value = *fitted;
  if (std::find(store.changed.begin(), store.changed.end(), setting->name) == store.changed.end()) store.changed.push_back(setting->name);
  store.kept[setting->mod][setting->name] = ToJson(*fitted);
  std::ofstream out(store.file, std::ios::binary | std::ios::trunc);
  out << store.kept.dump(2, ' ', false, nlohmann::json::error_handler_t::replace) << '\n';
  if (!out) Warn(setting->mod, {}, "{} is set for this run alone, as {} can't be written", setting->name, Utf8(store.file));
  return true;
}

std::vector<ModSetting> ModSettings() {
  Store& store = Get();
  std::lock_guard lock(store.mutex);
  return store.settings;
}

std::vector<std::string> TakeChangedSettings() {
  Store& store = Get();
  std::lock_guard lock(store.mutex);
  return std::exchange(store.changed, {});
}

}  // namespace detip::native::fabric
