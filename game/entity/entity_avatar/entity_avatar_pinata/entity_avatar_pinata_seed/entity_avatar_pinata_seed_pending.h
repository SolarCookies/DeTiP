#pragma once

// entity_avatar_pinata_seed, native: what the seed's scene side files call that has no native version yet, or whose
// native header cannot sit beside the scene's headers. Declared only, with the guest symbol each stands for. The pinata
// avatar's functions, the juice's calls and the live session tests come from entity_avatar_pinata_produce_common.h; the
// net sync files use entity_avatar_pinata_seed_net.h.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/game_event/game_event_netsync.h"
#include "game/obj/obj_types.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_avatar_types.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::cursor {

struct cursorInst_s;    // a player's cursor (stage 1 game/cursor)
struct cursorMarker_s;  // a cursor's marker

// cursorMainGetCursorCarryingAvatar(avatar) (sub_822CC720): the cursor carrying the avatar, null for none. (As in
// entity_avatar_pinata_houseblock_pending.h.) A cursor's marker (+224). Read inline. (As in
// entity_avatar_pinata_crate_pending.h.) cursorMarkerRecoil(marker, a, b) (sub_822DDD20). (As in
// entity_avatar_pinata_crate_pending.h.)
cursorInst_s* cursorMainGetCursorCarryingAvatar(avatar::avatarInst_s* avatar);
cursorMarker_s* cursorInstGetMarker(const cursorInst_s* cursor);
void cursorMarkerRecoil(cursorMarker_s* marker, uint32_t a, uint32_t b);

}  // namespace detip::native::cursor

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08): the avatar's world position. (As in
// game/avatar/avatar_pending.h.) The avatar's resident flag: the byte at +1120 of the block whose address is at +2416,
// null when it has none. Read inline. (As in game/avatar/avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);
const uint8_t* avatarInstGetResidentFlag(const avatarInst_s* avatar);

}  // namespace detip::native::avatar

namespace detip::native::db {

struct dbModel_s;

// A model asset's extent's bounding sphere radius (the block at the model's +16, its extent at +28, the radius at +16
// of that), null when the model has no extent. Read inline. (game/avatar/avatar_pending.h has the extent as
// dbModelGetExtent.)
const float* dbModelGetExtentBoundingSphereRadius(const dbModel_s* model);

}  // namespace detip::native::db

namespace detip::native::game {

// gameIdPatchupCancelTask(task) (sub_82221C28): a patch up task dropped. (As in bif_pending.h.)
// gameEventSendCharacterFromTable(character, line, avatar, allsObj, subject, c) (sub_824CB440) and
// gameEventNetSyncSendCharacterEvent(player, character, line, avatar, allsObj, subject) (sub_824C9B38). (As in
// entity_avatar_pinata_egg_pending.h; entity_avatar_pinata_crate_pending.h has the second with a word fourth.)
void gameIdPatchupCancelTask(gameIdPatchupTask_s* task);
uint32_t gameEventSendCharacterFromTable(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, avatar::avatarInst_s* subject, uint32_t c);

}  // namespace detip::native::game

namespace detip::native::garden {

struct gardenMain_s;

// The garden's played seconds (+19964). (As in generator2_pending.h.) SpaceCheck2(kind) (sub_824DD508): nonzero when
// the garden has no room for the kind. (As in bif_pending.h.) The garden's half size in world units (+8). (As in
// diggablesurface_pending.h.)
float gardenMainGetPlayedSeconds(const gardenMain_s* garden);
int32_t SpaceCheck2(uint32_t kind);
int32_t gardenMainGetHalfSize(const gardenMain_s* garden);

// gardenBudgetGetIsTagAvailable(tag, tagClass) (sub_824DC2B8) and gardenBudgetGetIsTagAvailableEx(tag, limitTag)
// (rex_gardenBudgetGetIsTagAvailable_824DC840). (As in entity_avatar_pinata_bag_pending.h.) gardenPavingIsPavingPresentAtPos
// (garden, pos) (sub_824E3C70): the paving at the position, null for none. (As in entity_avatar_pinata_egg_pending.h.)
int32_t gardenBudgetGetIsTagAvailable(int32_t tag, int32_t tagClass);
int32_t gardenBudgetGetIsTagAvailableEx(int32_t tag, int32_t* limitTag);
avatar::avatarInst_s* gardenPavingIsPavingPresentAtPos(gardenMain_s* garden, const ml::mlVec* pos);

}  // namespace detip::native::garden

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340) and sprintf_s(buffer, size, format, ...) (sub_82ADE598): the guest
// CRT's. (As in game/avatar/avatar_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);

}  // namespace detip::native::libcmt

namespace detip::native::live {

// liveSessionInstIsUserLocal(session, key) (sub_821C2210). (As in entity_avatar_pinata_bifplant_pending.h.)
uint32_t liveSessionInstIsUserLocal(uint32_t session, uint32_t key);

}  // namespace detip::native::live

namespace detip::native::spawn {

// spawn_plant(seed) (sub_8235DE98, not decompiled in stage 1): the plant of the seed's stats grown where it lies;
// nonzero when it was.
int32_t spawn_plant(avatar::avatarInst_s* seed);

}  // namespace detip::native::spawn

namespace detip::native::support {

// The pinata messages and support calls the seed makes, native in support_pinata_msg.h, which cannot sit beside the
// support avatar headers: supportPinataObjIsDecoy(object) (sub_8258D258), supportPinataMsg_Send_SetHealth(target,
// health, a, b) (sub_82588798), supportPinataMsg_Send_Die(target, cause, delay) (sub_82587BF0),
// supportPinataTagClassify(tag) (sub_825A0818) and supportPinataSurfaceGetDiggableSurfaceTypeAtPosition(scene, pos,
// excludedType) (sub_825A0290).
uint32_t supportPinataObjIsDecoy(avatar::avatarInst_s* object);
uint32_t supportPinataMsg_Send_SetHealth(avatar::avatarInst_s* target, float health, uint32_t a, uint32_t b);
uint32_t supportPinataMsg_Send_Die(avatar::avatarInst_s* target, uint32_t cause, float delay);
int32_t supportPinataTagClassify(int32_t tag);
uint32_t supportPinataSurfaceGetDiggableSurfaceTypeAtPosition(app::appScene_s* scene, const ml::mlVec* pos, uint32_t excludedType);

// supportSceneIsThisASubGardenScene(scene) (sub_8228D0F0). (As in diggablesurface_pending.h.)
int32_t supportSceneIsThisASubGardenScene(const app::appScene_s* scene);

}  // namespace detip::native::support
