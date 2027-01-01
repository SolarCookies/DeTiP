// asset_id_debug, native: aid masks: an aid pattern split at '_' into parts, and matching an aid's parts against them.

#include <cstring>

#include "core/native.h"
#include "game/asset/asset_pending.h"
#include "game/asset/asset_support.h"
#include "game/gl/gl_mem/gl_mem.h"

namespace detip::native::asset {

namespace {

constexpr int32_t kMaxMasks = 10;
constexpr int32_t kWildcard = '*';

}  // namespace

// j_glStringCompare(a, b): glStringCompare, the qsort callback of assetIdArraySort.
int32_t j_glStringCompare(const void* a, const void* b) {
  return gl::glStringCompare(static_cast<const char*>(a), static_cast<const char*>(b));
}
DETIP_NATIVE(sub_821D14F8, j_glStringCompare);

// j_strstr(string, search): strstr.
const char* j_strstr(const char* string, const char* search) {
  return std::strstr(string, search);
}
DETIP_NATIVE(sub_821D1500, j_strstr);

// assetIdDebugCreateMask(pattern, masks, maxMasks): the pattern split at '_' into up to 10 allocated parts (a lone
// "*" part becomes null, matching anything). Returns how many parts it made; maxMasks is not used.
int32_t assetIdDebugCreateMask(const char* pattern, char** masks, int32_t maxMasks) {
  int32_t count = 0;
  const char* p = pattern;
  for (;;) {
    const char* start = p;
    while (*p != 0 && *p != '_') {
      ++p;
    }
    const uint32_t length = static_cast<uint32_t>(p - start);
    if (length == 1 && *start == kWildcard) {
      *masks = nullptr;
    } else {
      char* mask = static_cast<char*>(gl::glMemAlloc(length + 2));
      *masks = mask;
      libcmt::strncpy_s(mask, length + 1, start, length);
    }
    ++count;
    ++masks;
    if (count >= kMaxMasks || *p == 0) {
      return count;
    }
    ++p;
  }
}
DETIP_NATIVE(sub_821D1508, assetIdDebugCreateMask);

// assetIdDebugMaskName(aidString, maskCount, masks): 1 when every mask matches the aid's part of the same number
// (the "aid" part first, '*' a wildcard, case ignored; the type part must also have the mask's length), else 0.
int32_t assetIdDebugMaskName(const char* aidString, int32_t maskCount, char* const* masks) {
  for (int32_t i = 0; i < maskCount; ++i) {
    const char* mask = masks[i];
    if (mask == nullptr) {
      continue;
    }
    // The aid's part for mask i, counting from 1 at its start.
    const char* p = aidString;
    const char* start;
    for (int32_t part = 1;; ++part) {
      start = p;
      while (*p != 0 && *p != '_') {
        ++p;
      }
      if (part == i + 1) {
        break;
      }
      if (*p == 0) {
        return 0;
      }
      ++p;
    }
    const uint32_t length = static_cast<uint32_t>(p - start);
    if (length == 0) {
      return 0;
    }
    if (i == 1 && length != StringLength(mask)) {
      return 0;
    }
    if (gl::glStringCompareMaxLengthWildCards(start, mask, length, StringLength(mask), kWildcard) != 0) {
      return 0;
    }
  }
  return 1;
}
DETIP_NATIVE(sub_821D15C8, assetIdDebugMaskName);

}  // namespace detip::native::asset
