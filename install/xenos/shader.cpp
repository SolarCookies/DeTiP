#include "install/xenos/shader.h"

#include <algorithm>
#include <cstring>
#include <format>
#include <map>
#include <utility>

#include <xxhash.h>

namespace detip::install::xenos {

namespace {

constexpr uint32_t kContainerMagic = 0x102A1100;
constexpr uint32_t kContainerMagicMask = 0xFFFFFF00;
constexpr uint32_t kHeaderWords = 9;
constexpr uint32_t kVertexFlag = 1;
constexpr uint32_t kShaderOffsetAt = 0x18;    // the shader table's offset in the header
constexpr uint32_t kElementCountsAt = 0x18;   // in the shader table: prefix, element count, tail count
constexpr uint32_t kElementsAt = 0x24;        // in the shader table: the entries
constexpr uint32_t kInstructionBytes = 12;    // one ALU or fetch slot: three words

// The control flow exec instructions, and the ones that end the program (xenos_to_hlsl.EXEC_OPS, END_OPS).
constexpr bool IsExec(uint32_t op) { return op == 1 || op == 2 || op == 3 || op == 4 || op == 5 || op == 6 || op == 13 || op == 14; }
constexpr bool IsEnd(uint32_t op) { return op == 2 || op == 4 || op == 6 || op == 14; }

constexpr const char* kUsageNames[] = {"POSITION", "BLENDWEIGHT", "BLENDINDICES", "NORMAL", "PSIZE", "TEXCOORD", "TANGENT", "BINORMAL", "TESSFACTOR", "POSITIONT", "COLOR", "FOG", "DEPTH", "SAMPLE"};

constexpr uint8_t kFormat8888 = 6;

uint32_t BigU32(const uint8_t* p) { return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3]; }

int8_t SignExtend6(uint32_t value) { return int8_t(value & 0x20 ? int32_t(value) - 64 : int32_t(value)); }

struct ControlFlow {
  uint32_t op = 0;
  uint32_t address = 0;
  uint32_t count = 0;
  uint32_t sequence = 0;
};

// The control flow up to the first instruction slot an exec points at, trimmed after the last end (decode_cf).
std::vector<ControlFlow> DecodeControlFlow(const std::vector<uint32_t>& ucode) {
  std::vector<ControlFlow> flows;
  size_t first_instruction = ucode.size() / 3;
  for (size_t slot = 0; slot < first_instruction && slot * 3 + 2 < ucode.size(); ++slot) {
    const uint64_t d0 = ucode[slot * 3], d1 = ucode[slot * 3 + 1], d2 = ucode[slot * 3 + 2];
    for (const uint64_t bits : {d0 | ((d1 & 0xFFFF) << 32), (d1 >> 16) | (d2 << 16)}) {
      ControlFlow flow;
      flow.op = uint32_t((bits >> 44) & 0xF);
      if (IsExec(flow.op)) {
        flow.address = uint32_t(bits & 0xFFF);
        flow.count = uint32_t((bits >> 12) & 7);
        flow.sequence = uint32_t((bits >> 16) & 0xFFF);
        if (flow.count) first_instruction = std::min<size_t>(first_instruction, flow.address);
      }
      flows.push_back(flow);
    }
  }
  size_t last = flows.empty() ? 0 : flows.size() - 1;
  for (size_t i = 0; i < flows.size(); ++i) {
    if (IsEnd(flows[i].op)) last = i;
  }
  if (!flows.empty()) flows.resize(last + 1);
  return flows;
}

// A fetch as the microcode has it, keyed by fetch constant and offset, with the instruction addresses fetching it.
struct RawFetch {
  VertexFetch fetch;
  std::vector<uint32_t> addresses;
};

std::vector<RawFetch> DecodeFetches(const std::vector<uint32_t>& ucode) {
  std::vector<RawFetch> fetches;
  std::map<std::pair<uint32_t, uint32_t>, size_t> by_key;
  std::optional<uint32_t> last_constant;
  uint32_t last_stride = 0;
  for (const ControlFlow& flow : DecodeControlFlow(ucode)) {
    if (!IsExec(flow.op)) continue;
    for (uint32_t i = 0; i < flow.count; ++i) {
      const uint32_t address = flow.address + i;
      if (!((flow.sequence >> (2 * i)) & 1) || size_t(address) * 3 + 2 >= ucode.size()) continue;
      const uint32_t w0 = ucode[address * 3], w1 = ucode[address * 3 + 1], w2 = ucode[address * 3 + 2];
      if ((w0 & 0x1F) != 0) continue;  // not a vfetch
      uint32_t constant = ((w0 >> 20) & 0x1F) * 3 + ((w0 >> 25) & 3);
      const bool mini = ((w1 >> 30) & 1) != 0;
      uint32_t stride = 0;
      if (mini && last_constant) {
        constant = *last_constant;
        stride = last_stride;
      } else {
        stride = w2 & 0xFF;
        last_constant = constant;
        last_stride = stride;
      }
      const std::pair<uint32_t, uint32_t> key{constant, (w2 >> 8) & 0x7FFFFF};
      auto found = by_key.find(key);
      if (found == by_key.end()) {
        RawFetch raw;
        raw.fetch.fetch_constant = uint8_t(constant);
        raw.fetch.offset_dwords = key.second;
        raw.fetch.stride_dwords = stride;
        raw.fetch.format = uint8_t((w1 >> 16) & 0x3F);
        raw.fetch.is_signed = ((w1 >> 12) & 1) != 0;
        raw.fetch.is_integer = ((w1 >> 13) & 1) != 0;
        raw.fetch.exp_adjust = SignExtend6((w1 >> 24) & 0x3F);
        raw.fetch.swizzle = uint16_t(w1 & 0xFFF);
        found = by_key.emplace(key, fetches.size()).first;
        fetches.push_back(std::move(raw));
      } else {
        VertexFetch& fetch = fetches[found->second].fetch;
        const uint16_t swizzle = uint16_t(w1 & 0xFFF);
        if (swizzle != fetch.swizzle && std::find(fetch.other_swizzles.begin(), fetch.other_swizzles.end(), swizzle) == fetch.other_swizzles.end()) fetch.other_swizzles.push_back(swizzle);
      }
      fetches[found->second].addresses.push_back(address);
    }
  }
  return fetches;
}

struct Element {
  uint8_t usage = 0;
  uint8_t index = 0;
  bool operator==(const Element&) const = default;
  bool operator<(const Element& o) const { return usage != o.usage ? usage < o.usage : index < o.index; }
};

// Pairs each fetch with its usage (vertex_semantics): by the container's instruction addresses, or rebuilt from the
// declaration order when the counts allow it. Returns whether it was rebuilt.
bool PairUsages(std::vector<RawFetch>& fetches, const std::vector<std::pair<uint32_t, Element>>& declared) {
  // The container's pairing: each element names the instruction that fetches it.
  std::vector<Element> elements;
  for (const auto& [address, element] : declared) {
    if (std::find(elements.begin(), elements.end(), element) == elements.end()) elements.push_back(element);
  }
  for (RawFetch& raw : fetches) {
    for (const auto& [address, element] : declared) {
      if (std::find(raw.addresses.begin(), raw.addresses.end(), address) != raw.addresses.end()) {
        raw.fetch.usage = element.usage;
        raw.fetch.usage_index = element.index;
      }
    }
  }
  if (elements.size() != fetches.size()) return false;

  constexpr uint8_t kPosition = uint8_t(Usage::kPosition), kNormal = uint8_t(Usage::kNormal), kBinormal = uint8_t(Usage::kBinormal), kTangent = uint8_t(Usage::kTangent), kColor = uint8_t(Usage::kColor), kTexCoord = uint8_t(Usage::kTexCoord);
  std::vector<RawFetch*> stream0, others;
  for (RawFetch& raw : fetches) (raw.fetch.fetch_constant == kStream0FetchConstant ? stream0 : others).push_back(&raw);
  std::sort(stream0.begin(), stream0.end(), [](const RawFetch* a, const RawFetch* b) { return a->fetch.offset_dwords < b->fetch.offset_dwords; });
  std::sort(others.begin(), others.end(), [](const RawFetch* a, const RawFetch* b) { return a->fetch.fetch_constant > b->fetch.fetch_constant; });
  std::vector<Element> fixed, colors, texcoords, extra_positions;
  for (const Element e : {Element{kPosition, 0}, Element{kNormal, 0}, Element{kBinormal, 0}, Element{kTangent, 0}}) {
    if (std::find(elements.begin(), elements.end(), e) != elements.end()) fixed.push_back(e);
  }
  for (const Element& e : elements) {
    if (e.usage == kColor) colors.push_back(e);
    if (e.usage == kTexCoord) texcoords.push_back(e);
    if (e.usage == kPosition && e.index > 0) extra_positions.push_back(e);
  }
  std::sort(colors.begin(), colors.end());
  std::sort(texcoords.begin(), texcoords.end());
  std::sort(extra_positions.begin(), extra_positions.end());
  if (fixed.size() + colors.size() + texcoords.size() + extra_positions.size() != elements.size()) return false;
  if (extra_positions.size() != others.size() || stream0.size() != fixed.size() + colors.size() + texcoords.size()) return false;
  std::vector<RawFetch*> rest(stream0.begin() + fixed.size(), stream0.end());
  std::vector<RawFetch*> color_slots, texcoord_slots;
  for (RawFetch* raw : rest) (raw->fetch.format == kFormat8888 && !raw->fetch.is_integer ? color_slots : texcoord_slots).push_back(raw);
  if (color_slots.size() != colors.size()) return false;

  auto assign = [](RawFetch* raw, const Element& e) {
    raw->fetch.usage = e.usage;
    raw->fetch.usage_index = e.index;
  };
  bool changed = false;
  auto assign_all = [&](const std::vector<RawFetch*>& slots, const std::vector<Element>& wanted) {
    for (size_t i = 0; i < slots.size(); ++i) {
      changed |= slots[i]->fetch.usage != wanted[i].usage || slots[i]->fetch.usage_index != wanted[i].index;
      assign(slots[i], wanted[i]);
    }
  };
  assign_all(std::vector<RawFetch*>(stream0.begin(), stream0.begin() + fixed.size()), fixed);
  assign_all(color_slots, colors);
  assign_all(texcoord_slots, texcoords);
  assign_all(others, extra_positions);
  return changed;
}

}  // namespace

