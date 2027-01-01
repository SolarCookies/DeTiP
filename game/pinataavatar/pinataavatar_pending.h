#pragma once

// pinataavatar, native: what the pinata avatar calls that has no native version yet, declared with the guest symbol
// each stands for, and the juice's object function slots it writes that the native juice keeps as unknown bytes.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/obj/obj_types.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "ml/ml_types.h"

namespace detip::native::anim {

struct animPose_s;

}  // namespace detip::native::anim

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;

}  // namespace detip::native::diggablesurface

namespace detip::native::model {

struct modelInst_s;

}  // namespace detip::native::model

namespace detip::native::app {

// The cutscenes allocated (0x83D28CE4) and their flags (0x83D28CE8: 0x80 keeps the avatars running). Read inline. (As
// in pinataactor_pending.h.)
uint32_t appGetAllocatedCutscenes();
uint32_t appGetCutsceneFlags();

}  // namespace detip::native::app

namespace detip::native::avatar {

// The pinatabg's diggable ground (+3712 of the background avatar). Read inline. (As in avatar_pending.h; defined by
// game/pinatabg.)
diggablesurface::diggablesurfaceInst_s* avatarInstGetDiggableSurface(const avatarInst_s* background);

}  // namespace detip::native::avatar

namespace detip::native::gl {

// glModelGetPose(model) (sub_82225890): the pose of the active scene's buffer, its override when set. (As in
// anim_pending.h.)
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::live {

// The live message data buffer let go (inlined by the original). (As in pinataactor_pending.h.)
void meLiveMsgsInstReleaseDataBuffer(void* buffer);

// Native in game/live (live.h), copied here because live.h's types clash with pinataactor_types_pending.h, which the
// support headers bring in: meLiveMsgsInstGetDataBuffer(clear) (sub_8222ED40),
// liveMsgsInstUnpackUsingStaticBufferForEx(src, data, extra, extraBitsPtr, bitOffset) (sub_822308F0) and
// liveSessionInstIsHosting(sessionKey) (sub_821C2158).
void* meLiveMsgsInstGetDataBuffer(uint32_t clear);
void liveMsgsInstUnpackUsingStaticBufferForEx(const uint8_t* src, void* data, uint8_t* extra, uint32_t* extraBitsPtr, uint32_t bitOffset);
uint32_t liveSessionInstIsHosting(uint32_t sessionKey);

}  // namespace detip::native::live

namespace detip::native::pinatajuice {

// The juice's object functions the pinata avatar sets, which the native juice leaves as unknown bytes: whether the
// object can be placed (+0x1A4, a function answering 1, 0x8237ACF8), where it is put down (+0x1A8, mePlaceHere), its
// set XZ call (+0x1B4) and its first insert call (+0x1B8). Written inline. The last two as in pinataactor_pending.h.
using pinatajuiceCanBePlacedFunc = uint32_t (*)(avatar::avatarInst_s* avatar);
using pinatajuiceObjectPlaceHereFunc = uint32_t (*)(avatar::avatarInst_s* avatar, const ml::mlVec* pos);
using pinatajuiceSetXZFunc = void (*)(avatar::avatarInst_s* avatar, const ml::mlVec* xyz, const ml::mlRot_s* pyr);
void pinatajuiceInstSetObjectCanBePlaced(pinatajuiceInst_s* juice, pinatajuiceCanBePlacedFunc function);
void pinatajuiceInstSetObjectPlaceHere(pinatajuiceInst_s* juice, pinatajuiceObjectPlaceHereFunc function);
void pinatajuiceInstSetOnSetXZ(pinatajuiceInst_s* juice, pinatajuiceSetXZFunc function);
void pinatajuiceInstSetOnInsertFirst(pinatajuiceInst_s* juice, pinatajuiceOnInsertFunc function);

}  // namespace detip::native::pinatajuice

namespace detip::native::cursor {

struct cursorMain_s;

}  // namespace detip::native::cursor

namespace detip::native::scene {

struct sceneMainPinataWorkspace_s;

// The pinata workspace's cursors (+0x8E8). Read inline. (As in bif_watermeter_netsync_pending.h.)
cursor::cursorMain_s* scenePinataGetCursorMain(sceneMainPinataWorkspace_s* pinata);

}  // namespace detip::native::scene

namespace detip::native::net {

struct netPackInst_s;

}  // namespace detip::native::net

namespace detip::native::platform::online {

// The header pack of a live message (liveMsgsInst, 0x83D3C9B8), whose first field is the message id. (As in
// action_netsync_pending.h.)
net::netPackInst_s* liveMsgsInstGetHeaderPack();

}  // namespace detip::native::platform::online
