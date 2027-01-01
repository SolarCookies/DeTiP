// detip_shader_tool: the renderer's shader build step after DXC (render/shaders/shaders.cmake, docs/native_rhi.md).
// It reads one entry point's SPIR-V, checks that its resources keep SDL GPU's slot layout (shaders/render_slots.hlsli),
// and writes:
//
// * <entry.spv> again without the ImageGatherExtended capability when nothing needs it: DXC declares it for a texel
//   offset that reaches a sample through a function argument, though its optimiser turns every such offset into a
//   constant one, and a Vulkan device without the shaderImageGatherExtended feature (SDL GPU does not ask for it)
//   refuses a module that declares it.
// * <out>.meta, the resources the entry declares, which every backend needs to make the shader: "textures N",
//   "storage_buffers N" and "uniform_buffers N", a line each. N is one past the highest slot used, since a backend
//   binds slots 0 to N - 1. Then "clip_distances N", the user clip distances a vertex shader writes. A compute entry
//   adds "readwrite_storage_buffers N" (its written storage buffers, SPIR-V set 1) and "threads X Y Z", its thread
//   group size; its read only resources are in set 0 and its uniforms in set 2, SDL GPU's compute layout. An entry that
//   traces rays (docs/native_sdl_raytracing.md 3.2) adds "acceleration_structures N", the top level structures it binds
//   after its read only storage buffers; such an entry is SPIR-V 1.4 and gets no MSL or GLSL.
// * <out>.msl (with --msl or --msl-ios), Metal Shading Language for SDL GPU's Metal driver, translated by SPIRV-Cross
//   with SDL GPU's Metal slots: texture and sampler n for texture slot n, buffer n for uniform slot n, then the storage
//   buffers after the uniform buffers.
// * <out>.430.glsl, <out>.330.glsl, <out>.310es.glsl and <out>.300es.glsl (with --glsl), GLSL for the OpenGL backend
//   (rhi/gl, docs/native_rhi.md 7) at each version it may run on. SPIRV-Cross translates; the resources get names the
//   backend binds by after linking, the same at every version: texture slot n is `detip_vs_t<n>` (`detip_fs_t<n>` in
//   the fragment stage), uniform slot n the block `detip_vs_b<n>`. Storage buffers keep explicit bindings (they exist
//   from GLSL 4.30 and ES 3.10 only, where those are allowed): vertex slot n at binding n, fragment slot n at 8 + n.
//   Vertex inputs are `detip_a<location>`, the varyings `detip_v<location>` in both stages, so they match by name where
//   the version has no locations for them. The vertex stage turns y around (gl_Position.y = -gl_Position.y), so every
//   texture the backend draws into is laid out top row first as on the other APIs, and moves the depth from Direct3D's
//   0 to 1 into OpenGL's -1 to 1 unless the backend defines DETIP_CLIP_CONTROL (glClipControl does it instead). A
//   version the entry cannot be written in (storage buffers below 4.30 and ES 3.10, or for ES what SPIRV-Cross cannot
//   write there, such as a vertex input that is an array) gets a file holding one comment line, "// unavailable: <why>",
//   which the backend reports. A desktop version SPIRV-Cross cannot write fails the build.
//
//   Compute entries are written for GLSL 4.30 and ES 3.10 only (the versions with compute); the others get the
//   "unavailable" comment. Their uniform blocks are `detip_cs_b<n>`, read only storage slot n is binding n and read
//   write slot n binding 8 + n.
//
// * <file> (with --uam <file>), GLSL 4.60 for uam, the shader compiler of the deko3d backend (rhi/deko3d,
//   docs/native_rhi.md 7.5). An intermediate file and no shader format: the build gives it to uam, which writes
//   <out>.dksh. uam wants every resource bound explicitly, and numbers uniform blocks, samplers and storage buffers on
//   their own from 0 in each stage: texture slot n is sampler binding n, uniform slot n uniform block binding n, read
//   only storage slot n storage binding n and a compute entry's read write slot n storage binding 8 + n. Stages match by
//   location. deko3d's clip space is Direct3D's (y up, depth 0 to 1) and so is its image origin, so nothing is turned.
//   What uam compiles badly is written another way (UamCompiler): an integer division by anything but a power of two and
//   the minimum and maximum that pass over a NaN.
//
//   detip_shader_tool <entry.spv> <vertex|fragment|compute> <out base path> [--msl|--msl-ios] [--glsl] [--uam <file>]
//
// A host tool: it runs during the build, on the machine that builds.

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

