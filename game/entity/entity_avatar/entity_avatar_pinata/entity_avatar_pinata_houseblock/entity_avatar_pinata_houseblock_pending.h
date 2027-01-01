#pragma once

// entity_avatar_pinata_houseblock, native: what the house block's files call that has no native version yet. Declared
// only, with the guest symbol each stands for; they get their definitions when their modules go native. Declarations
// other pending headers already have are repeated word for word (the header each comes from is named), and the egg's
// pending header (entity_avatar_pinata_egg/entity_avatar_pinata_egg_pending.h) repeats the ones both classes call in
// the same words. This header does not include game/avatar/avatar_pending.h or entity_avatar_pending.h: their stand ins
// for the scene's structures clash with game/scene/scene_types.h, which the block's files include.
//
// Fields the original reads inline from structures of modules that are not native are declared as accessors with the
// offset they stand for.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/net/net_pack.h"
#include "game/obj/obj_types.h"
#include "game/pinataobj/pinataobj.h"
#include "game/scene/scene_fwd.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::cursor {

struct cursorInst_s;    // a player's cursor (stage 1 game/cursor)
struct cursorCamera_s;  // a cursor's camera (stage 1 game/cursor/cursor_camera.cpp): its avatar at +0, its cursor at +4

}  // namespace detip::native::cursor

namespace detip::native::db {

struct dbModel_s;

}  // namespace detip::native::db

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;  // the garden's diggable ground (game/diggablesurface)

}  // namespace detip::native::diggablesurface

namespace detip::native::entity {

struct entityAvatarFxExplodePartsParams_s;  // what an explode parts effect is made from

}  // namespace detip::native::entity

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataBuilderInst_s;  // the builder's scene control (stage 1 entity_scenecontrol_pinata_builder)

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::gl {

struct glModelTexOverride_s;  // a texture of a model replaced (stage 1 game/gl, glModelTexOverrideAlloc)

}  // namespace detip::native::gl

namespace detip::native::model {

struct modelInst_s;  // an avatar's model (glModel_s)

}  // namespace detip::native::model

namespace detip::native::platform::online {

struct liveMsg_s;             // a received live message
struct liveMsgAddress_s;      // where a live message came from
struct liveSessionInst_s;     // a live session
struct liveSessionMember_s;   // a session's member table
struct liveSessionUser_s;     // a session user
struct netPackInst_s;         // a net pack instance (game/avatar/avatar_pending.h lays it out)

}  // namespace detip::native::platform::online

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::ui {

using uiXuiHandle = uint32_t;  // as ui_xui_pending.h

struct uiXuiClass_s;          // an XUI class
struct uiXuiHandleManager_s;  // an XUI system's handle manager
struct uiXuiSystem_s;         // the XUI system

}  // namespace detip::native::ui

namespace detip::native::audio {

// assetIdText_Serialise(stream, aid) (sub_821D9D90): an asset id kept as its text (128 bytes) read or written. (As in
// serialise_pending.h.)
int32_t assetIdText_Serialise(serialise::serialiseStream_s* stream, char* aid);

}  // namespace detip::native::audio

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08): the avatar's world position. (As in avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::cursor {

// cursorMainGetCursorCarryingAvatar(avatar) (sub_822CC720): the cursor carrying the avatar, null for none. (As in
// pinatajuice_pending.h.) cursorInstGetPartnerCursor(cursor) (sub_822CBB08): the other cursor of the same player box.
// (As in entity_mind_pincam_pending.h.)
cursorInst_s* cursorMainGetCursorCarryingAvatar(avatar::avatarInst_s* avatar);
cursorInst_s* cursorInstGetPartnerCursor(cursorInst_s* cursor);

// A cursor's camera (+216). (As in entity_mind_pincam_pending.h.) Whether it has a partner cursor (+1280). Read inline.
cursorCamera_s* cursorInstGetCamera(const cursorInst_s* cursor);
int32_t cursorInstGetHasPartner(const cursorInst_s* cursor);

