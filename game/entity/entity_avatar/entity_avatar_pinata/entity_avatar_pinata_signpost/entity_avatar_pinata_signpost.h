#pragma once

// entity_avatar_pinata_signpost, native: the signpost's functions (stage 1 entity_avatar_pinata_signpost.cpp), each
// marked with its guest symbol where it is defined. A signpost is an avatar::avatarInst_s; its own part is
// SignpostOf(avatar).
//
// Native only (unmarked): entityAvatarPinataSignpost_meGetSizeNative (the signpost's size; the guest's slot is the
// store's getSize), entityAvatarPinataSignpostGetSlot (the garden's three signposts, 0x83DBDA34, which this module
// fills) and entityAvatarPinataSignpostSetLit (a field the frontend writes).

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_signpost/entity_avatar_pinata_signpost_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::cursor {

struct cursorInst_s;

}  // namespace detip::native::cursor

namespace detip::native::entity {

obj::objFunc_s* entityAvatarPinataSignpostClassFuncGet();
void entityAvatarPinataSignpost_meGetSizeNative(obj::objSizeInfo_s* sizeInfo);
uint32_t entityAvatarPinataSignpost_meInstConstruct(avatar::avatarInst_s* sign, const obj::objParams_s* params, int32_t switchable);
void entityAvatarPinataSignpost_meInstTick(avatar::avatarInst_s* sign);
void entityAvatarPinataSignpost_meSwitchGardenScene(avatar::avatarInst_s* signpost);
void entityAvatarPinataSignpostOpenSubGardenBorder(int32_t threadId, const uint8_t* aid, uint32_t scene);
void entityAvatarPinataSignpost_meInstDestruct(avatar::avatarInst_s* sign);
uint32_t entityAvatarPinataSignpost_meInstMessage(avatar::avatarInst_s* sign, obj::objMsg_s* msg);
void entityAvatarPinataSignpostShowTexture(avatar::avatarInst_s* sign, void* texture);
void entityAvatarPinataSignpostShowOwnTexture(avatar::avatarInst_s* signpost);
void entityAvatarPinataSignpostShowAssetTexture(avatar::avatarInst_s* signpost, const char* aid);
void entityAvatarPinataSignpostReleaseTexture(avatar::avatarInst_s* sign, const void* texture);
uint32_t entityAvatarPinataSignpostHandleActionPreExecute(avatar::avatarInst_s* sign, obj::objMsg_s* msg, cursor::cursorInst_s* cursor);

// The garden's three signposts (0x83DBDA34): slot 0 the way into the trap garden of service 10, slot 1 into that of
// service 11, slot 2 the way out of a sub garden. (support_pinata_service_pending.h reads them.)
avatar::avatarInst_s* entityAvatarPinataSignpostGetSlot(uint32_t slot);

// A signpost lit: its juice's display shown (+664 of the juice). (entity_scenecontrol_pinata_frontend_pending.h.)
void entityAvatarPinataSignpostSetLit(avatar::avatarInst_s* signpost);

}  // namespace detip::native::entity
