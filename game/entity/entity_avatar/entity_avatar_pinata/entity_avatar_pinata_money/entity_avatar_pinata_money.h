#pragma once

// entity_avatar_pinata_money, native: the coin's functions with native versions. Each is marked with its guest symbol
// where it is defined. A coin is an avatar::avatarInst_s; its own part is MoneyOf(avatar).

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_money/entity_avatar_pinata_money_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::platform::online {

struct liveMsg_s;  // a received live message

}  // namespace detip::native::platform::online

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

// entity_avatar_pinata_money.cpp
void entityAvatarPinataMoney_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityAvatarPinataMoneyClassFuncGet();
uint32_t entityAvatarPinataMoney_meInstMessage(avatar::avatarInst_s* money, obj::objMsg_s* msg);
void entityAvatarPinataMoney_meCreditMoney(avatar::avatarInst_s* money);
uint32_t entityAvatarPinataMoney_meInstConstruct(avatar::avatarInst_s* money, const obj::objParams_s* params);
void entityAvatarPinataMoneySetMode(avatar::avatarInst_s* coin, uint32_t mode);
void entityAvatarPinataMoney_meInstTick(avatar::avatarInst_s* money);
int32_t entityAvatarPinataMoneyInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* money);
void entityAvatarPinataMoneyInstall();  // native only: the getter put on the native object factory

// entity_avatar_pinata_money_netsync.cpp
uint32_t _entityAvatarPinataMoneyNetSyncGetCreateSize(const obj::objInst_s* inst);
uint32_t _entityAvatarPinataMoneyNetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);
void _entityAvatarPinataMoneyNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _entityAvatarPinataMoneyNetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataMoneyNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);
void entityAvatarPinataMoneyNetSyncSendCollectRequest(cursor::cursorInst_s* cursor, avatar::avatarInst_s* money);
void entityAvatarPinataMoneyNetSyncHandleCollectRequest(avatar::avatarInst_s* money, platform::online::liveMsg_s* msg, uint32_t offset);
void entityAvatarPinataMoneyNetSyncSendCollect(avatar::avatarInst_s* money, uint32_t key);
void entityAvatarPinataMoneyNetSyncHandleCollect(avatar::avatarInst_s* money, platform::online::liveMsg_s* msg, uint32_t offset);

}  // namespace detip::native::entity