// A cursor camera's fields the house block reads and writes inline: its mode (+8), its distance (+32) and height
// (+36), the distance it aims at (+52) and rests at (+56), the height it rests at (+80) and aims at (+84), the aim
// height a house block saved (+124), and the wanted distance (+1700) and height (+1696) of its view's body (its avatar
// at +0, whose body is at +2416).
int32_t cursorCameraGetMode(const cursorCamera_s* camera);
float* cursorCameraGetDistance(cursorCamera_s* camera);
float* cursorCameraGetHeight(cursorCamera_s* camera);
float* cursorCameraGetDistanceTarget(cursorCamera_s* camera);
float* cursorCameraGetDistanceRest(cursorCamera_s* camera);
float* cursorCameraGetHeightRest(cursorCamera_s* camera);
float* cursorCameraGetHeightTarget(cursorCamera_s* camera);
float* cursorCameraGetHeightSaved(cursorCamera_s* camera);
float* cursorCameraGetViewDistance(cursorCamera_s* camera);
float* cursorCameraGetViewHeight(cursorCamera_s* camera);

}  // namespace detip::native::cursor

namespace detip::native::db {

// A model asset's switches (dbModelGetSwitches, dbModelSwitchesHas) are native in game/db/db.h.

}  // namespace detip::native::db

namespace detip::native::entity {

// entityAvatarFxExplodePartsParamsInit(params, avatar) (sub_8220D388) and the size of its params (the original keeps
// them in its frame). (As in pinataactor_accessory_pending.h.)
void entityAvatarFxExplodePartsParamsInit(entityAvatarFxExplodePartsParams_s* params, avatar::avatarInst_s* avatar);
uint32_t entityAvatarFxExplodePartsParamsSize();


}  // namespace detip::native::entity

namespace detip::native::garden {

// The garden object its link at +1644 holds (an avatar of kind 23 whose +3712 is the diggable surface): the garden's
// diggable surface, null when the link is not the garden. Read inline. (As in entity_avatar_pinata_bifplant_pending.h.)
diggablesurface::diggablesurfaceInst_s* gardenMainGetLinkedDiggableSurface(const gardenMain_s* garden);

// The players' session keys (0x83DC1F70, 13 bytes, 0xFE for none). Read inline. (As in scene_pinata_pending.h.)
uint8_t* gardenMainGetPlayerKeys();

// The builder's controller, where it registers (the word at +19412). (As in
// entity_scenecontrol_pinata_helperchars_pending.h.)
Ptr<entity::scenecontrol::entitySceneControlPinataBuilderInst_s>* gardenMainGetBuilderController(gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::gl {

// glModelTexOverrideAlloc(model, name) (sub_822241E0), glModelTexOverrideReplaceTexture(override, texture, frame)
// (sub_82224328) and glModelTexOverrideUpdate(override, time) (sub_82224268). (As in
// entity_scenecontrol_pinata_competition_pending.h.)
glModelTexOverride_s* glModelTexOverrideAlloc(model::modelInst_s* model, const char* name);
void glModelTexOverrideReplaceTexture(glModelTexOverride_s* override, void* texture, uint32_t frame);
void glModelTexOverrideUpdate(glModelTexOverride_s* texOverride, float time);

// A model's model asset (+8) and switch states (+212, two bits a switch). (As in avatar_pending.h.) The model's mask
// words (+32, one per index). (As in avatar_pending.h.) Its switches' redraw flags (the byte at +224). Read and
// written inline.
const db::dbModel_s* glModelGetDbModel(const model::modelInst_s* model);
uint8_t* glModelGetSwitchStates(model::modelInst_s* model);
uint32_t* glModelGetMaskWords(model::modelInst_s* model);
uint8_t* glModelGetSwitchFlags(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session. (As in
// avatar_pending.h.) liveSessionInstIsHosting(session) (sub_821C2158). (As in entity_avatar_pinata_bifplant_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);
uint32_t liveSessionInstIsHosting(uint32_t session);

// A user of the live user group (g_meLiveUserGroup, 0x82C4AC70, 72 bytes a user): its signed in word (+16). (As in
// entity_scenecontrol_pinata_competition_pending.h.)
uint32_t liveUserGroupGetMember(uint32_t user);

// Native in game/live (game/live/live.h, which this header cannot include beside its own live records).
void* meLiveMsgsInstGetDataBuffer(uint32_t clear);
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t sessionKey);

}  // namespace detip::native::live

namespace detip::native::pad {

// padHardwareRumbleReset() (sub_822529F0): every pad's rumble stopped. (As in support_pinata_actor_pending.h.)
void padHardwareRumbleReset();

}  // namespace detip::native::pad

namespace detip::native::pinataavatar {

// The pinata avatar's functions the house block and the egg call (as in entity_avatar_pending.h, word for word).
void pinataavatarClassFuncInit(pinataavatarFunc_s* funcs);
uint32_t _pinataavatarMessageHandler(avatar::avatarInst_s* avatar, obj::objMsg_s* msg);
void pinataavatarInstTick(avatar::avatarInst_s* avatar);
int32_t pinataavatarInstDraw(avatar::avatarInst_s* avatar, const scene::sceneObjDrawParams_s* params);
obj::objInst_s* _pinataavatarNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);
obj::objInst_s* _pinataavatarDOV1NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);
obj::objInst_s* _pinataavatarDOV2NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);
void pinataavatarInstSetMature(avatar::avatarInst_s* avatar, uint32_t mature);
uint32_t pinataavatarImpactGetHitStrength(avatar::avatarInst_s* avatar, uint32_t a);

// pinataavatarImpactInflictDamage(avatar, strength, a) (sub_82512AC0): the hit taken; the health left, read as a
// signed byte. (As in entity_avatar_pinata_bifplant_pending.h.)
uint32_t pinataavatarImpactInflictDamage(avatar::avatarInst_s* avatar, uint32_t strength, uint32_t a);

// pinataAvatarAdjustOccupancy(avatar, on, occupancy) (sub_8255E6F0): the avatar's A star occupancy changed. (As in
// entity_avatar_pinata_bifplant_pending.h.)
void pinataAvatarAdjustOccupancy(avatar::avatarInst_s* avatar, uint32_t on, uint32_t occupancy);

}  // namespace detip::native::pinataavatar

