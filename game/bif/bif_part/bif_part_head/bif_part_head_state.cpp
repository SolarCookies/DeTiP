// bif_part_head_state, native: a flower head's state block: the part's growth, its anim's state, its modes and timers,
// its anim aids, and whether its food source was edible and its perch enabled.

#include <cstdint>
#include <cstring>

#include "game/avatar/avatar_types.h"
#include "game/bif/bif.h"
#include "game/bif/bif_support.h"
#include "core/native.h"

namespace detip::native::bif {

namespace {

// The food source flag that lets pinatas eat from it.
constexpr uint32_t kFoodSourceEdible = 0x00200000u;

}  // namespace

// _bifPartHeadInstStateRestore(part, state): the anim's aids and state (restarted as dumped), the modes and timers, the
// head's perch of the owner enabled again when it was, and the part's growth.
void _bifPartHeadInstStateRestore(bifPartInst_s* part, const bifPartState_s* common) {
  bifPartHeadInst_s* head = AsPart<bifPartHeadInst_s>(part);
  const bifPartHeadState_s* state = reinterpret_cast<const bifPartHeadState_s*>(common);
  avatar::avatarInst_s* owner = part->owner;
  bifAnimState_s anim;
  std::memcpy(&anim, &state->anim, sizeof(bifAnimState_s));
  bifAnimSetAnimAid(&head->anim, state->animationAid, state->animationEventAid);
  bifAnimStateRestore(&head->anim, &anim, owner, 0, 1);
  head->mode = state->mode;
  head->prevMode = state->prevMode;
  head->budOpenTimer = state->timers[0];
  head->flowerOpenTimer = state->timers[1];
  head->flowerClosedTimer = state->timers[2];
  head->willFallIfAttackedTimer = state->willFallIfAttackedTimer;
  if (state->perchEnabled != 0) {
    avatar::avatarVertexPathSetPerchDisabled(owner, static_cast<uint32_t>(head->perchIdx), 0);
  }
  RestoreCommonState(part, common);
}
DETIP_NATIVE(sub_822B8538, _bifPartHeadInstStateRestore);

// _bifPartHeadInstStateDump(part): a new state block of the head (its anim's state dumped through a copy of the new
// block's bytes, which keeps the word the dump does not write).
bifPartState_s* _bifPartHeadInstStateDump(bifPartInst_s* part) {
  bifPartHeadInst_s* head = AsPart<bifPartHeadInst_s>(part);
  avatar::avatarInst_s* owner = part->owner;
  bifPartHeadState_s* state = NewStateBlock<bifPartHeadState_s>(sizeof(bifPartHeadState_s));
  bifAnimState_s anim;
  std::memcpy(&anim, &state->anim, sizeof(bifAnimState_s));
  bifAnimStateDump(&head->anim, &anim, 0);
  std::memcpy(&state->anim, &anim, sizeof(bifAnimState_s));
  state->mode = head->mode;
  state->prevMode = head->prevMode;
  state->timers[0] = head->budOpenTimer;
  state->timers[1] = head->flowerOpenTimer;
  state->timers[2] = head->flowerClosedTimer;
  state->willFallIfAttackedTimer = head->willFallIfAttackedTimer;
  CopyAid(state->animationAid, head->anim.animationAid);
  CopyAid(state->animationEventAid, head->anim.animationEventAid);
  scene::scenePinataFoodSource_s* source = head->foodSource;
  state->foodSourceEdible = source != nullptr && (*scene::scenePinataFoodSourceGetFlags(source) & kFoodSourceEdible) != 0 ? 1u : 0u;
  const int32_t perch = head->perchIdx;
  uint32_t enabled = 0;
  if (perch >= 0) {
    const ds::dsList_s* list = avatar::avatarInstGetPerchList(owner);
    const uint8_t* entry = list->base + static_cast<uint32_t>(list->blockSize) * static_cast<uint32_t>(perch);
    enabled = reinterpret_cast<const avatar::avatarVertexPathPerch_s*>(entry)->isDisabled == 0 ? 1u : 0u;
  }
  state->perchEnabled = enabled;
  DumpCommonState(part, &state->common, sizeof(bifPartHeadState_s));
  return &state->common;
}
DETIP_NATIVE(sub_822B8610, _bifPartHeadInstStateDump);

}  // namespace detip::native::bif
