#include "install/asset_reader.h"

#include <cstring>

namespace detip::install {

uint32_t LoadBigU32(const uint8_t* p) { return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3]; }
uint16_t LoadBigU16(const uint8_t* p) { return uint16_t((p[0] << 8) | p[1]); }

float LoadBigF32(const uint8_t* p) {
  const uint32_t bits = LoadBigU32(p);
  float value;
  std::memcpy(&value, &bits, 4);
  return value;
}

AssetReader::AssetReader(const Caff& caff, uint32_t asset) : caff_(caff), asset_(asset) {
  const uint32_t data_section = caff.assets[asset].data_section;
  for (const CaffRelocations& group : caff.relocations) {
    if (group.source != data_section) continue;
    for (const uint32_t slot : group.slots) pointers_[slot] = group.destination;
  }
}

uint8_t AssetReader::U8(uint32_t at) const { return Has(at, 1) ? data()[at] : 0; }
uint16_t AssetReader::U16(uint32_t at) const { return Has(at, 2) ? LoadBigU16(data().data() + at) : 0; }
uint32_t AssetReader::U32(uint32_t at) const { return Has(at, 4) ? LoadBigU32(data().data() + at) : 0; }
float AssetReader::F32(uint32_t at) const { return Has(at, 4) ? LoadBigF32(data().data() + at) : 0.0f; }

std::string AssetReader::String(uint32_t at) const {
  if (at >= data().size()) return {};
  const char* start = reinterpret_cast<const char*>(data().data() + at);
  return std::string(start, strnlen(start, data().size() - at));
}

std::optional<AssetReader::Target> AssetReader::Pointer(uint32_t at) const {
  const auto found = pointers_.find(at);
  if (found == pointers_.end() || !Has(at, 4)) return std::nullopt;
  return Target{found->second, U32(at)};
}

std::optional<uint32_t> AssetReader::DataPointer(uint32_t at) const {
  const std::optional<Target> target = Pointer(at);
  if (!target || target->section != asset().data_section) return std::nullopt;
  return target->offset;
}

std::optional<uint32_t> AssetReader::GpuPointer(uint32_t at) const {
  const std::optional<Target> target = Pointer(at);
  if (!target || target->section != asset().gpu_section) return std::nullopt;
  return target->offset;
}

std::string AssetReader::StringAt(uint32_t at) const {
  const std::optional<uint32_t> target = DataPointer(at);
  return target ? String(*target) : std::string();
}

std::span<const uint8_t> AssetReader::Section(uint32_t section) const {
  if (section == 0 || section > caff_.sections.size()) return {};
  return caff_.sections[section - 1].bytes;
}

}  // namespace detip::install