namespace detip::native::pinatajuice {

// The juice's object functions the house block and the egg set, which the native juice leaves as unknown bytes: the
// place here call (+0x1A8), the impact reply (+0x1AC, which the native juice types as its onImpact), the hard impact
// reply (+0x1B0) and the occupancy call (+0x1B8). Written inline. (The first and last as in
// entity_avatar_pinata_bifplant_pending.h.)
using pinatajuicePlaceHereFunc = uint32_t (*)(avatar::avatarInst_s* avatar);
using pinatajuiceAdjustOccupancyFunc = void (*)(avatar::avatarInst_s* avatar, uint32_t affect);
void pinatajuiceInstSetPlaceHere(pinatajuiceInst_s* juice, pinatajuicePlaceHereFunc func);
void pinatajuiceInstSetImpactReply(pinatajuiceInst_s* juice, pinatajuicePlaceHereFunc func);
void pinatajuiceInstSetHardImpactReply(pinatajuiceInst_s* juice, pinatajuicePlaceHereFunc func);
void pinatajuiceInstSetAdjustOccupancy(pinatajuiceInst_s* juice, pinatajuiceAdjustOccupancyFunc func);

}  // namespace detip::native::pinatajuice

namespace detip::native::live {

// meLiveMsgsInstReleaseDataBuffer(buffer): a message data buffer let go (native in game/live/live_msgs/live_msgs_inst.cpp;
// the original inlines it).
void meLiveMsgsInstReleaseDataBuffer(void* buffer);

}  // namespace detip::native::live

