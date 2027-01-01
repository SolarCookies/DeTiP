#pragma once

// entity_avatar_pinata_spade, native: the player's spade, its functions by the file they are defined in. Each is marked
// with its guest symbol where it is defined. A spade is an avatar::avatarInst_s; its own part is SpadeOf(avatar).

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spade/entity_avatar_pinata_spade_types.h"
#include "game/obj/obj_types.h"
#include "ml/ml_types.h"

namespace detip::native::scene {

struct scenePartitionInst_s;

}  // namespace detip::native::scene

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

// entity_avatar_pinata_spade_class.cpp
void entityAvatarPinataSpade_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityAvatarPinataSpadeClassFuncGet();

// The spade's cursor (+3920) and pond hole (+3844), which the support module's action queue reads (native only,
// unmarked; declared there as well, in support_pinata_animal_pending.h).
cursor::cursorInst_s* entityAvatarPinataSpadeGetCursor(avatar::avatarInst_s* spade);
float* entityAvatarPinataSpadeGetPondHole(avatar::avatarInst_s* spade);

// entity_avatar_pinata_spade_inst.cpp
uint32_t entityAvatarPinataSpade_meInstConstruct(avatar::avatarInst_s* spade, const obj::objParams_s* params, int32_t fromStream);
void entityAvatarPinataSpade_meInstDestruct(avatar::avatarInst_s* spade);
void entityAvatarPinataSpadeSetHead(avatar::avatarInst_s* spade, int32_t index);
void entityAvatarPinataSpadeSetHandle(avatar::avatarInst_s* spade, int32_t index);
void entityAvatarPinataSpadeSetExtra(avatar::avatarInst_s* spade, int32_t index);
void entityAvatarPinataSpadeShowParts(avatar::avatarInst_s* spade, uint32_t show);
int32_t entityAvatarPinataSpadeInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* spade);

// entity_avatar_pinata_spade_netsync.cpp
void _entityAvatarPinataSpadeNetSyncPackUpdate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _entityAvatarPinataSpadeNetSyncUnpackUpdate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
uint32_t _entityAvatarPinataSpadeNetSyncGetSizeInBitsUpdate(const obj::objInst_s* inst);
uint32_t _entityAvatarPinataSpadeNetSyncGetUpdateDataSize(const obj::objNetSyncCreateParams_s* params);
obj::objInst_s* _entityAvatarPinataSpadeNetSyncUpdateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);

// entity_avatar_pinata_spade_interface.cpp
void entityAvatarPinataSpade_meUpdateInterfaceAction(avatar::avatarInst_s* spade, uint32_t slot, uint32_t ability, uint32_t state);
void entityAvatarPinataSpade_meUpdateInterfaceToSuitNewTarget(avatar::avatarInst_s* spade);
uint32_t entityAvatarPinataSpade_meGetCanChangeSpadeHitAbility(avatar::avatarInst_s* spade);
void entityAvatarPinataSpade_meSetSpadeHitTapAbility(avatar::avatarInst_s* spade, uint32_t hit, uint32_t tap);
void entityAvatarPinataSpade_meSetSpadeInterface(avatar::avatarInst_s* spade, int32_t id, uint32_t force);
void entityAvatarPinataSpade_meDoNewTargetContextSwitch(avatar::avatarInst_s* spade, avatar::avatarInst_s* target, const ml::mlVec* pos);
uint32_t entityAvatarPinataSpade_meGetTargetInterfaceId(avatar::avatarInst_s* spade, const ml::mlVec* pos, avatar::avatarInst_s* target);

// entity_avatar_pinata_spade_abilities.cpp
uint32_t entityAvatarPinataSpade_meGetIsPositionLocked(avatar::avatarInst_s* spade, uint32_t moving);
uint32_t entityAvatarPinataSpadeGetIsBusy(avatar::avatarInst_s* spade);
void entityAvatarPinataSpadeNotifySurfaceChange(avatar::avatarInst_s* spade);
uint32_t meIsAvatarGardenSurface(avatar::avatarInst_s* spade);
void entityAvatarPinataSpadeStopUsing(avatar::avatarInst_s* spade, uint32_t stop);
uint32_t entityAvatarPinataSpade_meCanSpadeHitTap(avatar::avatarInst_s* spade, uint32_t update, uint32_t unlocked);
uint32_t entityAvatarPinataSpade_meCanSpadeDigFillSeedHoles(avatar::avatarInst_s* spade, uint32_t update, uint32_t unlocked);
uint32_t entityAvatarPinataSpade_meCanSpadeDigFillPondHoles(avatar::avatarInst_s* spade, uint32_t update, uint32_t unlocked);
void entityAvatarPinataSpadeUpdateAbilities(avatar::avatarInst_s* spade, uint32_t stopWhenEmpty);
void entityAvatarPinataSpade_meSetAbilitiesEnabled(avatar::avatarInst_s* spade, uint32_t force);

// entity_avatar_pinata_spade_action.cpp
void _entityAvatarPinataSpadeSendHit(avatar::avatarInst_s* spade, uint32_t force);
void _entityAvatarPinataSpadeSendTap(avatar::avatarInst_s* spade, uint32_t force, uint32_t send);
void _entityAvatarPinataSpadeWhackSurface(avatar::avatarInst_s* spade, const ml::mlVec* sphere);
void entityAvatarPinataSpade_meScytheGrass(avatar::avatarInst_s* spade, const ml::mlVec* pos);
void _entityAvatarPinataSpadeFillHole(avatar::avatarInst_s* spade, uint32_t kind, const ml::mlVec* sphere);
void _entityAvatarPinataSpadeDigHole(avatar::avatarInst_s* spade, uint32_t kind, const ml::mlVec* pos);
uint32_t entityAvatarPinataSpade_meIsAnotherSeedHoleAroundHere(cursor::cursorInst_s* cursor, const ml::mlVec* pos);

// entity_avatar_pinata_spade_blade.cpp
void entityAvatarPinataSpadeInitBlade(avatar::avatarInst_s* spade);
uint32_t entityAvatarPinataSpadeUpdateBlade(avatar::avatarInst_s* spade, float fill, uint32_t force);
uint32_t entityAvatarPinataSpadeGetBladeProperties(avatar::avatarInst_s* spade, cursor::cursorAppearance_s* out);

// entity_avatar_pinata_spade_target.cpp
uint32_t entityAvatarPinataSpadeSetTarget(avatar::avatarInst_s* spade, avatar::avatarInst_s* target, const ml::mlVec* pos);
void entityAvatarPinataSpadeSetTargetPosEx(avatar::avatarInst_s* spade, const ml::mlVec* pos, uint32_t force);
void entityAvatarPinataSpadeFindTarget(avatar::avatarInst_s* spade);
int32_t entityAvatarPinataSpadeConsiderTarget(scene::scenePartitionInst_s* entry, void* search);

// entity_avatar_pinata_spade_mode.cpp
void entityAvatarPinataSpade_meSetMode(avatar::avatarInst_s* spade, uint32_t mode);

// GetTickCount when the spade's multi hit started (the guest word at 0x83E9A20C, which meSetMode writes). Native only,
// unmarked.
uint32_t entityAvatarPinataSpadeGetMultiStartTick();

// entity_avatar_pinata_spade_tick.cpp
void entityAvatarPinataSpade_meInstTick(avatar::avatarInst_s* spade);

// entity_avatar_pinata_spade_message.cpp
uint32_t entityAvatarPinataSpade_meInstMessage(avatar::avatarInst_s* spade, obj::objMsg_s* msg);

}  // namespace detip::native::entity
