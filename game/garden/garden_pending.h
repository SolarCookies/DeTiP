#pragma once

// garden, native: what the native garden code calls that has no native version yet. Declared only, with the guest
// symbol each stands for; they get their definitions when their modules go native. Where another pending header
// already declares one, the declaration here is the same.
//
// Many are not guest functions but fields the original reads inline from structures with no native layout yet (the
// cursor, the live sessions, the profile, the pinata subclasses of avatars, the UI's XUI objects). They are declared as
// accessors with the offset each stands for, and become plain field reads once those structures are native.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/diggablesurface/diggablesurface_types.h"
#include "game/game_event/game_event_types.h"
#include "game/garden/garden.h"
#include "game/obj/obj_types.h"
#include "game/pinataobj/pinataobj.h"
#include "game/player/player.h"
#include "game/stats/stats_types.h"
#include "ml/ml_types.h"
#include "render/render_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::ui {

struct uiLocTextArgList_s;  // the arguments a localised text is filled with (gameEventSendCharacter)

}  // namespace detip::native::ui

namespace detip::native::ui {

struct uiLocTextArgList_s;  // a list of text arguments
struct uiXuiSystem_s;       // the XUI system the ui draws its scenes with
struct uiXuiScene_s;        // an XUI scene object (game/ui)
struct uiXuiHandleManager_s;  // an XUI system's handle manager
struct uiXuiScenePinata_s;  // a pinata XUI scene (game/ui)
struct XuiButtonMenuProxy_s;  // a scene's button menu proxy (game/ui)

}  // namespace detip::native::ui