#include <spirv_glsl.hpp>
#include <spirv_msl.hpp>

namespace {

struct Counts {
  uint32_t textures = 0;
  uint32_t storage_buffers = 0;
  uint32_t uniform_buffers = 0;
  uint32_t clip_distances = 0;
  uint32_t readwrite_storage_buffers = 0;
  uint32_t acceleration_structures = 0;
};

enum class Stage { kVertex, kFragment, kCompute };

// A GLSL version the OpenGL backend loads: the file's suffix and SPIRV-Cross's version.
struct GlslTarget {
  const char* suffix;
  uint32_t version;
  bool es;
};

constexpr GlslTarget kGlslTargets[] = {
    {"430", 430, false},
    {"330", 330, false},
    {"310es", 310, true},
    {"300es", 300, true},
};

// The storage buffer binding points of the fragment stage start after the vertex stage's (rhi.h kMaxStorageSlots).
constexpr uint32_t kGlFragmentStorageBase = 8;

// deko3d's storage buffer bindings of a compute entry's read write slots start after the read only ones (rhi.h
// kMaxStorageSlots; uam takes 16 a stage).
constexpr uint32_t kUamReadWriteStorageBase = 8;

// SDL GPU's descriptor sets for the stage: textures and (read only) storage buffers, then uniform buffers; a compute
// stage's written storage buffers have a set of their own.
struct Sets {
  uint32_t resources = 0;
  uint32_t uniforms = 1;
  uint32_t readwrite = 1;
};

int Fail(const std::string& message) {
  std::fprintf(stderr, "detip_shader_tool: %s\n", message.c_str());
  return 1;
}

std::vector<uint32_t> ReadWords(const std::string& file) {
  std::ifstream stream(file, std::ios::binary);
  const std::vector<char> bytes{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
  std::vector<uint32_t> words(bytes.size() / 4);
  if (!words.empty()) {
    std::copy(bytes.begin(), bytes.begin() + words.size() * 4, reinterpret_cast<char*>(words.data()));
  }
  return words;
}

bool WriteWords(const std::string& file, const std::vector<uint32_t>& words) {
  std::ofstream stream(file, std::ios::binary);
  stream.write(reinterpret_cast<const char*>(words.data()), std::streamsize(words.size() * 4));
  return bool(stream);
}

// The word of an image instruction's operand mask, or 0 when the opcode has none (SPIR-V 1.0's sampling, fetch, gather
// and read instructions).
uint32_t ImageOperandsWord(uint32_t opcode) {
  switch (opcode) {
    case spv::OpImageSampleImplicitLod:
    case spv::OpImageSampleExplicitLod:
    case spv::OpImageSampleProjImplicitLod:
    case spv::OpImageSampleProjExplicitLod:
    case spv::OpImageFetch:
    case spv::OpImageRead: return 5;
    case spv::OpImageSampleDrefImplicitLod:
    case spv::OpImageSampleDrefExplicitLod:
    case spv::OpImageSampleProjDrefImplicitLod:
    case spv::OpImageSampleProjDrefExplicitLod:
    case spv::OpImageGather:
    case spv::OpImageDrefGather: return 6;
    default: return 0;
  }
}

// Removes OpCapability ImageGatherExtended when no image instruction takes a variable offset; true when it did.
bool TrimGatherExtended(std::vector<uint32_t>& words) {
  constexpr size_t kHeaderWords = 5;
  size_t capability = 0;
  for (size_t at = kHeaderWords; at < words.size();) {
    const uint32_t count = words[at] >> 16;
    const uint32_t opcode = words[at] & 0xFFFF;
    if (count == 0 || at + count > words.size()) {
      return false;
    }
    if (opcode == spv::OpCapability && count == 2 && words[at + 1] == spv::CapabilityImageGatherExtended) {
      capability = at;
    }
    const uint32_t mask = ImageOperandsWord(opcode);
    if (mask && mask < count && (words[at + mask] & spv::ImageOperandsOffsetMask)) {
      return false;  // a variable offset: the capability is needed
    }
    at += count;
  }
  if (capability == 0) {
    return false;
  }
  words.erase(words.begin() + capability, words.begin() + capability + 2);
  return true;
}

bool WriteText(const std::string& file, const std::string& text) {
  std::ofstream stream(file, std::ios::binary);
  stream << text;
  return bool(stream);
}

// The highest binding plus one of these resources in `set`; false (with `error`) when one sits in another set.
bool SpanOf(const spirv_cross::Compiler& compiler, const spirv_cross::SmallVector<spirv_cross::Resource>& resources, uint32_t set, uint32_t* span, std::string* error) {
  *span = 0;
  for (const spirv_cross::Resource& resource : resources) {
    const uint32_t found_set = compiler.get_decoration(resource.id, spv::DecorationDescriptorSet);
    const uint32_t binding = compiler.get_decoration(resource.id, spv::DecorationBinding);
    if (found_set != set) {
      *error = resource.name + " is in descriptor set " + std::to_string(found_set) + ", not " + std::to_string(set);
      return false;
    }
    *span = std::max(*span, binding + 1);
  }
  return true;
}

// The storage buffers of one descriptor set.
spirv_cross::SmallVector<spirv_cross::Resource> InSet(const spirv_cross::Compiler& compiler, const spirv_cross::SmallVector<spirv_cross::Resource>& resources, uint32_t set) {
  spirv_cross::SmallVector<spirv_cross::Resource> out;
  for (const spirv_cross::Resource& resource : resources) {
    if (compiler.get_decoration(resource.id, spv::DecorationDescriptorSet) == set) {
      out.push_back(resource);
    }
  }
  return out;
}

// The number of user clip distances the shader writes: the size of its ClipDistance output.
uint32_t ClipDistancesOf(const spirv_cross::Compiler& compiler, const spirv_cross::ShaderResources& resources) {
  for (const spirv_cross::BuiltInResource& builtin : resources.builtin_outputs) {
    if (builtin.builtin == spv::BuiltInClipDistance) {
      const spirv_cross::SPIRType& type = compiler.get_type(builtin.value_type_id);
      return type.array.empty() ? 1 : type.array[0];
    }
  }
  return 0;
}

// Wraps every line of the depth fixup SPIRV-Cross writes in #ifndef DETIP_CLIP_CONTROL, so a backend with glClipControl
// can leave it out. False when there was none to wrap.
bool GuardDepthFixup(std::string& source) {
  const std::string fixup = "gl_Position.z = 2.0 * gl_Position.z - gl_Position.w;";
  std::string out;
  bool found = false;
  size_t at = 0;
  while (at < source.size()) {
    const size_t end = std::min(source.find('\n', at), source.size());
    const std::string line = source.substr(at, end - at);
    if (line.find(fixup) != std::string::npos) {
      out += "#ifndef DETIP_CLIP_CONTROL\n" + line + "\n#endif\n";
      found = true;
    } else {
      out += line + "\n";
    }
    at = end + 1;
  }
  source = std::move(out);
  return found;
}

// The entry as GLSL for the OpenGL backend at one version, named and bound as the top of this file says; an
// "unavailable" comment when the version cannot hold it.
std::string ToGlsl(const std::vector<uint32_t>& words, Stage stage, const GlslTarget& target, uint32_t texture_slots) {
  spirv_cross::CompilerGLSL compiler(words);
  const spirv_cross::ShaderResources resources = compiler.get_shader_resources();
  const bool vertex = stage == Stage::kVertex;
  const bool compute = stage == Stage::kCompute;
  const bool storage_blocks = target.es ? target.version >= 310 : target.version >= 430;
  if (compute && !storage_blocks) {
    return std::string("// unavailable: a compute entry, which GLSL ") + target.suffix + " does not have\n";
  }
  if (!resources.storage_buffers.empty() && !storage_blocks) {
    return std::string("// unavailable: the entry reads storage buffers, which GLSL ") + target.suffix + " does not have\n";
  }
  const std::string prefix = vertex ? "detip_vs_" : compute ? "detip_cs_" : "detip_fs_";
  for (const spirv_cross::Resource& resource : resources.sampled_images) {
    const uint32_t binding = compiler.get_decoration(resource.id, spv::DecorationBinding);
    compiler.set_name(resource.id, prefix + "t" + std::to_string(binding));
    compiler.unset_decoration(resource.id, spv::DecorationBinding);
    compiler.unset_decoration(resource.id, spv::DecorationDescriptorSet);
  }
  for (const spirv_cross::Resource& resource : resources.uniform_buffers) {
    const uint32_t binding = compiler.get_decoration(resource.id, spv::DecorationBinding);
    compiler.set_name(resource.base_type_id, prefix + "b" + std::to_string(binding));
    compiler.set_name(resource.id, prefix + "u" + std::to_string(binding));
    compiler.unset_decoration(resource.id, spv::DecorationBinding);
    compiler.unset_decoration(resource.id, spv::DecorationDescriptorSet);
  }
  for (const spirv_cross::Resource& resource : resources.storage_buffers) {
    const bool written = compute && compiler.get_decoration(resource.id, spv::DecorationDescriptorSet) == 1;
    const uint32_t binding = compiler.get_decoration(resource.id, spv::DecorationBinding);
    const uint32_t slot = written ? binding : binding - texture_slots;
    compiler.set_name(resource.id, prefix + (written ? "w" : "s") + std::to_string(slot));
    compiler.set_decoration(resource.id, spv::DecorationBinding, vertex || (compute && !written) ? slot : kGlFragmentStorageBase + slot);
    compiler.unset_decoration(resource.id, spv::DecorationDescriptorSet);
  }
  for (const spirv_cross::Resource& resource : resources.stage_inputs) {
    const uint32_t location = compiler.get_decoration(resource.id, spv::DecorationLocation);
    compiler.set_name(resource.id, (vertex ? "detip_a" : "detip_v") + std::to_string(location));
  }
  for (const spirv_cross::Resource& resource : resources.stage_outputs) {
    const uint32_t location = compiler.get_decoration(resource.id, spv::DecorationLocation);
    compiler.set_name(resource.id, (vertex ? "detip_v" : "detip_o") + std::to_string(location));
  }

  spirv_cross::CompilerGLSL::Options options;
  options.version = target.version;
  options.es = target.es;
  options.enable_420pack_extension = false;
  options.vertex.flip_vert_y = true;
  options.vertex.fixup_clipspace = true;
  options.vertex.support_nonzero_base_instance = false;
  options.fragment.default_float_precision = spirv_cross::CompilerGLSL::Options::Highp;
  options.fragment.default_int_precision = spirv_cross::CompilerGLSL::Options::Highp;
  compiler.set_common_options(options);
  std::string source = compiler.compile();
  if (vertex && !GuardDepthFixup(source)) {
    throw std::runtime_error("SPIRV-Cross wrote no depth fixup to guard");
  }
  return source;
}

// Integer division and remainder for uam. The GPU has no integer division: uam does it in floating point and warns that
// the result may be off, which at a multiple of the divisor is off by one. These divide in floating point as well, then
// put the quotient right with integers: once by what the first rounding left over, then by one at most. The remainder has
// the sign of the dividend, as in HLSL. Divisors are below 2^31.
constexpr const char* kUamDivision = R"(uint detip_div(uint a, uint b)
{
    uint q = uint(float(a) / float(b));
    q += uint(int(floor(float(int(a - q * b)) / float(b))));
    int rest = int(a - q * b);
    return rest < 0 ? q - 1u : (uint(rest) >= b ? q + 1u : q);
}
uvec2 detip_div(uvec2 a, uvec2 b) { return uvec2(detip_div(a.x, b.x), detip_div(a.y, b.y)); }
uvec3 detip_div(uvec3 a, uvec3 b) { return uvec3(detip_div(a.xy, b.xy), detip_div(a.z, b.z)); }
uvec4 detip_div(uvec4 a, uvec4 b) { return uvec4(detip_div(a.xy, b.xy), detip_div(a.zw, b.zw)); }
int detip_div(int a, int b) { int q = int(detip_div(uint(abs(a)), uint(abs(b)))); return (a ^ b) < 0 ? -q : q; }
ivec2 detip_div(ivec2 a, ivec2 b) { return ivec2(detip_div(a.x, b.x), detip_div(a.y, b.y)); }
ivec3 detip_div(ivec3 a, ivec3 b) { return ivec3(detip_div(a.xy, b.xy), detip_div(a.z, b.z)); }
ivec4 detip_div(ivec4 a, ivec4 b) { return ivec4(detip_div(a.xy, b.xy), detip_div(a.zw, b.zw)); }
uint detip_rem(uint a, uint b) { return a - b * detip_div(a, b); }
uvec2 detip_rem(uvec2 a, uvec2 b) { return a - b * detip_div(a, b); }
uvec3 detip_rem(uvec3 a, uvec3 b) { return a - b * detip_div(a, b); }
uvec4 detip_rem(uvec4 a, uvec4 b) { return a - b * detip_div(a, b); }
int detip_rem(int a, int b) { return a - b * detip_div(a, b); }
ivec2 detip_rem(ivec2 a, ivec2 b) { return a - b * detip_div(a, b); }
ivec3 detip_rem(ivec3 a, ivec3 b) { return a - b * detip_div(a, b); }
ivec4 detip_rem(ivec4 a, ivec4 b) { return a - b * detip_div(a, b); }
)";

// SPIRV-Cross's GLSL as uam compiles it best.
class UamCompiler final : public spirv_cross::CompilerGLSL {
 public:
  using CompilerGLSL::CompilerGLSL;

