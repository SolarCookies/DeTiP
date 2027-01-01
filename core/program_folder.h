#pragma once

// The folder holding what the running program was built with (its shaders and data folders): the one its file is in, or on a Mac
// the app bundle's Resources folder, as a bundle's MacOS folder may hold programs only. Header only, so that the installer, the
// renderer and the platform layer share it without linking each other. Windows has the wide character version of its callers' own.

#if !defined(_WIN32)

#include <cstdint>
#include <filesystem>
#include <string>
#include <system_error>

#if defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

namespace detip::native {

// The running program's file, empty when the system does not say.
inline std::filesystem::path ProgramFile() {
  std::error_code error;
#if defined(__APPLE__)
  uint32_t size = 0;
  _NSGetExecutablePath(nullptr, &size);
  std::string path(size, '\0');
  if (_NSGetExecutablePath(path.data(), &size) != 0) return {};
  return std::filesystem::canonical(path.c_str(), error);
#else
  return std::filesystem::read_symlink("/proc/self/exe", error);
#endif
}

inline std::filesystem::path ProgramFolder() {
  const std::filesystem::path file = ProgramFile();
  if (file.empty()) return std::filesystem::current_path();
  const std::filesystem::path folder = file.parent_path();
#if defined(__APPLE__)
  if (folder.filename() == "MacOS" && folder.parent_path().filename() == "Contents") return folder.parent_path() / "Resources";
#endif
  return folder;
}

}  // namespace detip::native

#endif
