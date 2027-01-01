#pragma once

// The sweets of the game that its code knows by their tags, asked of any tag: a mod's sweet with one of them as its base is
// treated as that one, and one without a base as an ordinary sweet (docs/native_fabric_items.md 3).

#include <cstdint>

#include "game/tags/tags.h"

namespace detip::native::tags {

inline constexpr int32_t kSweetFirst = 1353;
inline constexpr int32_t kSweetBad = 1355;
inline constexpr int32_t kSweetJoyous = 1371;
inline constexpr int32_t kSweetBadSmelly = 1374;
inline constexpr int32_t kSweetGolfFirst = 1375;  // red, green, blue and amber
inline constexpr int32_t kSweetGolfLast = 1378;
inline constexpr int32_t kSweetLast = 1381;

// A bad sweet or a smelly one: worth less than nothing, in the way of a train, in no crate, and good to be rid of.
inline bool IsBadSweet(int32_t tag) {
  const int32_t sweet = BehaviourTag(tag);
  return sweet == kSweetBad || sweet == kSweetBadSmelly;
}

// A golf ball: it counts its hits and carries them over the network.
inline bool IsGolfSweet(int32_t tag) {
  const int32_t sweet = BehaviourTag(tag);
  return sweet >= kSweetGolfFirst && sweet <= kSweetGolfLast;
}

// The sweet of the game a sweet is taken for where a diet names one by itself, as they do the happy, the joyous and the
// romance sweet. Anything else is only itself.
inline int32_t SweetLike(int32_t tag) {
  const int32_t base = BehaviourTag(tag);
  return base >= kSweetFirst && base <= kSweetLast ? base : tag;
}

}  // namespace detip::native::tags
