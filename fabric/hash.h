#pragma once

// A 64 bit FNV-1a hash of text: the same on every machine, in every run and in every version, for what's kept or sent
// (an asset's id, the mod set's identity). Not for anything a mod could gain by forging.

#include <cstdint>
#include <string_view>

namespace detip::native::fabric {

class Hash64 {
 public:
  // The bytes of `text`. Two texts in a row hash as their join does; use Part for texts that must stay apart.
  constexpr Hash64& Add(std::string_view text) {
    for (const char c : text) Byte(static_cast<uint8_t>(c));
    return *this;
  }
  // `text` as a part of its own, its length first: ("ab", "c") isn't ("a", "bc").
  constexpr Hash64& Part(std::string_view text) {
    for (int shift = 0; shift < 64; shift += 8) Byte(static_cast<uint8_t>(static_cast<uint64_t>(text.size()) >> shift));
    return Add(text);
  }
  constexpr uint64_t value() const { return value_; }

 private:
  constexpr void Byte(uint8_t byte) { value_ = (value_ ^ byte) * 0x100000001B3ull; }

  uint64_t value_ = 0xCBF29CE484222325ull;
};

}  // namespace detip::native::fabric
