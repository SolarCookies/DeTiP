#pragma once

// entity_scenecontrol_pinata_fight2, native: the pinata fight scene controller's functions, by the source file they
// mirror (entity_scenecontrol_pinata_fight2.cpp and its fight2/ files). Each is marked with its guest symbol where it
// is defined.

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_fight2_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::astar {

struct aStarSurfaceTable_s;  // the surfaces a search may cross (game/astar)

}  // namespace detip::native::astar

namespace detip::native::live {

struct liveMsg_s;  // a received live message (stage 1 game/live)

}  // namespace detip::native::live

namespace detip::native::entity::scenecontrol {

// entity_scenecontrol_pinata_fight2.cpp
obj::objFunc_s* entitySceneControlPinataFight2ClassFuncGet();
void entitySceneControlPinataFight2SetMode(entitySceneControlPinataFight2Inst_s* inst, uint32_t mode);
int32_t entitySceneControlPinataFightInstFighter_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataFightInstFighter_s* fighter);
int32_t entitySceneControlPinataFight2Inst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataFight2Inst_s* inst);
void entitySceneControlPinataAttack_meInstDestruct(scene::sceneControlObjInst_s* inst);  // the attack's destructor, which stage 1 keeps here

// The fight's getter handed to the class table and its serialiser to the serialise tree (native only, unmarked).
void entitySceneControlPinataFight2Install();

// entity_scenecontrol_pinata_fight2/entity_scenecontrol_pinata_fight2_interface.cpp
int32_t entitySceneControlPinataFight2IsActorFighting(avatar::avatarInst_s* actor);
void entitySceneControlPinataFight2ResumeFight(entitySceneControlPinataFight2Inst_s* inst);

// entity_scenecontrol_pinata_fight2/entity_scenecontrol_pinata_fight2_logic.cpp
void entityScenecontrolPinataFight2LogicSetupRounds(entitySceneControlPinataFight2Inst_s* inst);
void entityScenecontrolPinataFight2LogicCleanUpFight(entitySceneControlPinataFight2Inst_s* inst);
void entityScenecontrolPinataFight2LogicSetLoserToSick(entitySceneControlPinataFight2Inst_s* inst);
void entityScenecontrolPinataFight2LogicSetLoserToDisappoint(entitySceneControlPinataFight2Inst_s* inst);
void entityScenecontrolPinataFight2LogicSetWinnerToCelebrate(entitySceneControlPinataFight2Inst_s* inst);
int32_t entityScenecontrolPinataFight2LogicApproachAttackTarget(entitySceneControlPinataFight2Inst_s* inst);
int32_t entityScenecontrolPinataFight2LogicFightTick(entitySceneControlPinataFight2Inst_s* inst);
void entityScenecontrolPinataFight2LogicStartAttack(entitySceneControlPinataFight2Inst_s* inst);
int32_t entityScenecontrolPinataFight2LogicGetAttacker(entitySceneControlPinataFight2Inst_s* inst);
int32_t entityScenecontrolPinataFight2LogicResetFight(entitySceneControlPinataFight2Inst_s* inst, avatar::avatarInst_s* first, avatar::avatarInst_s* second, uint32_t keepControllers);
void meRuffianAfterFight(entitySceneControlPinataFight2Inst_s* inst, avatar::avatarInst_s* avatar, uint32_t index);
void entityScenecontrolPinataFight2LogicTauntAnimalOnce(avatar::avatarInst_s* avatar);
int32_t entityScenecontrolPinataFight2LogicSetupStage(entitySceneControlPinataFight2Inst_s* inst);
void entityScenecontrolPinataFight2LogicMoveToStage(entitySceneControlPinataFight2Inst_s* inst);
void entityScenecontrolPinataFight2LogicSetupBothTaunt(entitySceneControlPinataFight2Inst_s* inst, uint32_t face);
int32_t entityScenecontrolPinataFight2LogicHasFightFinished(entitySceneControlPinataFight2Inst_s* inst);
int32_t meLastAttackScoredHit(entitySceneControlPinataFight2Inst_s* inst);
int32_t entityScenecontrolPinataFight2LogicBothAnimalsHaveNoGoals(entitySceneControlPinataFight2Inst_s* inst);
void entityScenecontrolPinataFight2LogicMoveBackToFightPosition(entitySceneControlPinataFight2Inst_s* inst, uint32_t fighter, float distance);

// entity_scenecontrol_pinata_fight2/entity_scenecontrol_pinata_fight2_netsync.cpp
uint32_t entitySceneControlPinataFight2NetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);
obj::objInst_s* entitySceneControlPinataFight2NetSyncCreateExecute(obj::objInst_s* netSync, obj::objNetSyncCreateParams_s* params);
uint32_t entityScenecontrolPinataFight2NetSyncCheckInterrupts(entitySceneControlPinataFight2Inst_s* inst);
uint32_t entitySceneControlPinataFight2NetSyncGetCreateSize(const obj::objInst_s* inst);
void entitySceneControlPinataFight2NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void entitySceneControlPinataFight2NetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
void entitySceneControlPinataFight2NetSyncSendMode(entitySceneControlPinataFight2Inst_s* inst, uint32_t mode);
void meSendFightResult(entitySceneControlPinataFight2Inst_s* inst, avatar::avatarInst_s* avatar, uint32_t won);

// The fight mode a live message from another box carries (message 254), as the fight's message handler unpacks it
// inline: the message unpacked into a data buffer, the mode read through the fight's mode pack after the fight's game
// id, the buffer let go (native only, unmarked).
uint32_t entitySceneControlPinataFight2UnpackModeMsg(live::liveMsg_s* msg, uint32_t offset);

// entity_scenecontrol_pinata_fight2/entity_scenecontrol_pinata_fight2_regions.cpp: what MoveBackToFightPosition inlines
// of the scene's regions and an avatar's path object (native only, unmarked).
const scene::sceneRegion_s* FightSceneRegionOfId(app::appScene_s* scene, uint32_t regionId);
const astar::aStarSurfaceTable_s* FightAvatarPathSurfaces(const avatar::avatarInst_s* avatar);

// entity_scenecontrol_pinata_fight2/entity_scenecontrol_pinata_fight2_support.cpp
void entityScenecontrolPinataFight2SupportLoadProjectileBundles(entitySceneControlPinataFight2Inst_s* inst, uint32_t flags);
void entityScenecontrolPinataFight2SupportCreateLights(entitySceneControlPinataFight2Inst_s* inst);
void entitySceneControlPinataFight2Support_meHandleFightReplyMsg(live::liveMsg_s* msg, uint32_t offset, entitySceneControlPinataFight2Inst_s* inst);

}  // namespace detip::native::entity::scenecontrol
