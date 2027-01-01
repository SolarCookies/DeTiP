#pragma once

// Reading one asset of a caff as the game's loader sees it once relocated (docs/native_install.md 2.1): its .data
// section's fields big endian, and its pointer slots, the ones the caff's relocation table lists, each an offset into
// a section of the same caff (its own .data or .gpu, or another asset's). A slot the table does not list is not a
// pointer, whatever it holds, so a null pointer and an offset of 0 never get mixed up.

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>

#include "install/caff.h"

namespace detip::install {

class AssetReader {
 public:
  AssetReader(const Caff& caff, uint32_t asset);

  const CaffAsset& asset() const { return caff_.assets[asset_]; }
  std::span<const uint8_t> data() const { return asset().data; }
  std::span<const uint8_t> gpu() const { return asset().gpu; }

  bool Has(uint64_t at, uint64_t bytes) const { return at <= data().size() && bytes <= data().size() - at; }
  uint8_t U8(uint32_t at) const;
  uint16_t U16(uint32_t at) const;
  uint32_t U32(uint32_t at) const;
  int16_t I16(uint32_t at) const { return int16_t(U16(at)); }
  int32_t I32(uint32_t at) const { return int32_t(U32(at)); }
  float F32(uint32_t at) const;
  // A nul terminated string of .data; empty past the end.
  std::string String(uint32_t at) const;

  // Where the pointer slot at `at` of .data points: the section (1 based) and the offset in it; none when the slot is
  // not a relocated pointer (a null pointer).
  struct Target {
    uint32_t section = 0;
    uint32_t offset = 0;
  };
  std::optional<Target> Pointer(uint32_t at) const;
  // A pointer slot's offset when it points into this asset's .data, or into its .gpu; none otherwise.
  std::optional<uint32_t> DataPointer(uint32_t at) const;
  std::optional<uint32_t> GpuPointer(uint32_t at) const;
  // The string a pointer slot points at in .data; empty for a null pointer.
  std::string StringAt(uint32_t at) const;
  // A section's bytes by its number.
  std::span<const uint8_t> Section(uint32_t section) const;

 private:
  const Caff& caff_;
  uint32_t asset_ = 0;
  std::unordered_map<uint32_t, uint32_t> pointers_;  // slot offset to destination section
};

uint32_t LoadBigU32(const uint8_t* p);
uint16_t LoadBigU16(const uint8_t* p);
float LoadBigF32(const uint8_t* p);

}  // namespace detip::install
