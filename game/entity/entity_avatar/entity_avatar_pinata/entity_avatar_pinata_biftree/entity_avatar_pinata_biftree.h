#pragma once

// entity_avatar_pinata_biftree, native: the tree's functions by the source file they mirror, each marked with its
// guest symbol where it is defined. A tree is an avatar::avatarInst_s; its own part is BifTreeOf(avatar).
//
// Defined in the tree's files but declared elsewhere, with these signatures: the plant's functions stage 1 keeps in
// the tree's files (entityAvatarPinataBifPlantWeed_meCanTarget, _meEat and _meChooseAttackDirection in the
// bifpartmanager, entityAvatarPinataBifPlantNetSyncPackSendKill in the netsync) are in
// entity_avatar_pinata_bifplant.h.
//
// Native only and unmarked:
// - entityAvatarPinataBifTreeInstall, which puts the class's getter on the native object factory and its _Serialise on
//   its node type.
// - entityAvatarPinataBifTreeGetCreatePack, _GetDOV1Pack and _GetDOV2Pack: the tree's pack instances (the guest's
//   statics at 0x83A587A4 to 0x83A587E4), set up by entityAvatarPinataBifTreeInstInitDataTable.
// - entityAvatarPinataBudParentGetWatermeter and _ParentGetColourTarget: the two fields of the tree a bud grows on that
//   the bud reads inline (the bud's pending header declares them).

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_biftree/entity_avatar_pinata_biftree_types.h"
#include "game/obj/obj_types.h"
#include "ml/ml_types.h"

namespace detip::native::bif {

struct bifPartInst_s;
struct bifWatermeter_s;

}  // namespace detip::native::bif

namespace detip::native::platform::online {

struct liveMsg_s;      // a received live message
struct netPackInst_s;  // a net pack instance

}  // namespace detip::native::platform::online

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

using StatsTree = stats::statsAvatarBifTree_s;

// entity_avatar_pinata_biftree_bifpartmanager.cpp
void entityAvatarPinataBifTree_meSetAnimPlayOnce(avatar::avatarInst_s* avatar);
void entityAvatarPinataBifTreeBifPartManagerCreateBifComponents(avatar::avatarInst_s* inst, serialise::serialiseStream_s* owner);
void entityAvatarPinataBifTreeBifPartManagerDestroyBifComponents(avatar::avatarInst_s* inst);

// entity_avatar_pinata_biftree_class.cpp
void entityAvatarPinataBifTree_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityAvatarPinataBifTreeClassFuncGet();
void entityAvatarPinataBifTreeClassFuncInit(pinataavatar::pinataavatarFunc_s* funcs);
void entityAvatarPinataBifTreeInstall();

// entity_avatar_pinata_biftree_climbpath.cpp
int32_t perchPathLink_Serialise(serialise::serialiseStream_s* stream, perchPathLink_s* link);
void entityAvatarPinataBifTreeClimbPathSetFullyGrown(avatar::avatarInst_s* tree, int32_t path, int32_t grown);

// entity_avatar_pinata_biftree_donetsync.cpp
void _entityAvatarPinataBifTreeDOV1NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _entityAvatarPinataBifTreeDOV1NetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataBifTreeDOV1NetSyncExecuteCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);
uint32_t _entityAvatarPinataBifTreeDOV1NetSyncGetSizeInBitsCreate(const obj::objInst_s* inst);
uint32_t _entityAvatarPinataBifTreeDOV1NetSyncGetParamsSizeCreate(const obj::objNetSyncCreateParams_s* params);

// entity_avatar_pinata_biftree_dov2netsync.cpp
void _entityAvatarPinataBifTreeDOV2NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _entityAvatarPinataBifTreeDOV2NetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataBifTreeDOV2NetSyncExecuteCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);
uint32_t _entityAvatarPinataBifTreeDOV2NetSyncGetSizeInBitsCreate(const obj::objInst_s* inst);
uint32_t _entityAvatarPinataBifTreeDOV2NetSyncGetParamsSizeCreate(const obj::objNetSyncCreateParams_s* params);

// entity_avatar_pinata_biftree_inst.cpp
uint32_t _entityAvatarPinataBifTreeInstConstruct(avatar::avatarInst_s* inst, const obj::objParams_s* params, int32_t fromStream);
void _entityAvatarPinataBifTreeInstDestruct(avatar::avatarInst_s* inst);
void _entityAvatarPinataBifTreeInstSetMode(avatar::avatarInst_s* inst, uint32_t mode);
int32_t entityAvatarPinataBifTreeInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* inst);
void entityAvatarPinataBifTreeInstInitDataTable();
void _entityAvatarPinataBifTreeInstSetXZ(avatar::avatarInst_s* inst, const ml::mlVec* pos, const ml::mlRot_s* pyr);
uint32_t entityAvatarPinataBifTreeInstGetCanBePlanted(avatar::avatarInst_s* inst);
void entityAvatarPinataBifTreeInstSetPreferredSurfaces(avatar::avatarInst_s* inst);
void _entityAvatarPinataBifTreeInstTrySetOldAge(avatar::avatarInst_s* inst, uint32_t dying);
uint32_t entityAvatarPinataBifTree_meOnImpact(avatar::avatarInst_s* inst);
void entityAvatarPinataBifTree_meSetClimbAbilities(avatar::avatarInst_s* inst, uint32_t on, uint32_t ability9);
float meGetTreeScale(int32_t kind, int32_t stage);
void entityAvatarPinataBifTree_meDropSeed(avatar::avatarInst_s* inst, int32_t seedTag);
void entityAvatarPinataBifTree_meAffectAStar(avatar::avatarInst_s* inst, uint32_t blocks);
void entityAvatarPinataBifTree_meAddDelayCatalysts(avatar::avatarInst_s* tree, int32_t count, app::appScene_s* scene);
int32_t entityAvatarPinataBifTreeInstCatalyst_Serialise(serialise::serialiseStream_s* stream, entityAvatarPinataBifPlantCatalyst_s* catalyst);