const char* UsageName(uint8_t usage) { return usage < std::size(kUsageNames) ? kUsageNames[usage] : "ATTR"; }

uint32_t FormatComponents(uint8_t format) {
  switch (format) {
    case 6: case 7: case 26: case 32: case 35: case 38: return 4;
    case 57: return 3;
    case 25: case 31: case 34: case 37: return 2;
    case 33: case 36: return 1;
    default: return 0;
  }
}

uint32_t FormatBytes(uint8_t format) {
  switch (format) {
    case 26: case 32: case 34: case 37: return 8;
    case 35: case 38: return 16;
    case 57: return 12;
    default: return 4;
  }
}

std::string HashText(uint64_t hash) { return std::format("{:016X}", hash); }

std::optional<ContainerSizes> ReadContainerSizes(std::span<const uint8_t> header) {
  if (header.size() < kHeaderWords * 4) return std::nullopt;
  ContainerSizes sizes{BigU32(header.data()), BigU32(header.data() + 4), BigU32(header.data() + 8)};
  if ((sizes.flags & kContainerMagicMask) != kContainerMagic) return std::nullopt;
  return sizes;
}

std::optional<ShaderInfo> ReadShader(std::span<const uint8_t> header, std::span<const uint8_t> physical, std::string* why) {
  const std::optional<ContainerSizes> sizes = ReadContainerSizes(header);
  if (!sizes || header.size() < sizes->virtual_size || physical.size() < sizes->physical_size) {
    *why = "not a whole shader container";
    return std::nullopt;
  }
  header = header.first(sizes->virtual_size);
  physical = physical.first(sizes->physical_size);
  ShaderInfo info;
  info.vertex = (sizes->flags & kVertexFlag) != 0;
  const uint32_t shader_at = BigU32(header.data() + kShaderOffsetAt);
  if (shader_at + 8 > header.size()) {
    *why = "its shader table is outside its header";
    return std::nullopt;
  }
  const uint32_t ucode_at = BigU32(header.data() + shader_at);
  const uint32_t ucode_size = BigU32(header.data() + shader_at + 4);
  if (uint64_t(ucode_at) + ucode_size > physical.size()) {
    *why = "its microcode runs past its physical part";
    return std::nullopt;
  }

  // The vertex elements of the shader table: (instruction address, usage, index) each.
  std::vector<std::pair<uint32_t, Element>> declared;
  std::vector<uint32_t> fetch_slots;
  if (info.vertex) {
    if (shader_at + kElementsAt > header.size()) {
      *why = "its vertex element table is outside its header";
      return std::nullopt;
    }
    const uint32_t prefix = BigU32(header.data() + shader_at + kElementCountsAt);
    const uint32_t count = BigU32(header.data() + shader_at + kElementCountsAt + 4);
    const uint64_t entries = (header.size() - (shader_at + kElementsAt)) / 4;
    if (uint64_t(prefix) + count > entries) {
      *why = "its vertex element table runs past its header";
      return std::nullopt;
    }
    for (uint32_t i = 0; i < count; ++i) {
      const uint32_t e = BigU32(header.data() + shader_at + kElementsAt + (prefix + i) * 4);
      declared.push_back({e & 0xFFF, Element{uint8_t((e >> 12) & 0xF), uint8_t((e >> 16) & 0xF)}});
      fetch_slots.push_back(ucode_at + (e & 0xFFF) * kInstructionBytes);
    }
  }

  // The hash: the header, then the microcode with the patched fetch slots zeroed.
  std::vector<uint8_t> code(physical.begin(), physical.end());
  for (const uint32_t slot : fetch_slots) {
    if (uint64_t(slot) + kInstructionBytes <= code.size()) std::memset(code.data() + slot, 0, kInstructionBytes);
  }
  XXH3_state_t* state = XXH3_createState();
  XXH3_64bits_reset(state);
  XXH3_64bits_update(state, header.data(), header.size());
  XXH3_64bits_update(state, code.data(), code.size());
  info.hash = XXH3_64bits_digest(state);
  XXH3_freeState(state);

  if (info.vertex) {
    std::vector<uint32_t> ucode(ucode_size / 4);
    for (size_t i = 0; i < ucode.size(); ++i) ucode[i] = BigU32(physical.data() + ucode_at + i * 4);
    std::vector<RawFetch> fetches = DecodeFetches(ucode);
    info.declaration_order = PairUsages(fetches, declared);
    for (RawFetch& raw : fetches) info.fetches.push_back(std::move(raw.fetch));
  }
  return info;
}

}  // namespace detip::install::xenos
