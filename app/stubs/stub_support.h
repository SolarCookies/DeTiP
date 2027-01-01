#pragma once

// Link stubs: what the generated files in this folder share (tools/detip/native_stubs.py writes them). Every function
// the native program calls that has no native version yet gets a stub here, so the program links while the work goes
// on: it logs its name the first time it runs and gives back a zeroed value (or does nothing). A stub is a to do item;
// once the real function exists, the generator leaves it out.

#include <cstdlib>
#include <new>
#include <type_traits>

namespace detip::native::app::stubs {

// Logs "not native yet: <name>" once per stub; returns true so a stub can keep the result in a static.
bool Hit(const char* name);

// Pointer traps (--pointer-debug stubs, docs/native_pointer_debug.md): a stub returning a pointer gives an address in
// a slot of the no access stub trap range (core/native_pointer_debug.h) instead of a zeroed block, so the first use of
// what the missing function should have given faults, and the crash report names the stub (a namer added to the crash
// handler). A caller that only compares it with null sees it set, as it sees the zeroed block: the program takes the
// same way up to the first read or write through it.
//
// EnablePointerTraps reserves the range; false (and blocks as before) when the address space is taken. Call it before
// any stub runs. With goOn (--pointer-debug stubs=report) a use is not a crash: it is logged with the instruction that
// made it ("pointer traps: ... used"), the stub's slot becomes zeroed memory as its block was, and the program goes on,
// so one run lists every stub whose pointer is used.
bool EnablePointerTraps(bool goOn);
bool PointerTrapsEnabled();

// A slot of its own for the stub that last logged (Hit) on this thread, and its trap pointer: a stub's first call
// runs Hit and then makes its value, so the slot is named after it.
void* TrapPointer();

// The bytes behind every pointer a stub returns: at least the pointee, and never less than a megabyte, because a
// caller may treat what a stubbed accessor gives as a bigger record or a table than its declared type (one that did
// wrote past a small static and over the next stub's statics).
inline constexpr size_t kBlockBytes = 1024 * 1024;

// The value a stub gives back, whatever the function returns: a single conversion to T& covers values and references
// alike, a zeroed static of the type. A pointer is never null where it can be helped, because most stubbed pointer
// functions are workspace accessors the caller writes through: it points at a zeroed block of its own (kBlockBytes or
// the pointee's size, the pointee default constructed in it when it can be), made on first use so only stubs that run
// cost memory.
//
// Tag makes the statics each stub's own: a generated stub passes a lambda's type (decltype([] {})), unique to it, so
// two stubs returning the same type never share storage (one stub's caller writing its int must not change what an
// unrelated stub's caller reads; that made the loading screen draw on a word another stub's caller had set).
template <typename Tag>
struct Zero {
  template <typename T>
  operator T&() const {
    static T value = Make<T>();
    return value;
  }

 private:
  template <typename T>
  static T Make() {
    if constexpr (std::is_pointer_v<T>) {
      using Pointee = std::remove_cv_t<std::remove_pointer_t<T>>;
      if constexpr (std::is_function_v<Pointee>) {
        return nullptr;
      } else if (PointerTrapsEnabled()) {
        return static_cast<T>(TrapPointer());
      } else if constexpr (std::is_void_v<Pointee> || !requires { sizeof(Pointee); }) {
        return static_cast<T>(std::calloc(1, kBlockBytes));  // void, or a type the header only forward declares
      } else {
        void* block = std::calloc(1, sizeof(Pointee) > kBlockBytes ? sizeof(Pointee) : kBlockBytes);
        if constexpr (std::is_default_constructible_v<Pointee> && !std::is_abstract_v<Pointee>) {
          new (block) Pointee{};
        }
        return static_cast<T>(block);
      }
    } else {
      return T{};
    }
  }
};

}  // namespace detip::native::app::stubs
