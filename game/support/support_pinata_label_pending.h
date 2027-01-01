#pragma once

// support_pinata_label, native: what the pinata label files (the label and its net sync, the impact files, the audio
// net sync and the leaderboards) call that has no native version yet. Declared only, with the guest symbol each stands
// for; they get their definitions when their modules go native.
//
// Fields the original reads inline from structures that have no native layout yet (the garden, a player and its
// profile, a cursor, the session, the live users) and guest globals other modules own are declared as accessors with
// the offset or address the original uses. The leaderboard module's read and write come from game/leaderboard, since the
// journal's read and write workspaces hold them in place. Declarations other pending headers already have are repeated
// here word for word.
//
// The Xbox services go through interfaces of our own: the Vision camera through platform::camera (platform_camera.h,
// a console with no camera plugged in), overlapped status, events and Live through platform and platform::online, the
// label's offscreen drawing and its textures through render, the vision scene through ui, its bell through audio.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/audio/audio.h"  // audioCueIdGetToken, audioPrepare2d, audioCueSetVolume, audioCuePlayPrepared
#include "game/db/db_types.h"
#include "game/ds/ds_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ambienttune.h"
#include "game/leaderboard/leaderboard.h"  // the leaderboard read and write the journal's workspaces hold in place
#include "game/ml/ml_net/ml_net.h"
#include "game/obj/obj_types.h"
#include "game/pinataobj/pinataobj.h"
#include "game/scene/scene_fwd.h"
#include "game/support/support_pinata_label_types.h"
#include "game/ui/ui_xui/ui_xui_pinata.h"
#include "ml/ml_types.h"
#include "platform/platform_camera.h"
#include "platform/platform_win32.h"
#include "render/render_types.h"

namespace detip::native::app {

struct appScene_s;  // a scene (sceneMainWorkspace_s)

}  // namespace detip::native::app

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::cursor {

struct cursorMain_s;    // the scene's cursors (+2280 of the pinata workspace)
struct cursorInst_s;    // a player's cursor
struct cursorMarker_s;  // a cursor's marker (+224)

}  // namespace detip::native::cursor

namespace detip::native::entity {

struct entityAvatarFxExplodePartsParams_s;  // what an explode parts effect is made from

}  // namespace detip::native::entity

namespace detip::native::garden {

struct gardenMain_s;  // a garden

}  // namespace detip::native::garden

namespace detip::native::model {

struct modelInst_s;  // a drawn model (glModel_s)

}  // namespace detip::native::model

namespace detip::native::gl {

struct glModel_s;             // a model instance (stage 1 game/gl/gl_model)
struct glModelTexOverride_s;  // a texture of a model replaced

}  // namespace detip::native::gl

namespace detip::native::live {

struct liveSessionInst_s;  // a session of the session workspace (stage 1 game/live)
struct liveMsgAddress_s;   // a machine's address
struct liveMsg_s;          // a received live message
struct netPackInst_s;      // a net pack table

}  // namespace detip::native::live

namespace detip::native::pinatajuice {

struct pinatajuiceInst_s;

}  // namespace detip::native::pinatajuice

namespace detip::native::player {

struct playerInst_s;     // a player
struct profileInst_s;    // a player's profile (+7792)
struct playerHistory_s;  // a player's history of events

}  // namespace detip::native::player

namespace detip::native::thread {

struct threadMsg_s;  // a message between game threads: a 16 byte header, then its payload

}  // namespace detip::native::thread

namespace detip::native::ui {

struct uiVisionCard_s;  // a vision card as the ui lays it out (ui_xui_pinata_types.h)

// meVisionEncodeCard(card, cursor, remaining) (sub_8264DD38): every field the card holds written as its opcode and
// value. (As in ui_xui_pinata.h.)
void meVisionEncodeCard(uiVisionCard_s* card, char** cursor, uint32_t* remaining);

}  // namespace detip::native::ui

