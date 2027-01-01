#pragma once

// entity_avatar_pinata_packet, native: what the packet's file calls that has no native version yet. Declared only,
// with the guest symbol each stands for; they get their definitions when their modules go native. Declarations other
// pending headers already have are repeated word for word; entity_avatar_pending.h is not included, since
// game/avatar/avatar_pending.h (which it brings in) clashes with the native support_pinata_msg.h and scene_types.h the
// packet uses.
//
// Fields the original reads inline from structures of modules that are not native (the cursor and its tool, a live
// timer) are declared as accessors with the offset they stand for.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/obj/obj_types.h"
#include "ml/ml_types.h"
#include "platform/platform_win32.h"

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;  // the garden's diggable ground (game/diggablesurface)

}  // namespace detip::native::diggablesurface

namespace detip::native::garden {

struct gardenMain_s;  // the garden (stage 1 game/garden)

}  // namespace detip::native::garden

namespace detip::native::scene {

struct sceneObjDrawParams_s;  // what an object is drawn with

}  // namespace detip::native::scene

namespace detip::native::cursor {

struct cursorInst_s;    // a player's cursor (stage 1 game/cursor), an avatar
struct cursorTarget_s;  // a cursor's target info (+220 of a cursor), whose tool list the packet joins
struct cursorTool_s;    // the tool a cursor holds (+4040 of a cursor)

// cursorNetSyncSendToolAction(cursor, action, target, pos, data, a, b) (sub_822E2F28): a tool action sent to the host.
// (As in entity_avatar_pinata_fertiliser_pending.h.)
void cursorNetSyncSendToolAction(cursorInst_s* cursor, int32_t action, avatar::avatarInst_s* target, const ml::mlVec* pos, const void* data, uint32_t a, uint32_t b);

// cursorTargetToolListAddAvatar(target, avatar) (sub_822E6EA8): the avatar joins the target info's tool list. (As in
// entity_avatar_pinata_trickstick_pending.h.)
void cursorTargetToolListAddAvatar(cursorTarget_s* target, avatar::avatarInst_s* avatar);

// cursorInstGetPos(cursor): the cursor's position (+3924). (As in entity_scenecontrol_pinata_gardenparts_pending.h.)
ml::mlVec* cursorInstGetPos(cursorInst_s* cursor);

// A cursor's session key (the byte at +172). (As in entity_body_pinata_animal_pending.h.)
uint8_t cursorInstGetSessionKey(const cursorInst_s* cursor);

// A cursor's target info (+220). (As in entity_scenecontrol_misc_pending.h.)
cursorTarget_s* cursorInstGetTarget(const cursorInst_s* cursor);

// A cursor's tool (+4040), the tool's cursor (its +0) and the avatar it holds (its +60). Read inline. (As in
// entity_avatar_pinata_trickstick_pending.h.)
cursorTool_s* cursorInstGetTool(const cursorInst_s* cursor);
cursorInst_s* cursorToolGetCursor(const cursorTool_s* tool);
avatar::avatarInst_s* cursorToolGetAvatar(const cursorTool_s* tool);

}  // namespace detip::native::cursor

namespace detip::native::garden {

// The garden object the garden's link at +1644 holds (an avatar of kind 23 whose +3712 is the diggable surface): the
// garden's diggable surface, null when the link is not the garden. Read inline. (As in
// entity_avatar_pinata_bifplant_pending.h.)
diggablesurface::diggablesurfaceInst_s* gardenMainGetLinkedDiggableSurface(const gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::libcmt {

// sprintf_s(buffer, size, format, ...) (sub_82ADE598). (As in avatar_pending.h.)
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);

}  // namespace detip::native::libcmt

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session. (As in
// avatar_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);

// liveSessionInstIsUserLocal(session, key) (sub_821C2210). (As in entity_avatar_pinata_bifplant_pending.h.)
uint32_t liveSessionInstIsUserLocal(uint32_t session, uint32_t key);

// The live messages' interval scale (the float at 0x82C4ABFC the live session code keeps), which the packet's pour
// interval is scaled by. Read inline.
float liveGetIntervalScale();

}  // namespace detip::native::live

namespace detip::native::ml {

// mlNetVecIsNear(a, b, scene) (mlNetVecIsNear_822481E0): nonzero when the two positions pack to the same net sync
// position in the scene. (As in avatar_pending.h.)
int32_t mlNetVecIsNear(const mlVec* a, const mlVec* b, const app::appScene_s* scene);

}  // namespace detip::native::ml

namespace detip::native::pinataavatar {

// pinataavatarClassFuncInit(funcs) (sub_82511E18), _pinataavatarMessageHandler(avatar, msg) (sub_82513A08),
// pinataavatarInstTick(avatar) (sub_82516080) and pinataavatarInstDraw(avatar, params) (sub_825131B0). (As in
// entity_avatar_pending.h.)
void pinataavatarClassFuncInit(pinataavatarFunc_s* funcs);
uint32_t _pinataavatarMessageHandler(avatar::avatarInst_s* avatar, obj::objMsg_s* msg);
void pinataavatarInstTick(avatar::avatarInst_s* avatar);
int32_t pinataavatarInstDraw(avatar::avatarInst_s* avatar, const scene::sceneObjDrawParams_s* params);

}  // namespace detip::native::pinataavatar

