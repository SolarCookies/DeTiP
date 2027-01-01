#include "platform/platform_device.h"

#include <algorithm>
#include <iterator>
#include <string>

#include "platform/platform_log.h"

#if defined(__linux__) && !defined(__ANDROID__)
#include <fstream>
#elif defined(__APPLE__)
#include <TargetConditionals.h>
#include <sys/sysctl.h>
#endif

namespace detip::native::platform {

namespace {

// A machine by the model name its maker gave it.
struct Model {
  std::string_view model;
  Device device;
};

constexpr Model kModels[] = {
    {"Mac17,5", Device::kMacBookNeo},
    {"Jupiter", Device::kSteamDeck},  // the first one, with an LCD
    {"Galileo", Device::kSteamDeck},  // the OLED one
};

// The model name as the system knows it, empty where it is not asked for.
std::string ReadModel() {
  std::string model;
#if defined(__linux__) && !defined(__ANDROID__)
  std::ifstream file("/sys/class/dmi/id/product_name");
  std::getline(file, model);
#elif defined(__APPLE__)
  constexpr const char* kModelName = TARGET_OS_IPHONE ? "hw.machine" : "hw.model";  // on an iPad the second is the board's own name
  char name[64] = {};
  size_t size = sizeof(name) - 1;
  if (sysctlbyname(kModelName, name, &size, nullptr, 0) == 0) model = name;
#endif
  return model;
}

Device Read() {
  const std::string model = ReadModel();
  const auto known = std::ranges::find(kModels, model, &Model::model);
  if (!model.empty()) LogInfo("platform: this machine's model is \"{}\"{}", model, known == std::end(kModels) ? "" : ", which has settings of its own");
  return known == std::end(kModels) ? Device::kOther : known->device;
}

std::optional<Device> g_pretended;

}  // namespace

Device ThisDevice() {
  static const Device device = g_pretended ? *g_pretended : Read();
  return device;
}

void PretendDevice(Device device) {
  g_pretended = device;
}

std::optional<Device> ParseDevice(std::string_view name) {
  if (name == "other") return Device::kOther;
  if (name == "macbook-neo") return Device::kMacBookNeo;
  if (name == "steam-deck") return Device::kSteamDeck;
  return std::nullopt;
}

}  // namespace detip::native::platform
