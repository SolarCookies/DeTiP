// gl_mem_physical, native: physical (GPU visible) memory, with a free list that keeps freed blocks for reuse. Natively a
// physical block is a block of the native allocator: XPhysicalAlloc is Allocate with the alignment, XPhysicalSize is
// AllocationSize, XPhysicalFree is Free, and XPhysicalProtect (write combining) has no host meaning.

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/thread/thread.h"

namespace detip::native::gl {

namespace {

constexpr uint32_t kPhysicalAlignment = 128;  // mePhysicalAlloc's block alignment and size granularity
constexpr int32_t kSortInsertionMax = 32;     // std::_Sort's _ISORT_MAX
constexpr int32_t kMedianOfNineMin = 40;      // std::_Median uses nine samples above this

// A size class of FreeList<20,3>: blocks below `limit` bytes, and how many bytes more than asked a reused block may
// have.
struct SizeClass {
  uint32_t limit;
  uint32_t slack;
};
constexpr SizeClass kSizeClasses[FreeList_s::kClasses] = {{0x8000, 3276}, {0x18000, 4915}, {0x80000, 10485}};

// The size class of a block of `size` bytes, or -1 for a block too big to keep.
int SizeClassOf(uint32_t size) {
  for (int index = 0; index < FreeList_s::kClasses; ++index) {
    if (size < kSizeClasses[index].limit) {
      return index;
    }
  }
  return -1;
}

FreeListNode_s* ClassNodes(FreeList_s* list, int sizeClass) {
  return &list->node[sizeClass * FreeList_s::kNodesPerClass];
}

int32_t NodeDistance(const FreeListNode_s* first, const FreeListNode_s* last) {
  return static_cast<int32_t>(last - first);
}

void SwapNodes(FreeListNode_s& a, FreeListNode_s& b) {
  const FreeListNode_s saved = a;
  a = b;
  b = saved;
}

uint32_t PhysicalSize(const void* block) {
  return static_cast<uint32_t>(AllocationSize(block));
}

// A block from the free list when it has one big enough and aligned (an unaligned one is given back to it), else a new
// one; counted in the physical bytes.
void* AllocFromFreeList(uint32_t size, uint32_t rounded, uint32_t alignment) {
  glMemWorkspace_s* workspace = glMemGetWorkspace();
  thread::threadSpinLockLock(&workspace->freeListLock);
  void* block = FreeList_Alloc(&workspace->physicalFreeList, rounded);
  if (block == nullptr) {
    block = Allocate(size, alignment);
  } else if ((reinterpret_cast<uintptr_t>(block) & (alignment - 1)) != 0) {
    FreeList_DeAlloc(&workspace->physicalFreeList, block);
    block = Allocate(size, alignment);
  }
  thread::threadSpinLockUnlock(&workspace->freeListLock);
  if (block != nullptr) {
    uint32_t& bytes = *glMemPhysicalGetBytes();
    bytes += PhysicalSize(block);
  }
  return block;
}

}  // namespace

// mePhysicalAlloc(size): a write combined physical block of size bytes, 128 byte aligned, from the free list when it
// has one big enough (rounded up to 128 bytes), else a new one.
void* mePhysicalAlloc(uint32_t size) {
  const uint32_t rounded = (size + kPhysicalAlignment - 1) & ~(kPhysicalAlignment - 1);
  return AllocFromFreeList(size, rounded, kPhysicalAlignment);
}
DETIP_NATIVE(sub_82222E38, mePhysicalAlloc);

// glMemPhysicalFree(p): gives a physical block back to the free list (which frees it when it cannot keep it).
void glMemPhysicalFree(void* p) {
  glMemWorkspace_s* workspace = glMemGetWorkspace();
  thread::threadSpinLockLock(&workspace->freeListLock);
  uint32_t& bytes = *glMemPhysicalGetBytes();
  bytes -= PhysicalSize(p);
  FreeList_DeAlloc(&workspace->physicalFreeList, p);
  thread::threadSpinLockUnlock(&workspace->freeListLock);
}
DETIP_NATIVE(sub_82222F18, glMemPhysicalFree);

// glMemPhysicalAllocNoWriteCombine(size, alignment): as mePhysicalAlloc, cached and with the given power of two
// alignment.
void* glMemPhysicalAllocNoWriteCombine(uint32_t size, uint32_t alignment) {
  const uint32_t rounded = (size + alignment - 1) & ~(alignment - 1);
  return AllocFromFreeList(size, rounded, alignment);
}
DETIP_NATIVE(sub_82222F88, glMemPhysicalAllocNoWriteCombine);

// FreeList<20,3>::Alloc(this, sz): takes the smallest kept block of at least sz bytes from sz's size class, unless it
// is more than the class's slack bigger. Returns it, or null.
void* FreeList_Alloc(FreeList_s* list, uint32_t sz) {
  const int sizeClass = SizeClassOf(sz);
  if (sizeClass < 0) {
    return nullptr;
  }
  FreeListNode_s* first = ClassNodes(list, sizeClass);
  FreeListNode_s* const last = first + list->count[sizeClass];
  // std::upper_bound for sz - 1: the first node of sz bytes or more.
  for (int32_t count = NodeDistance(first, last); count > 0;) {
    const int32_t half = count / 2;
    FreeListNode_s* const middle = first + half;
    if (sz - 1 < middle->size) {
      count = half;
    } else {
      first = middle + 1;
      count -= half + 1;
    }
  }
  if (first == last || first->size > sz + kSizeClasses[sizeClass].slack) {
    return nullptr;
  }
  void* const address = first->address;
  list->count[sizeClass] = static_cast<uint8_t>(list->count[sizeClass] - 1);
  for (FreeListNode_s* node = first + 1; node != last; ++node) {
    node[-1] = *node;
  }
  last[-1].address = nullptr;
  last[-1].size = 0;
  return address;
}
DETIP_NATIVE(sub_82223070, FreeList_Alloc);

// FreeList<20,3>::DeAlloc(this, p): keeps the physical block p in its size class, sorted by size. A full class is
// emptied first (all its blocks freed); a block too big for any class, or of no size, is freed. True when kept.
bool FreeList_DeAlloc(FreeList_s* list, void* p) {
  const uint32_t size = PhysicalSize(p);
  const int sizeClass = size != 0 ? SizeClassOf(size) : -1;
  if (sizeClass < 0) {
    Free(p);
    return false;
  }
  FreeListNode_s* const nodes = ClassNodes(list, sizeClass);
  if (list->count[sizeClass] >= FreeList_s::kNodesPerClass) {
    for (int index = 0; index < FreeList_s::kNodesPerClass; ++index) {
      Free(nodes[index].address);
      nodes[index].address = nullptr;
      nodes[index].size = 0;
    }
    list->count[sizeClass] = 0;
  }
  FreeListNode_s& node = nodes[list->count[sizeClass]];
  node.size = size;
  node.address = p;
  const uint8_t count = static_cast<uint8_t>(list->count[sizeClass] + 1);
  list->count[sizeClass] = count;
  FreeList_Sort(nodes, nodes + count, count);
  return true;
}
DETIP_NATIVE(sub_822231C8, FreeList_DeAlloc);

// std::_Sort(first, last, ideal) for FreeList<20,3>::Node by size: introsort. Ranges above 32 nodes are partitioned
// while ideal lasts, then heap sorted; the rest is insertion sorted. (A size class holds 20 nodes at most, so only the
// insertion sort runs in practice.)
void FreeList_Sort(FreeListNode_s* first, FreeListNode_s* last, int32_t ideal) {
  int32_t count = NodeDistance(first, last);
  for (; count > kSortInsertionMax && ideal > 0; count = NodeDistance(first, last)) {
    FreeListNodePair_s middle;
    FreeList_UnguardedPartition(&middle, first, last);
    FreeListNode_s* const middleFirst = middle.first;
    FreeListNode_s* const middleLast = middle.second;
    ideal = ideal / 2 + ideal / 2 / 2;
    if (NodeDistance(first, middleFirst) < NodeDistance(middleLast, last)) {
      FreeList_Sort(first, middleFirst, ideal);
      first = middleLast;
    } else {
      FreeList_Sort(middleLast, last, ideal);
      last = middleFirst;
    }
  }
  if (count > kSortInsertionMax) {
    // std::make_heap, then std::sort_heap.
    for (int32_t hole = count / 2; hole > 0;) {
      --hole;
      FreeList_AdjustHeap(first, hole, count, first[hole]);
    }
    for (; count > 1; --count) {
      FreeListNode_s& back = first[count - 1];
      const FreeListNode_s value = back;
      back = *first;
      FreeList_AdjustHeap(first, 0, count - 1, value);
    }
    return;
  }
  // std::_Insertion_sort.
  if (count <= 1 || first == last || first + 1 == last) {
    return;
  }
  for (FreeListNode_s* next = first + 1; next != last; ++next) {
    const FreeListNode_s value = *next;
    if (value.size < first->size) {
      for (FreeListNode_s* node = next; node != first;) {
        --node;
        node[1] = *node;
      }
      *first = value;
    } else {
      FreeListNode_s* hole = next;
      for (FreeListNode_s* previous = next - 1; value.size < previous->size; --previous) {
        *hole = *previous;
        hole = previous;
      }
      *hole = value;
    }
  }
}
DETIP_NATIVE(sub_822233B8, FreeList_Sort);

// std::_Unguarded_partition(result, first, last) for FreeList<20,3>::Node by size: picks a median pivot (of three, or
// of nine above 40 nodes), then splits the range into nodes smaller than, equal to and greater than it. The equal run
// goes to *result. Returns result.
FreeListNodePair_s* FreeList_UnguardedPartition(FreeListNodePair_s* result, FreeListNode_s* first, FreeListNode_s* last) {
  FreeListNode_s* const middle = first + NodeDistance(first, last) / 2;
  FreeListNode_s* const back = last - 1;
  const int32_t span = NodeDistance(first, back);
  if (span > kMedianOfNineMin) {
    const int32_t step = (span + 1) / 8;
    FreeList_Med3(first, first + step, first + 2 * step);
    FreeList_Med3(middle - step, middle, middle + step);
    FreeList_Med3(back - 2 * step, back - step, back);
    FreeList_Med3(first + step, middle, back - step);
  } else {
    FreeList_Med3(first, middle, back);
  }
  FreeListNode_s* pivotFirst = middle;
  FreeListNode_s* pivotLast = middle + 1;
  while (first < pivotFirst && !(pivotFirst[-1].size < pivotFirst->size) && !(pivotFirst->size < pivotFirst[-1].size)) {
    --pivotFirst;
  }
  while (pivotLast < last && !(pivotLast->size < pivotFirst->size) && !(pivotFirst->size < pivotLast->size)) {
    ++pivotLast;
  }
  FreeListNode_s* greaterFirst = pivotLast;
  FreeListNode_s* greaterLast = pivotFirst;
  for (;;) {
    for (; greaterFirst < last; ++greaterFirst) {
      if (pivotFirst->size < greaterFirst->size) {
        continue;
      }
      if (greaterFirst->size < pivotFirst->size) {
        break;
      }
      SwapNodes(*pivotLast, *greaterFirst);
      ++pivotLast;
    }
    for (; first < greaterLast; --greaterLast) {
      if (greaterLast[-1].size < pivotFirst->size) {
        continue;
      }
      if (pivotFirst->size < greaterLast[-1].size) {
        break;
      }
      --pivotFirst;
      SwapNodes(*pivotFirst, greaterLast[-1]);
    }
    if (greaterLast == first) {
      if (greaterFirst == last) {
        result->first = pivotFirst;
        result->second = pivotLast;
        return result;
      }
      if (pivotLast != greaterFirst) {
        SwapNodes(*pivotFirst, *pivotLast);
      }
      ++pivotLast;
      SwapNodes(*pivotFirst, *greaterFirst);
      ++pivotFirst;
      ++greaterFirst;
    } else {
      --greaterLast;
      if (greaterFirst == last) {
        if (--pivotFirst != greaterLast) {
          SwapNodes(*greaterLast, *pivotFirst);
        }
        --pivotLast;
        SwapNodes(*pivotFirst, *pivotLast);
      } else {
        SwapNodes(*greaterFirst, *greaterLast);
        ++greaterFirst;
      }
    }
  }
}
DETIP_NATIVE(sub_822235B8, FreeList_UnguardedPartition);

// std::_Med3(a, b, c) for FreeList<20,3>::Node: orders the three nodes by size.
void FreeList_Med3(FreeListNode_s* a, FreeListNode_s* b, FreeListNode_s* c) {
  if (b->size < a->size) {
    SwapNodes(*a, *b);
  }
  if (c->size < b->size) {
    SwapNodes(*b, *c);
  }
  if (b->size < a->size) {
    SwapNodes(*a, *b);
  }
}
DETIP_NATIVE(sub_82223840, FreeList_Med3);

// std::_Adjust_heap(first, hole, bottom, value) for FreeList<20,3>::Node by size: sifts the hole down to a leaf
// through the larger children, then pushes value back up from there.
void FreeList_AdjustHeap(FreeListNode_s* first, int32_t hole, int32_t bottom, FreeListNode_s value) {
  const int32_t top = hole;
  int32_t child = 2 * hole + 2;
  for (; child < bottom; child = 2 * child + 2) {
    if (first[child].size < first[child - 1].size) {
      --child;
    }
    first[hole] = first[child];
    hole = child;
  }
  if (child == bottom) {
    first[hole] = first[bottom - 1];
    hole = bottom - 1;
  }
  for (int32_t parent = (hole - 1) / 2; top < hole && first[parent].size < value.size; parent = (hole - 1) / 2) {
    first[hole] = first[parent];
    hole = parent;
  }
  first[hole] = value;
}
DETIP_NATIVE(sub_822238C0, FreeList_AdjustHeap);

}  // namespace detip::native::gl
