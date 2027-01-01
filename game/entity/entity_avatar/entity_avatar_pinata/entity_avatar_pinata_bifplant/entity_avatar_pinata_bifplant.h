#pragma once

// entity_avatar_pinata_bifplant, native: the plant's functions that have native versions, by the source file they
// mirror. Each is marked with its guest symbol where it is defined. A plant is an avatar::avatarInst_s; its own part is
// BifPlantOf(avatar).
//
// Declared here as well: the plant's functions stage 1 keeps in the tree's files (entity_avatar_pinata_biftree,
// fork B1's): entityAvatarPinataBifPlantWeed_meCanTarget (sub_82312E78), entityAvatarPinataBifPlantWeed_meEat
// (sub_82312CE8) and entityAvatarPinataBifPlantWeed_meChooseAttackDirection (sub_82312F80) in its bifpartmanager, and
// entityAvatarPinataBifPlantNetSyncPackSendKill (sub_8230F9D0) in its netsync.

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_fwd.h"
#include "ml/ml_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::cursor {

struct cursorInst_s;

}  // namespace detip::native::cursor

namespace detip::native::platform::online {

struct liveMsg_s;
struct netPackInst_s;

}  // namespace detip::native::platform::online

namespace detip::native::entity {

using StatsPlant = stats::statsAvatarBifPlant_s;

// entity_avatar_pinata_bifplant_class.cpp
void entityAvatarPinataBifPlant_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityAvatarPinataBifPlantClassFuncGet();
void entityAvatarPinataBifPlantClassFuncInit(pinataavatar::pinataavatarFunc_s* funcs);

// entity_avatar_pinata_bifplant_anim.cpp
void _entityAvatarPinataBifPlantInstSetAnimMode(avatar::avatarInst_s* inst, int32_t mode);
void _entityAvatarPinataBifPlantInstAnimTick(avatar::avatarInst_s* inst);

// entity_avatar_pinata_bifplant_bifpartmanager.cpp
void entityAvatarPinataBifPlantBifPartManagerCreateBifComponents(avatar::avatarInst_s* inst, serialise::serialiseStream_s* owner);

// entity_avatar_pinata_bifplant_donetsync.cpp
void _entityAvatarPinataBifPlantDOV1NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _entityAvatarPinataBifPlantDOV1NetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataBifPlantDOV1NetSyncExecuteCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);
uint32_t _entityAvatarPinataBifPlantDOV1NetSyncGetSizeInBitsCreate(const obj::objInst_s* inst);
uint32_t _entityAvatarPinataBifPlantDOV1NetSyncGetParamsSizeCreate(const obj::objNetSyncCreateParams_s* params);

// entity_avatar_pinata_bifplant_dov2netsync.cpp
void _entityAvatarPinataBifPlantDOV2NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _entityAvatarPinataBifPlantDOV2NetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataBifPlantDOV2NetSyncExecuteCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);
uint32_t _entityAvatarPinataBifPlantDOV2NetSyncGetSizeInBitsCreate(const obj::objInst_s* inst);
uint32_t _entityAvatarPinataBifPlantDOV2NetSyncGetParamsSizeCreate(const obj::objNetSyncCreateParams_s* params);

// entity_avatar_pinata_bifplant_inst.cpp
void entityAvatarPinataBifPlantInstInitDataTable();
void _entityAvatarPinataBifPlantInstTrySetOldAge(avatar::avatarInst_s* inst);
void _entityAvatarPinataBifPlantInstSetXZ(avatar::avatarInst_s* inst, const ml::mlVec* pos, const ml::mlRot_s* pyr);
uint32_t entityAvatarPinataBifPlantInstGetCanBePlanted(avatar::avatarInst_s* inst);
void entityAvatarPinataBifPlantInstSetPreferredSurfaces(avatar::avatarInst_s* inst);
void entityAvatarPinataBifplantInstKill(avatar::avatarInst_s* inst);
void entityAvatarPinataBifPlant_meAffectAStarInScene(avatar::avatarInst_s* inst, uint32_t on);
void entityAvatarPinataBifPlantInstDebugAddNumDelayedCatalysts(avatar::avatarInst_s* inst, int32_t count);
uint32_t entityAvatarPinataBifPlant_meTryWaterFlowerBase(avatar::avatarInst_s* inst);
void entityAvatarPinataBifPlant_meAffectAStar(avatar::avatarInst_s* inst, uint32_t affect);
uint32_t _entityAvatarPinataBifPlantInstConstruct(avatar::avatarInst_s* inst, const obj::objParams_s* params, int32_t fromStream);
void _entityAvatarPinataBifPlantInstDestruct(avatar::avatarInst_s* inst);
int32_t entityAvatarPinataBifPlantInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* inst);

