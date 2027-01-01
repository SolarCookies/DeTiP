#pragma once

// entity scenecontrol pinata competition, native: what the race (competitionrace2), the competition lobby
// (competitionlobby2), the competition manager and the competition sounds call that has no native version yet.
// Declared only, with the guest symbol each stands for; they get their definitions when their modules go native.
//
// Fields the original reads inline from structures with no native layout yet (the competitor avatar and the prop the
// entity agents convert, the live sessions, the competition workspace, the XUI scenes of the competition, the cutscene,
// the stats record) are declared as accessors with the offset or address the original uses; a few globals of other
// modules with a known shape (the competition workspace, the game's live session) as structs with the fields the
// competition code reads. Calls into other files of this module are marked "(native in this module: <stage 1 file>)".
// The race's draw needs the renderer's records (namespace render at the end).

#include <cstdint>

#include "game/audio/audio.h"
#include "game/avatar/avatar_types.h"
#include "game/game_live/game_live_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "game/support/support_pinata/support_pinata_create_ida.h"
#include "game/support/support_pinata_garden_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_game_state_types.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "ml/ml_types.h"
#include "platform/platform_win32.h"
#include "render/render_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::anim {

struct animMixer_s;       // an avatar's animation mixer (game/anim)
struct animTable_s;       // an animation table
struct animTableEntry_s;  // one of its entries

}  // namespace detip::native::anim

namespace detip::native::asset {

struct assetDbPackageManagerLoadUnit_s;  // a load unit of the package manager (game/asset)

}  // namespace detip::native::asset

namespace detip::native::cam {

struct camVirt_s;  // a virtual camera (game/cam)

}  // namespace detip::native::cam

namespace detip::native::cutscene {

struct cutsceneStackNode_s;       // a playing cutscene (stage 1 game/cutscene)
struct cutsceneMainWorkspace_s;  // a scene's cutscenes

}  // namespace detip::native::cutscene

namespace detip::native::db {

struct dbModel_s;    // a model asset (game/db)
struct dbTexture_s;  // a texture asset

}  // namespace detip::native::db

namespace detip::native::fx {

struct effectNode_s;        // a scene's effect list (game/fx)
struct effectScreenBlur;  // the screen blur effect (stage 1 game/fx, effectScreenBlur)

}  // namespace detip::native::fx

namespace detip::native::gl {

struct glModelTexOverride_s;  // a texture of a model replaced (stage 1 game/gl)

}  // namespace detip::native::gl

namespace detip::native::live {

struct liveConnection_s;    // a member's connection (stage 1 game/live)
struct liveSessionGroup_s;  // a session's members (68 bytes a member)
struct liveSessionInst_s;   // a live session
struct netPackInst_s;       // a net pack (stage 1 game/net)

}  // namespace detip::native::live

namespace detip::native::marker {

struct markerList_s;  // a level's markers (game/marker)

}  // namespace detip::native::marker

namespace detip::native::ml {

struct mlInfSprSystem_s;  // a verlet system (ml)

}  // namespace detip::native::ml

namespace detip::native::model {

struct modelInst_s;  // a drawn model (glModel_s, stage 1 game/gl)

}  // namespace detip::native::model

namespace detip::native::prim {

struct PrimAABox_s;  // an axis aligned box (game/prim)

}  // namespace detip::native::prim

namespace detip::native::rendermanager {

struct rendermanagerScreenMaskManager_s;  // the pinata render manager (stage 1 game/rendermanager)

}  // namespace detip::native::rendermanager

namespace detip::native::scene {

struct sceneRenderManagerWorkspace_s;  // a scene's render jobs (scene_main_types.h)
struct sceneStreamStack_s;             // a stack of stream refs (scene_sfx_types.h)
struct sceneStreamWorkspace_s;         // the scene's streams
struct sceneSfxWorkspace_s;            // the scene's placed sounds

}  // namespace detip::native::scene

namespace detip::native::stats {

struct statsCommon_s;        // a stats record (game/stats)
struct statsManagerUnit_s;   // one loaded stats asset

}  // namespace detip::native::stats

namespace detip::native::ui {

using uiXuiHandle = uint32_t;  // as ui_xui_pending.h
struct uiXuiButton_s;

struct uiXuiButton_s;  // an XUI button object (XuiClass_Button_c)
struct uiCompetitionHud_s;         // the race's hud scene object (CompetitionHud)
struct uiCompetitionLobby_s;       // the competition lobby scene object (CompetitionLobby)
struct uiCompetitionLobbySlot_s;   // one of its four player slots (XuiCompetitionLobbySlot)
struct uiXuiClass_s;               // an XUI class
struct uiXuiHandleManager_s;       // an XUI system's handle manager
struct uiXuiScene_s;               // an XUI scene object (XuiClass_Scene)
struct uiXuiSystem_s;              // the XUI system the ui draws its scenes with

}  // namespace detip::native::ui

