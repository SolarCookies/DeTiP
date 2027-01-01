#pragma once

// The compiled shader files the build writes beside the program (shaders.cmake): "<entry>.<backend's extension>", the
// code, and "<entry>.meta", what the shader declares. A pass asks for its shaders when it first draws, so a frame would
// read them from the disk one after another: a dozen or two in the first frame of a garden, a second and more on a busy
// hard disk. A thread therefore reads every file of the device's backend (some 370, 4 MB) as soon as the device is made.
//
// A shader asked for before its turn is read by who asks, as if there were no such thread. Bytes read ahead are used only
// while the file on the disk is still the one they came from, and let go of once they are handed out.
//
// Threads: ReadAhead once, before any Read. Read from any thread.

#include <cstdint>
#include <filesystem>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "render/rhi/rhi.h"

namespace detip::native::render::rhi {

struct ShaderFile {
  std::filesystem::path path;  // the code's
  std::vector<uint8_t> code;
  ShaderResources resources;
  bool found = false;  // both files are there
};

class ShaderFiles {
 public:
  explicit ShaderFiles(std::filesystem::path folder) : folder_(std::move(folder)) {}
  ~ShaderFiles();
  ShaderFiles(const ShaderFiles&) = delete;
  ShaderFiles& operator=(const ShaderFiles&) = delete;

  // Starts the thread on the folder's files for the backend's extension ("spv", "dxil", "430.glsl", ...).
  void ReadAhead(std::string_view extension);
  ShaderFile Read(std::string_view entry, std::string_view extension);

 private:
  // Which version of a file its bytes are from.
  struct Stamp {
    std::filesystem::file_time_type written;
    uint64_t size = 0;
    bool operator==(const Stamp&) const = default;
  };
  struct Held {
    Stamp stamp;
    std::vector<uint8_t> bytes;
  };

  static Stamp StampOf(const std::filesystem::path& file);
  void ReadFolder(const std::string& extension);
  std::vector<uint8_t> Take(const std::string& file);

  const std::filesystem::path folder_;
  std::mutex mutex_;
  std::unordered_map<std::string, Held> held_;  // by file name, read and not asked for yet
  std::unordered_set<std::string> asked_;       // not read ahead any more
  bool stopping_ = false;
  std::thread thread_;
};

}  // namespace detip::native::render::rhi
