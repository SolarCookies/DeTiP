// budget_device, native only: what this PC handles, read once at the start (docs/native_budget.md 4.5.1 and 12.1): its
// memory, its processors and its graphics adapter's class, matched against the table's rows to give the type a new
// garden takes when budget.default_type is "auto". Never read by a rule: the type a garden was made with, not the PC,
// decides what it allows, and a recording keeps the resolved type (budget.default_type_resolved).

#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>

#include "game/budget/budget.h"
#include "game/budget/budget_internal.h"
#include "game/settings/settings.h"
#include "platform/platform_hardware.h"
#include "platform/platform_log.h"

namespace detip::native::budget {

namespace {

// Lower case, for matching names.
std::string Lower(std::string_view text) {
  std::string out(text);
  std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return out;
}

// The vendor of a PCI vendor id as the table names it.
std::string_view VendorName(uint32_t vendor) {
  switch (vendor) {
    case 0x10DE:
      return "nvidia";
    case 0x1002:
      return "amd";
    case 0x8086:
      return "intel";
    default:
      return "unknown";
  }
}

// The adapter's class by the table's list (its vendor, and a name the adapter's name holds); unknown (counted as low)
// when the list has none.
GpuClass ClassOf(const Table& table, const platform::Hardware& hardware) {
  const std::string vendor(VendorName(hardware.gpuVendor));
  const std::string name = Lower(hardware.gpuName);
  for (const GpuClassRow& row : table.gpuClasses) {
    if (row.vendor == vendor && name.find(Lower(row.name)) != std::string::npos) {
      return row.gpuClass;
    }
  }
  return GpuClass::kUnknown;
}

uint32_t Rank(GpuClass gpuClass) {
  switch (gpuClass) {
    case GpuClass::kHigh:
      return 3;
    case GpuClass::kMid:
      return 2;
    case GpuClass::kLow:
    case GpuClass::kUnknown:
      break;
  }
  return 1;
}

}  // namespace

DeviceProfile_s DeviceProfile() {
  const platform::Hardware& hardware = platform::HardwareProfile();
  DeviceProfile_s profile;
  profile.memoryGiB = (hardware.memoryMiB + 512) / 1024;
  profile.threads = hardware.threads;
  profile.gpuClass = ClassOf(CurrentTable(), hardware);
  return profile;
}

BudgetType DeviceType(const DeviceProfile_s& profile, const std::vector<DeviceRow>& rows) {
  for (const DeviceRow& row : rows) {
    if (profile.memoryGiB >= row.memoryGiB && profile.threads >= row.threads && Rank(profile.gpuClass) >= Rank(row.gpuClass)) {
      return row.type;
    }
  }
  return BudgetType::kOriginal;
}

void ResolveDefaultType(bool replaying) {
  if (replaying) {
    settings::settingsOverride(settings::kBudgetDefaultType, TypeKey(BudgetType::kOriginal));
    settings::settingsOverride(settings::kBudgetDefaultTypeResolved, TypeKey(BudgetType::kOriginal));
    return;
  }
  const DeviceProfile_s profile = DeviceProfile();
  const BudgetType type = DeviceType(profile, CurrentTable().newGardenDefault);
  settings::settingsOverride(settings::kBudgetDefaultTypeResolved, TypeKey(type));
  platform::LogInfo("budget: this PC ({} GiB, {} threads, graphics class {}) gives a new garden the {} type", profile.memoryGiB, profile.threads, static_cast<uint32_t>(profile.gpuClass), TypeKey(type));
}

}  // namespace detip::native::budget
