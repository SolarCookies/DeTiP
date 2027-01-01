#pragma once

// requirements, native: what the requirement memories' network functions call that has no native version yet.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/obj/obj_types.h"

namespace detip::native::live {

// The live message data buffer let go (inlined by the original: the outbox buffer's use count lowered). (As in
// pinataactor_pending.h.)
void meLiveMsgsInstReleaseDataBuffer(void* buffer);

}  // namespace detip::native::live

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::support {

// Native in game/support (support_pinata_msg.h and support_pinata_animal.h), copied here because those headers clash
// with requirements_support.h: supportPinataMsg_Send_CalculateValue(object, a, b) (sub_8258A1C0),
// supportPinataMsg_Send_GetLogicalSize(target) (sub_8258A330) and supportPinataAnimalGetVariantType(actor)
// (sub_8255CEC0).
int32_t supportPinataMsg_Send_CalculateValue(avatar::avatarInst_s* object, uint32_t a, uint32_t b);
uint32_t supportPinataMsg_Send_GetLogicalSize(avatar::avatarInst_s* target);
uint32_t supportPinataAnimalGetVariantType(avatar::avatarInst_s* actor);

}  // namespace detip::native::support

namespace detip::native::game {

struct gameIdPatchupTask_s;
using gameIdPatchupCallback = void (*)(avatar::avatarInst_s* avatar, const obj::gameIdComplete_s* id, void* userData);

// Native in game/game (game.h), copied here because game.h clashes with requirements_pending.h:
// gameIdFindOwner(id, requestIfMissing, skipDestroyed) (rex_net_gameIdFindOwner_82221FE8) and
// gameIdPatchupAddTask(id, slot, callback, userData) (sub_82221B28).
avatar::avatarInst_s* gameIdFindOwner(const obj::gameIdComplete_s* id, uint32_t requestIfMissing, uint32_t skipDestroyed);
gameIdPatchupTask_s* gameIdPatchupAddTask(const obj::gameIdComplete_s* id, Ptr<avatar::avatarInst_s>* slot, gameIdPatchupCallback callback, void* userData);

}  // namespace detip::native::game
