#pragma once

// entity_avatar_pinata_prop, native: the garden props' functions with native versions, by the file they are in. Each
// is marked with its guest symbol where it is defined. A prop is an avatar::avatarInst_s; its own part is PropOf(avatar).

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_prop/entity_avatar_pinata_prop_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_fwd.h"
#include "ml/ml_types.h"

namespace detip::native::db {

struct dbLocatorUnit_s;

}  // namespace detip::native::db

namespace detip::native::platform::online {

struct liveMsg_s;  // a received live message

}  // namespace detip::native::platform::online

namespace detip::native::player {

struct playerInst_s;  // a player (stage 1 game/player)

}  // namespace detip::native::player

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

using StatsProp = stats::statsAvatarProp_s;

// entity_avatar_pinata_prop_class.cpp
void entityAvatarPinataProp_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityAvatarPinataPropClassFuncGet();
uint32_t entityAvatarPinataProp_meInstConstruct(avatar::avatarInst_s* prop, const obj::objParams_s* params, int32_t loading);
void entityAvatarPinataProp_meInstDestruct(avatar::avatarInst_s* prop);
int32_t entityAvatarPinataPropInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* prop);
void entityAvatarPinataPropInstall();  // native only: the getter put on the native object factory

// entity_avatar_pinata_prop_base.cpp
uint32_t entityAvatarPinataPropSetBase(avatar::avatarInst_s* prop, avatar::avatarInst_s* base, int32_t attach);
// The totem pole's heads: its prop part's avatar stack (+3800, a dsList2 of avatar pointers, the top head last), which
// the totem cursor and the star menu read inline.
ds::dsList2_s* entityAvatarPinataTotemPoleGetHeads(avatar::avatarInst_s* pole);
int32_t meSearchIsAvatarValidBase(void* context, avatar::avatarInst_s* avatar);
const db::dbLocatorUnit_s* entityAvatarPinataProp_meGetFirstLocatorUnit(avatar::avatarInst_s* avatar, uint32_t id);
uint32_t entityAvatarPinataProp_meGetMovePosRot(avatar::avatarInst_s* prop, const ml::mlVec* pos, ml::mlVec* outPos, const ml::mlRot_s* rot, ml::mlRot_s* outRot, uint32_t keep);
void entityAvatarPinataProp_meAttachToBase(avatar::avatarInst_s* prop);

// entity_avatar_pinata_prop_fx.cpp
void entityAvatarPinataProp_meStartParticleFx(avatar::avatarInst_s* prop);
void entityAvatarPinataProp_meTickParticleFx(avatar::avatarInst_s* prop);
void entityAvatarPinataProp_meStartSfx(avatar::avatarInst_s* prop);
void entityAvatarPinataProp_meStartLocatorEmitter(avatar::avatarInst_s* prop);
void entityAvatarPinataProp_meStopLocatorEmitter(avatar::avatarInst_s* prop);
void entityAvatarPinataProp_meVibrate(avatar::avatarInst_s* prop);
void entityAvatarPinataProp_meVibrateAndMove(avatar::avatarInst_s* prop);

// entity_avatar_pinata_prop_effects.cpp
void entityAvatarPinataPropSetActionDisappearing(avatar::avatarInst_s* prop);
void entityAvatarPinataProp_meOnImpact(avatar::avatarInst_s* prop, avatar::avatarInst_s* other, const ml::mlVec* pos, const ml::mlVec* dir, uint32_t b, uint32_t force, uint32_t limit);
void entityAvatarPinataProp_meClearGround(avatar::avatarInst_s* prop);
void entityAvatarPinataProp_meTestPropBurning(avatar::avatarInst_s* prop, avatar::avatarInst_s* burner);
void entityAvatarPinataProp_meWardSetActive(avatar::avatarInst_s* prop, int32_t tag, uint32_t active);
void entityAvatarPinataProp_meSetTurnOnOffButton(avatar::avatarInst_s* prop, uint32_t on);
int32_t meIsWeatherControllerProp(void* context, avatar::avatarInst_s* prop);
void meSwitchOffAllOtherWeatherControllers(app::appScene_s* scene, avatar::avatarInst_s* prop);
void entityAvatarPinataProp_meAlterGlobalEffects(avatar::avatarInst_s* prop, const StatsProp* stats, int32_t on);
void entityAvatarPinataProp_meHandleSetOwnerMsg(avatar::avatarInst_s* prop, const StatsProp* stats, obj::objMsg_s* msg);
void entityAvatarPinataPropTurnOn(avatar::avatarInst_s* prop);

// entity_avatar_pinata_prop_lights.cpp
void entityAvatarPinataPropUnlightPavings(avatar::avatarInst_s* prop);
void entityAvatarPinataPropStartLightSweep(avatar::avatarInst_s* prop, int32_t line, float time);
void entityAvatarPinataPropLightLine(avatar::avatarInst_s* prop, int32_t on);
void entityAvatarPinataPropTickLightSweep(avatar::avatarInst_s* prop);

// entity_avatar_pinata_prop_mode.cpp
void entityAvatarPinataPropSetMode(avatar::avatarInst_s* prop, uint32_t mode);
void entityAvatarPinataProp_meInstTick(avatar::avatarInst_s* prop);
void entityAvatarPinataProp_meHandleSceneInsertMsg(avatar::avatarInst_s* prop);

// entity_avatar_pinata_prop_message.cpp
uint32_t entityAvatarPinataProp_meInstMessage(avatar::avatarInst_s* prop, obj::objMsg_s* msg);
void entityAvatarPinataProp_meInstMessageHandleActionExecute(avatar::avatarInst_s* prop, obj::objMsg_s* msg);
void entityAvatarPinataProp_meWishingWellPipFinishedCallback(avatar::avatarInst_s* prop, int32_t kind, uint32_t amount);

// entity_avatar_pinata_prop_netsync.cpp
uint32_t _entityAvatarPinataPropNetSyncGetCreateSize(const obj::objInst_s* inst);
void _entityAvatarPinataPropNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _entityAvatarPinataPropNetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
void entityAvatarPinataPropNetSyncSendMode(avatar::avatarInst_s* prop, uint32_t mode);
void entityAvatarPinataPropNetSyncHandleMode(avatar::avatarInst_s* prop, platform::online::liveMsg_s* msg, uint32_t offset);
void entityAvatarPinataPropNetSyncSendWishingWellMoneyRequest(player::playerInst_s* player, avatar::avatarInst_s* prop, uint32_t amount);
void entityAvatarPinataPropNetSyncHandleWishingWellMoneyRequest(avatar::avatarInst_s* prop, platform::online::liveMsg_s* msg, uint32_t offset);
void entityAvatarPinataPropNetSyncSendMoneyThrownIntoWishingWell(avatar::avatarInst_s* prop, uint32_t amount, uint32_t key);
void entityAvatarPinataPropNetSyncHandleWishingWellMoneyThrown(avatar::avatarInst_s* prop, platform::online::liveMsg_s* msg, uint32_t offset);
obj::objInst_s* _entityAvatarPinataPropNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);

}  // namespace detip::native::entity