// The plant's pack instances (native only: the guest's are statics at 0x83A58764 to 0x83A58794), set up by
// entityAvatarPinataBifPlantInstInitDataTable: version 1's, version 2's, the live create's and the kill's.
platform::online::netPackInst_s* entityAvatarPinataBifPlantGetDOV1Pack();
platform::online::netPackInst_s* entityAvatarPinataBifPlantGetDOV2Pack();
platform::online::netPackInst_s* entityAvatarPinataBifPlantGetCreatePack();
platform::online::netPackInst_s* entityAvatarPinataBifPlantGetKillPack();
void entityAvatarPinataBifPlantNetSyncInitPacks();  // the four set up over their entries (in the net sync file)

// The live messages the plant's message handler takes from other boxes, unpacked (native only: the original handles
// them inline in _entityAvatarPinataBifPlantMessageHandler; they live with the net sync): the time to die in the kill
// pack (167), a flytrap's new target (170) and a flytrap letting its target go (172). Each returns what the original
// leaves in r3.
uint32_t entityAvatarPinataBifPlantNetSyncHandleDie(avatar::avatarInst_s* plant, platform::online::liveMsg_s* msg, uint32_t offset);
uint32_t entityAvatarPinataBifPlantNetSyncHandleFlytrapEat(avatar::avatarInst_s* plant, platform::online::liveMsg_s* msg, uint32_t offset);
uint32_t entityAvatarPinataBifPlantNetSyncHandleFlytrapClearTarget(avatar::avatarInst_s* plant, platform::online::liveMsg_s* msg, uint32_t offset);

// entity_avatar_pinata_bifplant_message.cpp
void entityAvatarPinataBifPlant_meUpdatePlantAndGrowthStageGroup(avatar::avatarInst_s* inst, int32_t stage);
void entityAvatarPinataBifPlant_meGenerateResponseToMolePest(avatar::avatarInst_s* inst);
uint32_t entityAvatarPinataBifPlant_meHandleSetOwnerMsg(avatar::avatarInst_s* plant, obj::objMsg_s* msg);
void entityAvatarPinataBifPlant_meHandleSetFullyGrownMsg(avatar::avatarInst_s* plant, const StatsPlant* stats, obj::objMsg_s* msg);
void entityAvatarPinataBifPlant_meSetPlayerCatalystStat(avatar::avatarInst_s* plant, cursor::cursorInst_s* cursor);
void entityAvatarPinataBifPlant_meAdvanceCatalystStage(avatar::avatarInst_s* plant);
void entityAvatarPinataBifPlant_meHandleCatalystMsg(avatar::avatarInst_s* plant, const StatsPlant* stats, obj::objMsg_s* msg);
float entityAvatarPinataBifPlant_meCalculatePlantValueModifier(avatar::avatarInst_s* inst);
uint32_t entityAvatarPinataBifPlant_meHandleImpactMsg(avatar::avatarInst_s* plant, obj::objMsg_s* msg);
uint32_t entityAvatarPinataBifPlant_meHandleHit(avatar::avatarInst_s* plant, uint32_t mode, obj::objMsg_s* msg);
void entityAvatarPinataBifPlant_mePlayImpactReactAnim(avatar::avatarInst_s* plant, uint32_t hard);
uint32_t entityAvatarPinataBifPlant_meHandleSceneInsertMsg(avatar::avatarInst_s* plant, const StatsPlant* stats, obj::objMsg_s* msg);
uint32_t _entityAvatarPinataBifPlantMessageHandler(avatar::avatarInst_s* plant, obj::objMsg_s* msg);

// entity_avatar_pinata_bifplant_mode.cpp
void entityAvatarPinataBifPlantWeedEaten(avatar::avatarInst_s* weed, avatar::avatarInst_s* eater);
void entityAvatarPinataBifPlantFunctionAddressInstall();
void _entityAvatarPinataBifPlantInstSetMode(avatar::avatarInst_s* plant, uint32_t mode);

// entity_avatar_pinata_bifplant_netsync.cpp
void entityAvatarPinataBifPlant_meSetMature(avatar::avatarInst_s* inst);
void entityAvatarPinataBifPlant_meDropSeed(avatar::avatarInst_s* inst, int32_t seedTag);
uint32_t _entityAvatarPinataBifPlantNetSyncGetSizeInBitsCreate(const obj::objInst_s* inst);
uint32_t _entityAvatarPinataBifPlantNetSyncGetParamsSizeCreate(const obj::objNetSyncCreateParams_s* params);
void entityAvatarPinataBifPlantNetSyncHandleProjectileImpact(avatar::avatarInst_s* inst, platform::online::liveMsg_s* msg, uint32_t offset);
void entityAvatarPinataBifPlantNetSyncHandleImpact(avatar::avatarInst_s* plant, platform::online::liveMsg_s* msg, uint32_t offset);
void entityAvatarPinataBifPlantNetSyncSendProjectileImpact(avatar::avatarInst_s* avatar, uint32_t uid);
void entityAvatarPinataBifPlantNetSyncSendVenusFlytrapEat(avatar::avatarInst_s* plant, avatar::avatarInst_s* target);
void entityAvatarPinataBifPlantNetSyncSendVenusFlytrapAttack(avatar::avatarInst_s* plant, avatar::avatarInst_s* target, uint32_t kind);
void entityAvatarPinataBifPlantNetSyncHandleVenusFlytrapAttack(avatar::avatarInst_s* plant, platform::online::liveMsg_s* msg, uint32_t offset);
void entityAvatarPinataBifPlantNetSyncSendVenusFlytrapClearTarget(avatar::avatarInst_s* plant);
void entityAvatarPinataBifPlantNetSyncSendMatureVegetable(avatar::avatarInst_s* plant);
void _entityAvatarPinataBifPlantNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _entityAvatarPinataBifPlantNetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataBifPlantNetSyncExecuteCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);