namespace detip::native::avatar {

struct avatarInst_s;  // an object in the world (game/avatar)

// The scene's first background (pinatabgInst_s): its node at +1644 (obj.backgroundListSentinel.nextPtr) is 2400 into
// it; null when there is none. Defined by native app (app_access.cpp); declared here as other pending headers do.
//
// The pinatabg's diggable ground (+3712 of the background avatar). Read inline. (As in avatar_pending.h.)
diggablesurface::diggablesurfaceInst_s* avatarInstGetDiggableSurface(const avatarInst_s* background);

// The avatar whose subclass list node is node: the node just past avatarInst_s (+0x960), an actor's actorListNode in
// the scene's actor list. The original subtracts 2400. Read inline. (As in scene_misc_pending.h.)
avatarInst_s* avatarInstFromSceneListNode(ds::dsLinkedListNode_s* node);

// The avatar's resident flag: the byte at +1120 of the block whose address is at +2416, null when it has none. Read
// inline. (As in avatar_pending.h.)
const uint8_t* avatarInstGetResidentFlag(const avatarInst_s* avatar);

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08). (As in actor_body_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::cursor {

struct cursorMain_s;    // the cursors (stage 1 game/cursor)
struct cursorMarker_s;  // a cursor's marker token

// A cursor's fields the garden reads: its scene (+108), its player's slot (+172) and key (+173), its marker token
// (+224), the avatar it holds (+1260), its couch flag as the shops and the cookie cutter read it (+1280), and its two
// pending shop visits (+3776, +3780) and their count (+3832). Read and written inline. (Native in cursor_access.cpp.)
app::appScene_s* cursorInstGetScene(const cursorInst_s* cursor);
int8_t cursorInstGetSlot(const cursorInst_s* cursor);
uint8_t cursorInstGetPlayerKey(const cursorInst_s* cursor);
cursorMarker_s* cursorInstGetMarker(const cursorInst_s* cursor);
avatar::avatarInst_s* cursorInstGetHeldAvatar(const cursorInst_s* cursor);
int32_t cursorInstIsCouch(const cursorInst_s* cursor);
uint32_t cursorInstGetCookieCutter(const cursorInst_s* cursor);
uint32_t* cursorInstGetShopVisit(cursorInst_s* cursor, uint32_t visit);
uint32_t* cursorInstGetShopVisitCount(cursorInst_s* cursor);

// The cursor of a scene (the pinata workspace's cursor targets, +20). Read inline. (Native in cutscene_cursormain.h.)
cursorInst_s* sceneGetCursor(const app::appScene_s* scene);

// cursorInstAttachToAvatar(cursor, avatar) (sub_822CB0D8).
void cursorInstAttachToAvatar(cursorInst_s* cursor, avatar::avatarInst_s* avatar);

// cursorInstGetPartnerCursor(cursor) (sub_822CBB08): the second cursor, or null. (As in
// entity_avatar_pinata_houseblock_pending.h.)
cursorInst_s* cursorInstGetPartnerCursor(cursorInst_s* cursor);

// cursorInstOpenToolEx(cursor, kind, sub, a, data, size) (sub_822C9CE0). (Native in cursor_inst.cpp; as cursor.h declares it.)
uint32_t cursorInstOpenToolEx(cursorInst_s* cursor, uint32_t kind, uint32_t sub, uint32_t a, const void* data, uint32_t size);

// cursorMarkerGetActiveToken(marker) (sub_822DF958). (As in cursor_pending.h.)
avatar::avatarInst_s* cursorMarkerGetActiveToken(cursorMarker_s* marker);

// The marker's shop state the garden sets up when a shop opens: the player (+304), the item's cost (+328) and the
// other words it clears and sets (+308, +332, +340, +344, +348, +836, +840). Written inline.
uint32_t* cursorMarkerGetShopWord(cursorMarker_s* marker, uint32_t offset);
void cursorMarkerSetShopPlayer(cursorMarker_s* marker, player::playerInst_s* player);

// cursorMarkerShopMarkItemForSale(marker, item) (sub_822D7478) and cursorMarkerShopMarkItemForDoctorOrTinker(marker,
// item) (sub_822D81B8).
void cursorMarkerShopMarkItemForSale(cursorMarker_s* marker, avatar::avatarInst_s* item);
void cursorMarkerShopMarkItemForDoctorOrTinker(cursorMarker_s* marker, avatar::avatarInst_s* item);

// cursorCookieCutterSpawnCells(cursor, pos, radius) (sub_822C5478). (As in support_pinata_animal_pending.h.)
void cursorCookieCutterSpawnCells(cursorInst_s* cursor, const ml::mlVec* pos, float radius);

// cursorAreaIsPointInside(area, point) (sub_822C0440).
int32_t cursorAreaIsPointInside(const cursorArea_s* area, const ml::mlVec* point);

// The cursors of a scene's pinata workspace (its cursor targets, +2280), what cursorMainIsAvatarInIgnoreList reads.
// (Native in cutscene_cursormain.h.)
cursorMain_s* sceneGetCursorMain(app::appScene_s* scene);

}  // namespace detip::native::cursor

namespace detip::native::entity {

// Space_823DA2C0(garden) (sub_823DA2C0) and Space_823DA328(garden, tag) (sub_823DA328): the helpers' room. (As in
// entity_avatar_pinata_crate_pending.h.)
uint32_t Space_823DA2C0(garden::gardenMain_s* garden);
uint32_t Space_823DA328(garden::gardenMain_s* garden, int32_t tag);

}  // namespace detip::native::entity

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataWeatherControllerInst_s;  // the weather controller (game/entity)

// entitySceneControlPinataWeatherController_meSetWeatherField(inst, field, value) (sub_824135E8). (Native, in
// entity_scenecontrol_pinata_weathercontroller.h, whose types header brings in a pending header that clashes with the
// garden's; repeated here word for word.)
void entitySceneControlPinataWeatherController_meSetWeatherField(entitySceneControlPinataWeatherControllerInst_s* inst, uint32_t field, float value);

// meTickForcedWeather(inst, current) (sub_82414BC8): the forced weather let go. Native, but in an anonymous namespace
// of entity_scenecontrol_pinata_weathercontroller.cpp; its header has to expose it for the garden to link.
void meTickForcedWeather(entitySceneControlPinataWeatherControllerInst_s* inst, int32_t current);

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::game {


// gameAssetRefGetAid(label, aid) (sub_822215D8): the assetId_s label stands for, or a cleared one and false. (As in
// asset_pending.h.)
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);

// gameAssetRefGetAidString(label, aidText) (sub_822214B0). (As in entity_body_pinata_animal_pending.h.)
int32_t gameAssetRefGetAidString(const char* label, char* aidText);

// gameLiveSessionSyncSendGardenSize(garden) (sub_824D62A0): the host sends the garden's new size.
void gameLiveSessionSyncSendGardenSize(garden::gardenMain_s* garden);

// gameIdFindOwner(id, a, b) (sub_82221FE8). (As in avatar_pending.h.)
avatar::avatarInst_s* gameIdFindOwner(const obj::gameIdComplete_s* id, uint32_t a, uint32_t b);

// gameEventSendCharacterFromTableEx (sub_824CB760), gameEventSendCharacterFromTable (sub_824CB440) and
// gameEventSendCharacter (sub_824CB2B8): a character's line. (As in bif_pending.h and
// entity_strategy_pending_id01.h.)
uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f, ui::uiLocTextArgList_s* args, uint32_t g, uint32_t h, uint32_t i, uint32_t j, uint32_t k, uint32_t l, uint32_t m);
uint32_t gameEventSendCharacterFromTable(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, avatar::avatarInst_s* subject, uint32_t c);
uint32_t gameEventSendCharacter(uint32_t character, const uint8_t* aid, avatar::avatarInst_s* avatar, gameEventCharacterParams_s* params, void* subject, ui::uiLocTextArgList_s* args, uint32_t c, int32_t d, uint32_t e, int32_t f, uint32_t g);

}  // namespace detip::native::game

