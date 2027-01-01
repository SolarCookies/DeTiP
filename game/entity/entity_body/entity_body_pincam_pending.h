#pragma once

// entity body pincam, native: what the native pincam body files call that has no native version yet. Declared only,
// with the guest symbol each stands for; they get their definitions when their modules go native.
//
// Fields the original reads inline from structures with no native layout yet (the cursor, its camera and marker) are
// declared as accessors with the offset the original uses. Declarations other pending headers already have are
// repeated here word for word.

#include <cstdint>

#include "game/entity/entity_pincam_types.h"
#include "ml/ml_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

// avatarPosGet(avatar, pos) (sub_821EBC08). (Also in other pending headers.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::scene {

struct sceneObjHitWorkspace_s;

// sceneObjHitUnlock(hits), inlined: the workspace's result list emptied (+268: its +8 cleared, its +12 its +4) and its
// owner's lock word for its slot (+0, +264, the owner's +664 words) cleared. (Also in avatar_pending.h.)
void sceneObjHitUnlock(sceneObjHitWorkspace_s* hits);

}  // namespace detip::native::scene

namespace detip::native::support {

// The object type of a tag class: the word for tagClass in the guest table at 0x820D36F0, 1 for an actor. (Also in
// pinataactor_pending.h and pinatajuice_pending.h.)
int32_t supportPinataTagClassObjType(uint32_t tagClass);

}  // namespace detip::native::support

namespace detip::native::app {

// Me_24.ticks (0x82C34528): the game's tick count. Read inline. (Also in avatar_pending.h.)
uint32_t appGetTickCount();

}  // namespace detip::native::app

namespace detip::native::cursor {

struct cursorInst_s;    // a player's cursor (stage 1 game/cursor)
struct cursorMarker_s;  // a cursor's marker
struct cursorTargetInfo_s;  // what a cursor targets

// A cursor's marker (+224) and whether it is driven remotely (+1280), the flag the line of sight reads as the cursor
// owning one of its own; its position (+3924). Read inline. (Also in scene_pinata_saving_pending.h.)
cursorMarker_s* cursorInstGetMarker(const cursorInst_s* cursor);
int32_t cursorInstGetRemote(const cursorInst_s* cursor);
const ml::mlVec* cursorInstGetPosition(const cursorInst_s* cursor);

// A cursor's reach (+4148): how far round it the marker reaches. Read inline.
float cursorInstGetReach(const cursorInst_s* cursor);

// A cursor's active word (+108) and its target info (+220). Read inline. (Also in pinataactor_accessory_pending.h.)
int32_t cursorInstGetActive(const cursorInst_s* cursor);
cursorTargetInfo_s* cursorInstGetTargetInfo(cursorInst_s* cursor);

// The avatar a cursor's target info holds (+12). Read inline.
avatar::avatarInst_s* cursorTargetInfoGetAvatar(const cursorTargetInfo_s* target);

// A marker's two players' cursors (+36 and +40). Read inline.
cursorInst_s* cursorMarkerGetFirstCursor(const cursorMarker_s* marker);
cursorInst_s* cursorMarkerGetSecondCursor(const cursorMarker_s* marker);

// A cursor camera's cursor (+4). Read inline.
cursorInst_s* cursorCameraGetCursor(const cursorCamera_s* camera);

}  // namespace detip::native::cursor

namespace detip::native::entity {

// entityBodyPincamInstUpdateCamPosRot(body) (sub_8238E2E0): the virtual camera placed and turned as the pincam's
// avatar. Stage 1 has no decompiled version.
void entityBodyPincamInstUpdateCamPosRot(entityBodyPincamInst_s* body);

}  // namespace detip::native::entity
