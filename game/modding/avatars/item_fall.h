#pragma once

// How an item with TiP/Physics falls (physics_component.cpp): what it has in place of its kind's own when the game steps its
// fall (support/support_pinata/support_pinata_avatar.cpp, supportPinataAvatarTickFall).

#include <cstdint>

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::modding::avatars {

inline constexpr int32_t kNotStepped = -2;

struct Fall {
  float gravity = 0.0f;
  float bounce = 0.0f;
  float friction = 0.0f;
  bool rolls = false;
  // The most of its fall so far, which its roll goes by, as the game's fruit keeps them in themselves.
  float peak_height = 0.0f;
  float peak_pitch = 0.0f;
  float peak_roll = 0.0f;
  int32_t stepped = kNotStepped;  // the object's tick the game last stepped its fall in
};

// An item's own fall, noted as stepped in its tick; null for one that falls as its kind does.
Fall* FallStepped(const avatar::avatarInst_s* object);
// An item was put somewhere else by its handle (game_objects.h): it falls from there, if it has TiP/Physics.
void FallAgain(uint64_t handle);

}  // namespace detip::native::modding::avatars
