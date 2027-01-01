#pragma once

// entity scenecontrol pinata garden parts, native: what the sub garden, script, status bar (and the store's net sync
// that lives in its file), achievements, garden feature and weather controller files call that has no native version
// yet, beyond entity_scenecontrol_pending.h. Declared only, with the guest symbol each stands for; they get their
// definitions when their modules go native.
//
// Fields the original reads inline from structures with no native layout yet (the cursor and its marker, the traps,
// the garden, the pinata script, the players, the live session, the net packers, the scene's lighting) are declared
// as accessors with the offset or address the original uses. Declarations other pending headers already have are
// repeated word for word. Native functions whose own headers clash with the avatar types (scene_types.h and the
// headers that include it) are declared here again, as they are defined.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/fs/fs_types.h"
#include "game/garden/garden_feature_types.h"
#include "game/obj/obj_types.h"
#include "game/pinataobj/pinataobj.h"
#include "game/pinatascript/pinatascript_types.h"
#include "game/player/player.h"
#include "game/scene/scene_fwd.h"
#include "game/support/support_pinata_msg.h"
#include "ml/ml_types.h"
#include "platform/platform_online_types.h"
#include "platform/platform_win32.h"

namespace detip::native::astar {

struct aStarData_s;      // an A* graph (game/astar)
struct aStarNodeList_s;  // a list of A* nodes and its graph (game/astar)

}  // namespace detip::native::astar

namespace detip::native::cursor {

struct cursorInst_s;       // a player's cursor (stage 1 game/cursor)
struct cursorMarker_s;     // a cursor's marker, the token the cursor carries (the cursor's +224)
struct cursorAStarData_s;  // a cursor's A* data (the cursor's +4040)

// The two wedge appearances cursorCookieCutterFillAppearance fills, 44 bytes each on the guest (the original keeps
// them in its frame and hands the second at +44).
struct cursorCookieCutterAppearance_s {
  uint8_t bytes[44];
};

}  // namespace detip::native::cursor

namespace detip::native::live {

struct liveMsg_s;             // a received live message (stage 1 game/live)
struct liveSessionInst_s;     // a live session
struct liveMsgAddress_s;      // a machine's address
struct liveSessionGroup_s;    // a session's group (its +116)
struct liveSessionGroup_s;     // a session's member group
struct liveNetworkAddress_s;   // a network address

}  // namespace detip::native::live

namespace detip::native::net {

struct netPackInst_s;  // a net pack: how a message's fields are packed into bits (stage 1 game/net)

}  // namespace detip::native::net

namespace detip::native::ui {

struct uiScene_s;  // the ui system's XUI scene

}  // namespace detip::native::ui

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataStoreInst_s;  // the store scene controller (entity_scenecontrol_pinata_store)

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::support {

struct supportPinataTagGroup_Unit_s;  // an opened tag group asset (stage 1 game/support)

}  // namespace detip::native::support

// The garden feature structures the feature controller reads (gardenFeatureInst_s and the asset's records) are in
// game/garden/garden_feature_types.h.

namespace detip::native::pinata {

struct pinataClockState_s;  // the game clock's state (stage 1 game/pinata)

}  // namespace detip::native::pinata

namespace detip::native::scene {

struct sceneLightWorkspace_s;  // the scene's lighting (game/scene)

}  // namespace detip::native::scene

namespace detip::native::weather {

struct weatherObject_s;  // a scene's weather (game/weather)

}  // namespace detip::native::weather

namespace detip::native::cutscene {

struct cutsceneStackNode_s;  // a playing cutscene (stage 1 game/cutscene)

}  // namespace detip::native::cutscene

namespace detip::native::garden {

struct gardenMain_s;  // the pinata garden (stage 1 game/garden)

}  // namespace detip::native::garden

namespace detip::native::player {

struct playerInst_s;  // a player (stage 1 game/player)

}  // namespace detip::native::player

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::traps {

struct trapsManagerTrap_s;  // a trap of the traps manager's list (84 bytes on the guest)

}  // namespace detip::native::traps

