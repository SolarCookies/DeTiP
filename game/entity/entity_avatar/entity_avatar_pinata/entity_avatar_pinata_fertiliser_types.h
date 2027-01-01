#pragma once

// entity_avatar_pinata_fertiliser, native (stage 2): the structures of a bag of fertiliser being poured (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fertiliser.cpp, which reaches them by offset). A
// fertiliser is a pinata avatar (guest +0x000 to +0xEC0) and its own part (entityAvatarPinataFertiliserInst_s, guest
// +0xEC0 to +0xEF8, 3832 bytes in all, the size the journal's shared getSize gives it), found with FertiliserOf.
//
// Same conventions as the plant's types (entity_avatar_pinata_bifplant_types.h): guest field order, Ptr and Fn for
// addresses, guest offsets in the comments; the sizes and offsets are checked against the guest's in 32 bit pointer
// mode.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "ml/ml_types.h"

namespace detip::native::cursor {

struct cursorInst_s;  // a player's cursor (stage 1 game/cursor)

}  // namespace detip::native::cursor

namespace detip::native::entity {

// What a fertiliser tells whoever poured it once its end anim finishes after one pour: the fertiliser and the data
// given with the callback.
using entityAvatarPinataFertiliserDoneFunc = void (*)(avatar::avatarInst_s* fertiliser, void* data);

// entityAvatarPinataFertiliserInst_s: the fertiliser's own fields, guest +0xEC0 to +0xEF8.
struct entityAvatarPinataFertiliserInst_s {
  int32_t mode;                                     // +0xEC0 kFertiliserMode*
  uint32_t pourCount;                               // +0xEC4 the pours so far (anim event 72)
  Fn<entityAvatarPinataFertiliserDoneFunc> callback;  // +0xEC8 run at the end after one pour
  Ptr<void> callbackData;                           // +0xECC
  ml::mlVec pour;                                   // +0xED0 where the pour lands
  float pourTime;                                   // +0xEDC the fertilise radius handed on with the pour
  uint32_t effectA;                                 // +0xEE0 from the stats
  uint32_t effectB;                                 // +0xEE4
  float strength;                                   // +0xEE8 the speed scale the cursor takes while it pours
  float amount;                                     // +0xEEC the cursor's own speed scale, kept while it pours
  float radius;                                     // +0xEF0 the pour anim's cycle time scale
  Ptr<cursor::cursorInst_s> target;                 // +0xEF4 the cursor pouring it (message 631)
};

// entityAvatarPinataFertiliserInst_s.mode.
inline constexpr int32_t kFertiliserModeStand = 1;
inline constexpr int32_t kFertiliserModePourInto = 2;
inline constexpr int32_t kFertiliserModePour = 3;
inline constexpr int32_t kFertiliserModePourOutOf = 4;

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataFertiliserInst_s) == 3832 - 0xEC0);
static_assert(offsetof(entityAvatarPinataFertiliserInst_s, pour) == 3792 - 0xEC0 && offsetof(entityAvatarPinataFertiliserInst_s, target) == 3828 - 0xEC0);
#endif

// A fertiliser's own part.
inline entityAvatarPinataFertiliserInst_s* FertiliserOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataFertiliserInst_s>(avatar);
}

}  // namespace detip::native::entity