namespace detip::native::entity::scenecontrol {

struct competitionRace2Competitor_s;
struct competitionRace2RacerParams_s;
struct competitionRace2Tuning_s;
struct competitionRace2TrackItem_s;
struct entitySceneControlPinataCompetitionRace2Inst_s;

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::entity {

struct entityAvatarFxExplodePartsParams_s;  // what an explode parts effect is made from

}  // namespace detip::native::entity

namespace detip::native::support {

struct supportPinataLabel_s;

struct supportPinataClusteredSurface_s;

}  // namespace detip::native::support

// ---------------------------------------------------------------------------------------------------------------------
// The game's modules
// ---------------------------------------------------------------------------------------------------------------------

namespace detip::native::app {

// The scene's mode (sceneMainWorkspace_s +0x84; 9 while it goes away), its streams (+0xEF8), its placed sounds
// (+0xDB0), its cutscenes (+0xC48), the first node of its avatar list (+0x624, an avatar's avatarListNode), its render
// jobs (+0x1194) and the done callback it keeps (+0x42B0, written inline).
int32_t appSceneGetMode(const appScene_s* scene);
scene::sceneStreamWorkspace_s* appSceneGetStreams(appScene_s* scene);
scene::sceneSfxWorkspace_s* appSceneGetSfx(appScene_s* scene);
cutscene::cutsceneMainWorkspace_s* appSceneGetCutscenes(appScene_s* scene);
ds::dsLinkedListNode_s* appSceneGetFirstAvatarNode(const appScene_s* scene);
scene::sceneRenderManagerWorkspace_s* appSceneGetRenderManager(appScene_s* scene);
void appSceneSetDoneCallback(appScene_s* scene, void (*callback)(appScene_s* scene, uint32_t* mode));

}  // namespace detip::native::app

namespace detip::native::audio {

// The cue functions are native, on uint32_t sound handles: game/audio/audio.h (included above).

// audioWorkspaceSetDistanceScalar(listener, scalar) (sub_82A49800). The settings' distance scalar is native
// (audio.h's audioMainGetDistanceScalar).
void audioWorkspaceSetDistanceScalar(uint32_t listener, float scalar);

}  // namespace detip::native::audio

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (sub_821EBC08). (As in actor_mind_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::cutscene {

// cutsceneInstCreate(ws, aid, flags, scale, virt, avatar, useCamera) (sub_821F6988), cutsceneInstFree(cutInst, ws)
// (sub_821F6CC8), cutsceneInstTick(cutscene, camera, step) (sub_821F7130; nonzero once it ends) and
// cutsceneInstDraw(cutscene, a) (sub_821F7330). (As in entity_scenecontrol_pinata_mate_pending.h.)
cutsceneStackNode_s* cutsceneInstCreate(cutsceneMainWorkspace_s* ws, const uint8_t* aid, uint32_t flags, float scale, cam::camVirt_s* virt, avatar::avatarInst_s* avatar, int32_t useCamera);
void cutsceneInstFree(cutsceneStackNode_s* cutInst, cutsceneMainWorkspace_s* ws);
uint32_t cutsceneInstTick(cutsceneStackNode_s* cutInst, cam::camVirt_s* virt, float delta);
void cutsceneInstDraw(cutsceneStackNode_s* cutInst, int32_t cam);

// A cutscene's actors (+72, 120 bytes each with the avatar first; as in entity_scenecontrol_pinata_mate_pending.h),
// its time (+48) and its length (+56). Read inline. (Native in cutscene_access.cpp.)
avatar::avatarInst_s* cutsceneInstGetActor(const cutsceneStackNode_s* cutInst, int32_t index);
float cutsceneInstGetTime(const cutsceneStackNode_s* cutInst);
float cutsceneInstGetLength(const cutsceneStackNode_s* cutInst);

}  // namespace detip::native::cutscene

namespace detip::native::d3dx {

// D3DXMatrixTranslation(out, x, y, z) (sub_82711A10, render_D3DXMatrixTranslation). (As in cam_pending.h.)
ml::mlMtx44* D3DXMatrixTranslation(ml::mlMtx44* out, float x, float y, float z);

// D3DXMatrixMultiply(out, a, b) (sub_827113F0, render_D3DXMatrixMultiply): a times b; out may be either. (As in
// cam_pending.h.)
ml::mlMtx44* D3DXMatrixMultiply(ml::mlMtx44* out, const ml::mlMtx44* a, const ml::mlMtx44* b);

// D3DXMatrixTranspose(out, m) (sub_82711570, render_D3DXMatrixTranspose); out may be m. (As in cam_pending.h.)
ml::mlMtx44* D3DXMatrixTranspose(ml::mlMtx44* out, const ml::mlMtx44* m);

}  // namespace detip::native::d3dx

namespace detip::native::db {

// dbLayoutUnit_s (name proposed): a model's layout unit (meGetUnit(model, 10), sub_821FB3C0): the perimeter meshes
// around a race track (+12, 108 bytes each, +16 the count) and the long grass patches (+20, 104 bytes each, +24 the
// count). Raw asset records; the native loader fills them from the installed glb (docs/native_renderer.md 3.8).
// (meGetUnit itself is native in db.h.)
struct dbLayoutUnit_s;
int32_t dbLayoutUnitGetPerimeterCount(const dbLayoutUnit_s* unit);
int32_t dbLayoutUnitGetPatchCount(const dbLayoutUnit_s* unit);

// A perimeter mesh's or patch's geometry: its vertices (+40), indices (+72) and index count (+36); a patch's copies of
// its vertices (+28) and its bounds (+12). The renderer's buffers natively.
render::BufferId dbLayoutUnitGetPerimeterVertices(const dbLayoutUnit_s* unit, int32_t index);
render::BufferId dbLayoutUnitGetPerimeterIndices(const dbLayoutUnit_s* unit, int32_t index);
int32_t dbLayoutUnitGetPerimeterIndexCount(const dbLayoutUnit_s* unit, int32_t index);
render::BufferId dbLayoutUnitGetPatchVertices(const dbLayoutUnit_s* unit, int32_t index);
render::BufferId dbLayoutUnitGetPatchIndices(const dbLayoutUnit_s* unit, int32_t index);
int32_t dbLayoutUnitGetPatchIndexCount(const dbLayoutUnit_s* unit, int32_t index);
int32_t dbLayoutUnitGetPatchCopies(const dbLayoutUnit_s* unit, int32_t index);
const prim::PrimAABox_s* dbLayoutUnitGetPatchBounds(const dbLayoutUnit_s* unit, int32_t index);

// The renderer's texture of a texture asset at a frame (what dbTextureSetTextureFrame, sub_821FC798, binds).
render::TextureRef dbTextureGetFrameRef(const dbTexture_s* texture, uint32_t frame, render::Sampling sampling);

}  // namespace detip::native::db

namespace detip::native::entity {

// entityAvatarPinataCompetitor_meTakePlace(inst, effect, how) (sub_82327730), _meResetReactions(inst) (sub_82327380),
// _meKnock(inst) (sub_82327828), _meGetSpeed(inst, leftover) (sub_82326BC0), _meReleasePad(inst) (sub_82322F50),
// _meKillEffect(inst, slot) (sub_82326C60), _meCheer(inst) (sub_82327258), _meDisappoint(inst) (sub_823272D8),
// _mePlayRandomDisappointment(inst) (sub_82327198) and _meGetLocalPos(inst, pos, noOffset) (sub_82326AB0).
void entityAvatarPinataCompetitor_meTakePlace(avatar::avatarInst_s* inst, uint32_t effect, uint32_t how);
void entityAvatarPinataCompetitor_meResetReactions(avatar::avatarInst_s* inst);
void entityAvatarPinataCompetitor_meKnock(avatar::avatarInst_s* inst);
float entityAvatarPinataCompetitor_meGetSpeed(avatar::avatarInst_s* inst, uint32_t leftover);
void entityAvatarPinataCompetitor_meReleasePad(avatar::avatarInst_s* inst);
void entityAvatarPinataCompetitor_meKillEffect(avatar::avatarInst_s* inst, uint32_t slot);
void entityAvatarPinataCompetitor_meCheer(avatar::avatarInst_s* inst);
void entityAvatarPinataCompetitor_meDisappoint(avatar::avatarInst_s* inst);
void entityAvatarPinataCompetitor_mePlayRandomDisappointment(avatar::avatarInst_s* inst);
void entityAvatarPinataCompetitor_meGetLocalPos(avatar::avatarInst_s* inst, ml::mlVec* pos, uint32_t noOffset);

// entityAvatarPinataPropSetMode(prop, mode) (sub_82356FD0).
void entityAvatarPinataPropSetMode(avatar::avatarInst_s* prop, uint32_t mode);

// entityAvatarFxExplodePartsParamsInit(params, avatar) (sub_8220D388) and the size of its params (the original keeps them
// in its frame). (As in pinataactor_accessory_pending.h.)
void entityAvatarFxExplodePartsParamsInit(entityAvatarFxExplodePartsParams_s* params, avatar::avatarInst_s* avatar);
uint32_t entityAvatarFxExplodePartsParamsSize();

}  // namespace detip::native::entity

namespace detip::native::entity::scenecontrol {

// competitionRace2Finish(race) (sub_823B75F0) and competitionRace2ButtonPromptCallback(race, prompt, player)
// (sub_823B7470). (native in this module: stage 1 entity_scenecontrol_pinata_competitionshow.cpp)
void competitionRace2Finish(entitySceneControlPinataCompetitionRace2Inst_s* race);
void competitionRace2ButtonPromptCallback(entitySceneControlPinataCompetitionRace2Inst_s* race, uint32_t prompt, uint32_t player);

// creditsCompareWords(a, b) (sub_823BBB08) and creditsBorderSetSubState6() (sub_823BBB30). (native in this module:
// stage 1 entity_scenecontrol_pinata_credits.cpp)
int32_t creditsCompareWords(const void* a, const void* b);
void creditsBorderSetSubState6();

// meSetDoneCallback(scene, mode) (sub_82401068): the scene draws in mode 1. (native in this module: stage 1
// entity_scenecontrol_pinata_slotmachine.cpp)
void meSetDoneCallback(app::appScene_s* scene, uint32_t* mode);

// meSetupDirectXStuff(race) (sub_823B6BF8): the ground grid's render resources (the race's groundVertices,
// groundIndices, layoutTexture and bankTexture) made from the surface grid. (native in this module:
// entity_scenecontrol_pinata_competitionrace2_draw.cpp)
void meSetupDirectXStuff(entitySceneControlPinataCompetitionRace2Inst_s* race);

// competitionRace2TrackItemCreate(item, scale, pos, lane, distance) (sub_823AF6C0). (native in this module, its stage 1
// version is in entity_scenecontrol_pinata_competitionmanager.cpp: entity_scenecontrol_pinata_competitionmanager.h)
void competitionRace2TrackItemCreate(competitionRace2TrackItem_s* item, float scale, const ml::mlVec* pos, uint32_t lane, uint32_t distance);

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::fx {

// The screen blur made on an 80 byte block of operator new (effectScreenBlur__effectScreenBlur, sub_822187F8: manualTime
// and holdForever in r7 and r8, fadeInTime, holdTime and strength in f1 to f3), null when the block is not had; and the
// blur let go (its +76, holdForever, cleared by the race, which forgets it). (As in fx.h, native in
// fx_effect_screenblur.cpp.)
effectScreenBlur* effectScreenBlurNew(app::appScene_s* scene, uint32_t manualTime, uint32_t holdForever, float fadeInTime, float holdTime, float strength);
void effectScreenBlurRelease(effectScreenBlur* blur);

}  // namespace detip::native::fx

namespace detip::native::garden {

// gardenBudgetSetException(tag, tagClass) (sub_824DC068): the garden budget lifted for the tag's class while it is
// set; (1, 46) clears it. (As in marker_pending.h.)
void gardenBudgetSetException(int32_t tag, int32_t tagClass);

}  // namespace detip::native::garden

namespace detip::native::gl {

// glModelTexOverrideAlloc(model, name) (sub_822241E0), glModelTexOverrideReplaceTexture(override, texture, frame)
// (sub_82224328) and glModelTexOverrideUpdate(override, time) (sub_82224268). (As in asset_pending.h, with the model as
// the native gl model.)
glModelTexOverride_s* glModelTexOverrideAlloc(model::modelInst_s* model, const char* name);
void glModelTexOverrideReplaceTexture(glModelTexOverride_s* override, void* texture, uint32_t frame);
void glModelTexOverrideUpdate(glModelTexOverride_s* texOverride, float time);

// The texture an override shows (+8), read inline. (glModelTexOverrideRestore, the inlined part of
// glModelTexOverrideFree, is in gl_model.h.)
const void* glModelTexOverrideGetTexture(const glModelTexOverride_s* texOverride);

}  // namespace detip::native::gl

namespace detip::native::libcmt {

// sprintf_s(buffer, size, format, ...) (sub_82ADE598): the guest CRT's printf into size bytes. (As in asset_pending.h.)
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);

// wcsncpy_s(dst, size, src, count) (sub_82ADE758). (As in entity_scenecontrol_pinata_frontend_pending.h.)
int32_t wcsncpy_s(char16_t* dst, uint32_t size, const char16_t* src, uint32_t count);

}  // namespace detip::native::libcmt

namespace detip::native::light {

// The shadow caster list the frame draws from (g_shadowCasterListIndex, 0x82C495D0), read inline.
uint32_t lightShadowGetCasterListIndex();

}  // namespace detip::native::light

namespace detip::native::live {

// liveSessionInstIsHosting(session) (sub_821C2158), liveSessionGroupUserIsSet(session, key) (sub_8223A208),
// liveSessionInstIsActive(session) (sub_82239F10), liveSessionGroupUserGetTag(session, key) (sub_8223A330) and
// liveSessionGroupUserGetId(session, key) (sub_8223A2D8, the user's xuid).
uint32_t liveSessionInstIsHosting(uint32_t session);
int32_t liveSessionGroupUserIsSet(uint32_t session, uint32_t key);
int32_t liveSessionInstIsActive(uint32_t session);
const char16_t* liveSessionGroupUserGetTag(uint32_t session, uint32_t key);
uint64_t liveSessionGroupUserGetId(uint32_t session, uint32_t key);

// liveSessionSendMessage(group, mode, key, a, msgId, kind, b, buffer, bits) (sub_822340F8). Natively the message's data
// and its size.
uint32_t liveSessionSendMessage(uint32_t group, uint32_t mode, uint32_t key, uint32_t a, uint32_t msgId, uint32_t kind, const void* data, uint32_t dataSize, uint32_t bits);

// liveMsgsOutboxSendEx(storage, from, channel, msgId, properties, data, extra, extraBits, address, a, lock, terminate, d)
// (sub_82230E28): a message to one member's address. (As in asset_pending.h's garden spelling.)
uint32_t liveMsgsOutboxSendEx(uint32_t storage, uint32_t from, uint32_t channel, uint32_t msgId, uint32_t properties, const void* data, const void* extra, uint32_t extraBits, void* address, uint32_t a, uint32_t lock, uint32_t terminate, uint32_t d);

// liveMsgsInboxRegisterHandler(handler, min, max, iAmWhiteNoise, context) (sub_8222EF98): the handler of the message
// ids min to max, given the sender, the message, the bit its data starts at, the sender's address and the context; its
// handle back. liveMsgsInboxUnregisterHandler(handle) (sub_8222F038, which the race inlines). Native in game/live, as
// live.h and live_types.h declare them.
struct liveSessionUser_s;
struct liveNetworkAddress_s;
using liveMsgsInboxHandlerFunc = uint32_t (*)(liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address, void* context);
uint32_t liveMsgsInboxRegisterHandler(liveMsgsInboxHandlerFunc handler, uint32_t min, uint32_t max, int32_t iAmWhiteNoise, void* context);
void liveMsgsInboxUnregisterHandler(uint32_t id);

// liveMsgsInstUnpackUsingStaticBufferForEx(src, data, extra, extraBitsPtr, bitOffset) (sub_822308F0): a message's data
// into data and the rest of its bits into extra (native in game/live), and the live messages' net pack
// (g_liveMsgsInstNetpack, 0x83D3C9B8).
void liveMsgsInstUnpackUsingStaticBufferForEx(const uint8_t* src, void* data, uint8_t* extra, uint32_t* extraBitsPtr, uint32_t bitOffset);
netPackInst_s* liveMsgsGetNetPack();

// The live sessions (g_liveSessions, 0x82C4A4D8): the keys in use (a dsList2 at +0), the instance slot of a key (+20,
// a word a key; the running competition's is key 1, +24), and the running session's state word (+24's +0, 1 while a
// session runs).
ds::dsList2_s* liveSessionsGetKeys();
Ptr<liveSessionInst_s>* liveSessionsGetInstanceSlot(uint32_t key);
liveSessionInst_s* liveSessionsGetCurrent();
int32_t liveSessionsGetRunningState();

// A live session's fields read inline: its state (+12), its members (+176, 68 bytes each), their count (+460) and the
// key of each in order (+468, bytes), its results flag (+484), its first word (+0, its kind) and its +492.
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
liveSessionGroup_s* liveSessionInstGetMembers(liveSessionInst_s* session);
int32_t liveSessionInstGetMemberCount(const liveSessionInst_s* session);
uint8_t liveSessionInstGetMemberKey(const liveSessionInst_s* session, uint32_t index);
int32_t liveSessionInstGetResultsReady(const liveSessionInst_s* session);
uint32_t liveSessionInstGetKind(const liveSessionInst_s* session);
void liveSessionInstSetCompetition(liveSessionInst_s* session, uint32_t value);

// A member's connection (+4 of its 68 bytes, null for none) and its flags (+12, bit 0 connected); liveSessionGroupGetAddress
// (members, member) (sub_82235540).
const liveConnection_s* liveSessionGroupGetConnection(liveSessionGroup_s* members, int8_t member);
uint32_t liveConnectionGetFlags(const liveConnection_s* connection);
liveNetworkAddress_s* liveSessionGroupGetAddress(liveSessionGroup_s* group, uint32_t key);

// A user of the live user group (g_meLiveUserGroup, 0x82C4AC70, 72 bytes a user): its signed in word (+16) and its xuid
// (+80's +16), null when it has no user record.
uint32_t liveUserGroupGetMember(uint32_t user);
const uint64_t* liveUserGroupGetMemberXuid(uint32_t user);

// liveUserGroupIsDefaultUserInSession(a) (sub_8223EAC8) and the local user group (0x82C4AC70 +4).
int32_t liveUserGroupIsDefaultUserInSession(uint32_t a);
uint32_t liveUserGroupGetLocal();

// liveSessionInstCreate(slot, key, kind) (sub_82238790), liveSessionInstUpdateCurrent(a) (sub_8223A4F8),
// liveSessionInstCanStartSession(user, kind) (sub_82239E58) and liveSessionInstBegin(session, a, gameMode, b, publicSlots,
// privateSlots, contexts) (sub_82239490).
void liveSessionInstCreate(Ptr<liveSessionInst_s>* slot, uint32_t key, uint32_t network);  // as live.h
void liveSessionInstUpdateCurrent(uint32_t a);
uint32_t liveSessionInstCanStartSession(uint32_t user, uint32_t kind);
uint32_t liveSessionInstBegin(liveSessionInst_s* session, uint32_t a, uint32_t gameMode, uint32_t b, uint32_t publicSlots, uint32_t privateSlots, void* contexts);

// The live inbox's session flags (0x83D3C938, IDA's g_liveMsgsInboxHandleWhiteNoise; bit 2 a competition session),
// written inline.
uint32_t* liveMsgsInboxGetSessionFlags();

}  // namespace detip::native::live

namespace detip::native::net {

// netPackInstCompressFrom(pack, buffer, data, index, extraOffset) (sub_8224EAE0): the message's id unpacked.
void netPackInstCompressFrom(live::netPackInst_s* pack, const uint8_t* buffer, uint32_t* data, uint32_t index, uint32_t extraOffset);

}  // namespace detip::native::net

namespace detip::native::pad {

// The pad manager's pushes (g_padManager_Me +0x18, 0x83DBCC90), written inline.
uint32_t* padManagerGetPushCount();

}  // namespace detip::native::pad

namespace detip::native::pinatajuice {

struct pinatajuiceInst_s;

// A juice's competition score (+636), read and written inline.
float* pinatajuiceGetCompetitionScore(pinatajuiceInst_s* juice);

// pinatajuice_meSyncDirtyRelations(juice) (sub_8251A3E8). (As in pinatajuice_pending.h.)
void pinatajuice_meSyncDirtyRelations(pinatajuiceInst_s* juice);

}  // namespace detip::native::pinatajuice

namespace detip::native::player {

// playerTickPresenceOfActivePlayer() (sub_82533178).
void playerTickPresenceOfActivePlayer();

}  // namespace detip::native::player

namespace detip::native::rendermanager {

// rendermanagerSystemPinataWaitForAllJobsToFinish(manager, jobs, flags) (sub_825342E0) and
// rendermanagerSystemPinataFlushPendingVisQueries(manager) (sub_825347B8). (As in scene_main_pending.h.)
void rendermanagerSystemPinataWaitForAllJobsToFinish(rendermanagerScreenMaskManager_s* manager, scene::sceneRenderManagerWorkspace_s* jobs, uint32_t flags);
void rendermanagerSystemPinataFlushPendingVisQueries(rendermanagerScreenMaskManager_s* manager);

}  // namespace detip::native::rendermanager

namespace detip::native::scene {

// sceneSfxUnitRequestHash(sfx, unit, listId, avatar, token, channel, pos, unused, volume) (sub_8226CFB8),
// sceneSfxUnitRelease(sfx, unit) (sub_8226D228), sceneSfxOneShotHash(scene, token, pos, dir, volume),
// sceneStreamStackPushTune(streams, cueId, volume, muteAmbient) and mePopRefAtHeadOfStack(streams, stack): native in
// scene_sfx.h, which brings in scene_sfx_types.h, whose sceneSfxUnit_s clashes with avatar_types.h's.
void sceneSfxUnitRequestHash(sceneSfxWorkspace_s* sfx, sceneSfxUnit_s* unit, uint32_t listId, avatar::avatarInst_s* avatar, const uint32_t* token, uint32_t channel, const ml::mlVec* pos, uint32_t unused, float volume);
void sceneSfxUnitRelease(sceneSfxWorkspace_s* sfx, sceneSfxUnit_s* unit);
void sceneSfxOneShotHash(app::appScene_s* scene, const uint32_t* token, const ml::mlVec* pos, const ml::mlVec* dir, float volume);
int32_t sceneStreamStackPushTune(sceneStreamWorkspace_s* streams, uint32_t* cueId, float volume, int32_t muteAmbient);
int32_t mePopRefAtHeadOfStack(sceneStreamWorkspace_s* streams, sceneStreamStack_s* stack);

// The streams' tune stack (+612) and its count (+644), read inline. (Native in scene_stream.cpp, declared in
// scene_sfx.h.)
sceneStreamStack_s* sceneStreamGetTuneStack(sceneStreamWorkspace_s* streams);
uint32_t sceneStreamGetTuneCount(const sceneStreamWorkspace_s* streams);

// sceneGetScreenMaskManager(scene) (sub_8253B5D0) and sceneMainPinataStallUntilGraphicsThreadIdle(scene)
// (sub_8253B5E8): native in scene_pinata.h, which clashes with avatar_types.h.
rendermanager::rendermanagerScreenMaskManager_s* sceneGetScreenMaskManager(app::appScene_s* scene);
void sceneMainPinataStallUntilGraphicsThreadIdle(app::appScene_s* scene);

// scenePinataLightingDirectionalShadowingPreTilingPassEx(scene, focus, radius) (sub_82542D88). (As in scene_pinata.h,
// native in scene_pinata_lighting.cpp.)
void scenePinataLightingDirectionalShadowingPreTilingPassEx(app::appScene_s* scene, const ml::mlVec* focus, float radius);

// meFindClose and the matches the race hands it (native in scene_pinata_foodsource.h, which clashes with the avatar's
// headers through scene_partition_types.h): meFindClose (sub_82547110), meMatchPinataTag (0x82547290) and
// meMatchPinataClass (0x825472B8).
using scenePinataSearchMatchFunc = int32_t (*)(const void* context, int32_t candidateTag);
using scenePinataSearchExtraFunc = int32_t (*)(void* context, avatar::avatarInst_s* avatar);
int32_t meMatchPinataTag(const void* context, int32_t candidateTag);
int32_t meMatchPinataClass(const void* context, int32_t candidateTag);
avatar::avatarInst_s* meFindClose(app::appScene_s* scene, avatar::avatarInst_s* avatar, const ml::mlVec* pos, uint32_t typeOne, scenePinataSearchMatchFunc match, const void* matchValue, const scenePinataSearchFlags_s* flags, uint32_t unused, float radius, float* distance, uint32_t closest, scenePinataSearchExtraFunc extra, void* extraValue, ds::dsList2_s* list);

}  // namespace detip::native::scene

namespace detip::native::support {

// supportAvatarVolumeAreSolidIntersectingOtherAvatarXZ(a, b) (sub_8228A890): nonzero when the two avatars' solid volumes
// meet on the ground.
uint32_t supportAvatarVolumeAreSolidIntersectingOtherAvatarXZ(avatar::avatarInst_s* a, avatar::avatarInst_s* b);

// The class tables the race reads inline (native in support_pinata_tag_names.cpp): a class's object type (ClassTypes,
// 0x820D36F0: 1 actor, 2 background, 3 avatar), name (ClassNames, 0x82BA3C20) and first tag (0x820D3538).
int32_t supportPinataTagClassObjType(uint32_t tagClass);
const char* supportPinataTagClassName(int32_t tagClass);
int32_t supportPinataTagClassFirstTag(int32_t tagClass);

// supportPinataLabelGetPlayersLabelTexture(player) (sub_82580690).
supportPinataLabel_s* supportPinataLabelGetPlayersLabelTexture(uint32_t player);

// supportPinataCompetitionGetRandomNumberSeeds(a, b) (sub_825744F8), supportPinataCompetitionFillParams(index, params)
// (sub_82573EF8) and meGetLobbySlotValueForMember(member) (sub_825745B0).
void supportPinataCompetitionGetRandomNumberSeeds(uint32_t member, uint32_t* seeds);
void supportPinataCompetitionFillParams(uint32_t slot, obj::objParams_s* params);
uint32_t meGetLobbySlotValueForMember(uint32_t member);

// supportPinataClusteredSurfaceInit(surface, a) (sub_82573828), meInitRandomiseClusterPoints(surface, a) (sub_82573A80)
// and meRunClusterAlgorithm(surface) (sub_82573BE0).
void supportPinataClusteredSurfaceInit(supportPinataClusteredSurface_s* surface, uint32_t a);
void meInitRandomiseClusterPoints(supportPinataClusteredSurface_s* surface, uint32_t a);
void meRunClusterAlgorithm(supportPinataClusteredSurface_s* surface);


}  // namespace detip::native::support

namespace detip::native::game {

gameLiveSession_s* gameLiveSessionGetCompetition();

// gameLiveSessionIsInactive(session) (sub_824D7200), gameLiveSessionIsActive(session) (sub_824D7190),
// gameLiveSessionShutdown(session) (sub_824D7120), gameLiveSessionPropertiesSetDynamicSessionPropertiesAndContexts()
// (sub_824D1E90) and gameLiveSessionSetMode(session, mode) (sub_824D79B0).
uint32_t gameLiveSessionIsInactive(uint32_t session);
int32_t gameLiveSessionIsActive(uint32_t session);
void gameLiveSessionShutdown(uint32_t session);
void gameLiveSessionPropertiesSetDynamicSessionPropertiesAndContexts();
void gameLiveSessionSetMode(gameLiveSession_s* session, uint32_t mode);

}  // namespace detip::native::game

namespace detip::native::ui {

// The ui system instance's XUI system and the index of the signed in user. Read inline. (As in
// entity_scenecontrol_misc_pending.h.)
uiXuiSystem_s* uiSystemInstGetXuiSystem();
uint32_t uiSystemInstGetUserIndex();

// XuiSystem_c::OpenScene(system, id, data, user, owner, a, b, c, d, e, f) (sub_82299FF8) and XuiSystem_c::CreateScene
// (system, id, created, init, a, b) (sub_82299D58). (As in entity_scenecontrol_pinata_frontend_pending.h.) A create
// block of another shape with the same layout goes through the untyped overload, as in
// entity_scenecontrol_pinata_store_pending.h.
uint32_t uiXuiSystemOpenScene(uiXuiSystem_s* system, uint32_t id, const void* data, uint32_t user, void* owner, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f);
uint32_t uiXuiSystemCreateScene(uiXuiSystem_s* system, uint32_t id, uint32_t* created, const uiXuiSceneCreateInit_s* init, uint32_t a, uint32_t b);
uint32_t uiXuiSystemCreateScene(uiXuiSystem_s* system, uint32_t id, uint32_t* created, const void* init, uint32_t a, uint32_t b);

// The ui game's can do set by index (0x83DC23E8, 248 bytes each) and the current one (+0x1F0). (As in
// entity_scenecontrol_pinata_frontend_pending.h.)
uiGameCanDoSet_s* uiGameCanDoGetSet(uint32_t index);
int32_t uiGameCanDoGetCurrentSet();

// XuiSystem_c::GetInstance(manager, handle) (sub_82297D28), an XUI system's handle manager (+84), its root scene handle
// (+8), XuiHandleManager_c_GetObj(manager, handle) (sub_82297CC8) and the first id of a handle manager's scene list
// (+0x1A8: its +8 list, the list's +8 count and +4 ids; -1 when it has none). (The first four as in
// entity_scenecontrol_pinata_frontend_pending.h and entity_scenecontrol_misc_pending.h.)
uiXuiScene_s* uiXuiSystemGetInstance(uiXuiHandleManager_s* manager, uint32_t handle);
uiXuiHandleManager_s* uiXuiSystemGetHandleManager(const uiXuiSystem_s* system);
uint32_t uiXuiSystemGetRootHandle(const uiXuiSystem_s* system);
uint32_t uiXuiHandleManagerGetObj(uiXuiHandleManager_s* manager, uint32_t handle);
uint32_t uiXuiHandleManagerGetFirstSceneId(const uiXuiHandleManager_s* manager);

// The first id of a handle manager's competition scene list (+0x1E8, as above), -1 when it has none.
uint32_t uiXuiHandleManagerGetFirstCompetitionSceneId(const uiXuiHandleManager_s* manager);

// The modal scene of an XUI system (+96, -1 for none). Read inline.
int32_t uiXuiSystemGetModalScene(const uiXuiSystem_s* system);

// XuiSceneNavigateFirst(parent, scene, user) (sub_826B35A8, the ui runtime's). (As in entity_scenecontrol_misc_pending.h.)
void uiXuiSceneNavigateFirst(uint32_t parent, uint32_t scene, uint32_t user);

// XuiFindClass(name) (sub_826A7A08), XuiObjectFromHandle(handle, object) (sub_826A9758), XuiDynamicCast(handle, class)
// (sub_826AA200), XuiSceneInterruptTransitions(object) (sub_826B36E0) and XuiDestroyObject(object) (sub_826A9990). (The
// others as in entity_scenecontrol_pinata_frontend_pending.h.)
uiXuiClass_s* uiXuiFindClass(const char16_t* name);
int32_t uiXuiObjectFromHandle(uint32_t handle, void** object);
uint32_t uiXuiDynamicCast(uint32_t handle, const uiXuiClass_s* xuiClass);
void uiXuiSceneInterruptTransitions(uint32_t object);
void uiXuiDestroyObject(uint32_t object);

// The XUI class whose objects hold a scene's hand over (XuiScene's, its static at 0x83E9D2A0) and such an object's
// words: +72 handing over to a nested scene and +76 held, written inline. (Native in ui/ui_access.cpp.)
uiXuiClass_s* uiXuiPauseSceneClass();
void uiXuiPauseSceneSetWord(void* object, uint32_t offset, uint32_t value);

// XuiClass_Scene___MeCloseFromHandle(scene) (sub_822933B8) and XuiClass_Scene__NavigateToScene(scene, next)
// (sub_82293158); an XUI scene's system (+32) and own handle (+376), and the object that owns it (+12). (As in
// entity_scenecontrol_pinata_frontend_pending.h, with uiXuiSceneGetOwner new.)
void uiXuiSceneMeCloseFromHandle(uiXuiScene_s* scene);
void uiXuiSceneNavigateToScene(uiXuiScene_s* scene, uint32_t next);
uiXuiSystem_s* uiXuiSceneGetSystem(const uiXuiScene_s* scene);
uint32_t uiXuiSceneGetHandle(const uiXuiScene_s* scene);
void* uiXuiSceneGetOwner(const uiXuiScene_s* scene);

// XuiElementSetShow::SetShow(handle, show) (sub_825C4018), XuiControlSetEnable(handle, enable) (sub_82368730),
// XuiTextElementSetText(element, text) (sub_82296100), uiSetText(handle, text) (sub_82294B28), CXuiSlider__SetValue
// (slider, value) (sub_825E0BC8) and XuiClass_Button_c__SetPressKey(button, key) (sub_8228EF90).
void uiXuiElementSetShow(uint32_t handle, uint32_t show);
void uiXuiControlSetEnable(uint32_t handle, uint32_t enable);
void XuiTextElementSetText(uiXuiHandle* element, const char16_t* text);
int32_t uiSetText(uiXuiHandle object, const char16_t* text);
int32_t CXuiSlider__SetValue(const uiXuiHandle* slider, int32_t value);
void XuiClass_Button_c__SetPressKey(uiXuiButton_s* button, uint32_t key);

// A button's press key (+520) and handle (+4), and a scene's handle (+4). Read inline. (Native in
// game/ui/ui_xui/ui_xui_access.cpp.)
uint32_t uiButtonGetPressKey(const uiXuiButton_s* button);
uiXuiHandle uiXuiButtonGetHandle(const uiXuiButton_s* button);
uint32_t uiXuiObjectGetHandle(const void* object);

// The ui's wide text buffer (g_uiTextBuffer, 0x83E9F4B0, 2048 characters). (As in
// entity_scenecontrol_pinata_slotmachine_pending.h.)
char16_t* uiGetTextBuffer();

// uiSystemGetDefaultUserSessionKey(a) (sub_8228E318).
uint32_t uiSystemGetDefaultUserSessionKey(uint32_t a);

// The race's hud (CompetitionHud, native in ui_xui_ingame_competition_hud.cpp): its slots' buttons (+580) and visuals
// (+596), its meters (+676, the speedometers), the slots' lap lights (+692, three a slot), its mode (+820), its start
// light (+824), its laps element (+836) and its lap and laps texts (+840, +844). Read and written inline: each the
// element's handle word.
uiXuiButton_s* CompetitionHudSlotButton(uiCompetitionHud_s* hud, uint32_t slot);
uint32_t* CompetitionHudSlotVisual(uiCompetitionHud_s* hud, uint32_t slot);
uint32_t* CompetitionHudSlotMeter(uiCompetitionHud_s* hud, uint32_t slot);
uint32_t* CompetitionHudLapLight(uiCompetitionHud_s* hud, uint32_t slot, uint32_t light);
int32_t CompetitionHudGetMode(const uiCompetitionHud_s* hud);
int32_t* CompetitionHudStartLight(uiCompetitionHud_s* hud);
uint32_t* CompetitionHudLapsElement(uiCompetitionHud_s* hud);
uint32_t* CompetitionHudLapText(uiCompetitionHud_s* hud);
uint32_t* CompetitionHudLapsText(uiCompetitionHud_s* hud);

// The hud's own close (the slot +136 of its class table, called with 0).
void CompetitionHud_Close(uiCompetitionHud_s* hud, uint32_t fromHandle);

// CompetitionHud_SetSlotPrompts(hud, slot, prompt, enabled, highlighted, kind) (sub_825EA450), CompetitionHud_ShowMessage
// (hud, message) (sub_825EA720), CompetitionHud__FadeSlotsNearPosition(hud, pos, scale) (sub_825EA7F0),
// CompetitionHud__SetButtonPrompt(hud, button, visual, show, key, kind) (sub_825EA318), CompetitionHud___MeSetVisual(hud,
// visual, name) (sub_825EA298) and CompetitionHud__SetStartMessage(hud, message, buffer, size) (sub_825EA178).
void CompetitionHud_SetSlotPrompts(uiCompetitionHud_s* self, uint32_t slot, uint32_t key, uint32_t showSecond, uint32_t showReview, uint32_t label);
uint32_t CompetitionHud_ShowMessage(uiCompetitionHud_s* hud, uint32_t message);
void CompetitionHud__FadeSlotsNearPosition(uiCompetitionHud_s* hud, const ml::mlVec* pos, float scale);
void CompetitionHud__SetButtonPrompt(uiCompetitionHud_s* self, uiXuiButton_s* button, uiXuiHandle* element, uint32_t show, uint32_t key, uint32_t label);
void CompetitionHud___MeSetVisual(uiCompetitionHud_s* self, uiXuiHandle* element, const char16_t* visual);
void CompetitionHud__SetStartMessage(uiCompetitionHud_s* hud, uint32_t message, char16_t* buffer, uint32_t size);

// The competition lobby (CompetitionLobby): its four player slots (+508). (The points a place gives are its params',
// ui_xui_ingame_competition_lobby_data.h.) A slot's player (+160, a signed byte, below 0 for none), user (+161), avatar (+164),
// texture (+104), label texture (+492, its +12) and player name (its +48's +4120). Read inline. (The slot accessors are
// native in ui_xui_ingame_competition_lobby_slot.cpp.)
uiCompetitionLobbySlot_s* CompetitionLobbyGetSlot(uiCompetitionLobby_s* lobby, uint32_t slot);
int8_t CompetitionLobbySlotGetPlayer(const uiCompetitionLobbySlot_s* slot);
uint8_t CompetitionLobbySlotGetUser(const uiCompetitionLobbySlot_s* slot);
avatar::avatarInst_s* CompetitionLobbySlotGetAvatar(const uiCompetitionLobbySlot_s* slot);
const void* CompetitionLobbySlotGetTexture(const uiCompetitionLobbySlot_s* slot);
const void* CompetitionLobbySlotGetLabelTexture(const uiCompetitionLobbySlot_s* slot);
const char16_t* CompetitionLobbySlotGetPlayerName(const uiCompetitionLobbySlot_s* slot);

// CompetitionLobby_meSlotLabelTexture(lobby, player) (sub_825FB6E8) and XuiCompetitionLobbySlot__ApplyAvatarData(slot,
// avatar) (sub_825EE340).
const void* CompetitionLobby_meSlotLabelTexture(uiCompetitionLobby_s* lobby, int32_t player);
void XuiCompetitionLobbySlot__ApplyAvatarData(uiCompetitionLobbySlot_s* slot, avatar::avatarInst_s* avatar);

}  // namespace detip::native::ui

namespace detip::native::render {

// The renderer's resources let go (docs/native_renderer.md 3.3). (Release(TextureId) as in scene_main_pending.h.)
void Release(TextureId texture);
void Release(BufferId buffer);

}  // namespace detip::native::render

namespace detip::native::xapi {

// lstrlenW(text) (sub_82B0A598): the characters of a wide string before its terminator, 0 for null. (As in
// bif_pending.h.)
int32_t lstrlenW(const char16_t* text);

}  // namespace detip::native::xapi

namespace detip::native::game {

// The session properties' mode (the word at 0x83A59068, 0 while no session properties run), which the race's podium
// waits on. (Native in game_live_workspace.cpp.)
int32_t* gameLiveSessionPropertiesMode();

}  // namespace detip::native::game
