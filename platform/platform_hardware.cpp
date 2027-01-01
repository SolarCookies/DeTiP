// platform hardware (platform_hardware.h): the memory and processors from SDL, the graphics adapter from DXGI on
// Windows (the first adapter that is not the software one), from the kernel on Linux, and the chip's on a Mac; none elsewhere yet.

#include "platform/platform_hardware.h"

#include <SDL3/SDL_cpuinfo.h>

#include "platform/platform_log.h"

#if defined(_WIN32)
#include <dxgi.h>
#include <windows.h>
#elif defined(__linux__) && !defined(__ANDROID__)
#include <filesystem>
#include <format>
#include <fstream>
#elif defined(__APPLE__)
#include <sys/sysctl.h>
#endif

namespace detip::native::platform {

namespace {

#if defined(_WIN32)
// The first hardware adapter DXGI lists: its vendor and its name.
void ReadAdapter(Hardware& hardware) {
  constexpr uint32_t kSoftwareAdapter = DXGI_ADAPTER_FLAG_SOFTWARE;
  IDXGIFactory1* factory = nullptr;
  if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&factory)))) {
    return;
  }
  IDXGIAdapter1* adapter = nullptr;
  for (UINT index = 0; factory->EnumAdapters1(index, &adapter) != DXGI_ERROR_NOT_FOUND; ++index) {
    DXGI_ADAPTER_DESC1 desc{};
    const bool read = SUCCEEDED(adapter->GetDesc1(&desc));
    adapter->Release();
    if (!read || (desc.Flags & kSoftwareAdapter) != 0) {
      continue;
    }
    hardware.gpuVendor = desc.VendorId;
    const int bytes = WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, nullptr, 0, nullptr, nullptr);
    if (bytes > 1) {
      hardware.gpuName.resize(static_cast<size_t>(bytes - 1));
      WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, hardware.gpuName.data(), bytes, nullptr, nullptr);
    }
    break;
  }
  factory->Release();
}
#elif defined(__linux__) && !defined(__ANDROID__)
constexpr uint32_t kIntel = 0x8086;

// A number the kernel gives in a file of its own ("0x10de"), 0 when it does not.
uint32_t ReadNumber(const std::filesystem::path& path) {
  std::ifstream file(path);
  uint32_t number = 0;
  return file >> std::hex >> number ? number : 0;
}

// A device's name in the list of PCI devices most systems have (the pci.ids package), empty without one. The list has a
// vendor a line ("10de  NVIDIA Corporation") and its devices under it, one tab in ("\t25a2  GA107M [GeForce RTX 3050 Mobile]").
std::string PciName(uint32_t vendor, uint32_t device) {
  const std::string vendorStart = std::format("{:04x}  ", vendor);
  const std::string deviceStart = std::format("\t{:04x}  ", device);
  for (const char* path : {"/usr/share/hwdata/pci.ids", "/usr/share/misc/pci.ids"}) {
    std::ifstream list(path);
    bool inVendor = false;
    for (std::string line; std::getline(list, line);) {
      if (line.empty() || line[0] == '#') continue;
      if (line[0] != '\t') inVendor = line.starts_with(vendorStart);
      if (inVendor && line.starts_with(deviceStart)) return line.substr(deviceStart.size());
    }
  }
  return {};
}

// The kernel's first graphics card (/sys/class/drm/card<n>), one that is not Intel's before one that is: a laptop's own card
// comes after the processor's.
void ReadAdapter(Hardware& hardware) {
  constexpr int kMaxCards = 8;
  uint32_t device = 0;
  for (int index = 0; index < kMaxCards; ++index) {
    const std::filesystem::path folder = std::format("/sys/class/drm/card{}/device", index);
    const uint32_t vendor = ReadNumber(folder / "vendor");
    if (vendor == 0 || (hardware.gpuVendor != 0 && (hardware.gpuVendor != kIntel || vendor == kIntel))) continue;
    hardware.gpuVendor = vendor;
    device = ReadNumber(folder / "device");
  }
  if (hardware.gpuVendor != 0) hardware.gpuName = PciName(hardware.gpuVendor, device);
}
#elif defined(__APPLE__)
// The chip's name ("Apple M1"), whose graphics part is what draws.
void ReadAdapter(Hardware& hardware) {
  constexpr uint32_t kApple = 0x106B;
  char name[128] = {};
  size_t size = sizeof(name) - 1;
  if (sysctlbyname("machdep.cpu.brand_string", name, &size, nullptr, 0) != 0) return;
  hardware.gpuVendor = kApple;
  hardware.gpuName = name;
}
#else
void ReadAdapter(Hardware&) {}
#endif

Hardware Read() {
  Hardware hardware;
  const int memory = SDL_GetSystemRAM();
  hardware.memoryMiB = memory > 0 ? static_cast<uint32_t>(memory) : 0;
  const int threads = SDL_GetNumLogicalCPUCores();
  hardware.threads = threads > 0 ? static_cast<uint32_t>(threads) : 1;
  ReadAdapter(hardware);
  LogInfo("platform: this PC has {} MiB of memory, {} logical processors and the graphics adapter \"{}\" (vendor {:04X})", hardware.memoryMiB, hardware.threads, hardware.gpuName, hardware.gpuVendor);
  return hardware;
}

}  // namespace

const Hardware& HardwareProfile() {
  static const Hardware hardware = Read();
  return hardware;
}

}  // namespace detip::native::platform
