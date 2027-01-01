#pragma once

// stats, native: the patterns the stats getters inline (the thread's random float, the 8 byte aid copy and test), the
// views of a stats asset as its kind, and the shared text buffer the movement getters print aid formats into.

#include <cstdint>
#include <cstring>
#include <type_traits>

#include "game/asset/asset_aid.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/stats/stats_types.h"

namespace detip::native::stats {

using ml::RandomUnit;
using asset::CopyAid;

using asset::AidIsSet;

// An assetId_s cleared, as the original stores a 64 bit 0.
inline void ClearAid(uint8_t* aid) {
  std::memset(aid, 0, kAidSize);
}

// The guest's 2048 byte text buffer at 0x83E9ECB0, which the movement getters print an animation aid format into
// before statsCommonGetAid reads it. The guest shares it with other modules, none of which reads what the stats code
// leaves in it.
inline constexpr uint32_t kAidFormatBufferSize = 2048;

inline char* AidFormatBuffer() {
  static char buffer[kAidFormatBufferSize];
  return buffer;
}

}  // namespace detip::native::stats
