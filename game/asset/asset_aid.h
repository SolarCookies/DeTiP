#pragma once

// asset_aid, native: the 8 bytes that name an asset (an aid), and the texts that do.

#include <cstdint>
#include <cstring>

namespace detip::native::asset {

inline constexpr uint32_t kAidBytes = 8;

// Whether an aid names anything: any of its bytes is set.
inline bool AidIsSet(const uint8_t* aid) {
  uint64_t value;
  std::memcpy(&value, aid, kAidBytes);
  return value != 0;
}

// One aid copied over another, which may be the same one.
inline void CopyAid(uint8_t* to, const uint8_t* from) {
  std::memmove(to, from, kAidBytes);
}

// Whether a text names an asset: it starts with "aid_" (the original compares its first word).
inline bool IsAid(const char* text) {
  return text[0] == 'a' && text[1] == 'i' && text[2] == 'd' && text[3] == '_';
}

}  // namespace detip::native::asset
