#pragma once

// entity state pinata fight, native: the fight state's functions (stage 1 entity_state_pinata_fight.cpp and
// entity_state_pinata_fight/entity_state_pinata_fight_netsync.cpp), each marked with its guest symbol where it is
// defined.

#include <cstdint>

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_fight_types.h"

namespace detip::native::pad {

struct padInfo_s;

}  // namespace detip::native::pad

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::stats {

struct statsActorCommon_s;

}  // namespace detip::native::stats

namespace detip::native::entity {

// entity_state_pinata_fight.cpp
void entityStatePinataFight_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityStatePinataFightClassFuncGet();
int32_t entityStatePinataFight_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream);
void entityStatePinataFight_meInstDestruct(obj::objInst_s* inst);
void entityStatePinataFightSetMode(entityStatePinataFightInst_s* state, entityBodyPinataInst_s* body, uint32_t mode);
void entityStatePinataFight_meInstPreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad);
uint32_t entityStatePinataFight_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg);
void entityStatePinataFightTryToScare(entityStatePinataFightInst_s* state, const anim::animEvent_Common_Structure_s* event);
void entityStatePinataFight_meProcessTransitionMsg(actor::actorStateInst_s* state, obj::objMsg_s* msg);
uint32_t entityStatePinataFight_meGetStateFromTransition(entityStatePinataFightInst_s* state, const stats::statsActorCommon_s* stats, uint32_t transition);
void entityStatePinataFight_meUpdateAnimState(entityStatePinataFightInst_s* state, pad::padInfo_s* pad);
void entityStatePinataFightUpdateState(entityStatePinataFightInst_s* state);
void entityStatePinataFightSetFightState(entityStatePinataFightInst_s* state, int32_t fightState, uint32_t force);
void entityStatePinataFight_meFightStateCallout(avatar::avatarInst_s* actor, int32_t fightState);
void entityStatePinataFight_meUpdateState(entityStatePinataFightInst_s* state, pad::padInfo_s* pad);
uint32_t entityStatePinataFight_meIsAvailableToBlock(const entityStatePinataFightInst_s* state);
void entityStatePinataFight_meHandleAnimEvent(entityStatePinataFightInst_s* state, obj::objMsg_s* msg);
int32_t entityStatePinataFightInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataFightInst_s* state);
void entityStatePinataFightSerialiseInstall();  // native only

// entity_state_pinata_fight/entity_state_pinata_fight_netsync.cpp
obj::objInst_s* entityStatePinataFightNetSyncExecuteUpdate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);
uint32_t entityStatePinataFightNetSyncGetUpdateSize(const obj::objInst_s* inst);
void entityStatePinataFightNetSyncPackUpdate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void entityStatePinataFightNetSyncUnpackUpdate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
uint32_t entityStatePinataFightNetSyncGetUpdateParamsSize(const obj::objNetSyncCreateParams_s* params);  // native only
void entityStatePinataFightNetSyncSendCallout(avatar::avatarInst_s* actor);

}  // namespace detip::native::entity