 protected:
  // An integer division by anything but a power of two (which uam turns into a shift) calls kUamDivision's. By another
  // constant uam multiplies and keeps the product's upper half, exact as well, but with an instruction (IMUL) that the
  // emulators have not got: they leave out whatever such a shader draws.
  void emit_instruction(const spirv_cross::Instruction& instruction) override {
    const spv::Op op = spv::Op(instruction.op);
    const bool is_signed = op == spv::OpSDiv || op == spv::OpSRem;
    const bool division = op == spv::OpSDiv || op == spv::OpUDiv;
    if (is_signed || division || op == spv::OpUMod) {
      const uint32_t* operands = stream(instruction);
      if (!IsPowerOfTwo(operands[3])) {
        if (!divides_) {
          divides_ = true;
          add_header_line(kUamDivision);
          force_recompile();
        }
        emit_binary_func_op_cast(operands[0], operands[1], operands[2], operands[3], division ? "detip_div" : "detip_rem", is_signed ? spirv_cross::SPIRType::Int : spirv_cross::SPIRType::UInt, false);
        return;
      }
    }
    CompilerGLSL::emit_instruction(instruction);
  }

  // The GPU's minimum and maximum pass over a NaN by themselves, as HLSL's do; SPIRV-Cross would test for one each time.
  void emit_glsl_op(uint32_t result_type, uint32_t result_id, uint32_t op, const uint32_t* arguments, uint32_t count) override {
    switch (op) {
      case GLSLstd450NMin: op = GLSLstd450FMin; break;
      case GLSLstd450NMax: op = GLSLstd450FMax; break;
      case GLSLstd450NClamp: op = GLSLstd450FClamp; break;
      default: break;
    }
    CompilerGLSL::emit_glsl_op(result_type, result_id, op, arguments, count);
  }