bif::bifWatermeter_s* entityAvatarPinataBudParentGetWatermeter(avatar::avatarInst_s* parent);
int32_t entityAvatarPinataBudParentGetColourTarget(const avatar::avatarInst_s* parent);

// entity_avatar_pinata_biftree_message.cpp
void meCalculateTreeValue(avatar::avatarInst_s* inst);
void entityAvatarPinataBifTree_meHandleAnimEventMsg(avatar::avatarInst_s* inst, obj::objMsg_s* msg);
void _entityAvatarPinataBifTreeAddDelayCatalysts(avatar::avatarInst_s* inst, int32_t stage);
void entityAvatarPinataBifTree_meUpdateTreeAndGrowthStageGroup(avatar::avatarInst_s* tree, int32_t stage);
uint32_t _entityAvatarPinataBifTreeMessageHandler(avatar::avatarInst_s* tree, obj::objMsg_s* msg);
uint32_t entityAvatarPinataBifTree_meHandleSceneInsertMsg(avatar::avatarInst_s* tree, obj::objMsg_s* msg);
void entityAvatarPinataBifTree_meHandleWaterMsg(avatar::avatarInst_s* tree, const StatsTree* stats, obj::objMsg_s* msg);
uint32_t entityAvatarPinataBifTree_meHandleImpactMsg(avatar::avatarInst_s* tree, obj::objMsg_s* msg);
int32_t entityAvatarPinataBifTree_meHandleCatalystMsg(avatar::avatarInst_s* tree, const StatsTree* stats, obj::objMsg_s* msg);

// entity_avatar_pinata_biftree_netsync.cpp
void entityAvatarPinataBifTree_meGrowInstantly(avatar::avatarInst_s* tree, obj::objMsg_s* msg);
void _entityAvatarPinataBifTreeNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _entityAvatarPinataBifTreeNetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataBifTreeNetSyncExecuteCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);
uint32_t _entityAvatarPinataBifTreeNetSyncGetSizeInBitsCreate(const obj::objInst_s* inst);
uint32_t _entityAvatarPinataBifTreeNetSyncGetParamsSizeCreate(const obj::objNetSyncCreateParams_s* params);
void _entityAvatarPinataBifTreeNetSyncPackUpdate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _entityAvatarPinataBifTreeNetSyncUnpackUpdate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataBifTreeNetSyncExecuteUpdate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);
uint32_t _entityAvatarPinataBifTreeNetSyncGetSizeInBitsUpdate(const obj::objInst_s* inst);
void entityAvatarPinataBifTreeSyncHandleBudFinishedSprouting(avatar::avatarInst_s* inst, platform::online::liveMsg_s* msg, uint32_t offset);
void entityAvatarPinataBifTreeNetSyncSendIdOnly(avatar::avatarInst_s* avatar);
void entityAvatarPinataBifTreeNetSyncHandleMode(avatar::avatarInst_s* tree, platform::online::liveMsg_s* msg, uint32_t offset);
void entityAvatarPinataBifTreeNetSyncHandleImpact(avatar::avatarInst_s* tree, platform::online::liveMsg_s* msg, uint32_t offset);
uint32_t entityAvatarPinataBifTreeNetSyncSendImpact(avatar::avatarInst_s* avatar, uint32_t kind, uint32_t a);
void entityAvatarPinataBifTreeNetSyncSendBudDied(avatar::avatarInst_s* avatar, bif::bifPartInst_s* bud);
void entityAvatarPinataBifTreeNetSyncSendBudFinishedSprouting(avatar::avatarInst_s* avatar, uint32_t uid, uint32_t a);
void entityAvatarPinataBifTreeNetSyncSendMode(avatar::avatarInst_s* tree);

platform::online::netPackInst_s* entityAvatarPinataBifTreeGetCreatePack();
platform::online::netPackInst_s* entityAvatarPinataBifTreeGetDOV1Pack();
platform::online::netPackInst_s* entityAvatarPinataBifTreeGetDOV2Pack();
void entityAvatarPinataBifTreeNetSyncInitPacks();  // the three set up over their entries (in the net sync file)

// The tree's live messages from other boxes that the message handler unpacks inline in the original (native only, they
// live with the net sync): a bud of the tree died there (live 176).
void entityAvatarPinataBifTreeNetSyncHandleBudDied(avatar::avatarInst_s* tree, platform::online::liveMsg_s* msg, uint32_t offset);

// entity_avatar_pinata_biftree_tick.cpp
void _entityAvatarPinataBifTreeInstTick(avatar::avatarInst_s* inst);
void entityAvatarPinataBifTree_meTickHappinessFromWater(avatar::avatarInst_s* inst);
uint32_t entityAvatarPinataBifTree_meDestroyIntersectionSeedHoles(avatar::avatarInst_s* inst, const ml::mlVec* wp, float radius);
void entityAvatarPinataBifTree_meTickGrowthSpurt(avatar::avatarInst_s* inst);
void entityAvatarPinataBifTree_meTickFloatIcons(avatar::avatarInst_s* inst);
void entityAvatarPinataBifTree_meCheckSurfaceTyp(avatar::avatarInst_s* inst);
void entityAvatarPinataBifTree_meGetSolidVolumeWpRadius(avatar::avatarInst_s* inst, ml::mlVec* wp, float* radius);

}  // namespace detip::native::entity
