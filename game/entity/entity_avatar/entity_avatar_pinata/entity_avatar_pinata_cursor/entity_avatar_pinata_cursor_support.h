#pragma once

// entity_avatar_pinata_cursor_support, native: what the cursor avatar's files share: its pending calls, the scene's
// emitters and point lights it finds, its garden cursor, and the angle wrap and steps its tick inlines.

#include <algorithm>
#include <bit>
#include <cstdint>

#include "game/avatar/avatar.h"
#include "game/avatar/avatar_message_support.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor_pending.h"
#include "game/fx/fx_types.h"
#include "game/light/light_types.h"
#include "game/obj/obj_message.h"
#include "game/scene/scene_types.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity::cursor_avatar {

using avatar::avatarInst_s;

using avatar::AsObj;
using obj::IsLocal;

// The garden cursor of the cursor's user (none outside a scene).
inline cursor::cursorInst_s* UserCursor(avatarInst_s* inst) {
  cursor::cursorMain_s* cursors = inst->scene != nullptr ? cursor::cursorMainGetWorkspace(inst->scene) : nullptr;
  return cursor::cursorMainGetCursor(cursors, CursorAvatarOf(inst)->user);
}

// The emitter of a slot handle in the avatar's scene: the list in bits 8 to 15, the slot in bits 0 to 7.
inline fx::fxNextGenEmitter_s* FxEmitter(const avatarInst_s* avatar, int32_t handle) {
  const uint32_t list = static_cast<uint32_t>(handle >> 8) & 0xFFu;
  const uint32_t slot = static_cast<uint32_t>(handle) & 0xFFu;
  return avatar->scene->fxNextGen.lists[list]->slots[slot];
}

// The point light `id` of the scene's lights, null when there is none.
inline light::lightMainPointLight_s* FindPointLight(scene::sceneLightWorkspace_s* lights, int32_t id) {
  if (lights == nullptr) {
    return nullptr;
  }
  ds::dsList_s* list = lights->pointLights;
  if (list == nullptr) {
    return nullptr;
  }
  auto* end = reinterpret_cast<light::lightMainPointLight_s*>(list->top.get());
  for (auto* light = reinterpret_cast<light::lightMainPointLight_s*>(list->base.get()); light < end; ++light) {
    if (light->ref == id) {
      return light;
    }
  }
  return nullptr;
}

// An angle in turns wrapped to its fraction and back to radians, as the code inlines it: the whole turns rounded to
// nearest from turns - 0.49999999 (fctid), the rest times 2 pi in double.
inline float WrapTurns(float turns) {
  constexpr double kAlmostHalf = std::bit_cast<double>(0x3FDFFFFFF543388Full);   // 0x821611A0: 0.49999999
  constexpr double kTwoPiDouble = std::bit_cast<double>(0x401921FB60000000ull);  // 0x821612B0
  const double value = turns;
  const int64_t whole = ml::fpu::ConvertToInt64(value - kAlmostHalf);
  const float wholeTurns = static_cast<float>(static_cast<double>(whole));
  return static_cast<float>((value - static_cast<double>(wholeTurns)) * kTwoPiDouble);
}

// A value moved toward `target` by at most `step`, held with two fsels as the code does it.
inline float StepToward(float current, float target, float step) {
  const float gap = target - current;
  const float negStep = -step;
  const float high = std::min(std::max(negStep, gap), step);
  return high + current;
}

// The same toward 0, the gap taken as -current.
inline float StepToZero(float current, float step) {
  const float gap = -current;
  const float negStep = -step;
  const float high = std::min(std::max(negStep, gap), step);
  return high + current;
}

}  // namespace detip::native::entity::cursor_avatar