 private:
  // Whether a value is a constant whose every component is a power of two.
  bool IsPowerOfTwo(uint32_t id) const {
    const spirv_cross::SPIRConstant* constant = maybe_get<spirv_cross::SPIRConstant>(id);
    if (constant == nullptr || constant->specialization) return false;
    for (uint32_t i = 0; i < constant->vector_size(); ++i) {
      if (!std::has_single_bit(constant->scalar(0, i))) return false;
    }
    return true;
  }

  bool divides_ = false;
};

// The entry as GLSL 4.60 for uam, bound as the top of this file says.
std::string ToUamGlsl(const std::vector<uint32_t>& words, Stage stage, uint32_t texture_slots) {
  UamCompiler compiler(words);
  const spirv_cross::ShaderResources resources = compiler.get_shader_resources();
  for (const spirv_cross::Resource& resource : resources.sampled_images) {
    compiler.unset_decoration(resource.id, spv::DecorationDescriptorSet);
  }
  for (const spirv_cross::Resource& resource : resources.uniform_buffers) {
    compiler.unset_decoration(resource.id, spv::DecorationDescriptorSet);
  }
  for (const spirv_cross::Resource& resource : resources.storage_buffers) {
    const bool written = stage == Stage::kCompute && compiler.get_decoration(resource.id, spv::DecorationDescriptorSet) == 1;
    const uint32_t binding = compiler.get_decoration(resource.id, spv::DecorationBinding);
    compiler.set_decoration(resource.id, spv::DecorationBinding, written ? kUamReadWriteStorageBase + binding : binding - texture_slots);
    compiler.unset_decoration(resource.id, spv::DecorationDescriptorSet);
  }

  spirv_cross::CompilerGLSL::Options options;
  options.version = 460;
  options.es = false;
  options.enable_420pack_extension = true;
  options.separate_shader_objects = true;
  options.vertex.flip_vert_y = false;
  options.vertex.fixup_clipspace = false;
  options.vertex.support_nonzero_base_instance = false;
  compiler.set_common_options(options);
  return compiler.compile();
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 4) {
    return Fail("usage: detip_shader_tool <entry.spv> <vertex|fragment|compute> <out base path> [--msl|--msl-ios] [--glsl] [--uam <file>]");
  }
  const std::string input = argv[1];
  const std::string stage = argv[2];
  const std::string out = argv[3];
  std::string msl;
  bool glsl = false;
  std::string uam;
  for (int i = 4; i < argc; ++i) {
    const std::string flag = argv[i];
    if (flag == "--msl" || flag == "--msl-ios") {
      msl = flag;
    } else if (flag == "--glsl") {
      glsl = true;
    } else if (flag == "--uam" && i + 1 < argc) {
      uam = argv[++i];
    } else {
      return Fail("unknown flag " + flag);
    }
  }
  if (stage != "vertex" && stage != "fragment" && stage != "compute") {
    return Fail("the stage is vertex, fragment or compute, not " + stage);
  }
  const Stage kind = stage == "vertex" ? Stage::kVertex : stage == "compute" ? Stage::kCompute : Stage::kFragment;
  const Sets sets = kind == Stage::kVertex ? Sets{0, 1, 1} : kind == Stage::kCompute ? Sets{0, 2, 1} : Sets{2, 3, 3};
  std::vector<uint32_t> words = ReadWords(input);
  if (words.empty()) {
    return Fail("cannot read " + input);
  }
  if (TrimGatherExtended(words) && !WriteWords(input, words)) {
    return Fail("cannot write " + input);
  }

