// audiosoundsourcemanager_sort, native (stage 1 lib/fwaudio/audiosoundsourcemanager.cpp, its library copies): the
// guest's std::sort as the debug library compiled it, twice: for the sound source manager's priorities (a
// std::vector<int>, ascending) and for its stop candidates (a std::vector<AudioSoundSource_c*> in CloserDistanceLast
// order, the furthest first). Introsort: partition around a median of three (of nine past 40 elements) while the range
// is over 32 elements and the depth allows, heap sort what is left when it ran out, else insertion sort. Each step is
// its own marked function, as the guest's linker kept them; the checked iterators' traps are nothing natively, and so
// are the division's overflow traps of _Rotate's gcd loop (its counts are never negative nor its divisor 0).

#include "core/native.h"
#include "lib/fwaudio/sourcemanager.h"

namespace detip::native::fwaudio {

namespace {

// The insertion sort's and the partition loop's threshold (_ISORT_MAX), and the median's switch to nine elements.
constexpr int32_t kInsertionSortMax = 32;
constexpr int32_t kMedianOfNineAbove = 40;

template <typename T>
int32_t Count(const T* first, const T* last) {
  return static_cast<int32_t>(last - first);
}

template <typename T>
void SwapElements(T* a, T* b) {
  const T held = *a;
  *a = *b;
  *b = held;
}

// std::_Med3 on ints, inlined into _Median: the elements at a and b swapped when b's sorts first, three times.
void SortPairInt(int32_t* a, int32_t* b) {
  if (*b < *a) {
    SwapElements(a, b);
  }
}

void Med3Int(int32_t* first, int32_t* mid, int32_t* last) {
  SortPairInt(first, mid);
  SortPairInt(mid, last);
  SortPairInt(first, mid);
}

void SortPairSource(Ptr<AudioSoundSource_c>* a, Ptr<AudioSoundSource_c>* b, AudioSoundSourceCloserDistanceLast_s pred) {
  if (pred(*b, *a)) {
    SwapElements(a, b);
  }
}

// One step of std::_Sort's loop with the equal run _Unguarded_partition gave: the smaller side sorted by the recursive
// call, the larger kept for the loop.
template <typename T, typename Recurse>
void SortStep(const audioSourceManagerSortRange_s<T>& mid, T*& first, T*& last, int32_t ideal, Recurse recurse) {
  T* midFirst = mid.first;
  T* midLast = mid.second;
  if (Count(first, midFirst) < Count(midLast, last)) {
    recurse(first, midFirst, ideal);
    first = midLast;
  } else {
    recurse(midLast, last, ideal);
    last = midFirst;
  }
}

// std::_Unguarded_partition(result, first, last): the median of three moved to the middle, the run of elements equal
// to it gathered around it, then the rest partitioned into those before and after it; *result is the equal run.
// less(a, b) orders two elements' values and median(first, mid, last) is the range's _Median.
template <typename T, typename Less, typename Median>
audioSourceManagerSortRange_s<T>* UnguardedPartition(audioSourceManagerSortRange_s<T>* result, T* first, T* last, Less less, Median median) {
  T* mid = first + Count(first, last) / 2;
  median(first, mid, last - 1);
  T* pfirst = mid;
  T* plast = pfirst + 1;
  while (first < pfirst && !less(pfirst[-1], *pfirst) && !less(*pfirst, pfirst[-1])) {
    --pfirst;
  }
  while (plast < last && !less(*plast, *pfirst) && !less(*pfirst, *plast)) {
    ++plast;
  }
  T* gfirst = plast;
  T* glast = pfirst;
  for (;;) {
    for (; gfirst < last; ++gfirst) {
      if (less(*pfirst, *gfirst)) {
        continue;
      }
      if (less(*gfirst, *pfirst)) {
        break;
      }
      SwapElements(plast, gfirst);
      ++plast;
    }
    for (; first < glast; --glast) {
      if (less(glast[-1], *pfirst)) {
        continue;
      }
      if (less(*pfirst, glast[-1])) {
        break;
      }
      --pfirst;
      SwapElements(pfirst, glast - 1);
    }
    if (glast == first && gfirst == last) {
      result->first = pfirst;
      result->second = plast;
      return result;
    }
    if (glast == first) {
      // No room below: the run moves up by one.
      if (plast != gfirst) {
        SwapElements(pfirst, plast);
      }
      ++plast;
      SwapElements(pfirst, gfirst);
      ++pfirst;
      ++gfirst;
    } else if (gfirst == last) {
      // No room above: the run moves down by one.
      --glast;
      --pfirst;
      if (glast != pfirst) {
        SwapElements(glast, pfirst);
      }
      --plast;
      SwapElements(pfirst, plast);
    } else {
      --glast;
      SwapElements(gfirst, glast);
      ++gfirst;
    }
  }
}

}  // namespace

// AudioSoundSource_c::CloserDistanceLast(a, b): whether a sorts before b, a further from its listener than b is (the
// sources' vtable slot 0x6C, IsFurtherThan; never for the centre and multi sources).
bool AudioSoundSourceCloserDistanceLast_s::operator()(AudioSoundSource_c* a, AudioSoundSource_c* b) const {
  return a->vtable->isFurtherThan(a, b);
}

// std::_Push_heap(first, hole, top, value, CloserDistanceLast): value sifted up from hole towards top.
void std__Push_heap_AudioSoundSource_cPtrPtr_int_AudioSoundSource_cPtr_AudioSoundSource_c_CloserDistanceLast(Ptr<AudioSoundSource_c>* first, int32_t hole, int32_t top, AudioSoundSource_c* value, AudioSoundSourceCloserDistanceLast_s pred) {
  for (int32_t parent = (hole - 1) / 2; top < hole && pred(first[parent], value); parent = (hole - 1) / 2) {
    first[hole] = first[parent];
    hole = parent;
  }
  first[hole] = value;
}
DETIP_NATIVE(sub_82A55138, std__Push_heap_AudioSoundSource_cPtrPtr_int_AudioSoundSource_cPtr_AudioSoundSource_c_CloserDistanceLast);

// std::_Adjust_heap<int *>(first, hole, bottom, value): the hole moved down to a leaf along the larger children, then
// value pushed up from it (the push inlined).
void std__Adjust_heap_intPtr_int(int32_t* first, int32_t hole, int32_t bottom, int32_t value) {
  const int32_t top = hole;
  int32_t child = 2 * hole + 2;
  for (; child < bottom; child = 2 * child + 2) {
    if (first[child] < first[child - 1]) {
      --child;
    }
    first[hole] = first[child];
    hole = child;
  }
  if (child == bottom) {
    first[hole] = first[bottom - 1];
    hole = bottom - 1;
  }
  for (int32_t parent = (hole - 1) / 2; top < hole && first[parent] < value; parent = (hole - 1) / 2) {
    first[hole] = first[parent];
    hole = parent;
  }
  first[hole] = value;
}
DETIP_NATIVE(sub_82A55360, std__Adjust_heap_intPtr_int);

// std::_Med3(first, mid, last, CloserDistanceLast): the three sources put in order.
void std__Med3_AudioSoundSource_cPtrPtr_AudioSoundSource_c_CloserDistanceLast(Ptr<AudioSoundSource_c>* first, Ptr<AudioSoundSource_c>* mid, Ptr<AudioSoundSource_c>* last, AudioSoundSourceCloserDistanceLast_s pred) {
  SortPairSource(first, mid, pred);
  SortPairSource(mid, last, pred);
  SortPairSource(first, mid, pred);
}
DETIP_NATIVE(sub_82A55420, std__Med3_AudioSoundSource_cPtrPtr_AudioSoundSource_c_CloserDistanceLast);

// std::_Adjust_heap(first, hole, bottom, value, CloserDistanceLast): the hole moved down to a leaf, then value pushed
// up from it.
void std__Adjust_heap_AudioSoundSource_cPtrPtr_int_AudioSoundSource_cPtr_AudioSoundSource_c_CloserDistanceLast(Ptr<AudioSoundSource_c>* first, int32_t hole, int32_t bottom, AudioSoundSource_c* value, AudioSoundSourceCloserDistanceLast_s pred) {
  const int32_t top = hole;
  int32_t child = 2 * hole + 2;
  for (; child < bottom; child = 2 * child + 2) {
    if (pred(first[child], first[child - 1])) {
      --child;
    }
    first[hole] = first[child];
    hole = child;
  }
  if (child == bottom) {
    first[hole] = first[bottom - 1];
    hole = bottom - 1;
  }
  std__Push_heap_AudioSoundSource_cPtrPtr_int_AudioSoundSource_cPtr_AudioSoundSource_c_CloserDistanceLast(first, hole, top, value, pred);
}
DETIP_NATIVE(sub_82A554D0, std__Adjust_heap_AudioSoundSource_cPtrPtr_int_AudioSoundSource_cPtr_AudioSoundSource_c_CloserDistanceLast);

// std::_Median<int *>(first, mid, last): the median of three, or past 40 elements the median of three medians of
// three.
void std__Median_intPtr(int32_t* first, int32_t* mid, int32_t* last) {
  const int32_t count = Count(first, last);
  if (count > kMedianOfNineAbove) {
    const int32_t step = (count + 1) / 8;
    Med3Int(first, first + step, first + 2 * step);
    Med3Int(mid - step, mid, mid + step);
    Med3Int(last - 2 * step, last - step, last);
    Med3Int(first + step, mid, last - step);
  } else {
    Med3Int(first, mid, last);
  }
}
DETIP_NATIVE(sub_82A55590, std__Median_intPtr);

// std::_Make_heap<int *>(first, last): every parent adjusted, the last first.
void std__Make_heap_intPtr_int(int32_t* first, int32_t* last) {
  const int32_t bottom = Count(first, last);
  for (int32_t hole = bottom / 2; hole > 0;) {
    --hole;
    std__Adjust_heap_intPtr_int(first, hole, bottom, first[hole]);
  }
}
DETIP_NATIVE(sub_82A55730, std__Make_heap_intPtr_int);

// std::_Insertion_sort1<int *>(first, last): each element moved down to its place; one before the first moves the
// whole sorted run up by one (copy_backward, a memmove).
void std__Insertion_sort1_intPtr_int(int32_t* first, int32_t* last) {
  if (first == last) {
    return;
  }
  for (int32_t* next = first + 1; next != last; ++next) {
    const int32_t value = *next;
    if (value < *first) {
      for (int32_t* to = next; to != first; --to) {
        *to = to[-1];
      }
      *first = value;
      continue;
    }
    int32_t* hole = next;
    for (int32_t* before = next - 1; value < *before; --before) {
      *hole = *before;
      hole = before;
    }
    *hole = value;
  }
}
DETIP_NATIVE(sub_82A55788, std__Insertion_sort1_intPtr_int);

// std::_Median(first, mid, last, CloserDistanceLast).
void std__Median_AudioSoundSource_cPtrPtr_AudioSoundSource_c_CloserDistanceLast(Ptr<AudioSoundSource_c>* first, Ptr<AudioSoundSource_c>* mid, Ptr<AudioSoundSource_c>* last, AudioSoundSourceCloserDistanceLast_s pred) {
  const int32_t count = Count(first, last);
  if (count > kMedianOfNineAbove) {
    const int32_t step = (count + 1) / 8;
    std__Med3_AudioSoundSource_cPtrPtr_AudioSoundSource_c_CloserDistanceLast(first, first + step, first + 2 * step, pred);
    std__Med3_AudioSoundSource_cPtrPtr_AudioSoundSource_c_CloserDistanceLast(mid - step, mid, mid + step, pred);
    std__Med3_AudioSoundSource_cPtrPtr_AudioSoundSource_c_CloserDistanceLast(last - 2 * step, last - step, last, pred);
    std__Med3_AudioSoundSource_cPtrPtr_AudioSoundSource_c_CloserDistanceLast(first + step, mid, last - step, pred);
  } else {
    std__Med3_AudioSoundSource_cPtrPtr_AudioSoundSource_c_CloserDistanceLast(first, mid, last, pred);
  }
}
DETIP_NATIVE(sub_82A55838, std__Median_AudioSoundSource_cPtrPtr_AudioSoundSource_c_CloserDistanceLast);

// std::_Make_heap(first, last, CloserDistanceLast).
void std__Make_heap_AudioSoundSource_cPtrPtr_int_AudioSoundSource_cPtr_AudioSoundSource_c_CloserDistanceLast(Ptr<AudioSoundSource_c>* first, Ptr<AudioSoundSource_c>* last, AudioSoundSourceCloserDistanceLast_s pred) {
  const int32_t bottom = Count(first, last);
  for (int32_t hole = bottom / 2; hole > 0;) {
    --hole;
    std__Adjust_heap_AudioSoundSource_cPtrPtr_int_AudioSoundSource_cPtr_AudioSoundSource_c_CloserDistanceLast(first, hole, bottom, first[hole], pred);
  }
}
DETIP_NATIVE(sub_82A558D8, std__Make_heap_AudioSoundSource_cPtrPtr_int_AudioSoundSource_cPtr_AudioSoundSource_c_CloserDistanceLast);

// std::_Insertion_sort(first, last, CloserDistanceLast): each source found its place among those before it and rotated
// down to it (_Rotate of [place, next)).
void std__Insertion_sort_AudioSoundSource_cPtrPtr_AudioSoundSource_c_CloserDistanceLast(Ptr<AudioSoundSource_c>* first, Ptr<AudioSoundSource_c>* last, AudioSoundSourceCloserDistanceLast_s pred) {
  if (first == last) {
    return;
  }
  for (Ptr<AudioSoundSource_c>* it = first + 1; it != last; ++it) {
    Ptr<AudioSoundSource_c>* next = it + 1;
    Ptr<AudioSoundSource_c>* place = first;
    if (!pred(*it, *first)) {
      Ptr<AudioSoundSource_c>* before = it - 1;
      if (!pred(*it, *before)) {
        continue;
      }
      do {
        place = before;
        --before;
      } while (pred(*it, *before));
    }
    if (place != it && it != next) {
      std__Rotate_AudioSoundSource_cPtrPtr_int_AudioSoundSource_cPtr(place, it, next);
    }
  }
}
DETIP_NATIVE(sub_82A55FB0, std__Insertion_sort_AudioSoundSource_cPtrPtr_AudioSoundSource_c_CloserDistanceLast);

// std::_Sort_heap<int *>(first, last): the heap's top swapped to the end, one element at a time, the rest adjusted.
void std__Sort_heap_intPtr(int32_t* first, int32_t* last) {
  for (; Count(first, last) > 1; --last) {
    const int32_t value = last[-1];
    last[-1] = *first;
    std__Adjust_heap_intPtr_int(first, 0, Count(first, last - 1), value);
  }
}
DETIP_NATIVE(sub_82A56960, std__Sort_heap_intPtr);

// std::_Sort_heap(first, last, CloserDistanceLast).
void std__Sort_heap_AudioSoundSource_cPtrPtr_AudioSoundSource_c_CloserDistanceLast(Ptr<AudioSoundSource_c>* first, Ptr<AudioSoundSource_c>* last, AudioSoundSourceCloserDistanceLast_s pred) {
  for (; Count(first, last) > 1; --last) {
    AudioSoundSource_c* value = last[-1];
    last[-1] = *first;
    std__Adjust_heap_AudioSoundSource_cPtrPtr_int_AudioSoundSource_cPtr_AudioSoundSource_c_CloserDistanceLast(first, 0, Count(first, last - 1), value, pred);
  }
}
DETIP_NATIVE(sub_82A569C0, std__Sort_heap_AudioSoundSource_cPtrPtr_AudioSoundSource_c_CloserDistanceLast);

// std::_Sort<int *>(first, last, ideal): partitions while the range is over 32 elements and the ideal allows (the
// ideal cut to three quarters each time), then heap sorts what is left if the ideal ran out, else insertion sorts it.
void std__Sort_intPtr_int(int32_t* first, int32_t* last, int32_t ideal) {
  int32_t count = Count(first, last);
  for (; count > kInsertionSortMax && ideal > 0; count = Count(first, last)) {
    audioSourceManagerSortRange_s<int32_t> mid;
    std__Unguarded_partition_intPtr(&mid, first, last);
    ideal /= 2;
    ideal += ideal / 2;
    SortStep(mid, first, last, ideal, [](int32_t* from, int32_t* to, int32_t depth) { std__Sort_intPtr_int(from, to, depth); });
  }
  if (count > kInsertionSortMax) {
    if (Count(first, last) > 1) {
      std__Make_heap_intPtr_int(first, last);
    }
    std__Sort_heap_intPtr(first, last);
  } else if (count > 1) {
    std__Insertion_sort1_intPtr_int(first, last);
  }
}
DETIP_NATIVE(sub_82A57CB0, std__Sort_intPtr_int);

// std::_Sort(first, last, ideal, CloserDistanceLast).
void std__Sort_AudioSoundSource_cPtrPtr_int_AudioSoundSource_c_CloserDistanceLast(Ptr<AudioSoundSource_c>* first, Ptr<AudioSoundSource_c>* last, int32_t ideal, AudioSoundSourceCloserDistanceLast_s pred) {
  int32_t count = Count(first, last);
  for (; count > kInsertionSortMax && ideal > 0; count = Count(first, last)) {
    audioSourceManagerSortRange_s<Ptr<AudioSoundSource_c>> mid;
    std__Unguarded_partition_AudioSoundSource_cPtrPtr_AudioSoundSource_c_CloserDistanceLast(&mid, first, last, pred);
    ideal /= 2;
    ideal += ideal / 2;
    SortStep(mid, first, last, ideal, [pred](Ptr<AudioSoundSource_c>* from, Ptr<AudioSoundSource_c>* to, int32_t depth) { std__Sort_AudioSoundSource_cPtrPtr_int_AudioSoundSource_c_CloserDistanceLast(from, to, depth, pred); });
  }
  if (count > kInsertionSortMax) {
    if (Count(first, last) > 1) {
      std__Make_heap_AudioSoundSource_cPtrPtr_int_AudioSoundSource_cPtr_AudioSoundSource_c_CloserDistanceLast(first, last, pred);
    }
    std__Sort_heap_AudioSoundSource_cPtrPtr_AudioSoundSource_c_CloserDistanceLast(first, last, pred);
  } else if (count > 1) {
    std__Insertion_sort_AudioSoundSource_cPtrPtr_AudioSoundSource_c_CloserDistanceLast(first, last, pred);
  }
}
DETIP_NATIVE(sub_82A57DB8, std__Sort_AudioSoundSource_cPtrPtr_int_AudioSoundSource_c_CloserDistanceLast);

// std::sort(first, last) on std::vector<int> iterators: the debug check that both belong to one vector (nothing
// natively), then _Sort with the range's size as the ideal.
void std__sort__Vector_iterator_int(msstd::msVectorIterator_s<audioSourceManagerIntVector_s> first, msstd::msVectorIterator_s<audioSourceManagerIntVector_s> last) {
  std__Sort_intPtr_int(first.element, last.element, Count(first.element, last.element));
}
DETIP_NATIVE(sub_82A57ED8, std__sort__Vector_iterator_int);

// std::sort(first, last, CloserDistanceLast) on std::vector<AudioSoundSource_c *> iterators.
void std__sort__Vector_iterator_AudioSoundSource_cPtr_AudioSoundSource_c_CloserDistanceLast(msstd::msVectorIterator_s<audioSourceManagerSourceVector_s> first, msstd::msVectorIterator_s<audioSourceManagerSourceVector_s> last, AudioSoundSourceCloserDistanceLast_s pred) {
  std__Sort_AudioSoundSource_cPtrPtr_int_AudioSoundSource_c_CloserDistanceLast(first.element, last.element, Count(first.element, last.element), pred);
}
DETIP_NATIVE(sub_82A57F30, std__sort__Vector_iterator_AudioSoundSource_cPtr_AudioSoundSource_c_CloserDistanceLast);

// std::_Rotate(first, mid, last) of AudioSoundSource_c pointers: [first, last) rotated so mid comes first, in
// gcd(total, shift) cycles, each moving the elements round by the shift from first + its cycle number.
void std__Rotate_AudioSoundSource_cPtrPtr_int_AudioSoundSource_cPtr(Ptr<AudioSoundSource_c>* first, Ptr<AudioSoundSource_c>* mid, Ptr<AudioSoundSource_c>* last) {
  const int32_t shift = Count(first, mid);
  const int32_t total = Count(first, last);
  int32_t cycles = total;
  for (int32_t factor = shift; factor != 0;) {
    const int32_t remainder = cycles % factor;
    cycles = factor;
    factor = remainder;
  }
  if (!(cycles < total) || !(cycles > 0)) {
    return;
  }
  for (; cycles > 0; --cycles) {
    Ptr<AudioSoundSource_c>* start = first + cycles;
    const Ptr<AudioSoundSource_c> held = *start;
    Ptr<AudioSoundSource_c>* hole = start;
    Ptr<AudioSoundSource_c>* next = start + shift == last ? first : start + shift;
    while (next != start) {
      const int32_t left = Count(next, last);
      *hole = *next;
      hole = next;
      next = shift < left ? next + shift : first + (shift - left);
    }
    *hole = held;
  }
}
DETIP_NATIVE(sub_82A551C0, std__Rotate_AudioSoundSource_cPtrPtr_int_AudioSoundSource_cPtr);

// std::_Unguarded_partition<int *>(result, first, last): the priorities partitioned around their median. Returns
// result.
audioSourceManagerSortRange_s<int32_t>* std__Unguarded_partition_intPtr(audioSourceManagerSortRange_s<int32_t>* result, int32_t* first, int32_t* last) {
  const auto less = [](int32_t a, int32_t b) { return a < b; };
  return UnguardedPartition(result, first, last, less, std__Median_intPtr);
}
DETIP_NATIVE(sub_82A55B68, std__Unguarded_partition_intPtr);

// std::_Unguarded_partition(result, first, last, CloserDistanceLast): the stop candidates partitioned around their
// median. Returns result.
audioSourceManagerSortRange_s<Ptr<AudioSoundSource_c>>* std__Unguarded_partition_AudioSoundSource_cPtrPtr_AudioSoundSource_c_CloserDistanceLast(audioSourceManagerSortRange_s<Ptr<AudioSoundSource_c>>* result, Ptr<AudioSoundSource_c>* first, Ptr<AudioSoundSource_c>* last, AudioSoundSourceCloserDistanceLast_s pred) {
  const auto median = [pred](Ptr<AudioSoundSource_c>* low, Ptr<AudioSoundSource_c>* mid, Ptr<AudioSoundSource_c>* high) { std__Median_AudioSoundSource_cPtrPtr_AudioSoundSource_c_CloserDistanceLast(low, mid, high, pred); };
  return UnguardedPartition(result, first, last, pred, median);
}
DETIP_NATIVE(sub_82A55D38, std__Unguarded_partition_AudioSoundSource_cPtrPtr_AudioSoundSource_c_CloserDistanceLast);

}  // namespace detip::native::fwaudio
