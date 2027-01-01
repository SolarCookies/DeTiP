#pragma once

// obj_netsync_guard, native only: a version 2 create message from someone the game does not know, read safely. The game
// wrote such messages itself or had them from a console it trusted, so its readers (objNetSyncUnpackDOV2CreateParams and
// what each class reads) check nothing. A crate in a picture from the internet (docs/native_photos.md) can say anything.
//
// While a guard lives, the readers on its thread ask it before each object, and stop where the message is over, an object is
// of a class that cannot be there or what was read no longer fits in the shared buffer. What is refused is read as an
// object of no size, so the loops around it end as they always do, and the guard tells that it refused. Without a guard
// every question is answered with yes and the readers do what the original does.
//
// A single object's fixed fields and texts are read before the next question, so the message needs kGuardPadding zero
// bytes after it.

#include <cstddef>
#include <cstdint>

#include "game/obj/obj_types.h"

namespace detip::native::obj {

inline constexpr size_t kGuardPadding = 0x2000;

class objNetSyncGuard {
 public:
  // The message ends at endBit, and its outermost object is of class outerClass, which no object inside it is.
  objNetSyncGuard(uint32_t endBit, uint32_t outerClass);
  ~objNetSyncGuard();
  objNetSyncGuard(const objNetSyncGuard&) = delete;
  objNetSyncGuard& operator=(const objNetSyncGuard&) = delete;

  // Why the message was refused; null while it was not.
  const char* Refusal() const { return refusal_; }

 private:
  friend bool objNetSyncGuardAllowsRead(const uint8_t* buffer, uint32_t pos);
  friend bool objNetSyncGuardAllowsObject(uint32_t defId);
  friend bool objNetSyncGuardAllowsPlantPart(uint32_t defId);
  friend bool objNetSyncGuardAllowsCopy(uint32_t pos, uint32_t size, const objNetSyncCreateParams_s* dest);

  // The condition, with the first one that does not hold kept as the refusal.
  bool Require(bool condition, const char* refusal);

  objNetSyncGuard* outer_;  // the guard this thread had before
  uint32_t endBit_;
  uint32_t outerClass_;
  bool started_ = false;  // the outermost object's class was asked for
  const char* refusal_ = nullptr;
};

// What the readers ask: whether an object may be read at a bit into a shared buffer, whether it may be of its class (as an
// object, or as a part of a plant), and whether its params of `size` bytes, read up to a bit, may be copied to dest.
bool objNetSyncGuardAllowsRead(const uint8_t* buffer, uint32_t pos);
bool objNetSyncGuardAllowsObject(uint32_t defId);
bool objNetSyncGuardAllowsPlantPart(uint32_t defId);
bool objNetSyncGuardAllowsCopy(uint32_t pos, uint32_t size, const objNetSyncCreateParams_s* dest);

// What a reader returns when refused: no params, the shared buffer let go and dest an object of no size.
objNetSyncCreateParams_s* objNetSyncGuardRefuse(const uint8_t* buffer, objNetSyncCreateParams_s* dest);

}  // namespace detip::native::obj
