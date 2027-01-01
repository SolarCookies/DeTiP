#pragma once

// entity_avatar_pinata_flowerhead, native: what the flower head's files call that has no native version yet, or whose
// native header cannot sit beside the scene's headers. Declared only, with the guest symbol each stands for. The pinata
// avatar's functions and the live session tests come from entity_avatar_pinata_produce_common.h.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/bif/bif_types.h"
#include "game/support/support_pinata_avatar_types.h"
#include "ml/ml_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::actor {

struct actorBodyInst_s;
struct actorMindInst_s;

// An actor's body (+2416 of the actor). Read inline. (Native in game/actor/actor.h.)
actorBodyInst_s* actorInstGetBody(const avatar::avatarInst_s* actor);

}  // namespace detip::native::actor

namespace detip::native::entity {

// entityStrategyPinataAnimalSetPriorityNextStrategy(actor, id): the strategy the animal's main selector tries next
// (actor +2408, its +156), which a flower head attracting it sets to 1067. (Native in entity_strategy_decl_animal.h.)
void entityStrategyPinataAnimalSetPriorityNextStrategy(avatar::avatarInst_s* actor, int32_t id);

}  // namespace detip::native::entity

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08): the avatar's world position. (As in
// game/avatar/avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::bif {

// bifColourDisp_Serialise(stream, disp) (sub_822B2200, not native yet: bif.h). (As in
// entity_avatar_pinata_bifplant_pending.h.)
int32_t bifColourDisp_Serialise(serialise::serialiseStream_s* stream, bifColourDisp_s* disp);

}  // namespace detip::native::bif

namespace detip::native::entity::vegetable {

// ReturnOne(avatar) (sub_8237ACF8, the vegetable's, defined in entity_avatar_pinata_vegetable.cpp): answers 1; the
// produce juices take it as their can be eaten call.
uint32_t ReturnOne(avatar::avatarInst_s* avatar);

}  // namespace detip::native::entity::vegetable

namespace detip::native::game {

// gameIdPatchupCancelTask(task) (sub_82221C28): a patch up task dropped. (As in bif_pending.h.)
void gameIdPatchupCancelTask(gameIdPatchupTask_s* task);

}  // namespace detip::native::game

namespace detip::native::garden {

struct gardenMain_s;

// The garden's played seconds (+19964). (As in generator2_pending.h.)
float gardenMainGetPlayedSeconds(const gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340): the guest CRT's. (As in game/avatar/avatar_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);

}  // namespace detip::native::libcmt

namespace detip::native::support {

// supportPinataMsg_Send_SetResident(actor, resident, value) (sub_82588800) and supportPinataObjIsDecoy(object)
// (sub_8258D258), native in support_pinata_msg.h, which cannot sit beside the support avatar headers.
void supportPinataMsg_Send_SetResident(avatar::avatarInst_s* actor, uint32_t resident, uint32_t value);
uint32_t supportPinataObjIsDecoy(avatar::avatarInst_s* object);

}  // namespace detip::native::support
