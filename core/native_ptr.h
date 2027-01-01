#pragma once

// DeTiP native: the pointer and function handle types of native structs (docs/detip_native.md).
//
// Native structs keep the guest's fields in the guest's order. The pointer width is one switch,
// DETIP_NATIVE_POINTER_BITS:
//
//   64 (the default)  Ptr<T> wraps a T* and Fn<P> wraps a P: real host pointers, any object anywhere, and the native
//                     allocation API (native_alloc.h) is plain C++ allocation. Structs holding pointers grow past the
//                     guest's sizes, so code sizes them with sizeof, never with a guest size.
//   32                A check mode that keeps every struct at the guest's size and offsets, so it can be compared
//                     field by field with the stage 1 struct (the size asserts are under this mode). Ptr<T> is a 32 bit
//                     offset into the native arena (native_arena.cpp), 0 for null, so every object a Ptr points at
//                     lives in the arena and comes from the native allocation API. Fn<P> is a 32 bit index into a
//                     table of host functions (native_ptr.cpp), 0 for null.
//
// Only fields use these types. Function parameters and locals stay plain T*: a Ptr converts to T* implicitly, and is
// built from a T* implicitly, so `node->next = other;` and `T* p = node->next;` read as they would with raw pointers.
// Pointer arithmetic (`ptr + n`, `ptr - other`, relational comparisons) goes through that conversion and gives a T*;
// `ptr[i]`, `*ptr`, `ptr->field`, `++ptr` and `ptr += n` work on the Ptr itself.
//
// Both types are trivially copyable and trivially default constructible, like the raw pointers they stand for: a
// value initialised or cleared Ptr is null, and native structs can still be copied and cleared as bytes. In 32 bit mode
// an offset does not depend on where the arena is mapped, so a struct copied byte for byte still points at the same
// objects.

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <type_traits>
#include <utility>

#ifndef DETIP_NATIVE_POINTER_BITS
#define DETIP_NATIVE_POINTER_BITS 64
#endif

#if DETIP_NATIVE_POINTER_BITS != 32 && DETIP_NATIVE_POINTER_BITS != 64
#error "DETIP_NATIVE_POINTER_BITS must be 32 or 64"
#endif

namespace detip::native {

namespace detail {

#if DETIP_NATIVE_POINTER_BITS == 32

// The first byte of the arena's reservation, set once by the first reservation (native_arena.cpp) before any offset
// is handed out. Offsets count from here.
inline uint8_t* g_arenaBase = nullptr;

// Stops the program when a pointer that is not inside the arena is stored in a Ptr: in 32 bit mode it has no offset.
[[noreturn]] inline void PointerOutsideArena(const void* pointer) {
  std::fprintf(stderr, "detip native: %p is not in the native arena and cannot be stored in a 32 bit Ptr\n", pointer);
  std::abort();
}

// The arena offset of pointer, 0 for null.
inline uint32_t ArenaOffset(const void* pointer) {
  if (pointer == nullptr) {
    return 0;
  }
  const uintptr_t at = reinterpret_cast<uintptr_t>(pointer);
  const uintptr_t base = reinterpret_cast<uintptr_t>(g_arenaBase);
  if (g_arenaBase == nullptr || at <= base || at - base > UINT32_MAX) {
    PointerOutsideArena(pointer);
  }
  return static_cast<uint32_t>(at - base);
}

// The pointer an arena offset stands for, null for 0.
inline void* ArenaPointer(uint32_t offset) {
  return offset == 0 ? nullptr : g_arenaBase + offset;
}

// Any host function, as the function table keeps it (casting a function pointer to another function pointer type and
// back gives the original).
using AnyFunction = void (*)();

// The index of function in the function table, adding it the first time; 0 for null (native_ptr.cpp).
uint32_t RegisterFunction(AnyFunction function);

// The function at index in the function table, null for 0 (native_ptr.cpp).
AnyFunction RegisteredFunction(uint32_t index);

#endif

}  // namespace detail

// Ptr<T>: a pointer field of a native struct, DETIP_NATIVE_POINTER_BITS wide. T may be void, const or incomplete.
template <typename T>
class Ptr {
 public:
  using element_type = T;
  using reference = std::add_lvalue_reference_t<T>;

  Ptr() = default;
  constexpr Ptr(std::nullptr_t) : value_() {}
  Ptr(T* pointer) : value_(Store(pointer)) {}

  // A Ptr<U> converts wherever a U* converts to a T* (to a const T, to void).
  template <typename U>
    requires(!std::is_same_v<U, T> && std::is_convertible_v<U*, T*>)
  Ptr(Ptr<U> other) : Ptr(static_cast<T*>(other.get())) {}

