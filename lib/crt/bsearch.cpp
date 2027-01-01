// bsearch, native: the guest runtime's binary search over a sorted array (stage 1 sdk/libcmt/bsearch.cpp). Which of
// several equal elements it lands on follows from its halving, so the steps are the guest's.

#include <cstddef>

#include "lib/crt/crt.h"
#include "core/native.h"

namespace detip::native::crt {

// bsearch(key, base, count, width, compare): an element of the sorted array comparing equal to key, or null. Each step
// compares the middle element (the lower of the two middles for an even count) and keeps the half that can still hold
// key. The guest sets errno to EINVAL and calls the invalid parameter handler for a null base with a count, a width of
// 0 or a null compare; here those return null.
//
// The guest also keeps the address of the last element left and stops once it is below the first. That last address
// is always low + (count - 1) * width, so it falls below low exactly when count reaches 0, which is the test here; it
// spares forming an address before the array.
void* bsearch(const void* key, const void* base, uint32_t count, uint32_t width, CompareFunc compare) {
  if ((base == nullptr && count != 0) || width == 0 || compare == nullptr) {
    return nullptr;
  }
  const char* low = static_cast<const char*>(base);
  while (count != 0) {
    const uint32_t half = count >> 1;
    if (half == 0) {
      return compare(key, low) == 0 ? const_cast<char*>(low) : nullptr;
    }
    const bool odd = (count & 1) != 0;
    const char* middle = low + static_cast<size_t>(odd ? half : half - 1) * width;
    const int32_t order = compare(key, middle);
    if (order == 0) {
      return const_cast<char*>(middle);
    }
    if (order < 0) {
      count = odd ? half : half - 1;
    } else {
      low = middle + width;
      count = half;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_82AE52C0, bsearch);

}  // namespace detip::native::crt
