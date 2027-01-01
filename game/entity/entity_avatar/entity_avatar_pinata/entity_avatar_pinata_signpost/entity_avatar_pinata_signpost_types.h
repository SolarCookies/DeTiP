#pragma once

// entity_avatar_pinata_signpost, native (stage 2): the signposts that lead to the other garden scenes (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_signpost.cpp). A signpost is 3800 bytes on the
// guest (the store's getSize, 8236E7F0, which the signpost shares), its parameters 616: a pinata avatar, then the
// signpost's own part (guest +0xEC0 on), found with SignpostOf. The signpost has no parameters of its own.
//
// Same conventions as game/avatar/avatar_types.h: guest field order, Ptr for addresses, guest offsets in the comments.
// The sizes and offsets are checked against the guest's in 32 bit pointer mode.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"

namespace detip::native::gl {

struct glModelTexOverride_s;  // a texture of a model replaced

}  // namespace detip::native::gl

namespace detip::native::entity {

// entityAvatarPinataSignpostInst_s (name proposed): the signpost's own fields, guest +0xEC0 to +0xED8.
struct entityAvatarPinataSignpostInst_s {
  int32_t event;                                 // +0xEC0 the character event it sent, -1 for none
  Ptr<gl::glModelTexOverride_s> texOverride;     // +0xEC4 the sign's texture override, null when its stats name none
  Ptr<void> texture;                             // +0xEC8 its own texture's asset data
  Ptr<void> otherTexture;                        // +0xECC a texture opened by asset id, its asset data
  int32_t state;                                 // +0xED0 kSignpostState*
  uint8_t unknown_ED4[4];                        // +0xED4
};

// entityAvatarPinataSignpostInst_s.state: made, showing its own texture, one opened by asset id, one passed in.
inline constexpr int32_t kSignpostStateNone = 1;
inline constexpr int32_t kSignpostStateOwn = 2;
inline constexpr int32_t kSignpostStateOther = 3;
inline constexpr int32_t kSignpostStateGiven = 4;

// A signpost's own part of an avatar.
inline entityAvatarPinataSignpostInst_s* SignpostOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataSignpostInst_s>(avatar);
}

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataSignpostInst_s) == 3800 - 0xEC0);
static_assert(offsetof(entityAvatarPinataSignpostInst_s, otherTexture) == 3788 - 0xEC0 && offsetof(entityAvatarPinataSignpostInst_s, state) == 3792 - 0xEC0);
#endif

}  // namespace detip::native::entity
