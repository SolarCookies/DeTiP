#pragma once

// cursor, native: what the cursor's files call that has no native version yet. Declared only, with the guest symbol
// each stands for; they get their definitions when their modules go native. Signatures repeat the ones other pending
// headers already have where those match what the original passes.
//
// Fields the original reads inline in structures of modules that are not native (the player and its profile, the pad
// and its force feedback, the ui system, the tutorial's flags, the app's scene stack) are declared as accessors with
// the offset they stand for. The marker's own functions and fields (cursorMarker*) are converted by the marker's agent
// after this one; what the cursor needs of them is declared at the end, to be defined over the marker's native layout.

#include <cstdint>

#include "game/cursor/cursor_types.h"
#include "ml/ml_types.h"

namespace detip::native::garden {

struct gardenMain_s;  // a garden (stage 1 game/garden)

// gardenRegionGetClosestRegionId(garden, pos) (sub_824E80D0): the garden region nearest pos. (As in
// entity_body_pinata_pending.h.)
int32_t gardenRegionGetClosestRegionId(gardenMain_s* garden, const ml::mlVec* pos);

}  // namespace detip::native::garden

namespace detip::native::player {

struct playerInst_s;   // a player (stage 1 game/player)
struct profileInst_s;  // a player's profile

// playerInstGetFromKey(key) (sub_8223C0F8). (As in avatar_pending.h.)
playerInst_s* playerInstGetFromKey(uint32_t key);

// playerMainGetHost() (sub_8252ECD0): the session's host player. (As in entity_avatar_pinata_bag_pending.h.)
playerInst_s* playerMainGetHost();

// The players' box keys (the nine bytes at 0x83DC1F70; the first is 254 while this box's player may sell). Read
// inline.
const int8_t* playerMainGetKeys();

}  // namespace detip::native::player

namespace detip::native::app {

// The app's scene units (appSceneWorkspace_s at 0x83D26F70): five of 504 bytes from +144, a unit's scene at +4 and its
// scene type at +16. Read inline. (As in avatar_pending.h.)
appScene_s* appSceneWorkspaceGetUnitScene(uint32_t unit);
int32_t appSceneWorkspaceGetUnitType(uint32_t unit);

// The scene of the scene workspace's really active unit (+0xC64), the drawn one; null without one. Read inline. (As in
// award_pending.h.)
appScene_s* appSceneGetReallyActiveScene();

// appSceneIsThreadId(scene, id) (sub_821CACD0). (As game/app/app_scene.h declares it.)
bool appSceneIsThreadId(const appScene_s* scene, int32_t id);

}  // namespace detip::native::app

namespace detip::native::live {

// liveUserGroupGetSessionKey(user, sessionKey) (sub_8223EA30): the user's key in the session. (As in asset_pending.h.)
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t sessionKey);

// The local user group (the word at 0x82C4AC70 +4, -1 for none). Read inline.
int32_t liveGetLocalUserGroup();

}  // namespace detip::native::live

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_822395B8): 0xFFFFFFFF when the box key of save's session is a signed in local user,
// else key unchanged. (As in obj_pending.h.)
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

namespace detip::native::pinataobj {

// pinataobjGetInteractionPossible(avatar) (sub_825236F0). (As in entity_avatar_pinata_crate_pending.h.)
uint32_t pinataobjGetInteractionPossible(avatar::avatarInst_s* avatar);

}  // namespace detip::native::pinataobj

namespace detip::native::pinatajuice {

struct pinatajuiceInst_s;

// pinatajuiceGetPickedUp(juice) (sub_82519E50): the avatar that picked the juice up. Native in game/entity/
// entity_strategy (entity_strategy_pinata_animal_controller.cpp); its signature copied here.
avatar::avatarInst_s* pinatajuiceGetPickedUp(pinatajuiceInst_s* juice);

}  // namespace detip::native::pinatajuice

namespace detip::native::support {

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8). (As in
// entity_avatar_pinata_bag_pending.h.)
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

}  // namespace detip::native::support

namespace detip::native::cursor {

// ---------------------------------------------------------------------------------------------------------------------
// The marker (stage 1 cursor_marker.cpp and cursor_marker/): its functions and the fields the cursor reads, for the
// marker's agent to define over its native cursorMarker_s
// ---------------------------------------------------------------------------------------------------------------------

// The marker's fields: its mode (+0), its cursor (+8) and its two wedge avatars, the rings the cursor draws (+36, +40).
// Read inline. (As in entity_avatar_pinata_cursor_pending.h and entity_scenecontrol_pinata_gardenparts_pending.h.)
int32_t cursorMarkerGetMode(const cursorMarker_s* marker);
cursorInst_s* cursorMarkerGetCursor(const cursorMarker_s* marker);
avatar::avatarInst_s* cursorMarkerGetWedge(const cursorMarker_s* marker, uint32_t which);

// The marker's help mode (+968; 3 while it uses the cursor's interact radius, and the trigger a target is asked to sell
// by). Read inline.
int32_t cursorMarkerGetHelpMode(const cursorMarker_s* marker);

// The state the marker keeps round a carry (+340). Read and written inline.
uint32_t* cursorMarkerGetCarryState(cursorMarker_s* marker);

// cursorMarkerGetActiveToken(marker) (sub_822DF958): the wedge avatar the marker holds active. (As in
// entity_avatar_pinata_spade_pending.h.)
avatar::avatarInst_s* cursorMarkerGetActiveToken(cursorMarker_s* marker);

// cursorMarkerGetPickedUp(marker) (sub_822DF9D0): what the marker carries. (As in support_pinata_shop_pending.h.)
avatar::avatarInst_s* cursorMarkerGetPickedUp(cursorMarker_s* marker);

// cursorMarkerSyncTarget(marker, avatar) (sub_822DB940): the marker's target synced to the avatar.
void cursorMarkerSyncTarget(cursorMarker_s* marker, avatar::avatarInst_s* avatar);

// cursorMarkerTargetChange(marker, info, current, refill) (sub_822DB678): whether the marker takes the target change,
// *refill updated.
uint32_t cursorMarkerTargetChange(cursorMarker_s* marker, cursorTargetInfo_s* info, cursorTargetInfo_s* current, uint32_t* refill);

// cursorMarkerRecoil(marker, a, b) (sub_822DDD20). (As in entity_avatar_pinata_crate_pending.h.)
void cursorMarkerRecoil(cursorMarker_s* marker, uint32_t a, uint32_t b);

// cursorMarkerCarry(marker, avatar, a, b, mode) (sub_822DEDC8): the marker carries the avatar. (As in
// entity_scenecontrol_misc_pending.h.)
void cursorMarkerCarry(cursorMarker_s* marker, avatar::avatarInst_s* avatar, uint32_t a, uint32_t b, uint32_t c);

// ---------------------------------------------------------------------------------------------------------------------
// Owned by other modules but named in the cursor's namespace by them
// ---------------------------------------------------------------------------------------------------------------------

// cursorMainGetWorkspace(scene) (sub_821F6840): the scene's cursors. (As in entity_avatar_pinata_crate_pending.h.)
cursorMain_s* cursorMainGetWorkspace(app::appScene_s* scene);

}  // namespace detip::native::cursor
