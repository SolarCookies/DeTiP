#pragma once

// cursor_marker_place, native: what cursor_marker_place.cpp calls that has no native version yet. Declared only, with
// the guest symbol each stands for; they get their definitions when their modules go native. Signatures repeat the
// ones other pending headers already have, word for word, where one exists.
//
// Fields the original reads inline in structures of modules that are not native (the crate table's crates) are
// declared as accessors with the offset they stand for.

#include <cstdint>

#include "ml/ml_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::ds {

struct dsList2_s;

}  // namespace detip::native::ds

namespace detip::native::obj {

struct objInst_s;

// objNetSyncPackDOV2Create(avatar, buffer, written) (sub_82250DC0). (As in entity_scenecontrol_pinata_store_pending.h.)
uint32_t objNetSyncPackDOV2Create(objInst_s* inst, uint8_t* buffer, uint32_t* written);

}  // namespace detip::native::obj

namespace detip::native::support {

struct supportPinataCrate_s;  // a crate of the crate table (g_pinataCrateTable)

// The crate table (g_pinataCrateTable, the dsList2_s at 0x83A58FA0). Written inline. (As in app_scene_pending.h.)
ds::dsList2_s* supportPinataCrateGetTable();

// A crate of the crate table by index and its flags (+40). (As in entity_avatar_pinata_slotmachine_pending.h.)
supportPinataCrate_s* supportPinataCrateTableGetCrate(int32_t index);
uint32_t supportPinataCrateGetFlags(const supportPinataCrate_s* crate);

// The id of the crate's sender (the doubleword at +16), which the delivered crate avatar keeps as its fromId. Read
// inline.
uint64_t supportPinataCrateGetFromId(const supportPinataCrate_s* crate);

}  // namespace detip::native::support

namespace detip::native::game {

// gameDigitalObjectsDeliver(crate) (sub_824C8CD0): the crate avatar a crate of the crate table is delivered as.
avatar::avatarInst_s* gameDigitalObjectsDeliver(support::supportPinataCrate_s* crate);

// meGameDigitalObjectsReassessCrateNumbering() (sub_824C9018): the crate table's crates numbered again after one went.
void meGameDigitalObjectsReassessCrateNumbering();

}  // namespace detip::native::game

namespace detip::native::spawn {

// spawn_supportPinataCreateGeneralEx(scene, pos, rot, tag, a, b, scale, scale2)
// (rex_spawn_supportPinataCreateGeneralEx_82575C30): a new pinata, or null. (As in cursor_tool_pending.h.)
avatar::avatarInst_s* spawn_supportPinataCreateGeneralEx(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, int32_t tag, uint32_t a, uint32_t b, float scale, float scale2);

}  // namespace detip::native::spawn

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8) and liveSessionInstIsHosting(session) (sub_821C2158). (As in
// cursor_marker_crate_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);
uint32_t liveSessionInstIsHosting(uint32_t session);

}  // namespace detip::native::live

namespace detip::native::pinataobj {

// pinataobjAffectAStar(avatar, affect) (sub_82523990). (As in cursor_marker_crate_pending.h.)
void pinataobjAffectAStar(avatar::avatarInst_s* avatar, uint32_t affect);

}  // namespace detip::native::pinataobj
