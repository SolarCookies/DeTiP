#pragma once

// DeTiP native: the allocation API native code uses (docs/detip_native.md).
//
// In 32 bit pointer mode (DETIP_NATIVE_POINTER_BITS, native_ptr.h) every block comes from the native arena
// (native_arena.cpp), so a Ptr can point at it. In 64 bit mode the blocks are plain C++ allocations (aligned operator
// new). Either way:
//
//   Allocate(bytes, alignment)       a block of at least bytes, aligned to alignment (a power of two up to 4096); null
//                                    when out of memory. 0 bytes gives a valid block, as the game's heap does.
//   AllocateCleared(bytes, ...)      as Allocate, the block cleared to zero.
//   Reallocate(p, bytes, ...)        the block resized, its contents kept up to the smaller size; may move. Null p
//                                    allocates. Null when out of memory, with p left as it was.
//   Free(p)                          the block given back; null does nothing.
//   AllocationSize(p)                the bytes asked for when p was allocated or last reallocated (what the game's
//                                    heap reports for a block, glMemGetAllocSize).
//   New<T>(args...), Delete(p)       one object constructed in a block and destroyed before its block is freed.
//   NewArray<T>(count), DeleteArray  count value initialised objects. T must be trivially destructible (every native
//                                    struct is), so DeleteArray needs no count and a block from NewArray can also be
//                                    given back with Free.
//
// Everything here is thread safe. A pointer that did not come from here, or was already given back, stops the program.

#include <cstddef>
#include <cstdint>
#include <new>
#include <string_view>
#include <type_traits>
#include <utility>

#include "core/native_ptr.h"

namespace detip::native {

// The alignment a block gets unless asked for another: enough for the vector unit's 16 byte loads, as the guest heap
// gives.
inline constexpr size_t kDefaultAlignment = 16;

// The largest alignment a block can be asked for: a page.
inline constexpr size_t kMaxAlignment = 4096;

void* Allocate(size_t bytes, size_t alignment = kDefaultAlignment);
void* AllocateCleared(size_t bytes, size_t alignment = kDefaultAlignment);
void* Reallocate(void* pointer, size_t bytes, size_t alignment = kDefaultAlignment);
void Free(void* pointer);
size_t AllocationSize(const void* pointer);

// The alignment New and NewArray ask for: the type's own, at least the default.
template <typename T>
inline constexpr size_t kAlignmentOf = alignof(T) > kDefaultAlignment ? alignof(T) : kDefaultAlignment;

// A new T built from args, or null when out of memory.
template <typename T, typename... Args>
T* New(Args&&... args) {
  void* block = Allocate(sizeof(T), kAlignmentOf<T>);
  if (block == nullptr) {
    return nullptr;
  }
  return ::new (block) T(std::forward<Args>(args)...);
}

// object destroyed and its block given back; null does nothing.
template <typename T>
void Delete(T* object) {
  if (object == nullptr) {
    return;
  }
  object->~T();
  Free(const_cast<std::remove_cv_t<T>*>(object));
}

// count new value initialised Ts (zero for a native struct), or null when out of memory.
template <typename T>
T* NewArray(size_t count) {
  static_assert(std::is_trivially_destructible_v<T>, "NewArray keeps no count, so its elements must need no destructor");
  if (count > SIZE_MAX / sizeof(T)) {
    return nullptr;
  }
  void* block = Allocate(count * sizeof(T), kAlignmentOf<T>);
  if (block == nullptr) {
    return nullptr;
  }
  T* first = static_cast<T*>(block);
  for (size_t i = 0; i < count; ++i) {
    ::new (static_cast<void*>(first + i)) T();
  }
  return first;
}

// An array from NewArray given back; null does nothing.
template <typename T>
void DeleteArray(T* first) {
  static_assert(std::is_trivially_destructible_v<T>, "NewArray keeps no count, so its elements must need no destructor");
  Free(const_cast<std::remove_cv_t<T>*>(first));
}

// The debug fill (--memory-fill, app/main.cpp; docs/native_uninitialised.md): off by default and never on in normal
// play. With a fresh fill on, every block Allocate hands out (and the part a Reallocate grows by) is filled with that
// byte before its caller sees it, so code that reads memory it never set reads the same known bytes on every run instead
// of what the heap last held there; AllocateCleared still clears. With a freed fill on, a block is filled with that
// byte as it is given back, so a use after free reads it. A run with either on can be compared with one without: what
// changes is a read of memory nobody set.
namespace memory_fill {

inline constexpr int kNone = -1;
inline constexpr int kPoison = 0xA5;  // fresh blocks: no valid pointer, small count or ordinary float is made of it
inline constexpr int kFreed = 0xDD;   // freed blocks

// The byte fresh (or freed) blocks are filled with, kNone for none.
void SetFresh(int byte);
void SetFreed(int byte);
int Fresh();

// Options as --memory-fill takes them, commas between: "poison" (fresh blocks kPoison), "zero" (fresh blocks 0),
// "fresh=<hex byte>", "freed" (freed blocks kFreed), "freed=<hex byte>". False when a part does not read; the parts
// that read are set.
bool Configure(std::string_view options);

}  // namespace memory_fill

namespace arena {

// What the arena holds, for tests and diagnostics. Only the 32 bit arena counts pages; in 64 bit mode those are 0.
struct Stats {
  size_t liveBlocks;      // blocks handed out and not given back
  size_t liveBytes;       // the bytes those blocks were asked for
  size_t committedBytes;  // memory the arena has committed
  size_t reservedBytes;   // address space the arena has reserved
};

Stats GetStats();

// Reserves the arena now rather than at the first allocation. Stops the program when the reservation fails.
void Reserve();

// Whether pointer lies inside the arena's reservation (always false in 64 bit mode).
bool Contains(const void* pointer);

}  // namespace arena

}  // namespace detip::native