namespace detip::native::garden {

// SpaceCheck1(tag, type) (sub_824DC380): whether the garden has room for a tag of a type (stage 1 game/space).
int32_t SpaceCheck1(int32_t tag, int32_t type);

// The services' slot keys (g_pinataGiftSlotKeys, 0x83DC1F70): the key of the player in each service. (As in
// entity_avatar_pinata_houseblock_pending.h.)
uint8_t* gardenMainGetPlayerKeys();

}  // namespace detip::native::garden

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340) and sprintf_s(buffer, size, format, ...) (sub_82ADE598). (As in
// actor_mind_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);

// lstrlenW(text) (sub_82B0A598).
int32_t lstrlenW(const char16_t* text);

}  // namespace detip::native::libcmt

namespace detip::native::live {

struct liveSessionInst_s;  // a session of the session workspace (stage 1 game/live)
struct netPackInst_s;      // a net pack

// The live sessions (g_liveSessions, 0x82C4A4D8): the session of group 0 at +20 and of the current group (101) at +28,
// null for none. (As in diggablesurface_pending.h.)
liveSessionInst_s* liveSessionsGetGroupZero();
liveSessionInst_s* liveSessionsGetCurrentGroup();

// A session's state at +12 and its word at +484, set on the box that hosts it. (As in diggablesurface_pending.h.)
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
int32_t liveSessionInstGetIsHost(const liveSessionInst_s* session);

// A session's member group (+176), the member count (+460) and the members' keys (+468, a byte each), and whether the
// member with a key is connected. (As in asset_pending.h.)
struct liveSessionGroup_s;     // a session's member group
struct liveNetworkAddress_s;   // a network address
liveSessionGroup_s* liveSessionInstGetMembers(liveSessionInst_s* session);
int32_t liveSessionInstGetMemberCount(const liveSessionInst_s* session);
uint8_t liveSessionInstGetMemberKey(const liveSessionInst_s* session, int32_t index);
int32_t liveSessionInstIsMemberConnected(const liveSessionInst_s* session, uint8_t member);

// liveSessionGroupGetAddress(members, member) (sub_82235540): the address of a member, null for none. (As in
// asset_pending.h.)
liveNetworkAddress_s* liveSessionGroupGetAddress(liveSessionGroup_s* group, uint32_t key);

// liveSessionInstIsHosting(session) (sub_821C2158) and liveSessionInstIsClient(session) (sub_821C21A8).
uint32_t liveSessionInstIsHosting(uint32_t session);
uint32_t liveSessionInstIsClient(uint32_t session);

// liveMsgsOutboxSendEx(a, sessionKey, b, msgId, channel, header, buffer, bits, address, c, d, e, f) (sub_82230E28).
// (As in asset_pending.h.)
uint32_t liveMsgsOutboxSendEx(uint32_t a, uint32_t sessionKey, uint32_t b, uint32_t msgId, uint32_t channel, const void* header, const void* buffer, uint32_t bits, void* address, uint32_t c, uint32_t d, uint32_t e, uint32_t f);

// liveSessionGroupSendMessage(session, mode, target, a, msgId, channel, header, buffer, bits, b) (sub_82234160).
uint32_t liveSessionGroupSendMessage(liveSessionInst_s* session, uint32_t mode, uint32_t target, uint32_t a, uint32_t msgId, uint32_t channel, const void* header, const void* buffer, uint32_t bits, uint32_t b);

// meLiveMsgsInstGetDataBuffer(clear) (sub_8222ED40) and meLiveMsgsInstReleaseDataBuffer(buffer) (inlined). (As in
// asset_pending.h.)
void* meLiveMsgsInstGetDataBuffer(uint32_t clear);
void meLiveMsgsInstReleaseDataBuffer(void* buffer);

// liveMsgsInstUnpackUsingStaticBufferForEx(msg, header, buffer, a, msgOffset) (sub_822308F0). (As in asset_pending.h.)
uint32_t liveMsgsInstUnpackUsingStaticBufferForEx(liveMsg_s* msg, uint8_t* header, void* buffer, uint32_t a, uint32_t msgOffset);

}  // namespace detip::native::live

