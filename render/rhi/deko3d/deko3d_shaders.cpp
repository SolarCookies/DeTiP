// DKSH files (deko3d_shaders.h): a control section, which only the CPU reads, then the code.

#include "render/rhi/deko3d/deko3d_shaders.h"

#include <cstring>

#include "render/render_log.h"

namespace detip::native::render::rhi::deko3d {

namespace {

constexpr uint32_t kMagic = 0x48534B44;  // "DKSH"

// uam's file layout: the header, and what is read here of a program's own header.
struct Header {
  uint32_t magic;
  uint32_t header_bytes;
  uint32_t control_bytes;
  uint32_t code_bytes;
  uint32_t programs_offset;
  uint32_t program_count;
};

struct ProgramHeader {
  uint32_t type;
  uint32_t entry_point;
  uint32_t register_count;
  uint32_t constants_offset;
  uint32_t constants_bytes;
  uint32_t scratch_bytes_per_warp;
  uint32_t stage[10];
};
static_assert(sizeof(ProgramHeader) == 64);

}  // namespace

bool LoadShader(MemoryPool& pool, std::string_view entry, std::span<const uint8_t> file, DkShader* shader, Memory* code) {
  Header header = {};
  if (file.size() >= sizeof(header)) {
    std::memcpy(&header, file.data(), sizeof(header));
  }
  if (header.magic != kMagic || header.program_count == 0 || uint64_t(header.control_bytes) + header.code_bytes > file.size() || uint64_t(header.programs_offset) + sizeof(ProgramHeader) > header.control_bytes) {
    LogError("deko3d: {}.dksh is not a compiled shader", entry);
    return false;
  }
  ProgramHeader program;
  std::memcpy(&program, file.data() + header.programs_offset, sizeof(program));
  if (program.scratch_bytes_per_warp > kScratchBytesPerWarp) {
    LogError("deko3d: shader {} needs {} bytes of scratch memory, the queue has {} (kScratchBytesPerWarp)", entry, program.scratch_bytes_per_warp, kScratchBytesPerWarp);
    return false;
  }
  *code = pool.Allocate(header.code_bytes, DK_SHADER_CODE_ALIGNMENT);
  if (!*code) {
    return false;
  }
  std::memcpy(code->cpu, file.data() + header.control_bytes, header.code_bytes);
  DkShaderMaker maker;
  dkShaderMakerDefaults(&maker, code->block, code->offset);
  maker.control = file.data();
  dkShaderInitialize(shader, &maker);
  return true;
}

}  // namespace detip::native::render::rhi::deko3d