namespace detip::native::platform::online {

// netPackInstCompressTo(pack, buffer, data, index, extraOffset) (sub_8224E998) and netPackInstCompressFrom
// (sub_8224EAE0): entry index of the pack written from, or read into, the 4 byte value at data, at the entry's bit
// offset plus extraOffset. (As in avatar_pending.h.)
void netPackInstCompressTo(const netPackInst_s* pack, uint8_t* buffer, const void* data, uint32_t index, uint32_t extraOffset);
void netPackInstCompressFrom(const netPackInst_s* pack, const uint8_t* buffer, void* data, uint32_t index, uint32_t extraOffset);

// A pack's size in bits (+8), and the bits of its first entry (+4 of the entry its +4 points at). Read inline. (As in
// entity_scenecontrol_pinata_gardenparts_pending.h.)
uint32_t netPackInstGetSizeInBits(const netPackInst_s* pack);
uint32_t netPackInstGetFirstEntryBits(const netPackInst_s* pack);

// The pinata pack workspace (0x83DBE370, netPackInst_s of 16 bytes each, built by the pinata net code): the pack
// instance at byte `offset` into it, as the original reads it inline (the bool pack most messages send a flag with is
// at +80). (As in entity_avatar_pending.h.)
netPackInst_s* netPackPinataGetPack(uint32_t offset);

// The house block's pack instances (built by the pinata net code before it): its mode
// (g_entityAvatarPinataHouseBlockModePack, 0x83DBD920) and its build timer (0x83DBD930).
netPackInst_s* netPackPinataHouseBlockGetModePack();
netPackInst_s* netPackPinataHouseBlockGetTimerPack();

// The live sessions: the session of each key (key 0 holds the box's own) and its state. (As in avatar_pending.h.)
liveSessionInst_s* liveSessionsGetByKey(uint32_t key);
int32_t liveSessionInstGetState(const liveSessionInst_s* session);

// A session's member table and a member's user, and a user's flags (bit 0: connected). (As in avatar_pending.h.)
liveSessionMember_s* liveSessionInstGetMembers(liveSessionInst_s* session);
liveSessionUser_s* liveSessionMemberGetUser(liveSessionMember_s* members, int32_t member);
uint32_t* liveSessionUserGetFlags(liveSessionUser_s* user);

// The running session's members (the session +460 the member count, +468 their member numbers), and
// liveSessionGroupGetAddress(members, member) (sub_82235540; the bifplant's header names sub_8223A0F0): where a
// member's box is. Read inline. (As in entity_avatar_pinata_bifplant_pending.h.)
int32_t liveSessionInstGetMemberCount(const liveSessionInst_s* session);
uint8_t liveSessionInstGetMemberListEntry(const liveSessionInst_s* session, int32_t index);
liveMsgAddress_s* liveSessionGroupGetAddress(liveSessionMember_s* members, uint8_t member);

// The live message data buffer (meLiveMsgsInstGetDataBuffer, sub_8222ED40, its bytes zeroed when clear is 1; the
// release is inlined), a received message unpacked into one (sub_822308F0) and a message sent (sub_82230E28). (As in
// avatar_pending.h.)
using live::meLiveMsgsInstReleaseDataBuffer;
uint32_t liveMsgsInstUnpackUsingStaticBufferForEx(const liveMsg_s* msg, void* header, uint8_t* buffer, uint32_t a, uint32_t msgOffset);
uint32_t liveMsgsOutboxSendEx(uint32_t a, uint32_t key, uint32_t b, uint32_t msgId, uint32_t properties, const void* data, const uint8_t* extra, uint32_t extraBits, const liveMsgAddress_s* address, uint32_t c, uint32_t d, uint32_t e, uint32_t f);

}  // namespace detip::native::platform::online

namespace detip::native::spawn {

// spawn_supportPinataCreateGeneralEx(scene, pos, rot, tag, owner, flags, scale, scale2)
// (rex_spawn_supportPinataCreateGeneralEx_82575C30). (As in entity_scenecontrol_pinata_competition_pending.h.)
avatar::avatarInst_s* spawn_supportPinataCreateGeneralEx(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, int32_t tag, avatar::avatarInst_s* owner, uint32_t flags, float scale, float scale2);

}  // namespace detip::native::spawn

namespace detip::native::ui {

// The UI system's XUI system and the user it shows to (the pinata net workspace's +40 and +44). (As in
// entity_scenecontrol_pinata_competition_pending.h.)
uiXuiSystem_s* uiSystemInstGetXuiSystem();
uint32_t uiSystemInstGetUserIndex();

// XuiSystem_c::OpenScene(system, id, data, user, owner, a, b, c, d, e, f) (sub_82299FF8), an XUI system's handle
// manager (+84) and XuiHandleManager_c_GetObj(manager, handle) (sub_82297CC8). (As in
// entity_scenecontrol_pinata_competition_pending.h.)
uint32_t uiXuiSystemOpenScene(uiXuiSystem_s* system, uint32_t id, const void* data, uint32_t user, void* owner, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f);
uiXuiHandleManager_s* uiXuiSystemGetHandleManager(const uiXuiSystem_s* system);
uint32_t uiXuiHandleManagerGetObj(uiXuiHandleManager_s* manager, uint32_t handle);

// XuiFindClass(name) (sub_826A7A08), XuiObjectFromHandle(handle, object) (sub_826A9758) and
// XuiTextElementSetText(element, text) (sub_82296100). (As in entity_scenecontrol_pinata_competition_pending.h.)
uiXuiClass_s* uiXuiFindClass(const char16_t* name);
int32_t uiXuiObjectFromHandle(uint32_t handle, void** object);
void XuiTextElementSetText(uiXuiHandle* element, const char16_t* text);

// uiGameAvatarRefreshDisplay(avatar) (sub_825AE088): the cursors' displays of the avatar shown again.
void uiGameAvatarRefreshDisplay(avatar::avatarInst_s* avatar);

}  // namespace detip::native::ui