// entity_avatar_pinata_bifplant_soil.cpp
void _entityAvatarPinataBifPlantInstSoilOn(avatar::avatarInst_s* inst, float scale, const char* tag);

// entity_avatar_pinata_bifplant_tick.cpp
void entityAvatarPinataBifPlant_meTickHappinessFromWater(avatar::avatarInst_s* inst);
void entityAvatarPinataBifPlant_meCheckSurfaceTyp(avatar::avatarInst_s* inst, const StatsPlant* stats);
void entityAvatarPinataBifPlant_meTickJointManipulation(avatar::avatarInst_s* inst);
void _entityAvatarPinataBifPlantInstTick(avatar::avatarInst_s* plant);

// entity_avatar_pinata_bifplant_vibration.cpp (a tree's function stage 1 placed here; the plant uses it too)
void _entityAvatarPinataBifTreeVibrationTick(avatar::avatarInst_s* avatar, entityAvatarPinataBifTreeVibration_s* vibration, float step);

// entity_avatar_pinata_bifplant_waterflower.cpp
void _entityAvatarPinataBifPlantWaterFlowerRePosForBaseJoint(avatar::avatarInst_s* inst);
void entityAvatarPinataBifPlantWaterFlower_meTickDrain(avatar::avatarInst_s* plant);
int32_t meSetRequiredRotation(avatar::avatarInst_s* plant, app::appScene_s* scene);
void entityAvatarPinataBifPlantWeedTick(avatar::avatarInst_s* weed, avatar::avatarInst_s* touched);

// entity_avatar_pinata_bifplant_weed/entity_avatar_pinata_bifplant_weed_specialability.cpp
void entityAvatarPinataBifPlantWeedSetTarget(avatar::avatarInst_s* inst);
int32_t meIsCandidateSuitableForPoisoning(void* context, avatar::avatarInst_s* candidate);
int32_t entityAvatarPinataBifPlantWeed_meConsiderTarget(scene::scenePartitionInst_s* entry, void* weed);
void entityAvatarPinataBifPlantWeedSearchForAttackTarget(avatar::avatarInst_s* weed, float radius);
uint32_t entityAvatarPinataBifPlantWeed_meGetActorByte(avatar::avatarInst_s* inst, uint32_t index);
void entityAvatarPinataBifPlantWeed_meBite(avatar::avatarInst_s* inst, uint32_t restart, float damage);
void entityAvatarPinataBifPlantWeed_meStartAttack(avatar::avatarInst_s* inst, uint32_t restart);
void entityAvatarPinataBifPlantWeedAttackTarget(avatar::avatarInst_s* inst, avatar::avatarInst_s* target, uint32_t restart);
void entityAvatarPinataBifPlantWeed_meLoadAttackBundles(avatar::avatarInst_s* inst);
void entityAvatarPinataBifPlantWeed_meCalloutAtHeight(avatar::avatarInst_s* inst, float scale, float height, uint32_t id);
uint32_t entityAvatarPinataBifPlantWeed_meRollCalloutChance(avatar::avatarInst_s* plant);
void entityAvatarPinataBifPlantWeed_meAffectAvatar(avatar::avatarInst_s* plant, const StatsPlant* stats, avatar::avatarInst_s* avatar);
uint32_t entityAvatarPinataBifPlantWeed_meIsFacingTarget(avatar::avatarInst_s* plant);
void entityAvatarPinataBifPlantWeedInformPlantsOfPoison(avatar::avatarInst_s* weed, float radius);
void entityAvatarPinataBifPlantWeed_meTurnToTarget(avatar::avatarInst_s* weed, float range);

// The plant's functions in the tree's files (fork B1 defines them with these signatures).
int32_t entityAvatarPinataBifPlantWeed_meCanTarget(int32_t specialAbility, avatar::avatarInst_s* candidate);
void entityAvatarPinataBifPlantWeed_meEat(avatar::avatarInst_s* weed, const StatsPlant* stats, avatar::avatarInst_s* target);
void entityAvatarPinataBifPlantWeed_meChooseAttackDirection(avatar::avatarInst_s* weed);
void entityAvatarPinataBifPlantNetSyncPackSendKill(avatar::avatarInst_s* plant);

}  // namespace detip::native::entity
