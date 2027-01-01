#pragma once

// entity_avatar_pinata_paving, native: the paving slab's functions (stage 1 entity_avatar_pinata_paving.cpp), each
// marked with its guest symbol where it is defined. A slab is an avatar::avatarInst_s; its own part is PavingOf(avatar).
// Its net sync functions live in entity_avatar_pinata_paving/entity_avatar_pinata_paving_netsync.cpp, the rest in
// entity_avatar_pinata_paving.cpp.
//
// Native only (unmarked): entityAvatarPinataPavingNetSyncHandleColour (the live colour message the message handler
// takes, unpacked with the net code), entityAvatarPinataPaving_meGetSizeNative (the slab's size; the guest's slot is
// the camera target's getSize) and the accessors other modules read the slab's fields through.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_paving/entity_avatar_pinata_paving_types.h"
#include "game/obj/obj_types.h"
#include "ml/ml_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::platform::online {

struct liveMsg_s;

}  // namespace detip::native::platform::online

namespace detip::native::entity {

// entity_avatar_pinata_paving.cpp
void meOnImpact_4(avatar::avatarInst_s* avatar, avatar::avatarInst_s* other, const ml::mlVec* pos, const ml::mlVec* dir, uint32_t b, uint32_t force, uint32_t threshold);
obj::objFunc_s* entityAvatarPinataPavingClassFuncGet();
void entityAvatarPinataPaving_meGetSizeNative(obj::objSizeInfo_s* sizeInfo);
uint32_t entityAvatarPinataPaving_meInstConstruct(avatar::avatarInst_s* paving, const obj::objParams_s* params, int32_t fromStream);
void entityAvatarPinataPaving_meInstTick(avatar::avatarInst_s* paving);
uint32_t entityAvatarPinataPaving_meGetMovePosRot(avatar::avatarInst_s* paving, const ml::mlVec* pos, ml::mlVec* outPos, const ml::mlRot_s* rot, ml::mlRot_s* outRot, uint32_t keep);
uint32_t entityAvatarPinataPaving_meEntityAvatarPinataPavingShouldRunInsertFunctionality(const avatar::avatarInst_s* paving);
void entityAvatarPinataPaving_meEntityAvatarPinataPavingRunInsertFunctionality(avatar::avatarInst_s* paving);
void entityAvatarPinataPavingNextColour(avatar::avatarInst_s* paving);
int32_t entityAvatarPinataPavingInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* paving);
uint32_t entityAvatarPinataPaving_meGetCanPlaceHere(avatar::avatarInst_s* paving, const ml::mlVec* pos);
void entityAvatarPinataPavingSetLit(avatar::avatarInst_s* slab, uint32_t lit, uint32_t a);
uint32_t entityAvatarPinataPaving_meInstMessage(avatar::avatarInst_s* paving, obj::objMsg_s* msg);

// The slab's fields and constant data other modules read (entity_body_pinata, entity_body_pinata_animal).
uint32_t* entityAvatarPinataPavingGetLitCount(avatar::avatarInst_s* slab);
uint32_t entityAvatarPinataPavingGetLitCount(const avatar::avatarInst_s* paving);
uint32_t entityAvatarPinataPavingGetColourIndex(const avatar::avatarInst_s* slab);
uint32_t entityAvatarPinataPavingGetLights(const avatar::avatarInst_s* slab);
uint32_t entityAvatarPinataPavingGetDiscoColour(uint32_t index);

// entity_avatar_pinata_paving/entity_avatar_pinata_paving_netsync.cpp
void entityAvatarPinataPavingNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void entityAvatarPinataPavingNetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* entityAvatarPinataPavingNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);
void entityAvatarPinataPavingNetSyncSendColour(avatar::avatarInst_s* paving);
uint32_t entityAvatarPinataPavingNetSyncHandleColour(avatar::avatarInst_s* paving, platform::online::liveMsg_s* msg, uint32_t offset);

}  // namespace detip::native::entity