namespace detip::native::ml {

// mlNetPosXZCompressTo(buffer, pos, bit, scene, full) (sub_822489B0) and ...From (sub_82248AA8): a position's x and z;
// the bits used.
uint32_t mlNetPosXZCompressTo(uint8_t* buffer, const mlVec* pos, uint32_t bit, const app::appScene_s* scene, int32_t full);
uint32_t mlNetPosXZCompressFrom(const uint8_t* buffer, mlVec* pos, uint32_t bit, const app::appScene_s* scene, int32_t full);

}  // namespace detip::native::ml

namespace detip::native::net {

// netPackInstCompressTo(pack, buffer, data, a, bitOffset) (sub_8224E998) and netPackInstCompressFrom (sub_8224EA90).
// (As in entity_state_pinata_perch_pending.h.)
void netPackInstCompressTo(live::netPackInst_s* pack, void* buffer, const void* data, uint32_t a, uint32_t bitOffset);
void netPackInstCompressFrom(live::netPackInst_s* pack, const void* buffer, void* data, uint32_t a, uint32_t bitOffset);

// netPackPinataCompressBoolFrom(buffer, value, bit) (sub_824F9E78): a flag read; the bits read.
uint32_t netPackPinataCompressBoolFrom(const uint8_t* buffer, uint32_t* value, uint32_t bit);

// The pinata net packs (g_netPackPinataWorkspace, 0x83DBE370): the pack at byte offset (the bool pack +80, the tag
// pack +272, the global effect pack +464 with its bits at +472, the count pack +528 with its bits at +536), and the
// bits a pack's first entry takes (its netPackEntry_s, the word at +4, then that entry's +4).
live::netPackInst_s* netPackPinataGetLivePack(uint32_t offset);
uint32_t netPackPinataGetWord(uint32_t offset);
uint32_t netPackInstGetFirstEntryBits(const live::netPackInst_s* pack);

}  // namespace detip::native::net

namespace detip::native::player {

// A profile's garden width (+720, -1 for none). Read and written inline.
int32_t* profileInstGetGardenWidth(profileInst_s* profile);

}  // namespace detip::native::player

namespace detip::native::render {

// The renderer (docs/native_renderer.md 3.3): a texture released (the guest's D3DResource_Release). (As in
// scene_main_pending.h.)
void Release(TextureId texture);

}  // namespace detip::native::render

namespace detip::native::spawn {

// spawn_supportPinataCreateGeneral (rex_spawn_supportPinataCreateGeneral_82575AB8) and ...Ex
// (rex_spawn_supportPinataCreateGeneralEx_82575C30): a pinata object made. (As in support_pinata_avatar_pending.h and
// entity_avatar_pinata_spade_pending.h.)
avatar::avatarInst_s* spawn_supportPinataCreateGeneral(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* angles, float scale, int32_t tag, float scale2, avatar::avatarInst_s* owner);
avatar::avatarInst_s* spawn_supportPinataCreateGeneralEx(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, int32_t tag, uint32_t a, uint32_t b, float scale, float scale2);

}  // namespace detip::native::spawn

namespace detip::native::audio {

// audioCueIdGetToken(name) (sub_821D9CD8). (As in actor_body_pending.h.)
uint32_t audioCueIdGetToken(const char* name);

}  // namespace detip::native::audio