  T* get() const {
#if DETIP_NATIVE_POINTER_BITS == 32
    return static_cast<T*>(detail::ArenaPointer(value_));
#else
    return value_;
#endif
  }

  operator T*() const { return get(); }
  explicit operator bool() const { return value_ != Stored(); }

  T* operator->() const { return get(); }

  reference operator*() const
    requires(!std::is_void_v<T>)
  {
    return *get();
  }

  reference operator[](std::ptrdiff_t index) const
    requires(!std::is_void_v<T>)
  {
    return get()[index];
  }

  Ptr& operator+=(std::ptrdiff_t count)
    requires(!std::is_void_v<T>)
  {
    return *this = get() + count;
  }

  Ptr& operator-=(std::ptrdiff_t count)
    requires(!std::is_void_v<T>)
  {
    return *this = get() - count;
  }

  Ptr& operator++()
    requires(!std::is_void_v<T>)
  {
    return *this += 1;
  }

  Ptr& operator--()
    requires(!std::is_void_v<T>)
  {
    return *this -= 1;
  }

  Ptr operator++(int)
    requires(!std::is_void_v<T>)
  {
    const Ptr old = *this;
    *this += 1;
    return old;
  }

  Ptr operator--(int)
    requires(!std::is_void_v<T>)
  {
    const Ptr old = *this;
    *this -= 1;
    return old;
  }

  friend bool operator==(Ptr a, Ptr b) { return a.value_ == b.value_; }
  friend bool operator==(Ptr a, std::nullptr_t) { return a.value_ == Stored(); }
  friend bool operator==(Ptr a, T* b) { return a.get() == b; }

#if DETIP_NATIVE_POINTER_BITS == 32
  // The arena offset this Ptr holds, 0 for null.
  uint32_t Offset() const { return value_; }

  // The Ptr holding an arena offset.
  static Ptr FromOffset(uint32_t offset) {
    Ptr ptr;
    ptr.value_ = offset;
    return ptr;
  }
#endif

 private:
#if DETIP_NATIVE_POINTER_BITS == 32
  using Stored = uint32_t;
  static Stored Store(T* pointer) { return detail::ArenaOffset(pointer); }
#else
  using Stored = T*;
  static Stored Store(T* pointer) { return pointer; }
#endif

  Stored value_;
};

// Fn<P>: a function pointer field of a native struct that mirrors a guest layout, DETIP_NATIVE_POINTER_BITS wide. P is
// the function pointer type. Calls and converts like P.
template <typename P>
  requires(std::is_pointer_v<P> && std::is_function_v<std::remove_pointer_t<P>>)
class Fn {
 public:
  Fn() = default;
  constexpr Fn(std::nullptr_t) : value_() {}
  Fn(P function) : value_(Store(function)) {}

  P get() const {
#if DETIP_NATIVE_POINTER_BITS == 32
    return reinterpret_cast<P>(detail::RegisteredFunction(value_));
#else
    return value_;
#endif
  }

  operator P() const { return get(); }
  explicit operator bool() const { return value_ != Stored(); }

  template <typename... Args>
  decltype(auto) operator()(Args&&... args) const {
    return get()(std::forward<Args>(args)...);
  }

  friend bool operator==(Fn a, Fn b) { return a.value_ == b.value_; }
  friend bool operator==(Fn a, std::nullptr_t) { return a.value_ == Stored(); }

#if DETIP_NATIVE_POINTER_BITS == 32
  // The function table index this Fn holds, 0 for null.
  uint32_t Index() const { return value_; }
#endif

 private:
#if DETIP_NATIVE_POINTER_BITS == 32
  using Stored = uint32_t;
  static Stored Store(P function) { return function == nullptr ? 0 : detail::RegisterFunction(reinterpret_cast<detail::AnyFunction>(function)); }
#else
  using Stored = P;
  static Stored Store(P function) { return function; }
#endif

  Stored value_;
};

static_assert(sizeof(Ptr<int>) * 8 == DETIP_NATIVE_POINTER_BITS);
static_assert(sizeof(Ptr<void>) * 8 == DETIP_NATIVE_POINTER_BITS);
static_assert(sizeof(Fn<void (*)()>) * 8 == DETIP_NATIVE_POINTER_BITS);
static_assert(std::is_trivially_copyable_v<Ptr<int>> && std::is_trivially_default_constructible_v<Ptr<int>>);
static_assert(std::is_trivially_copyable_v<Fn<void (*)()>> && std::is_trivially_default_constructible_v<Fn<void (*)()>>);

}  // namespace detip::native