namespace detip::native::d3dx {

// D3DXMatrixRotationQuaternion(out, q) (sub_82711DD0), D3DXMatrixTranslation(out, x, y, z) (sub_82711A10),
// D3DXMatrixMultiply(out, a, b) (sub_827113F0) and D3DXMatrixTranspose(out, m) (sub_82711570). (As in cam_pending.h.)
ml::mlMtx44* D3DXMatrixRotationQuaternion(ml::mlMtx44* out, const ml::mlQuat* q);
ml::mlMtx44* D3DXMatrixTranslation(ml::mlMtx44* out, float x, float y, float z);
ml::mlMtx44* D3DXMatrixMultiply(ml::mlMtx44* out, const ml::mlMtx44* a, const ml::mlMtx44* b);
ml::mlMtx44* D3DXMatrixTranspose(ml::mlMtx44* out, const ml::mlMtx44* m);

}  // namespace detip::native::d3dx

namespace detip::native::ml {

// mlMtxPerspective(out, fovY, aspect, nearZ, farZ) (rex_mlMtxPerspective_82247408): fovY in degrees. (As in
// cam_pending.h.)
void mlMtxPerspective(mlMtx44* out, float fovY, float aspect, float nearZ, float farZ);

}  // namespace detip::native::ml

namespace detip::native::render {

// D3DDevice_CreateTexture(width, height, depth, levels, usage, format, pool, type) (0x8265C168): a texture the game
// draws into, made in the renderer.
TextureId CreateGameTexture(uint32_t width, uint32_t height, uint32_t depth, uint32_t levels, uint32_t usage, uint32_t format, uint32_t pool, uint32_t type);

// The device's pixel shader float constant `index` (D3DDevice +6016 for 0, +6032 for 1) written and the device's dirty
// mask's top bit set, as the label drawing inlines it.
void SetPixelShaderConstant(uint32_t index, const ml::mlVec4& value);

}  // namespace detip::native::render

namespace detip::native::db {

// dbTextureCreateDbTextureFromExistingD3DTexture(d3dTexture, texture): a db texture made around a renderer texture
// (into texture when given, else allocated).
dbTexture_s* dbTextureCreateDbTextureFromExistingD3DTexture(render::TextureId d3dTexture, dbTexture_s* texture);

}  // namespace detip::native::db

namespace detip::native::ui {

// The offscreen drawing the label is made with: uiOffscreenBegin(rect), uiOffscreenDrawTexture(rect, header, a, b,
// constants) and uiOffscreenResolve(header).
void uiOffscreenBegin(const support::supportPinataLabelRect_s* rect);
void uiOffscreenDrawTexture(const support::supportPinataLabelRect_s* rect, render::TextureRef header, uint32_t a, uint32_t b, uint32_t constants);
void uiOffscreenResolve(render::TextureRef header);

// The label editor's texture lists: TagEditor_TextureList::Create(list, name, element) and
// TagEditor_TextureList::CreateFromTwoLists(list, colouredName, plainName) fill a list with texture list entries (as in
// ui_xui_ingame_tageditor.h). The entries are uiTagEditorTextureList_s (ui_xui_ingame_tageditor_types.h).
void TagEditor_TextureList__Create(ds::dsList2_s* list, const char* name, uint32_t element);
void TagEditor_TextureList__CreateFromTwoLists(ds::dsList2_s* list, const char* colouredName, const char* plainName);

// The shared text buffer (g_uiTextBuffer, 0x83E9F4B0, 2048 characters) text is printed into for the UI.
inline constexpr uint32_t kTextBufferSize = 2048;
char16_t* uiGetTextBuffer();

// uiLocTextGetFormattedTime(seconds) (sub_8228DBB8): a time as text. (Native in game/ui/ui_loctext.h.)
const char16_t* uiLocTextGetFormattedTime(float seconds);

// uiLocTextGetText(aid, group, name) (sub_8228D9B8).
const char16_t* uiLocTextGetText(const char* aid, const char* group, const char* name);

// uiGameGetIngameAllsObj() (as game/ui/ui_game.h has it) and uiGameCanDoCursorAction(a) (sub_825AF3F0).
void* uiGameGetIngameAllsObj();
uint32_t uiGameCanDoCursorAction(uint32_t a);

// The can do set the queries read and a set's open menu count (its +0x10). (As in game/ui/ui_game.h.)
int32_t uiGameCanDoGetCurrentSet();
int32_t uiGameCanDoGetMenuCount(int32_t set);

// The XUI system the vision scene opens in (XuiSystem_c at 0x83DBD4C0 +40, null until it exists): a scene opened with
// the signed in user under an owner (XuiSystem_c::OpenScene, its handle manager id given back), the XUI handle behind
// such an id (XuiHandleManager_c_GetObj, carried as a pointer as this module's other scene calls take it), the object
// behind a handle (XuiObjectFromHandle), a class found by name (XuiFindClass), a scene's transitions interrupted and
// played back (XuiSceneInterruptTransitions, XuiScenePlayBackFromTransition) and an element shown or hidden
// (XuiElementSetShow). The signed in user beside the system (+44 of 0x83DBD4C0) is the user whose cards apply.
bool uiSystemIsReady();
int32_t uiSceneOpen(uint32_t sceneId, void* owner);
void* uiHandleGetObject(int32_t id);
void* uiObjectFromHandle(void* handle);
void* uiFindClass(const char16_t* name);
void uiSceneInterruptTransitions(void* scene);
void uiScenePlayBackFromTransition(void* scene);
void uiElementSetShow(uint32_t element, uint32_t show);
uint32_t uiSystemGetSignedInUser();

// The vision scene's (uiVision_s) three light elements (+476, +480 and +484: red, amber and green) and the owner it was
// opened under (+12, the in game alls object). Read inline.
uint32_t uiVisionSceneGetLight(void* scene, uint32_t light);
avatar::avatarInst_s* uiVisionSceneGetAllsObj(void* scene);

}  // namespace detip::native::ui

