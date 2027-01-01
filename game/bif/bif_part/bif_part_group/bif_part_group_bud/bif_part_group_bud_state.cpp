// bif_part_group_bud_state, native: a bud's state block: the part's growth, its mode and its bud avatar's id, patched
// up to the avatar once it exists again.

#include <cstdint>

#include "game/bif/bif.h"
#include "game/bif/bif_support.h"
#include "core/native.h"

namespace detip::native::bif {

namespace {

// An empty game id's key.
constexpr uint8_t kNoKey = 0xFF;

}  // namespace

// _bifPartGroupBudInstStateRestore(part, state): the mode, a patch up task for the bud avatar when it had one, and the
// part's growth.
void _bifPartGroupBudInstStateRestore(bifPartInst_s* part, const bifPartState_s* common) {
  bifPartGroupBudInst_s* bud = AsPart<bifPartGroupBudInst_s>(part);
  const bifPartGroupBudState_s* state = reinterpret_cast<const bifPartGroupBudState_s*>(common);
  bud->mode = state->mode;
  if (state->avatarId.id != 0) {
    bud->patchupTask = game::gameIdPatchupAddTask(&state->avatarId, &bud->budAvatar, bifPartGroupBudInstPatchUpBudAvatarCallback, bud);
  }
  RestoreCommonState(part, common);
}
DETIP_NATIVE(sub_822B5E50, _bifPartGroupBudInstStateRestore);

// _bifPartGroupBudInstStateDump(part): a new state block of the bud: its growth, mode and the bud avatar's id (marked
// for saving), or an empty id.
bifPartState_s* _bifPartGroupBudInstStateDump(bifPartInst_s* part) {
  const bifPartGroupBudInst_s* bud = AsPart<bifPartGroupBudInst_s>(part);
  bifPartGroupBudState_s* state = NewStateBlock<bifPartGroupBudState_s>(sizeof(bifPartGroupBudState_s));
  obj::gameIdComplete_s* id = &state->avatarId;
  state->mode = bud->mode;
  const avatar::avatarInst_s* avatar = bud->budAvatar;
  if (avatar != nullptr) {
    obj::objIdCopyComplete(AsObjInst(avatar), id);
    game::gameIdCompleteMarkForSave(id);
  } else {
    id->id = 0;
    id->unknown_03 = 0;
    id->key = kNoKey;
    id->save = 0;
  }
  DumpCommonState(part, &state->common, sizeof(bifPartGroupBudState_s));
  return &state->common;
}
DETIP_NATIVE(sub_822B5ED0, _bifPartGroupBudInstStateDump);

// bifPartGroupBudInstPatchUpBudAvatarCallback(avatar, id, bud): the bud avatar found again: kept by the bud, its task
// done, and linked back to the bud (locator, owner, bud, data, mode 2).
void bifPartGroupBudInstPatchUpBudAvatarCallback(avatar::avatarInst_s* avatar, [[maybe_unused]] const obj::gameIdComplete_s* id, void* userData) {
  bifPartGroupBudInst_s* bud = static_cast<bifPartGroupBudInst_s*>(userData);
  const db::dbLocatorUnit_s* locator = bud->locator;
  bud->budAvatar = avatar;
  bud->patchupTask = nullptr;
  *entity::entityAvatarPinataBudGetLocator(avatar) = locator;
  *entity::entityAvatarPinataBudGetOwner(bud->budAvatar) = bud->__bifPartGroup.__bifPart.owner;
  *entity::entityAvatarPinataBudGetBud(bud->budAvatar) = bud;
  avatar::avatarInst_s* linked = bud->budAvatar;
  *entity::entityAvatarPinataBudGetBudData(linked) = bud->budData;
  *entity::entityAvatarPinataBudGetMode(linked) = 2;
}
DETIP_NATIVE(sub_822B5F80, bifPartGroupBudInstPatchUpBudAvatarCallback);

}  // namespace detip::native::bif
