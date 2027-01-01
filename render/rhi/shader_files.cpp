#include "render/rhi/shader_files.h"

#include <chrono>
#include <fstream>
#include <iterator>
#include <sstream>
#include <system_error>
#include <utility>

#include <SDL3/SDL_thread.h>

#include "core/frame_stats.h"
#include "core/profile.h"
#include "render/render_log.h"

namespace detip::native::render::rhi {

namespace {

constexpr std::string_view kResourcesExtension = "meta";

std::string FileName(std::string_view entry, std::string_view extension) {
  return std::string(entry) + "." + std::string(extension);
}

// A file's bytes; empty when there is no such file.
std::vector<uint8_t> BytesOf(const std::filesystem::path& file) {
  std::ifstream stream(file, std::ios::binary);
  return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
}

// The shader's resources as the build's reflection wrote them: a name and a count a line.
ShaderResources ResourcesOf(const std::vector<uint8_t>& bytes) {
  ShaderResources resources;
  std::istringstream stream(std::string(bytes.begin(), bytes.end()));
  std::string name;
  uint32_t count = 0;
  while (stream >> name >> count) {
    if (name == "textures") {
      resources.textures = count;
    } else if (name == "storage_buffers") {
      resources.storage_buffers = count;
    } else if (name == "uniform_buffers") {
      resources.uniform_buffers = count;
    } else if (name == "clip_distances") {
      resources.clip_distances = count;
    } else if (name == "readwrite_storage_buffers") {
      resources.readwrite_storage_buffers = count;
    } else if (name == "acceleration_structures") {
      resources.acceleration_structures = count;
    } else if (name == "threads") {
      resources.threads[0] = count;
      stream >> resources.threads[1] >> resources.threads[2];
    }
  }
  return resources;
}

}  // namespace

ShaderFiles::~ShaderFiles() {
  {
    std::lock_guard lock(mutex_);
    stopping_ = true;
  }
  if (thread_.joinable()) {
    thread_.join();
  }
}

void ShaderFiles::ReadAhead(std::string_view extension) {
  thread_ = std::thread([this, extension = std::string(extension)] { ReadFolder(extension); });
}

ShaderFile ShaderFiles::Read(std::string_view entry, std::string_view extension) {
  const profile::FileTimeScope time;
  ShaderFile shader;
  shader.path = folder_ / FileName(entry, extension);
  shader.code = Take(FileName(entry, extension));
  const std::vector<uint8_t> resources = Take(FileName(entry, kResourcesExtension));
  shader.resources = ResourcesOf(resources);
  shader.found = !shader.code.empty() && !resources.empty();
  return shader;
}

ShaderFiles::Stamp ShaderFiles::StampOf(const std::filesystem::path& file) {
  std::error_code error;
  const std::filesystem::directory_entry entry(file, error);
  Stamp stamp;
  stamp.written = entry.last_write_time(error);
  stamp.size = entry.file_size(error);
  return stamp;
}

void ShaderFiles::ReadFolder(const std::string& extension) {
  DETIP_THREAD_NAME("shader reader");
  SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_LOW);
  const auto start = std::chrono::steady_clock::now();
  size_t files = 0;
  size_t bytes = 0;
  std::error_code error;
  for (std::filesystem::directory_iterator entry(folder_, error); !error && entry != std::filesystem::directory_iterator(); entry.increment(error)) {
    const std::string name = entry->path().filename().string();
    const size_t dot = name.find('.');
    if (dot == std::string::npos || (name.substr(dot + 1) != extension && name.substr(dot + 1) != kResourcesExtension)) {
      continue;
    }
    {
      std::lock_guard lock(mutex_);
      if (stopping_) {
        return;
      }
      if (asked_.contains(name)) {
        continue;
      }
    }
    Held held;
    held.stamp = StampOf(entry->path());  // before the bytes, so a file written in between is read again
    held.bytes = BytesOf(entry->path());
    ++files;
    bytes += held.bytes.size();
    std::lock_guard lock(mutex_);
    if (!asked_.contains(name)) {
      held_.emplace(name, std::move(held));
    }
  }
  LogInfo("rhi: read ahead {} shader files, {:.1f} MB, in {:.1f} s", files, double(bytes) / (1024.0 * 1024.0), std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
}

std::vector<uint8_t> ShaderFiles::Take(const std::string& file) {
  Held held;
  {
    std::lock_guard lock(mutex_);
    asked_.insert(file);
    if (const auto found = held_.find(file); found != held_.end()) {
      held = std::move(found->second);
      held_.erase(found);
    }
  }
  const std::filesystem::path path = folder_ / file;
  return !held.bytes.empty() && held.stamp == StampOf(path) ? std::move(held.bytes) : BytesOf(path);
}

}  // namespace detip::native::render::rhi