namespace detip::native::game {

// gameAssetRefGetAid(label, aid) (sub_822215D8): the assetId_s label stands for, or a cleared one and false. (As in
// asset_pending.h.)
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);

// gameEventSendCharacterFromTable(character, line, avatar, allsObj, subject, c). (As in entity_scenecontrol_pending.h.)
uint32_t gameEventSendCharacterFromTable(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, avatar::avatarInst_s* subject, uint32_t c);

}  // namespace detip::native::game

namespace detip::native::thread {

// threadMsgCreate(msgId, destination, msgPtr) (sub_8228D690): a new message to the thread, its mailbox left locked.
void threadMsgCreate(uint32_t msgId, uint32_t destination, threadMsg_s** msg);

// threadMsgSend(msg), inlined by the original: the destination mailbox's nested lock released and its event set.
void threadMsgSend(threadMsg_s* msg);

// threadMsg_s.msgId (+4) and the payload after the header (+16). Read inline.
void* threadMsgGetPayload(threadMsg_s* msg);

}  // namespace detip::native::thread

namespace detip::native::app {

// The scene workspace's units (0x83D26F70, five of 504 bytes from +144): a unit's scene (+4) and its scene type
// (appSceneId_e, +16). Read inline. (Also in obj_pending.h.)
appScene_s* appSceneWorkspaceGetUnitScene(uint32_t unit);
int32_t appSceneWorkspaceGetUnitType(uint32_t unit);

// The scene workspace's current unit (its +0xC64, 0x83D27BD4) and that unit's scene (+4): null when either is. Read
// inline.
appScene_s* appSceneWorkspaceGetCurrentScene();

// Me_24's seconds (0x82C34530, the tick counter's word at +8): the game clock. Read inline. (As in db_pending.h.)
float appGetGameSeconds();

// The scene's pinata workspace (+18944) and whether the scene shows (+132, 1 while it does). Read inline.
scene::scenePinata_s* appSceneGetPinata(const appScene_s* scene);
int32_t appSceneGetShowing(const appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::scene {

// The pinata workspace's cursors (+2280). Read inline.
cursor::cursorMain_s* scenePinataGetCursors(scenePinata_s* pinata);

// sceneMainPinataStallUntilGraphicsThreadIdle(scene).
void sceneMainPinataStallUntilGraphicsThreadIdle(app::appScene_s* scene);

// sceneAvatarRemoveInstX(avatar) (sub_8225D888): the avatar taken out of its scene.
void sceneAvatarRemoveInstX(avatar::avatarInst_s* avatar);

}  // namespace detip::native::scene

namespace detip::native::cursor {

// cursorMainGetCursor(cursors, key) (sub_822CC598): the cursor of a session key, null for none. (As in
// pinataactor_accessory_pending.h.)
cursorInst_s* cursorMainGetCursor(cursorMain_s* cursors, uint8_t key);

// The cursors' first cursor (+20). Read inline.
cursorInst_s* cursorMainGetFirstCursor(cursorMain_s* cursors);

// A cursor's marker (+224), whether it is driven by another box (+1280) and that box's player key (+173), and the word
// at +8 the card code send tests. Read inline.
cursorMarker_s* cursorInstGetMarker(cursorInst_s* cursor);
int32_t cursorInstGetIsRemote(const cursorInst_s* cursor);
uint8_t cursorInstGetRemoteKey(const cursorInst_s* cursor);
int32_t cursorInstGetWord8(const cursorInst_s* cursor);

// cursorMarkerSetWaitingForLiveReply(marker, waiting, a) (sub_822E05D0).
void cursorMarkerSetWaitingForLiveReply(cursorMarker_s* marker, uint32_t waiting, uint32_t a);

}  // namespace detip::native::cursor

namespace detip::native::garden {

// gardenMainGetGarden() (sub_824E10D8): the garden being played.
gardenMain_s* gardenMainGetGarden();

// The garden's label workspace (+19208). Read inline.
support::supportPinataLabelWorkspace_s* gardenMainGetLabelWorkspace(gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::player {

// playerInstGetFromKey(key) (sub_8223C0F8), and the player's key, its first byte. Read inline. (As in
// avatar_pending.h.)
playerInst_s* playerInstGetFromKey(uint32_t key);
uint8_t playerInstGetKey(const playerInst_s* player);

// The player the pinata code talks to: the tutorial's player while the tutorial or just for fun mode runs and it has
// one, else the local player (the player workspace at 0x83DBED4C: +4, +24, +48 and +52). Inlined by the original.
// (As in pinataactor_body_pending.h.)
playerInst_s* playerInstGetCurrentPlayer();

// The player workspace at 0x83DBED4C: the local player (+4), the tutorial player (+24), the tutorial flag (+48) and the
// just for fun flag (+52). (As in pinataactor_accessory_pending.h.)
playerInst_s* playerInstGetLocalPlayer();
playerInst_s* playerInstGetTutorialPlayer();
int32_t playerInstGetTutorialFlag();
int32_t playerInstGetJustForFunFlag();

// A player's profile at +7792. (As in diggablesurface_pending.h.)
profileInst_s* playerInstGetProfile(const playerInst_s* player);

// A player's history (+64). (As in pinataactor_body_pending.h.)
playerHistory_s* playerInstGetHistory(const playerInst_s* player);

// playerHistoryGetEventCount(history, event, tag) (sub_8252BC00). (Also in generator2_pending.h.)
uint32_t playerHistoryGetEventCount(const playerHistory_s* history, uint32_t event, int32_t tag);

// A player's money (+4), score (+20) and the value of the session board (+7796). Read inline.
uint32_t playerInstGetMoney(const playerInst_s* player);
uint32_t playerInstGetScore(const playerInst_s* player);
uint32_t playerInstGetSessionBoardValue(const playerInst_s* player);

// A profile's saved label (+36). Read and written inline.
support::supportPinataLabelRawData_s* profileInstGetLabel(profileInst_s* profile);

}  // namespace detip::native::player

namespace detip::native::live {

inline constexpr uint32_t kSessionKeyCurrent = 101;

// The session instance of a session key (the current one for 101), null for none, as retail inlines it. (As in
// asset_pending.h.)
liveSessionInst_s* liveSessionsGetInstance(uint32_t key);

// The session workspace's current session (g_liveSessions +20) and the session of the default key (+28). Read inline.
liveSessionInst_s* liveSessionsGetCurrent();
liveSessionInst_s* liveSessionsGetDefault();

// A session's fields. (As in asset_pending.h.)
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
liveMsgAddress_s* liveSessionInstGetHostAddress(liveSessionInst_s* session);
struct liveSessionGroup_s;     // a session's member group
struct liveNetworkAddress_s;   // a network address
liveSessionGroup_s* liveSessionInstGetMembers(liveSessionInst_s* session);
int32_t liveSessionInstGetMemberCount(const liveSessionInst_s* session);
uint8_t liveSessionInstGetMemberKey(const liveSessionInst_s* session, int32_t index);
int32_t liveSessionInstIsMemberConnected(const liveSessionInst_s* session, uint8_t member);

// A session's mode (+12; the same word as its state), whether this box hosts it (+484), its user (+80) and the Live
// session handle its leaderboard writes flush (the word the write's +36 points to). Read inline.
int32_t liveSessionInstGetHosting(const liveSessionInst_s* session);
uint32_t liveSessionInstGetUser(const liveSessionInst_s* session);

// liveSessionInstIsHosting(session) (sub_821C2158). (As in pinataactor_pending.h.)
uint32_t liveSessionInstIsHosting(uint32_t session);

// liveSessionInstIsClient(session) (sub_821C21A8). (As in pinataactor_body_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);

// liveSessionInstIsMultiplayerGame(session) (sub_8223A0D0). (As in entity_scenecontrol_misc_pending.h.)
int32_t liveSessionInstIsMultiplayerGame(uint32_t session);

// liveSessionGroupSendMessage(session, mode, target, a, msgId, channel, header, buffer, bits, b): a message sent to the
// session's boxes (mode 2 every box, 1 the target alone).
uint32_t liveSessionGroupSendMessage(liveSessionInst_s* session, uint32_t mode, uint32_t target, uint32_t a, uint32_t msgId, uint32_t channel, const void* header, const void* buffer, uint32_t bits, uint32_t b);

// liveSessionGroupGetAddress(members, member) (sub_82235540): the address of a member, null for none. (As in
// asset_pending.h.)
liveNetworkAddress_s* liveSessionGroupGetAddress(liveSessionGroup_s* group, uint32_t key);

// meLiveSessionGroupSendToSingleBox(session, a, address, b, msgId, channel, header, buffer, bits, c) (sub_822342A0): a
// message sent to one box. (asset_pending.h declares its last four as data, c, d and e; the original passes a header,
// the buffer and its bits as liveMsgsOutboxSendEx does.)
uint32_t meLiveSessionGroupSendToSingleBox(liveSessionInst_s* session, uint32_t a, void* address, uint32_t b, uint32_t msgId, uint32_t channel, const void* header, const void* buffer, uint32_t bits, uint32_t c);

// liveMsgsOutboxSendEx(a, sessionKey, b, msgId, channel, header, buffer, bits, address, c, d, e, f) (sub_82230E28). (As
// in asset_pending.h.)
uint32_t liveMsgsOutboxSendEx(uint32_t a, uint32_t sessionKey, uint32_t b, uint32_t msgId, uint32_t channel, const void* header, const void* buffer, uint32_t bits, void* address, uint32_t c, uint32_t d, uint32_t e, uint32_t f);

// meLiveMsgsInstGetDataBuffer(clear) (sub_8222ED40), the buffer let go (inlined), and
// liveMsgsInstUnpackUsingStaticBufferForEx(msg, header, buffer, a, msgOffset) (sub_822308F0). (As in asset_pending.h.)
void* meLiveMsgsInstGetDataBuffer(uint32_t clear);
void meLiveMsgsInstReleaseDataBuffer(void* buffer);
uint32_t liveMsgsInstUnpackUsingStaticBufferForEx(liveMsg_s* msg, uint8_t* header, void* buffer, uint32_t a, uint32_t msgOffset);

// The header pack of a live message (liveMsgsInst, 0x83D3C9B8), whose first field is the message id. (As in
// asset_pending.h.)
netPackInst_s* liveMsgsInstGetHeaderPack();

// The live users (0x82C4AC70): the signed in user (+4, -1 for none) and per user (72 bytes from +16) whether its slot
// holds a user (+0, as liveUserGroupIsUserSet), its XUID (+48) and its sign in state (+56, 2 signed in to Live). Read
// inline.
inline constexpr int32_t kUserSignedInLive = 2;
int32_t liveUserGroupGetSignedInUser();
int32_t liveUserGroupIsUserSet(uint32_t user);
uint64_t liveUserGroupGetXuid(uint32_t user);
int32_t liveUserGroupGetSignInState(uint32_t user);

// liveUserGroupGetSessionKey(user, sessionKey) (sub_8223EA30). (As in asset_pending.h.)
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t sessionKey);

}  // namespace detip::native::live

namespace detip::native::net {

// netPackInstCompressTo(pack, buffer, data, a, bitOffset) (sub_8224E998) and netPackInstCompressFrom(pack, buffer,
// data, a, bitOffset) (sub_8224EAE0). (As in asset_pending.h.)
void netPackInstCompressTo(live::netPackInst_s* pack, void* buffer, const void* data, uint32_t a, uint32_t bitOffset);
void netPackInstCompressFrom(live::netPackInst_s* pack, const void* buffer, void* data, uint32_t a, uint32_t bitOffset);

// A pack's size in bits (its word at +8). (As in asset_pending.h.) And the bits its first entry takes (the word at +4
// of the entry its +4 points to).
uint32_t netPackInstGetBits(const live::netPackInst_s* pack);
uint32_t netPackInstGetFirstEntryBits(const live::netPackInst_s* pack);

// netPackPinataCompressBoolFrom(buffer, value, bit) (sub_824F9E78), netPackCommonCompressSessionKeyFrom(buffer, key,
// bit) (sub_8224E8C8) and netPackCommonAvatarFrom(buffer, id, bit, a) (sub_822228D0). (As in pinataactor_pending.h.)
uint32_t netPackPinataCompressBoolFrom(const uint8_t* buffer, uint32_t* value, uint32_t bit);
uint32_t netPackCommonCompressSessionKeyFrom(const uint8_t* buffer, uint8_t* key, uint32_t bit);
uint32_t netPackCommonAvatarFrom(const uint8_t* buffer, obj::gameIdComplete_s* id, uint32_t bit, uint32_t a);

// netPackCommonAvatarTo(buffer, id, extraOffset, global) (sub_822227E8): an object's game id; the bits written. (As in
// avatar_pending.h.)
uint32_t netPackCommonAvatarTo(uint8_t* buffer, const obj::gameIdComplete_s* id, uint32_t extraOffset, uint32_t global);

// netPackCommonStringTo(text, size, buffer, bit) and netPackCommonStringFrom(text, size, buffer, bit): a string of at
// most size characters; *bit moves past it.
void netPackCommonStringTo(const char* text, uint32_t size, uint8_t* buffer, uint32_t* bit);
void netPackCommonStringFrom(char* text, uint32_t size, const uint8_t* buffer, uint32_t* bit);

// The packs these files pack with, read inline: the label pack workspace (0x83DC1B18; its element pack 16 bytes on) and
// the DOV1 one (0x83DC1AF8), the pinata workspace's bool pack (0x83DBE370 + 80), hit points pack (+192) and impact sound
// pack (+624), the common workspace's int pack (0x83D3CC18, which the session key and card code messages use), the
// ambient tune pack (0x83DBF958), and the word at +64 of the live position pack holder (0x83D3CB0C) the position
// packing is given with the bits a packed position takes (0x83D3CB10).
live::netPackInst_s* netPackGetLabelPack();
live::netPackInst_s* netPackGetLabelElementPack();
live::netPackInst_s* netPackGetLabelDov1Pack();
live::netPackInst_s* netPackGetLabelDov1ElementPack();
live::netPackInst_s* netPackGetPinataBoolPack();
live::netPackInst_s* netPackGetPinataHitPointsPack();
live::netPackInst_s* netPackGetPinataImpactSfxPack();
live::netPackInst_s* netPackGetCommonIntPack();
live::netPackInst_s* netPackGetAmbientTunePack();
uint32_t mlNetPosGetPackHolderWord();
uint32_t mlNetPosGetPackedBits();

}  // namespace detip::native::net

namespace detip::native::gl {

// glModelTexOverrideAlloc(model, name) (sub_822241E0) and glModelTexOverrideReplaceTexture(override, texture, frame)
// (sub_82224328). (As in asset_pending.h.)
glModelTexOverride_s* glModelTexOverrideAlloc(model::modelInst_s* model, const char* name);
void glModelTexOverrideReplaceTexture(glModelTexOverride_s* override, void* texture, uint32_t frame);

// glStringCompare(a, b) (sub_822276D0): 0 when the strings match. (As in actor_body_pending.h.)
int32_t glStringCompare(const char* a, const char* b);

// glTickerWorkspace_s.secs (the float at 0x83D30254): the frame's length in seconds. Read inline. (As in
// asset_pending.h.)
float glTickerGetSecs();

}  // namespace detip::native::gl

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) and strncat_s(dst, size, src, count) (the CRT's). (As in asset_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);
int32_t strncat_s(char* dst, uint32_t size, const char* src, uint32_t count);

}  // namespace detip::native::libcmt

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (sub_821EBC08). (As in actor_body_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::pinataavatar {

// pinataavatarImpactPlayImpactSfx(avatar, a, user, cursor) (sub_82512B58): the impact sound of the cursor, the user's
// when none is given. (As in pinataavatar.h.)
void pinataavatarImpactPlayImpactSfx(avatar::avatarInst_s* avatar, uint32_t a, int32_t user, cursor::cursorInst_s* cursor);

}  // namespace detip::native::pinataavatar

namespace detip::native::support {

// The leaderboard workspaces, which hold the leaderboard module's read and write in place.

// One read request of the journal (1792 bytes, from +960 of the reads): started, the read's kind (0 the XUIDs' stats,
// 1 to 3 the rows around a XUID, a rank or a rating; a rank window is 2), the board, the XUIDs to read, the rows to read
// and the pivots of the kinds 1 to 3, whether the slot is taken, its number and the leaderboard read itself.
struct supportPinataLeaderboardRequest_s {
  uint32_t started;
  uint32_t unknown_04;
  uint32_t kind;
  int32_t board;
  uint32_t xuidCount;
  uint32_t unknown_14;
  uint64_t xuids[leaderboard::kReadXuids];
  uint32_t rows;
  uint32_t unknown_344;
  uint64_t pivotXuid;    // +0x348 kind 1
  uint32_t pivotRank;    // +0x350 kind 2
  uint32_t unknown_354;
  uint64_t pivotRating;  // +0x358 kind 3
  uint8_t taken;
  uint8_t unknown_361[3];
  uint32_t number;
  leaderboard::leaderboardRead_s read;
};

inline constexpr uint32_t kLeaderboardRequests = 2;

// The journal's leaderboard reads (0x83D1BFE8): the read mode (+160), the last request number (+168), the local user's
// rank on every board (+172) and the two requests (+960).
struct supportPinataLeaderboardReads_s {
  uint8_t unknown_000[160];
  int32_t mode;
  int32_t users;  // +0xA4 the leaderboards read controllers in the scenes, counted as they start and end
  uint32_t lastRequest;
  uint32_t ranks[kLeaderboardBoards];
  supportPinataLeaderboardRequest_s requests[kLeaderboardRequests];
};

// The leaderboard writes (0x83D1D1A8): the write mode (+160), the board the next tick queues first (+168), the state
// (+176: 0 idle, 1 writing, 2 flushing), the pending rows (+180), the batch being written (+2544), the leaderboard write
// (+2608), the pending and batch counts and the boards queued a tick.
inline constexpr uint32_t kLeaderboardBatch = 5;

struct supportPinataLeaderboardWrites_s {
  uint8_t unknown_000[160];
  int32_t mode;
  int32_t users;  // +0xA4 the leaderboards write controllers in the scenes, counted as they start and end
  uint32_t nextBoard;
  uint32_t unknown_0AC;
  uint32_t state;
  supportPinataLeaderboardPendingRow_s pending[kLeaderboardBoards];
  supportPinataLeaderboardPendingRow_s batch[kLeaderboardBatch];
  uint32_t unknown_A2C;
  leaderboard::leaderboardWrite_s write;
  uint32_t pendingCount;
  uint32_t batchCount;
  uint32_t boardsPerTick;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(supportPinataLeaderboardRequest_s) == 1792 && offsetof(supportPinataLeaderboardRequest_s, rows) == 832 && offsetof(supportPinataLeaderboardRequest_s, taken) == 864 && offsetof(supportPinataLeaderboardRequest_s, read) == 872);
static_assert(offsetof(supportPinataLeaderboardReads_s, mode) == 160 && offsetof(supportPinataLeaderboardReads_s, ranks) == 172 && offsetof(supportPinataLeaderboardReads_s, requests) == 960);
static_assert(offsetof(supportPinataLeaderboardWrites_s, state) == 176 && offsetof(supportPinataLeaderboardWrites_s, pending) == 180 && offsetof(supportPinataLeaderboardWrites_s, batch) == 2544);
static_assert(offsetof(supportPinataLeaderboardWrites_s, write) == 2608 && offsetof(supportPinataLeaderboardWrites_s, pendingCount) == 2672 && offsetof(supportPinataLeaderboardWrites_s, boardsPerTick) == 2680);
#endif

// The leaderboard tables, constant data of the original, filled natively from the installed data: the columns of each
// board (0x820D4BB8) and the nine column type texts (0x82BA4D60). The boards are support_pinata_label.h's.
const supportPinataLeaderboardColumns_s* supportPinataLeaderboardsGetColumns();
const supportPinataLeaderboardColumnName_s* supportPinataLeaderboardsGetColumnNames();



// meVisionUnscramble(bits, check) (sub_8264D7E0), meVisionBitsToHex(bits) (sub_8264D858), meVisionHexToBitString(text)
// (sub_8264D910), meVisionWriteBits(cursor, remaining, value, bits) (sub_8264D9C8) and meVisionDecodeCardString(code,
// sessionKey) (sub_8264D0A0): the card code's bit string work, with no stage 1 version. meVisionEncodeCard
// (sub_8264DD38) is the ui's (ui_xui_pinata.h).

// visionReadCardRecord(reader, cardReader, column) (0x8264F6F0): the column readers' callback; no stage 1 version.
uint32_t visionReadCardRecord(void* reader, visionCardReader_s* cardReader, visionColumnReader_s* column);

// Other support groups (merged at the end).

// supportPinataMsg_Send_ValueChanged(avatar) (sub_8258C040).
void supportPinataMsg_Send_ValueChanged(avatar::avatarInst_s* avatar);

// supportPinataMsg_Send_SetClearPlayerStat(stat, set) (sub_8258ADC8).
void supportPinataMsg_Send_SetClearPlayerStat(uint32_t stat, uint32_t set);

// supportPinataMsg_Send_SetClearPlayerStatForPlayer(stat) (sub_8258AC58).
void supportPinataMsg_Send_SetClearPlayerStatForPlayer(uint32_t stat);

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8).
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

// supportPinataMsg_Send_LoudNoise(pos, scene).
void supportPinataMsg_Send_LoudNoise(const ml::mlVec* pos, app::appScene_s* scene);

// supportPinataSaveGameAutoSaveToDefaultSpot(a, b, c, d).
uint32_t supportPinataSaveGameAutoSaveToDefaultSpot(uint32_t a, uint32_t b, uint32_t c, uint32_t d);

// supportPinataTagIsUsable(tag) (sub_825A2168), supportPinataTagClassify(tag) (sub_825A0818) and
// supportPinataTagIsTotemPiece(tag) (sub_825A1D70, native in support_pinata_tag.cpp).
int32_t supportPinataTagIsUsable(int32_t tag);
int32_t supportPinataTagClassify(int32_t tag);
uint32_t supportPinataTagIsTotemPiece(int32_t tag);

// supportPinataAnimalGetBaseTag(tag) (sub_8255A4E8).
int32_t supportPinataAnimalGetBaseTag(int32_t tag);

// supportPinataAvatarGetGardenRegionAtPosition(avatar).
uint32_t supportPinataAvatarGetGardenRegionAtPosition(avatar::avatarInst_s* avatar);

// supportPinataBootyCreateForAvatar(avatar).
void supportPinataBootyCreateForAvatar(avatar::avatarInst_s* avatar);

}  // namespace detip::native::support