namespace detip::native::ui {

// The ui system instance's XUI system (MeUiSystemInst +0x28) and the parent of the scenes it opens (+0x2C). Read
// inline. (The first as in scene_pinata_pending.h.)
uiXuiSystem_s* uiSystemInstGetXuiSystem();
uint32_t uiSystemInstGetSceneParent();

// The XUI system's handle manager (+84), the first instance id the manager's instance list holds (the manager's +488,
// its +8 list's first entry; -1 for none) and an instance's handle (+12), system (+32) and scene id (+376). Read inline.
uiXuiHandleManager_s* uiXuiSystemGetHandleManager(const uiXuiSystem_s* system);
uint32_t uiXuiHandleManagerGetFirstInstanceId(const void* manager);
void* uiXuiInstanceGetHandle(const void* instance);
uiXuiSystem_s* uiXuiInstanceGetSystem(const void* instance);
uint32_t uiXuiInstanceGetSceneId(const void* instance);

// XuiSystem_c::GetInstance(manager, id) (sub_82297D28).
void* XuiSystem_c_GetInstance(void* manager, uint32_t id);

// The XUI calls the garden makes, native in the ui (ui_xui_pending.h, ds_list_rest.h): XuiHandleManager_c_GetObj
// (sub_82297CC8) as the handle it gives, the object of a handle of a game class (its class looked up by name once with
// XuiFindClass, sub_826A7A08, then XuiObjectFromHandle, sub_826A9758), XuiSceneInterruptTransitions (sub_826B36E0) and
// XuiDestroyObject (sub_826A9990) on that handle.
struct uiXuiObject_s;
uint32_t uiXuiHandleManagerGetObj(uiXuiHandleManager_s* manager, uint32_t handle);
uiXuiObject_s* uiXuiObjectFromHandleOfClass(uint32_t handle, const char16_t* className, const char16_t* baseClassName);
void uiXuiSceneInterruptTransitions(uint32_t scene);
void uiXuiDestroyObject(uint32_t object);

// XuiSystem_c::OpenScene(system, id, data, user, owner, a, b, c, d, e, f) (sub_82299FF8): a ui scene opened. (As in
// scene_pinata_pending.h.)
uint32_t uiXuiSystemOpenScene(uiXuiSystem_s* system, uint32_t id, const void* data, uint32_t user, void* owner, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f);

// XuiClass_Scene__Close(scene) (sub_82293290), XuiClass_Scene__CloseImmediately(scene, fromHandle) (sub_82293350) and
// XuiClass_Scene___MeCloseFromHandle(instance) (sub_822933B8).
uint32_t XuiClass_Scene__Close(uiXuiScene_s* self);
void XuiClass_Scene__CloseImmediately(uiXuiScene_s* self, uint32_t fromHandle);
void XuiClass_Scene___MeCloseFromHandle(void* instance);

// XuiElementSetShow::SetShow(handle, show) (sub_825C4018).
void XuiElementSetShow(uint32_t element, uint32_t show);



// XuiClass_Scene_Pinata::_MeGetButtonMenuProxy(scene) (sub_825C57A0) and XuiButtonMenuProxy::NotifyActionChange(proxy,
// scene, action) (sub_825E4B90, native in ui_xui_ingame_buttonmenu_proxy.cpp).
XuiButtonMenuProxy_s* XuiClass_Scene_Pinata___MeGetButtonMenuProxy(uiXuiScenePinata_s* self);
void XuiButtonMenuProxy__NotifyActionChange(XuiButtonMenuProxy_s* proxy, uint32_t scene, uint32_t action);

// Border::_MePlayAppearSwoopIn (sub_825E1EF8, native on the Border scene, ui_xui_ingame_border.h): the garden's name
// border (a MateMiniGameBorder, ui_xui_ingame_mateminigameborder_types.h) swoops in.
struct uiBorder_s;
void Border___MePlayAppearSwoopIn(uiBorder_s* self);

// The shop border (a ShopBorder XUI object, whose fields the shops read through its own type,
// ui_xui_ingame_shop_border_types.h). ShopBorder::_MeSetSubstate(border, substate) (sub_82631C60) is native on the
// ShopBorder scene (ui_xui_ingame_shop_border.h).
struct uiShopBorder_s;
void ShopBorder___MeSetSubstate(uiShopBorder_s* self, uint32_t substate);

// BouncerBoard::meSetSpeciesShown(tag, shown) (sub_825E2418; native in ui_xui_ingame_border.cpp).
void BouncerBoard__meSetSpeciesShown(int32_t tag, uint32_t shown);

// uiLocTextArgListInit() (sub_825B4F30), uiLocTextArgListAddTextArg (sub_825B5128) and uiLocTextArgListRelease
// (sub_825B4F78). (As in bif_pending.h.)
uiLocTextArgList_s* uiLocTextArgListInit();
uint32_t uiLocTextArgListAddTextArg(uiLocTextArgList_s* list, const char16_t* text, uint32_t length);
void uiLocTextArgListRelease(uiLocTextArgList_s* list);

// uiGameGetImageFromTag(tag, image) (sub_825B4698), uiGameShopCalloutGetCost(avatar) (sub_825B0C40),
// uiGameShopOpenService(kind, a, b) (sub_825B3508), uiGameShowCredits(a) (sub_825B43D8) and uiSystemMessageHandler(msg)
// (sub_8228E258). (As in entity_avatar_pinata_bag_pending.h, entity_strategy_pending_id02.h and award_pending.h.)
uint32_t uiGameGetImageFromTag(int32_t tag, uint8_t* image);
uint32_t uiGameShopCalloutGetCost(avatar::avatarInst_s* avatar);
void uiGameShopOpenService(uint32_t kind, void* a, void* b);
void uiGameShowCredits(uint32_t user);
uint32_t uiSystemMessageHandler(void* msg);

}  // namespace detip::native::ui
