// DeTiP native: a self test of the shader files read ahead (render/rhi/shader_files.h, docs/native_rhi.md 14.6): the same
// code and resources with the thread and without it, a file written after it was read ahead given as it is now, and a
// missing file said to be missing.
//
// It prints every failed check and exits 1 when any failed.

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <format>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>

#include "render/rhi/shader_files.h"

namespace {

using detip::native::render::rhi::ShaderFile;
using detip::native::render::rhi::ShaderFiles;

constexpr std::string_view kExtension = "430.glsl";

int failures = 0;

void Check(bool ok, const char* what) {
  if (!ok) {
    std::printf("FAILED: %s\n", what);
    ++failures;
  }
}

void Write(const std::filesystem::path& file, std::string_view text) {
  std::ofstream(file, std::ios::binary) << text;
}

std::string Code(const ShaderFile& shader) {
  return {shader.code.begin(), shader.code.end()};
}

// Long enough for the thread to have read a handful of small files.
void LetItRead() {
  std::this_thread::sleep_for(std::chrono::milliseconds(500));
}

void ReadsBoth(ShaderFiles& files, const char* what) {
  const ShaderFile shader = files.Read("SkyPS", kExtension);
  Check(shader.found && Code(shader) == "sky code" && shader.resources.textures == 3 && shader.resources.uniform_buffers == 1, what);
}

void Checks(const std::filesystem::path& folder) {
  Write(folder / "SkyPS.430.glsl", "sky code");
  Write(folder / "SkyPS.330.glsl", "another backend's");
  Write(folder / "SkyPS.meta", "textures 3\nuniform_buffers 1\n");
  Write(folder / "FurCS.430.glsl", "fur code");
  Write(folder / "FurCS.meta", "threads 8 4 1\n");
  Write(folder / "AloneVS.430.glsl", "no meta");
  {
    ShaderFiles files(folder);
    ReadsBoth(files, "a shader is read without the thread");
  }
  {
    ShaderFiles files(folder);
    files.ReadAhead(kExtension);
    ReadsBoth(files, "a shader asked for at once is read whether the thread was there or not");
    LetItRead();
    ReadsBoth(files, "a shader asked for again is read again");
    const ShaderFile fur = files.Read("FurCS", kExtension);
    Check(fur.found && Code(fur) == "fur code" && fur.resources.threads[0] == 8 && fur.resources.threads[1] == 4, "a shader read ahead has its code and resources");
    Check(!files.Read("AloneVS", kExtension).found, "a shader without its resources is missing");
    Check(!files.Read("NothingPS", kExtension).found, "a shader without files is missing");
  }
  {
    ShaderFiles files(folder);
    files.ReadAhead(kExtension);
    LetItRead();
    Write(folder / "SkyPS.430.glsl", "new code");  // as long as the old
    Write(folder / "SkyPS.meta", "textures 5\nuniform_buffers 2\n");
    std::filesystem::remove(folder / "FurCS.430.glsl");
    const ShaderFile sky = files.Read("SkyPS", kExtension);
    Check(Code(sky) == "new code" && sky.resources.textures == 5 && sky.resources.uniform_buffers == 2, "a shader written again after it was read ahead is the new one");
    Check(!files.Read("FurCS", kExtension).found, "a shader gone after it was read ahead is missing");
  }
}

}  // namespace

int main() {
  const std::filesystem::path folder = std::filesystem::temp_directory_path() / std::format("detip_shader_files_check_{}", std::chrono::steady_clock::now().time_since_epoch().count());
  std::filesystem::create_directories(folder);
  Checks(folder);
  std::error_code error;
  std::filesystem::remove_all(folder, error);
  if (failures != 0) {
    std::printf("shader_files_check: %d failed\n", failures);
    return 1;
  }
  std::printf("shader_files_check: all passed\n");
  return 0;
}
