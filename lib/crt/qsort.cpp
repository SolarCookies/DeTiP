// qsort, native: the guest runtime's quicksort (stage 1 sdk/libcmt/qsort.cpp): median of three partitioning with an
// explicit stack of the parts left to sort, and a selection sort for parts of eight elements or fewer. It is not
// stable, and which of several equal elements ends first is decided by exactly these partition steps, so every
// comparison and swap happens in the guest's order.

#include <array>
#include <cstddef>

#include "lib/crt/crt.h"
#include "core/native.h"

namespace detip::native::crt {

namespace {

constexpr uint32_t kCutoff = 8;      // parts this small are selection sorted
constexpr size_t kStackSize = 32;    // the original's two stacks in its frame (lostk and histk)

// The array being sorted: element width and the comparison.
class Sorter {
 public:
  Sorter(uint32_t width, CompareFunc compare) : width_(width), compare_(compare) {}

  int32_t Compare(const char* a, const char* b) const { return compare_(a, b); }

  // Swaps the elements at a and b byte by byte, unless they are the same.
  void Swap(char* a, char* b) const {
    if (a == b) {
      return;
    }
    for (uint32_t i = 0; i < width_; ++i) {
      const char from_b = b[i];
      b[i] = a[i];
      a[i] = from_b;
    }
  }

  // shortsort(lo, hi): moves the largest element to the end (the first of several largest), then sorts the rest the
  // same way.
  void ShortSort(char* lo, char* hi) const {
    while (hi > lo) {
      char* largest = lo;
      for (char* p = lo + width_; p <= hi; p += width_) {
        if (Compare(p, largest) > 0) {
          largest = p;
        }
      }
      Swap(largest, hi);
      hi -= width_;
    }
  }

 private:
  uint32_t width_;
  CompareFunc compare_;
};

}  // namespace

// qsort(base, count, width, compare): sorts count elements of width bytes in place. The guest sets errno to EINVAL and
// calls the invalid parameter handler for a null base with a count, a width of 0 or a null compare; here those return.
// The part sizes are compared as the guest's signed 32 bit differences, which byte differences of any array under 2 GB
// keep.
void qsort(void* base, uint32_t count, uint32_t width, CompareFunc compare) {
  if ((base == nullptr && count != 0) || width == 0 || compare == nullptr) {
    return;
  }
  if (count < 2) {
    return;
  }
  const Sorter sorter(width, compare);
  std::array<char*, kStackSize> low_stack{};
  std::array<char*, kStackSize> high_stack{};
  int32_t depth = 0;
  char* lo = static_cast<char*>(base);
  char* hi = lo + static_cast<size_t>(count - 1) * width;
  for (;;) {
    const uint32_t size = static_cast<uint32_t>(hi - lo) / width + 1;
    if (size <= kCutoff) {
      sorter.ShortSort(lo, hi);
    } else {
      char* mid = lo + static_cast<size_t>(size >> 1) * width;
      if (sorter.Compare(lo, mid) > 0) {
        sorter.Swap(lo, mid);
      }
      if (sorter.Compare(lo, hi) > 0) {
        sorter.Swap(lo, hi);
      }
      if (sorter.Compare(mid, hi) > 0) {
        sorter.Swap(mid, hi);
      }

      char* loguy = lo;
      char* higuy = hi;
      for (;;) {
        if (mid > loguy) {
          do {
            loguy += width;
          } while (loguy < mid && sorter.Compare(loguy, mid) <= 0);
        }
        if (mid <= loguy) {
          do {
            loguy += width;
          } while (loguy <= hi && sorter.Compare(loguy, mid) <= 0);
        }
        do {
          higuy -= width;
        } while (higuy > mid && sorter.Compare(higuy, mid) > 0);
        if (higuy < loguy) {
          break;
        }
        sorter.Swap(loguy, higuy);
        if (mid == higuy) {
          mid = loguy;
        }
      }

      // Step higuy back over the elements equal to the pivot, so they are left out of both parts.
      higuy += width;
      if (mid < higuy) {
        do {
          higuy -= width;
        } while (higuy > mid && sorter.Compare(higuy, mid) == 0);
      }
      if (mid >= higuy) {
        do {
          higuy -= width;
        } while (higuy > lo && sorter.Compare(higuy, mid) == 0);
      }

      // Sort the smaller part next and keep the larger one for later.
      if (static_cast<int32_t>(higuy - lo) >= static_cast<int32_t>(hi - loguy)) {
        if (lo < higuy) {
          low_stack[depth] = lo;
          high_stack[depth] = higuy;
          ++depth;
        }
        if (loguy < hi) {
          lo = loguy;
          continue;
        }
      } else {
        if (loguy < hi) {
          low_stack[depth] = loguy;
          high_stack[depth] = hi;
          ++depth;
        }
        if (lo < higuy) {
          hi = higuy;
          continue;
        }
      }
    }
    if (--depth < 0) {
      return;
    }
    lo = low_stack[depth];
    hi = high_stack[depth];
  }
}
DETIP_NATIVE(sub_82ADFB18, qsort);

}  // namespace detip::native::crt