namespace detip::native::app {

// The scene's +212: its A* workspace, whose first word is its graph. Read inline. (As in imap_pending.h.)
astar::aStarData_s* appSceneGetAStarData(const appScene_s* scene);

// The scene's lighting (+0x1E8), defined in scene_access.cpp. (As in avatar_pending.h.)
scene::sceneLightWorkspace_s* appSceneGetLight(appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::cursor {

// cursorInst_s fields the sub garden reads and writes inline: its marker (+224), its position (+3924), its user (the
// signed byte at +5016), its box (the byte at +172), its key (+3848), its camera (+3856), its turbo scale (+4032) and
// turbo mode (+4036), its A* data (+4040, whose +4 is nonzero once it changed), its sub garden mark and the count of
// marks (+3800, +3832), and the word at +108, nonzero once the cursor is up.
cursorMarker_s* cursorInstGetMarker(const cursorInst_s* cursor);
ml::mlVec* cursorInstGetPos(cursorInst_s* cursor);
int8_t cursorInstGetUser(const cursorInst_s* cursor);
uint8_t cursorInstGetBox(const cursorInst_s* cursor);
uint32_t* cursorInstKey(cursorInst_s* cursor);
uint32_t* cursorInstCamera(cursorInst_s* cursor);
float cursorInstGetTurboScale(const cursorInst_s* cursor);
uint32_t* cursorInstTurbo(cursorInst_s* cursor);
const cursorAStarData_s* cursorInstGetAStarData(const cursorInst_s* cursor);
uint32_t cursorAStarDataGetChanged(const cursorAStarData_s* data);
uint32_t* cursorInstSubGardenMarked(cursorInst_s* cursor);
uint32_t* cursorInstSubGardenMarkCount(cursorInst_s* cursor);
player::playerInst_s* cursorInstGetPlayer(const cursorInst_s* cursor);  // +0x6C, null until the cursor has its player

// cursorMarker_s fields read inline: its cursor (+8) and its two wedges (+36, +40).
cursorInst_s* cursorMarkerGetCursor(const cursorMarker_s* marker);
avatar::avatarInst_s* cursorMarkerGetWedge(const cursorMarker_s* marker, uint32_t which);

// cursorMarkerGetActiveToken(marker) (sub_822DF958): the avatar the marker holds.
avatar::avatarInst_s* cursorMarkerGetActiveToken(cursorMarker_s* marker);

// cursorMarkerSetWaitingForLiveReply(marker, waiting, a) (sub_822E05D0), cursorMarkerRecoil(marker, a, b)
// (sub_822DDD20) and cursorMarkerDrop(marker, a) (sub_822DF000).
void cursorMarkerSetWaitingForLiveReply(cursorMarker_s* marker, uint32_t waiting, uint32_t a);
void cursorMarkerRecoil(cursorMarker_s* marker, uint32_t a, uint32_t b);
void cursorMarkerDrop(cursorMarker_s* marker, uint32_t release);

// cursorInstCreateForJoiningPlayer(scene, user, box, key, kind, part, b, c, d, e) (sub_822C3CD8, name proposed by
// stage 1): a couch cursor spawned.
cursorInst_s* cursorInstCreateForJoiningPlayer(app::appScene_s* scene, uint8_t user, uint8_t box, uint32_t key, uint32_t kind, uint32_t part, uint32_t b, uint32_t c, uint32_t d, uint32_t e);

// cursorCookieCutterFillAppearance(cursor, appearance) (sub_822C5010): the two wedge appearances of the cursor's key.
void cursorCookieCutterFillAppearance(cursorInst_s* cursor, cursorCookieCutterAppearance_s* appearance);

// cursorInstSetPosAndRot(cursor, pos, rot, a) (sub_822C9F98).
void cursorInstSetPosAndRot(cursorInst_s* cursor, const ml::mlVec* pos, const ml::mlRot_s* rot, uint32_t a);

// cursorCookieCutterRemoveSceneCursor(scene, a) (sub_822C3F80).
void cursorCookieCutterRemoveSceneCursor(app::appScene_s* scene);

// cursorAreaRasterizeAndApplyAction(area, scene, value, action, pos, rot, scale, kind, user) (sub_822BFC88): a cursor
// action applied over an area at a placement.
void cursorAreaRasterizeAndApplyAction(const void* area, app::appScene_s* scene, float value, uint32_t action, const ml::mlVec* pos, const ml::mlRot_s* rot, float scale, uint32_t kind, uint32_t user);

// cursorNetSyncCompressCursorAndSceneFrom(buffer, bit, cursor) (sub_822E3E10): a cursor unpacked from a message; the
// next bit.
uint32_t cursorNetSyncCompressCursorAndSceneFrom(const uint8_t* buffer, uint32_t bit, cursorInst_s** cursor);

}  // namespace detip::native::cursor

namespace detip::native::achievement {

// achievementQueueAdd(index, achievementId, xuid) and achievementQueueIsBusy(index) (native in achievement_main.cpp,
// read inline in the original): an achievement queued for the controller's player, and whether a write runs. (As in
// achievement.h.)
bool achievementQueueAdd(uint32_t index, uint32_t achievementId, uint64_t xuid);
uint32_t achievementQueueIsBusy(uint32_t index);

// meWriteNextAchievement(index) (sub_821A0118; native in achievement_main.cpp): the next pending achievement of the
// controller index written.
void meWriteNextAchievement(uint8_t index);

}  // namespace detip::native::achievement

namespace detip::native::asset {

// assetIdGetNameCopy(name, aid) (sub_82241B20): the name of the asset aid names copied to name (128 bytes). (As in
// marker_pending.h.)
int32_t assetIdGetNameCopy(char* name, const uint8_t* aid);

}  // namespace detip::native::asset

namespace detip::native::cutscene {

// cutsceneInstDraw(cutscene, a) (sub_821F7330).
void cutsceneInstDraw(cutsceneStackNode_s* cutInst, int32_t cam);

}  // namespace detip::native::cutscene

namespace detip::native::entity {

// entityAvatarPinataCursorSetWedgeColours(wedge, appearance, carrying) (sub_82331A18).
void entityAvatarPinataCursorSetWedgeColours(avatar::avatarInst_s* wedge, const cursor::cursorCookieCutterAppearance_s* appearance, uint32_t carrying);

}  // namespace detip::native::entity

namespace detip::native::game {

// gameAssetRefGetAid(label, aid) (sub_822215D8): the assetId_s label stands for, or a cleared one and false. (As in
// asset_pending.h.)
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);

// gameIdCompleteMarkForSave(id) (sub_822229A8): an id marked as one a save refers to. (As in bif_pending.h.)
void gameIdCompleteMarkForSave(obj::gameIdComplete_s* id);

// gameIdFindOwner(id, a, b) (sub_82221FE8): the instance that owns the game id, null for none. (As in
// avatar_pending.h.)
avatar::avatarInst_s* gameIdFindOwner(const obj::gameIdComplete_s* id, uint32_t a, uint32_t b);

}  // namespace detip::native::game

namespace detip::native::garden {

// The garden's words the script controller reads and clears when its scene begins: the player is to be reset (+88),
// the script's unlocks are to be given (+84).
uint32_t* gardenMainResetPlayerOnBegin(garden::gardenMain_s* garden);
uint32_t* gardenMainUnlockOnBegin(garden::gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::garden {

// gardenMainGetGarden() (sub_824E10D8): the garden being played. (As in avatar_pending.h.)
gardenMain_s* gardenMainGetGarden();

// The garden's clock state (+19204). Read inline. (As in entity_scenecontrol_pinata_garden_pending.h.)
pinata::pinataClockState_s* gardenMainGetClockState(const gardenMain_s* garden);

// The garden's half size (the int at +36), read inline.
int32_t gardenMainGetHalfSize(const gardenMain_s* garden);

// gardenFeatureInstAlloc(aid) (sub_824DE5A0) and gardenFeatureInstFree(features) (sub_824DE6A8): a garden feature
// asset's features made ready to place, and let go.
gardenFeatureInst_s* gardenFeatureInstAlloc(const char* aid);
void gardenFeatureInstFree(gardenFeatureInst_s* features);

// gardenBudgetGetIsTagAvailable(tag, tagClass) (sub_824DC2B8): nonzero when the garden budget takes one more of tag.
int32_t gardenBudgetGetIsTagAvailable(int32_t tag, int32_t tagClass);

// gardenPavingIsPavingPresentAtPos(garden, pos) (sub_824E3C70).
avatar::avatarInst_s* gardenPavingIsPavingPresentAtPos(gardenMain_s* garden, const ml::mlVec* pos);

// The garden's store controller (+19424), null without one. Read inline.
entity::scenecontrol::entitySceneControlPinataStoreInst_s* gardenMainGetStore(const gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::live {

// The game's session (the word at 0x82C4A4EC, g_liveSessions + 48), null for none, and a session's state (+12; 2, 3
// and 4 are the started states). Read inline.
liveSessionInst_s* liveSessionsGetGameSession();
int32_t liveSessionInstGetState(const liveSessionInst_s* session);

// A session's host address (+116), its members (+176), whether member `index` is connected (the member's +4
// connection, bit 0 of its +12), its member count (+460) and the member of each slot (the bytes from +468). Read
// inline.
liveMsgAddress_s* liveSessionInstGetHostAddress(liveSessionInst_s* session);
liveSessionGroup_s* liveSessionInstGetMembers(liveSessionInst_s* session);
int32_t liveSessionGroupIsConnected(const liveSessionGroup_s* group, int32_t member);
int32_t liveSessionInstGetMemberCount(const liveSessionInst_s* session);
uint8_t liveSessionInstGetMemberOfSlot(const liveSessionInst_s* session, int32_t slot);

// A session's word at +484, set on the box that hosts it, and its word at +492. Read inline. (+484 as in
// scene_control_pending.h.)
int32_t liveSessionInstGetIsHost(const liveSessionInst_s* session);
uint32_t liveSessionInstGetWord492(const liveSessionInst_s* session);

// liveSessionInstIsHosting(session) (sub_821C2158). (As in bif_pending.h.)
uint32_t liveSessionInstIsHosting(uint32_t session);

// liveSessionGroupGetAddress(members, member) (sub_82235540): the address of a member, null for none. (As in
// asset_pending.h.)
liveNetworkAddress_s* liveSessionGroupGetAddress(liveSessionGroup_s* group, uint32_t key);

// meLiveSessionGroupSendToSingleBox(session, memberKey, address, a, msgId, properties, data, extra, extraBits, sendNow)
// (sub_822342A0): the message to the box at address (the host's, +116, from every caller here).
uint32_t meLiveSessionGroupSendToSingleBox(liveSessionInst_s* session, uint32_t memberKey, void* address, uint32_t a, uint32_t msgId, uint32_t properties, const void* data, const void* extra, uint32_t extraBits, uint32_t sendNow);

// liveMsgsOutboxSendEx(a, sessionKey, b, msgId, channel, header, buffer, bits, address, c, d, e, f) (sub_82230E28). (As
// in asset_pending.h.)
uint32_t liveMsgsOutboxSendEx(uint32_t a, uint32_t sessionKey, uint32_t b, uint32_t msgId, uint32_t channel, const void* header, const void* buffer, uint32_t bits, void* address, uint32_t c, uint32_t d, uint32_t e, uint32_t f);

// meLiveMsgsInstGetDataBuffer(clear) (sub_8222ED40): a message data buffer, its 1264 bytes zeroed when clear is 1. (As
// in asset_pending.h.)
void* meLiveMsgsInstGetDataBuffer(uint32_t clear);

// meLiveMsgsInstReleaseDataBuffer(buffer): a data buffer let go; inlined by the original, so no guest function of its
// own (the outbox buffer's use count at +1264 lowered). (As in asset_pending.h.)
void meLiveMsgsInstReleaseDataBuffer(void* buffer);

// liveMsgsInstUnpackUsingStaticBufferForEx(msg, header, buffer, a, msgOffset) (sub_822308F0): a received message
// unpacked into the static data buffer. (As in asset_pending.h.)
uint32_t liveMsgsInstUnpackUsingStaticBufferForEx(liveMsg_s* msg, uint8_t* header, void* buffer, uint32_t a, uint32_t msgOffset);

}  // namespace detip::native::live

namespace detip::native::net {

// A pack's size in bits (+8), and the bits of its first entry (+4 of the entry its +4 points at). Read inline. (The
// first as in scene_control_pending.h.)
uint32_t netPackInstGetSizeInBits(const netPackInst_s* pack);
uint32_t netPackInstGetFirstEntryBits(const netPackInst_s* pack);

// netPackInstCompressTo(pack, buffer, data, index, bitOffset) (sub_8224E998) and netPackInstCompressFrom(pack, buffer,
// data, index, bitOffset) (sub_8224EAE0). (As in scene_control_pending.h.)
void netPackInstCompressTo(netPackInst_s* pack, uint8_t* buffer, const void* data, uint32_t index, uint32_t bitOffset);
void netPackInstCompressFrom(netPackInst_s* pack, const uint8_t* buffer, void* data, uint32_t index, uint32_t bitOffset);

// The pinata packs (g_netPackPinataWorkspace, 0x83DBE370), by their offset in it: the bool pack (+80), the store
// item kind pack (+288), the byte pack the store items' tags and the weather's levels go through (+464) and the store
// item count pack (+480).
inline constexpr uint32_t kPinataPackBool = 80;
inline constexpr uint32_t kPinataPackStoreKind = 288;
inline constexpr uint32_t kPinataPackByte = 464;
inline constexpr uint32_t kPinataPackStoreCount = 480;
netPackInst_s* netPackPinataGetPack(uint32_t offset);

// The weather controller's packs (0x83DBE0A0): its create message's 17 fields, and its state message's seven (+16).
netPackInst_s* netPackWeatherGetCreatePack();
netPackInst_s* netPackWeatherGetStatePack();

// The live messages' packs (the block at 0x83D3C88C): a game id (+892) and the cursor's box of the cursor messages
// (+908).
netPackInst_s* liveMsgsGetGameIdPack();
netPackInst_s* liveMsgsGetCursorBoxPack();

// netPackCommonAvatarTo(buffer, id, extraOffset, global) (sub_822227E8) and netPackCommonAvatarFrom(buffer, id,
// extraOffset, global) (sub_822228D0): an object's game id; the bits written or read. (As in avatar_pending.h.)
uint32_t netPackCommonAvatarTo(uint8_t* buffer, const obj::gameIdComplete_s* id, uint32_t extraOffset, uint32_t global);
uint32_t netPackCommonAvatarFrom(const uint8_t* buffer, obj::gameIdComplete_s* id, uint32_t extraOffset, uint32_t global);

// netPackPinataCompressBoolTo(buffer, value, bit) (sub_824F9E18) and netPackPinataCompressBoolFrom(buffer, value, bit)
// (sub_824F9E78): a flag; the bits written or read. (The second as in avatar_pending.h.)
uint32_t netPackPinataCompressBoolTo(uint8_t* buffer, uint32_t value, uint32_t bit);
uint32_t netPackPinataCompressBoolFrom(const uint8_t* buffer, uint32_t* value, uint32_t bit);

// netPackCommonCompressSessionKeyFrom(buffer, key, bit) (sub_8224E8C8): a session key; the bits read.
uint32_t netPackCommonCompressSessionKeyFrom(const uint8_t* buffer, uint8_t* key, uint32_t bit);

}  // namespace detip::native::net

namespace detip::native::platform {

// The first word of an overlapped call's state (platform_win32.h's XOverlapped_s) while it runs: ERROR_IO_PENDING.
inline constexpr uint32_t kOverlappedPending = 997;

}  // namespace detip::native::platform

namespace detip::native::ml {

// mlRndInstSeed(seed) (sub_82249C48): a seed set from the clock.
void mlRndInstSeed(uint32_t* seed);

}  // namespace detip::native::ml

namespace detip::native::spawn {

// spawn_supportPinataCreateGeneral(scene, pos, rot, scale, tag, scale2, flags) (rex_spawn_supportPinataCreateGeneral,
// 0x82575AB8): a tagged object spawned. (As in bif_pending.h.)
avatar::avatarInst_s* spawn_supportPinataCreateGeneral(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, float scale, int32_t tag, float scale2, uint32_t flags);

}  // namespace detip::native::spawn

namespace detip::native::pinata {

// The clock state's seconds of the day (+4), the real seconds a garden day lasts (+16) and its word at +36, nonzero
// while the weather and the old lighting follow the clock. Read inline. (The first two as in
// entity_scenecontrol_pinata_garden_pending.h.)
float pinataClockStateGetSecondsOfDay(const pinataClockState_s* state);
float pinataClockStateGetDayLength(const pinataClockState_s* state);
uint32_t pinataClockStateGetLit(const pinataClockState_s* state);

}  // namespace detip::native::pinata

namespace detip::native::pinatajuice {

struct pinatajuiceInst_s;  // a pinata's juice (game/pinatajuice)

// The juice's place check (+0x1A8, inside unknown_1A4 of the native struct): a callback(object, pos, rot), 0 to leave
// the A* graph alone. Read inline.
using pinatajuicePlaceCheckFunc = uint32_t (*)(avatar::avatarInst_s* object, const ml::mlVec* pos, const ml::mlRot_s* rot);
pinatajuicePlaceCheckFunc pinatajuiceGetPlaceCheck(const pinatajuiceInst_s* juice);

}  // namespace detip::native::pinatajuice

namespace detip::native::platform::online {

uint32_t GetTitleXnAddr(XnAddr_s* address);

}  // namespace detip::native::platform::online

namespace detip::native::player {

// playerInstReset_82593398() (sub_82593398).
void playerInstReset_82593398();

}  // namespace detip::native::player

namespace detip::native::scene {

// The cursors of the pinata workspace's ui game block (+2280): slot 0 the one at its +20, slot 1 the one at its +24.
// Defined in scene_pinata_access.cpp; scene_pinata.h declares it too but brings in scene_types.h.
cursor::cursorInst_s* scenePinataGetUiGameCursor(const sceneMainPinataWorkspace_s* pinata, uint32_t slot);

// sceneAStarListRegister(nodeList, representation) (sub_8225A748) and sceneAStarListUnregister (sub_8225A798), native
// in scene_astar.cpp; scene_astar.h declares them too but its types clash with the actor's pending names.
void sceneAStarListRegister(astar::aStarNodeList_s* nodeList, int32_t representation);
void sceneAStarListUnregister(astar::aStarNodeList_s* nodeList, int32_t representation);

}  // namespace detip::native::scene

namespace detip::native::support {

// supportPinataCursorMoveCursorOutOfSubGarden(cursor) (sub_825763D8), meSetCursorCameraTowards(cursor, pos)
// (sub_82576498) and meGetSubGardenExitPos(cursor, pos, toExit, toEntrance) (sub_82576578).
void supportPinataCursorMoveCursorOutOfSubGarden(cursor::cursorInst_s* cursor);
void meSetCursorCameraTowards(cursor::cursorInst_s* cursor, const ml::mlVec* pos);
void meGetSubGardenExitPos(cursor::cursorInst_s* cursor, ml::mlVec* pos, uint32_t toExit, uint32_t toEntrance);

// A tag group's use count (+8), its tag list (+12, a tag at +4 of each entry), the entry size (+24) and the entry count
// (+28), read inline. (As in pinatajuice_pending.h.)
uint32_t* supportPinataTagGroupGetUses(supportPinataTagGroup_Unit_s* group);
const uint8_t* supportPinataTagGroupGetTags(const supportPinataTagGroup_Unit_s* group);
uint16_t supportPinataTagGroupGetTagSize(const supportPinataTagGroup_Unit_s* group);
uint16_t supportPinataTagGroupGetTagCount(const supportPinataTagGroup_Unit_s* group);

// supportPinataAvatarPlaceApplyDefaults(avatar, scene) (sub_82565FC0).
void supportPinataAvatarPlaceApplyDefaults(avatar::avatarInst_s* avatar, app::appScene_s* scene);

// supportPinataScriptUnlockStuff() (sub_82593258).
void supportPinataScriptUnlockStuff();

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8). (As in generator2_pending.h.)
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

}  // namespace detip::native::support

namespace detip::native::xnet {

// XNetRandom(buffer, size) (sub_82938670): size random bytes. (As in pinatajuice_pending.h.)
void XNetRandom(uint8_t* buffer, uint32_t size);

}  // namespace detip::native::xnet

namespace detip::native::traps {

// The traps manager's list (the dsList2_s at +96 of 0x83D1DFB0, of traps_manager_types.h's trapData_s).
ds::dsList2_s* trapsManagerGetTraps();

// trapsManagerNetSendBaitRemoved(trapAvatar, bait) (sub_825AABA0). (As in traps_manager.h, whose trapData_s the
// manager's own trapsManagerBaitRemovedFromScene and meMarkDiggableUnderTrap take.)
uint32_t trapsManagerNetSendBaitRemoved(avatar::avatarInst_s* trapAvatar, avatar::avatarInst_s* bait);

}  // namespace detip::native::traps

namespace detip::native::ui {

// Whether the tutorial is frozen (the guest word at 0x83DC25EC) and released (0x83DC25F0). (As in
// entity_body_pinata_pending.h.)
uint32_t uiTutorialGetFrozen();
uint32_t uiTutorialGetReleased();

// uiGameAvatarNewResident(avatar, a) (sub_825AE360).
void uiGameAvatarNewResident(avatar::avatarInst_s* avatar, uint32_t a);

// Store::PopulateList(store) (sub_8263E6B8, as in ui_xui_ingame_store.h): its list of items refreshed.
struct uiStore_s;
void Store__PopulateList(uiStore_s* self);

}  // namespace detip::native::ui

namespace detip::native::entity::scenecontrol {

// entitySceneControlPinataStoreGetStoreFull() (sub_82409C18), entitySceneControlPinataStoreCanPackTag(tag, a)
// (sub_82409A58), entitySceneControlPinataStorePackAvatar(avatar, a) (sub_82409EB8),
// entitySceneControlPinataStoreGetInteractionState() (sub_8240A910, a signed byte, -2 when free) and
// entitySceneControlPinataStoreSetInteractionState(state) (sub_8240A8B8). (Native in this module:
// entity_scenecontrol_pinata_store.cpp.)
int32_t entitySceneControlPinataStoreGetStoreFull();
int32_t entitySceneControlPinataStoreCanPackTag(int32_t tag, uint32_t a);
int32_t entitySceneControlPinataStorePackAvatar(avatar::avatarInst_s* avatar, uint32_t a);
uint32_t entitySceneControlPinataStoreGetInteractionState();
void entitySceneControlPinataStoreSetInteractionState(int32_t state);

struct entitySceneControlPinataSubGardenInst_s;

// The sub garden's message handler (sub_8240D358): not decompiled in stage 1, so no native version yet. (This module.)
void entitySceneControlPinataSubGarden_meInstMessage(entitySceneControlPinataSubGardenInst_s* inst, obj::objMsg_s* msg);

}  // namespace detip::native::entity::scenecontrol