  try {
    spirv_cross::CompilerMSL compiler(words);
    const spirv_cross::ShaderResources resources = compiler.get_shader_resources();
    if (!resources.separate_images.empty() || !resources.separate_samplers.empty() || !resources.storage_images.empty()) {
      return Fail(input + ": textures must be combined with their samplers ([[vk::combinedImageSampler]], render_slots.hlsli) and nothing is written");
    }
    Counts counts;
    uint32_t storage_span = 0;
    std::string error;
    // A compute entry's written storage buffers are in a set of their own; every other storage buffer is read only.
    const auto read_only = kind == Stage::kCompute ? InSet(compiler, resources.storage_buffers, sets.resources) : resources.storage_buffers;
    const auto written = kind == Stage::kCompute ? InSet(compiler, resources.storage_buffers, sets.readwrite) : spirv_cross::SmallVector<spirv_cross::Resource>{};
    if (read_only.size() + written.size() != resources.storage_buffers.size()) {
      return Fail(input + ": a storage buffer is in neither the read only nor the read write set");
    }
    if (!SpanOf(compiler, resources.sampled_images, sets.resources, &counts.textures, &error) || !SpanOf(compiler, read_only, sets.resources, &storage_span, &error) || !SpanOf(compiler, written, sets.readwrite, &counts.readwrite_storage_buffers, &error) || !SpanOf(compiler, resources.uniform_buffers, sets.uniforms, &counts.uniform_buffers, &error)) {
      return Fail(input + ": " + error);
    }
    // Storage buffers follow the textures in the same set.
    for (const spirv_cross::Resource& resource : read_only) {
      if (compiler.get_decoration(resource.id, spv::DecorationBinding) < counts.textures) {
        return Fail(input + ": storage buffer " + resource.name + " sits among the texture slots");
      }
    }
    counts.storage_buffers = storage_span > counts.textures ? storage_span - counts.textures : 0;
    counts.clip_distances = ClipDistancesOf(compiler, resources);
    // Acceleration structures follow the read only storage buffers in the same set (SDL GPU's ray query binding).
    uint32_t structure_span = 0;
    if (!SpanOf(compiler, resources.acceleration_structures, sets.resources, &structure_span, &error)) {
      return Fail(input + ": " + error);
    }
    const uint32_t structures_first = counts.textures + counts.storage_buffers;
    for (const spirv_cross::Resource& resource : resources.acceleration_structures) {
      if (compiler.get_decoration(resource.id, spv::DecorationBinding) < structures_first) {
        return Fail(input + ": acceleration structure " + resource.name + " sits among the texture or storage buffer slots");
      }
    }
    counts.acceleration_structures = structure_span > structures_first ? structure_span - structures_first : 0;
    if (counts.acceleration_structures != 0 && (!msl.empty() || glsl || !uam.empty())) {
      return Fail(input + ": an entry that traces rays is not written as MSL or GLSL");
    }

    std::string meta = "textures " + std::to_string(counts.textures) + "\nstorage_buffers " + std::to_string(counts.storage_buffers) + "\nuniform_buffers " + std::to_string(counts.uniform_buffers) + "\nclip_distances " + std::to_string(counts.clip_distances) + "\n";
    if (kind == Stage::kCompute) {
      const auto size = [&](uint32_t axis) { return std::to_string(compiler.get_execution_mode_argument(spv::ExecutionModeLocalSize, axis)); };
      meta += "readwrite_storage_buffers " + std::to_string(counts.readwrite_storage_buffers) + "\nthreads " + size(0) + " " + size(1) + " " + size(2) + "\n";
    }
    if (counts.acceleration_structures != 0) {
      meta += "acceleration_structures " + std::to_string(counts.acceleration_structures) + "\n";
    }
    if (!WriteText(out + ".meta", meta)) {
      return Fail("cannot write " + out + ".meta");
    }

    if (msl == "--msl" || msl == "--msl-ios") {
      spirv_cross::CompilerMSL::Options options;
      options.platform = msl == "--msl-ios" ? spirv_cross::CompilerMSL::Options::iOS : spirv_cross::CompilerMSL::Options::macOS;
      options.set_msl_version(2, 1);
      compiler.set_msl_options(options);
      const spv::ExecutionModel model = kind == Stage::kVertex ? spv::ExecutionModelVertex : kind == Stage::kCompute ? spv::ExecutionModelGLCompute : spv::ExecutionModelFragment;
      for (const spirv_cross::Resource& resource : resources.sampled_images) {
        const uint32_t binding = compiler.get_decoration(resource.id, spv::DecorationBinding);
        spirv_cross::MSLResourceBinding b;
        b.stage = model;
        b.desc_set = sets.resources;
        b.binding = binding;
        b.msl_texture = binding;
        b.msl_sampler = binding;
        compiler.add_msl_resource_binding(b);
      }
      for (const spirv_cross::Resource& resource : resources.uniform_buffers) {
        const uint32_t binding = compiler.get_decoration(resource.id, spv::DecorationBinding);
        spirv_cross::MSLResourceBinding b;
        b.stage = model;
        b.desc_set = sets.uniforms;
        b.binding = binding;
        b.msl_buffer = binding;
        compiler.add_msl_resource_binding(b);
      }
      for (const spirv_cross::Resource& resource : read_only) {
        const uint32_t binding = compiler.get_decoration(resource.id, spv::DecorationBinding);
        spirv_cross::MSLResourceBinding b;
        b.stage = model;
        b.desc_set = sets.resources;
        b.binding = binding;
        b.msl_buffer = counts.uniform_buffers + (binding - counts.textures);
        compiler.add_msl_resource_binding(b);
      }
      // A compute entry's written buffers after the read only ones (SDL GPU's Metal compute layout).
      for (const spirv_cross::Resource& resource : written) {
        const uint32_t binding = compiler.get_decoration(resource.id, spv::DecorationBinding);
        spirv_cross::MSLResourceBinding b;
        b.stage = model;
        b.desc_set = sets.readwrite;
        b.binding = binding;
        b.msl_buffer = counts.uniform_buffers + counts.storage_buffers + binding;
        compiler.add_msl_resource_binding(b);
      }
      const std::string source = compiler.compile();
      if (!WriteText(out + ".msl", source)) {
        return Fail("cannot write " + out + ".msl");
      }
    }

    if (glsl) {
      for (const GlslTarget& target : kGlslTargets) {
        const std::string file = out + "." + target.suffix + ".glsl";
        std::string source;
        try {
          source = ToGlsl(words, kind, target, counts.textures);
        } catch (const std::exception& e) {
          if (!target.es) {
            throw;
          }
          // The phones' GLSL is written for the contexts to come; what SPIRV-Cross cannot write yet is recorded.
          source = std::string("// unavailable: ") + e.what() + "\n";
        }
        if (!WriteText(file, source)) {
          return Fail("cannot write " + file);
        }
      }
    }

    if (!uam.empty() && !WriteText(uam, ToUamGlsl(words, kind, counts.textures))) {
      return Fail("cannot write " + uam);
    }
  } catch (const std::exception& e) {
    return Fail(input + ": " + e.what());
  }
  return 0;
}
