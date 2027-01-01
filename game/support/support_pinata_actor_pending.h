#pragma once

// support pinata actor group, native: what the native support_pinata_actor files (support_pinata_actor.cpp and its
// folder, support_pinata_strategy.cpp and support_pinata_alert.cpp) call that has no native version yet. Declared only,
// with the guest symbol each stands for; they get their definitions when their modules go native.
//
// Fields the original reads inline from structures that have no native layout yet (the scene, its pinata workspace, the
// cursors, the live sessions, the stats beyond their native layout, the explode parts parameters) are declared as
// accessors with the offset or address the original uses. Declarations other pending headers already have are repeated
// here word for word. The last block is the calls into the other support groups, merged when the module is put
// together.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/audio/audio.h"
#include "game/ds/ds_types.h"
#include "game/ml/ml_net/ml_net.h"
#include "game/obj/obj_types.h"
#include "game/pinataobj/pinataobj.h"
#include "game/scene/scene_fwd.h"
#include "game/stats/stats.h"
#include "ml/ml_types.h"

namespace detip::native::app {

struct appScene_s;  // a scene (sceneMainWorkspace_s)

}  // namespace detip::native::app

namespace detip::native::astar {

struct aStarNodeList_s;
struct aStarSurfaceTable_s;

}  // namespace detip::native::astar

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::actor {

struct actorBodyInst_s;
struct actorMindInst_s;
struct actorStateInst_s;
struct actorStrategyInst_s;

}  // namespace detip::native::actor

namespace detip::native::anim {

struct animTable_s;
struct animTableEntry_s;

}  // namespace detip::native::anim

namespace detip::native::cursor {

struct cursorInst_s;    // a player's cursor (stage 1 game/cursor)
struct cursorMain_s;    // the scene's cursors
struct cursorMarker_s;  // a cursor's marker
struct cursorTarget_s;  // a cursor's targets

}  // namespace detip::native::cursor

namespace detip::native::entity {

struct entityAvatarFxExplodePartsParams_s;     // what an explode parts effect is made from
struct entityBodyPinataInst_s;
struct entityBodyPinataHappyMeter_s;
struct entityMindPinataAnimalInst_s;
struct entityStrategyPinataAnimalInst_s;

}  // namespace detip::native::entity

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataFactoryInst_s;  // the scene's object factory (entity_scenecontrol_pinata_factory)

// entitySceneControlPinataRuffiansGetCanRuffianBeBribed(avatar) (sub_823F7100): native in
// entity_scenecontrol_pinata_ruffians.h, copied from its definition.
int32_t entitySceneControlPinataRuffiansGetCanRuffianBeBribed(avatar::avatarInst_s* avatar);

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::garden {

struct gardenMain_s;  // a garden

}  // namespace detip::native::garden

namespace detip::native::generator2 {

struct generator2Generator_s;

}  // namespace detip::native::generator2

namespace detip::native::live {

struct liveMsg_s;          // a received live message (stage 1 game/live)
struct liveSessionInst_s;  // a session of the session workspace
struct netPackInst_s;      // a net pack table

}  // namespace detip::native::live

namespace detip::native::player {

struct playerInst_s;  // a player (stage 1 game/player)

}  // namespace detip::native::player

namespace detip::native::scene {

struct sceneAStarWorkspace_s;
struct sceneExtentWorkspace_s;
struct sceneObjHitWorkspaceMain_s;
struct sceneRegion_s;
struct sceneRegionWorkspace_s;

}  // namespace detip::native::scene

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::stats {

struct statsActorCommon_s;

}  // namespace detip::native::stats

namespace detip::native::table {

struct tableAnimWeights_s;

}  // namespace detip::native::table

namespace detip::native::ui {

struct uiLocTextArgList_s;
struct uiXuiClassSpeechBubbleParams_s;

}  // namespace detip::native::ui

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08). (As in actor_body_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::app {

// The scene's pinata workspace (+18944), its A* workspace (+0xD4), its hit tests (+0x718), its regions (+0xB08), its
// handles (+0xEC8) and its extent (+0x114). Read inline. (As in other pending headers.)
scene::scenePinata_s* appSceneGetPinata(const appScene_s* scene);
scene::sceneAStarWorkspace_s* appSceneGetAStarWorkspace(appScene_s* scene);
scene::sceneObjHitWorkspaceMain_s* appSceneGetObjHits(appScene_s* scene);
scene::sceneRegionWorkspace_s* appSceneGetRegionWorkspace(appScene_s* scene);
ds::dsHandleWorkspace_s* appSceneGetHandles(appScene_s* scene);
scene::sceneExtentWorkspace_s* appSceneGetExtent(appScene_s* scene);

// The first link of the scene's pinata list (the word at +1572; the links are at avatar +2320, avatarListNode, and a
// link whose word at +16 is set is passed over). Read inline.
ds::dsLinkedListNode_s* appSceneGetFirstPinataNode(const appScene_s* scene);

// The scene of the first of the scene workspace's units in a state (the units' loop the original inlines), null when
// none is. (As in avatar_pending.h.)
appScene_s* appSceneGetSceneInState(int32_t state);

}  // namespace detip::native::app

namespace detip::native::scene {

// The pinata workspace's visitor generator (+0x9B8), its factory (+4, the fights', also tested as the meet switch), the anim
// weights table (+0xD4), its handles (+0x834), its cursors (+0x8E8) and the ui game cursors (+0x8FC and +0x900, slot 0
// and 1). Read inline.
generator2::generator2Generator_s* scenePinataGetGenerator(const scenePinata_s* pinata);
entity::scenecontrol::entitySceneControlPinataFactoryInst_s* scenePinataGetFactory(const scenePinata_s* pinata);
const table::tableAnimWeights_s* scenePinataGetAnimWeights(scenePinata_s* pinata);
ds::dsHandleWorkspace_s* scenePinataGetHandles(scenePinata_s* pinata);
cursor::cursorMain_s* scenePinataGetCursorMain(scenePinata_s* pinata);
cursor::cursorInst_s* scenePinataGetUiGameCursor(const scenePinata_s* pinata, uint32_t slot);

// The ticks its scene (+28) has run (timer.elapsedTicks, +3128): the break through search runs on the ticks whose low
// three bits are the actor's slot. Read inline.
uint32_t scenePinataGetSceneElapsedTicks(const scenePinata_s* pinata);

// meRecursiveRemove(child, avatar) (sub_8225D9A8) and meRemoveInst(avatar) (sub_8225D8D0). (As in avatar_pending.h.)
void meRecursiveRemove(ds::dsTreeNode_s* child, avatar::avatarInst_s* avatar);
void meRemoveInst(avatar::avatarInst_s* avatar);

}  // namespace detip::native::scene

namespace detip::native::garden {

// The garden's scene (its +0). (As in avatar_pending.h.)
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

// gardenMainGetTopMostGardenScene() (sub_824E1158), gardenRegionGetRegionIdFromPosition(garden, pos) (sub_824E7F70),
// gardenRegionClipOffset(garden, kind, pos, inset) (sub_824E7DF8), gardenRegionContainsPosition(regions, pos, region)
// (sub_8226A270), gardenRegionContainsPositionMutuallyExclusive(garden, region, pos) (sub_824E7EF0) and
// gardenRegionSetExclusionRegion(garden, region, enable) (sub_824E7D30). (As in the entity pending headers.)
app::appScene_s* gardenMainGetTopMostGardenScene();
int32_t gardenRegionGetRegionIdFromPosition(gardenMain_s* garden, const ml::mlVec* pos);
int32_t gardenRegionClipOffset(gardenMain_s* garden, uint32_t kind, ml::mlVec* pos, float inset);
int32_t gardenRegionContainsPosition(scene::sceneRegionWorkspace_s* regions, const ml::mlVec* pos, uint32_t region);
int32_t gardenRegionContainsPositionMutuallyExclusive(gardenMain_s* garden, uint32_t region, const ml::mlVec* pos);
void gardenRegionSetExclusionRegion(gardenMain_s* garden, int32_t id, uint32_t exclude);

}  // namespace detip::native::garden

namespace detip::native::cursor {

// cursorInstGetPartnerCursor(cursor) (sub_822CBB08), cursorMainGetCursor(cursors, key) (sub_822CC598),
// cursorMarkerSetWaitingForLiveReply(marker, waiting, a) (sub_822E05D0) and cursorToolBagTickTargets(target)
// (sub_822E7680). (As in the entity pending headers.)
cursorInst_s* cursorInstGetPartnerCursor(cursorInst_s* cursor);
cursorInst_s* cursorMainGetCursor(cursorMain_s* cursors, uint8_t key);
void cursorMarkerSetWaitingForLiveReply(cursorMarker_s* marker, uint32_t waiting, uint32_t a);
void cursorToolBagTickTargets(cursorTarget_s* target);

// A cursor's fields the interaction code reads: whether it has a partner (+1280), the avatar it points with (the word at
// +0 of the block at +216), its marker (+224), its targets (+220), its tool's type (the word at +4 of the tool at
// +4040, -1 without a tool) and its interaction count and flag (+3832, +3784). Read and written inline.
int32_t cursorInstGetHasPartner(const cursorInst_s* cursor);
avatar::avatarInst_s* cursorInstGetPointerAvatar(const cursorInst_s* cursor);
cursorMarker_s* cursorInstGetMarker(cursorInst_s* cursor);
cursorTarget_s* cursorInstGetTargets(cursorInst_s* cursor);
int32_t cursorInstGetToolType(const cursorInst_s* cursor);
uint32_t* cursorInstGetInteractionCount(cursorInst_s* cursor);
uint32_t* cursorInstGetInteracting(cursorInst_s* cursor);

}  // namespace detip::native::cursor

namespace detip::native::entity {

// entityAvatarFxExplodePartsParamsInit(params, avatar) (sub_8220D388). (As in pinataactor_accessory_pending.h.)
void entityAvatarFxExplodePartsParamsInit(entityAvatarFxExplodePartsParams_s* params, avatar::avatarInst_s* avatar);

// The explode parts parameters' size (a native allocation stands for the original's stack frame) and the fields the
// support code sets: the scale (+212), the parts kind (+460), speed (+464), the 1.0 at +468, the word at +472, the spin
// (+476) and the spread (+480). Written inline.
uint32_t entityAvatarFxExplodePartsParamsSize();
float* entityAvatarFxExplodePartsParamsGetScale(entityAvatarFxExplodePartsParams_s* params);
uint32_t* entityAvatarFxExplodePartsParamsGetKind(entityAvatarFxExplodePartsParams_s* params);
float* entityAvatarFxExplodePartsParamsGetSpeed(entityAvatarFxExplodePartsParams_s* params);
float* entityAvatarFxExplodePartsParamsGetUnit(entityAvatarFxExplodePartsParams_s* params);
uint32_t* entityAvatarFxExplodePartsParamsGetWord472(entityAvatarFxExplodePartsParams_s* params);
float* entityAvatarFxExplodePartsParamsGetSpin(entityAvatarFxExplodePartsParams_s* params);
float* entityAvatarFxExplodePartsParamsGetSpread(entityAvatarFxExplodePartsParams_s* params);

// The pinata body: entityBodyPinataAddHappyMeterEvent(body, meter, event, value) (sub_82386EC0),
// entityBodyPinataGetMovementAnimSpeeds(body, movementType, style, isPlayerControlled, min, max) (sub_8238C070),
// entityBodyPinataGetSpeedModifier(body) (sub_8238BEF8), entityBodyPinataPathMovementAddAvoidNode(body, node)
// (sub_82388FB0), entityBodyPinataGetSlowestSpeed(body) (sub_8238BE98), entityBodyPinataGetStandSpaceForFreespace
// (body) (sub_8238BE20) and entityBodyPinataPathIsUseable(actor, body) (sub_82388C20).
void entityBodyPinataAddHappyMeterEvent(entityBodyPinataInst_s* body, entityBodyPinataHappyMeter_s* meter, uint32_t event, int32_t value);
void entityBodyPinataGetMovementAnimSpeeds(entityBodyPinataInst_s* body, uint32_t movementType, int32_t style, uint32_t isPlayerControlled, float* minAnimSpeed, float* maxAnimSpeed);
float entityBodyPinataGetSpeedModifier(entityBodyPinataInst_s* body);
void entityBodyPinataPathMovementAddAvoidNode(entityBodyPinataInst_s* body, int32_t node);
float entityBodyPinataGetSlowestSpeed(entityBodyPinataInst_s* body);
float entityBodyPinataGetStandSpaceForFreespace(entityBodyPinataInst_s* body);
uint32_t entityBodyPinataPathIsUseable(avatar::avatarInst_s* actor, entityBodyPinataInst_s* body);

// meRecalcHappyMeterValue(actor, meter) (sub_82387310): the happy meter's value worked out again from its events.
void meRecalcHappyMeterValue(const avatar::avatarInst_s* actor, entityBodyPinataHappyMeter_s* meter);

// The pinata mind: entityMindPinataAnimalStuckTick(mind) (sub_82398FE8), entityMindPinataAnimalStuckSendMoveOutOfMyWay
// (mind, avatar, destination, radius) (sub_82399148) and entityMindPinataAnimalPathIgnorePostTick(mind) (sub_82398078).
void entityMindPinataAnimalStuckTick(entityMindPinataAnimalInst_s* mind);
uint32_t entityMindPinataAnimalStuckSendMoveOutOfMyWay(entityMindPinataAnimalInst_s* mind, avatar::avatarInst_s* avatar, const ml::mlVec* destination, float radius);
void entityMindPinataAnimalPathIgnorePostTick(entityMindPinataAnimalInst_s* mind);

// meMoveToPosition(context, pos) (sub_824AD620): the animal moved by the context to the position. (As in
// entity_scenecontrol_pinata_dastardos_pending.h.)
struct entityStrategyPinataAnimalMoveContext_s;
int32_t meMoveToPosition(entityStrategyPinataAnimalMoveContext_s* context, const ml::mlVec* pos);

}  // namespace detip::native::entity

namespace detip::native::game {

// gameEventSendCharacterFromTable(character, line, avatar, allsObj, subject, c) (sub_824CB440) and
// gameEventSendCharacterFromTableEx(...) (sub_824CB760). (As in bif_pending.h.)
uint32_t gameEventSendCharacterFromTable(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, avatar::avatarInst_s* subject, uint32_t c);
uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t a, avatar::avatarInst_s* actor, uint32_t c, uint32_t d, uint32_t e, uint32_t f, ui::uiLocTextArgList_s* args, uint32_t g, uint32_t h, uint32_t i, uint32_t j, uint32_t k, uint32_t l, uint32_t m);

// gameAssetRefGetAid(label, aid) (sub_822215D8). (As in asset_pending.h.)
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);

// Whether game events are off (the word at 0x83DC25F0). Read inline.
uint32_t gameEventsGetDisabled();

}  // namespace detip::native::game

namespace detip::native::gl {

// glStringCompare(a, b) and glStringCompareI(a, b). (As in actor_body_pending.h.)
int32_t glStringCompare(const char* a, const char* b);
int32_t glStringCompareI(const char* a, const char* b);

}  // namespace detip::native::gl

// support_pinata_actor_path.cpp
namespace detip::native::scene {

struct sceneObjHitWorkspace_s;

// sceneObjHitLock(objHitWorkspaceMain) (sub_82265D30) and sceneObjHitTestStaticSphereVol(hitWorkspace, wp, radius, mask)
// (sub_822665F8), native in scene_obj.h, whose scene_types.h clashes with this header's forward declared scenePinata_s;
// and sceneObjHitUnlock(hits), inlined by the original and in scene_obj.h. (As in avatar_pending.h and bif_pending.h.)
sceneObjHitWorkspace_s* sceneObjHitLock(sceneObjHitWorkspaceMain_s* objHitWorkspaceMain);
int32_t sceneObjHitTestStaticSphereVol(sceneObjHitWorkspace_s* hitWorkspace, const ml::mlVec* wp, float radius, uint32_t mask);
void sceneObjHitUnlock(sceneObjHitWorkspace_s* hits);

}  // namespace detip::native::scene

namespace detip::native::model {

struct modelInst_s;  // an avatar's model (glModel_s)

}  // namespace detip::native::model

namespace detip::native::db {

struct dbVertexPath_s;

}  // namespace detip::native::db

namespace detip::native::gl {

// glModelGetDbVertexPath(model) (sub_822258E8): the vertex path asset of the model, null for none. (As in
// avatar_pending.h.)
const db::dbVertexPath_s* glModelGetDbVertexPath(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::libcmt {

// strncpy_s, sprintf_s and wcsncpy_s (the CRT's). (As in the other pending headers.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);
int32_t wcsncpy_s(char16_t* dst, uint32_t size, const char16_t* src, uint32_t count);

}  // namespace detip::native::libcmt

namespace detip::native::audio {

// audioCueIdPrintf(cue, format, ...), audioCueIdGetToken(name) and audioCueExists(token). (As in
// actor_body_pending.h.)
int32_t audioCueIdPrintf(char* cueId, const char* format, ...);
uint32_t audioCueIdGetToken(const char* name);
uint32_t audioCueExists(uint32_t token);

}  // namespace detip::native::audio

namespace detip::native::anim {

// animTableFindEntry(table, label). (As in avatar_pending.h.)
const animTableEntry_s* animTableFindEntry(const animTable_s* table, const char* label);

}  // namespace detip::native::anim

namespace detip::native::pad {

struct padInfo_s;

// padHardwareRumbleReset() (sub_822529F0): every pad's rumble stopped.
void padHardwareRumbleReset();

// support_pinata_actor_state.cpp
// The pad's current frame (the frames from +0x14, 40 bytes each, indexed by the word at +0x14): its two sticks (four
// floats from its +20; as in actor_pending.h) and the buttons down in it (its +16, padHistoryPage_s.buttons). Read
// inline.
float* padInfoGetCurrentFrameSticks(padInfo_s* pad);
uint32_t padInfoGetCurrentFrameButtonsDown(const padInfo_s* pad);

}  // namespace detip::native::pad

namespace detip::native::pinatajuice {

// pinatajuiceNetSyncSendProperty(avatar, properties) (sub_82521588) and pinatajuiceNetSyncSendInteractionPossible
// (avatar, possible, a) (sub_82520A68). (As in the entity pending headers.)
void pinatajuiceNetSyncSendProperty(avatar::avatarInst_s* avatar, uint32_t properties);
void pinatajuiceNetSyncSendInteractionPossible(avatar::avatarInst_s* avatar, uint32_t possible, uint32_t a);

}  // namespace detip::native::pinatajuice

namespace detip::native::player {

// playerInstWorkspace_s.justForFunFlag (the guest word at 0x83DBED4C + 0x34): nonzero in the just for fun mode. (As in
// stats_pending.h.)
int32_t playerInstGetJustForFunFlag();

// playerCreditsDebit(player, amount, a) (sub_8252B9C0) and playerInstGetFromKey(key) (sub_8223C0F8). (As in the other
// pending headers.)
void playerCreditsDebit(playerInst_s* player, uint32_t amount);
playerInst_s* playerInstGetFromKey(uint32_t key);

}  // namespace detip::native::player

namespace detip::native::ui {

// uiLocTextArgListAddTextArg(list, text, length) and uiLocTextArgListRelease(list). (As in bif_pending.h.)
uint32_t uiLocTextArgListAddTextArg(uiLocTextArgList_s* list, const char16_t* text, uint32_t length);
void uiLocTextArgListRelease(uiLocTextArgList_s* list);

// uiXuiClassSpeechBubbleParams_Serialise(stream, params). (As in entity_strategy_pending_animal.h.)
struct uiXuiSpeechBubbleParams_s;
int32_t uiXuiClassSpeechBubbleParams_Serialise(serialise::serialiseStream_s* stream, uiXuiSpeechBubbleParams_s* params);

// uiGameShowSpeechBubble(cursor, text, kind, avatar, closed, ui, extra, a, value) (sub_825B3A98): a speech bubble over
// avatar for the cursor's player, closed through the callback.
using uiSpeechBubbleClosedFunc = uint32_t (*)(uint32_t playerTwo);
uint32_t uiGameShowSpeechBubble(cursor::cursorInst_s* cursor, const char* text, uint32_t kind, avatar::avatarInst_s* avatar, uiSpeechBubbleClosedFunc closed, void* ui, const uiXuiClassSpeechBubbleParams_s* extra, uint32_t a, uint32_t value);

// The wide name buffer the alerts copy a pinata's name into (0x83E9F4B0, 2048 characters).
char16_t* uiGetAlertNameBuffer();

}  // namespace detip::native::ui

namespace detip::native::live {

inline constexpr uint32_t kSessionKeyCurrent = 101;

// The session instance of a session key (the current one for 101), null for none, and its fields: its state (+12), its
// member group (+176), the member count (+460), the members' keys (+468, a byte each) and whether the member with a key
// is connected. (As in asset_pending.h.)
liveSessionInst_s* liveSessionsGetInstance(uint32_t key);
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
struct liveSessionGroup_s;     // a session's member group
struct liveNetworkAddress_s;   // a network address
liveSessionGroup_s* liveSessionInstGetMembers(liveSessionInst_s* session);
int32_t liveSessionInstGetMemberCount(const liveSessionInst_s* session);
uint8_t liveSessionInstGetMemberKey(const liveSessionInst_s* session, int32_t index);
int32_t liveSessionInstIsMemberConnected(const liveSessionInst_s* session, uint8_t member);

// The session's flag at +484 (set as it ends). (As in entity_scenecontrol_pinata_garden_pending.h.)
uint32_t* liveSessionInstGetEnding(liveSessionInst_s* session);

// The current session's flag at +456: the anims play in order rather than at random (the word at 0x82C4A4F4 is the
// session). Null session: false. Read inline.
int32_t liveSessionGetPredictableAnims();

// liveSessionInstIsClient(session) (sub_821C21A8) and liveSessionInstIsHosting(session) (sub_821C2158). (As in
// avatar_pending.h and bif_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);
uint32_t liveSessionInstIsHosting(uint32_t session);

// liveSessionGroupGetAddress(members, member) (sub_82235540), liveMsgsOutboxSendEx(...) (sub_82230E28) and
// liveSessionSendMessage(a, group, target, b, id, kind, c, buffer, size) (sub_822340F8). (As in asset_pending.h and
// diggablesurface_pending.h.)
liveNetworkAddress_s* liveSessionGroupGetAddress(liveSessionGroup_s* group, uint32_t key);
uint32_t liveMsgsOutboxSendEx(uint32_t a, uint32_t sessionKey, uint32_t b, uint32_t msgId, uint32_t channel, const void* header, const void* buffer, uint32_t bits, void* address, uint32_t c, uint32_t d, uint32_t e, uint32_t f);
void liveSessionSendMessage(uint32_t a, uint32_t group, uint32_t target, uint32_t b, uint32_t id, uint32_t kind, uint32_t c, const void* buffer, uint32_t size);

// meLiveMsgsInstGetDataBuffer(clear) (sub_8222ED40), the buffer let go (inlined), and
// liveMsgsInstUnpackUsingStaticBufferForEx(msg, header, buffer, a, msgOffset) (sub_822308F0). (As in asset_pending.h.)
void* meLiveMsgsInstGetDataBuffer(uint32_t clear);
void meLiveMsgsInstReleaseDataBuffer(void* buffer);
uint32_t liveMsgsInstUnpackUsingStaticBufferForEx(liveMsg_s* msg, uint8_t* header, void* buffer, uint32_t a, uint32_t msgOffset);

// liveUserGroupGetSessionKey(user, sessionKey) (sub_8223EA30), and the local user group the box plays as (the word at
// 0x82C4AC74, -1 for none). (The first as in asset_pending.h.)
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t sessionKey);
uint32_t liveUserGroupGetLocalGroup();

}  // namespace detip::native::live

namespace detip::native::net {

// netPackInstCompressTo(pack, buffer, data, a, bitOffset) (sub_8224E998) and netPackInstCompressFrom(pack, buffer, data,
// a, bitOffset) (sub_8224EAE0). (As in asset_pending.h.)
void netPackInstCompressTo(live::netPackInst_s* pack, void* buffer, const void* data, uint32_t a, uint32_t bitOffset);
void netPackInstCompressFrom(live::netPackInst_s* pack, const void* buffer, void* data, uint32_t a, uint32_t bitOffset);

// The bits a pack's first entry takes (its entries' first word, inlined).
uint32_t netPackInstGetFirstEntryBits(const live::netPackInst_s* pack);

// The pack tables: the pinata bool (0x83DBE370 + 80), the interaction slot (0x83DBE370 + 240) and the strategy
// (0x83D3C88C + 956).
live::netPackInst_s* netPackPinataGetBoolPack();
live::netPackInst_s* netPackPinataGetInteractionSlotPack();
live::netPackInst_s* liveMsgsGetStrategyPack();

// netPackCommonAvatarTo(buffer, id, extraOffset, global) (sub_822227E8), netPackCommonCompressSessionKeyFrom(buffer, key,
// bit) (sub_8224E8C8), netPackPinataCompressBoolFrom(buffer, value, bit) (sub_824F9E78),
// netPackCommonCompressLocalSessionKeyTo(buffer, bit) (sub_8224E7C8) and netPackPinataCompressInteractionTypeFrom(buffer,
// value, bit) (sub_824F9EE8): each the bits it wrote or read.
uint32_t netPackCommonAvatarTo(uint8_t* buffer, const obj::gameIdComplete_s* id, uint32_t extraOffset, uint32_t global);
uint32_t netPackCommonCompressSessionKeyFrom(const uint8_t* buffer, uint8_t* key, uint32_t bit);
uint32_t netPackPinataCompressBoolFrom(const uint8_t* buffer, uint32_t* value, uint32_t bit);
uint32_t netPackCommonCompressLocalSessionKeyTo(uint8_t* buffer, uint32_t bit);
uint32_t netPackPinataCompressInteractionTypeFrom(const uint8_t* buffer, uint32_t* value, uint32_t bit);

}  // namespace detip::native::net

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_822395B8): 0xFFFFFFFF when the box key of save's session is a signed in local user.
// (As in actor_pending.h.)
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

namespace detip::native::ui {

// Pip::CloseForOwner(owner) (sub_8262E9C8): a pip's dealings closed for its owner. Native in
// ui_xui_ingame_competition_options.cpp, declared by ui_xui_ingame_competition.h.
void Pip__CloseForOwner(const void* owner);

}  // namespace detip::native::ui

namespace detip::native::support {

// Other support groups (merged at the end).

// The pinata messages (support_pinata_msg): supportPinataMsg_BroadcastToScene_AvatarSmashed(avatar) (sub_8258B6B0),
// _Send_IsAvailableForInteraction(avatar) (sub_8258AB30), _Send_IsActorMyChild(actor, other) (sub_8258A158),
// _Send_IsAvailableToMeet(actor) (sub_8258A778), _Send_HelperBeingGivenMoney(actor) (sub_8258BA60), _Send_GiveMoney
// (actor, amount) (sub_825878C8), _Send_TalkToPlayerStop(target, other) (sub_8258AA38) and _Send_AbilityModify(avatar,
// ability, state) (sub_82588BF8).
void supportPinataMsg_BroadcastToScene_AvatarSmashed(avatar::avatarInst_s* avatar);
int32_t supportPinataMsg_Send_IsAvailableForInteraction(avatar::avatarInst_s* avatar);
int32_t supportPinataMsg_Send_IsActorMyChild(avatar::avatarInst_s* actor, avatar::avatarInst_s* other);
int32_t supportPinataMsg_Send_IsAvailableToMeet(avatar::avatarInst_s* actor);
uint32_t supportPinataMsg_Send_HelperBeingGivenMoney(avatar::avatarInst_s* helper);
uint32_t supportPinataMsg_Send_GiveMoney(avatar::avatarInst_s* actor, uint32_t amount);
uint32_t supportPinataMsg_Send_TalkToPlayerStop(avatar::avatarInst_s* target, obj::objInst_s* other);
uint32_t supportPinataMsg_Send_AbilityModify(avatar::avatarInst_s* target, uint32_t ability, uint32_t state);

// The tags (support_pinata_tag): supportPinataTagIsPest(tag) (sub_825A1CA8), supportPinataTagIsHiredHelp(tag)
// (sub_825A1CF8) and supportPinataTagClassify(tag) (sub_825A0818). The table form of
// supportPinataTagClassifyGetOffsetFromStartOfClass (sub_8254B490) is native in stats (game/stats/stats.h).
int32_t supportPinataTagIsPest(int32_t tag);
uint32_t supportPinataTagIsHiredHelp(int32_t tag);
int32_t supportPinataTagClassify(int32_t tag);

// supportPinataObjHasReactionTo(avatar, other, mask) (sub_8258D2E0).
uint32_t supportPinataObjHasReactionTo(avatar::avatarInst_s* avatar, avatar::avatarInst_s* other, uint32_t mask);

// The pinata A* support (support_pinata_astar): supportPinataAStarNodeAdjustWp(out, in, a, scene, space) (sub_825773B0),
// supportPinataAStarNodeAdjustWpForActor(wp, actor, a) (sub_8255FF50), supportPinataAStarIsWpSafeForActorX(actor, wp, a)
// (sub_8255FC70) and supportPinataAStarRemoveGatesIfPathable(actor, a, b) (sub_8255EFC0).
uint32_t supportPinataAStarNodeAdjustWp(ml::mlVec* out, const ml::mlVec* in, uint32_t a, app::appScene_s* scene, float space);
uint32_t supportPinataAStarNodeAdjustWpForActor(ml::mlVec* wp, avatar::avatarInst_s* actor, uint32_t a);
uint32_t supportPinataAStarIsWpSafeForActorX(avatar::avatarInst_s* actor, const ml::mlVec* wp, uint32_t a);
uint32_t supportPinataAStarRemoveGatesIfPathable(avatar::avatarInst_s* actor, uint32_t a, float b);

// The A* support (support_astar): supportAStarNodeListAllocSortedRelativeToDistanceFromPoint(out, list, point, min)
// (sub_82287760) and supportAStarSearchForUnoccupiedWithSectorExpandEx(...) (sub_82287AD8).
// (Both native in support_core.h; copied from their definitions.)
void supportAStarNodeListAllocSortedRelativeToDistanceFromPoint(astar::aStarNodeList_s** out, const astar::aStarNodeList_s* list, const ml::mlVec* point, float maxDistance);
uint32_t supportAStarSearchForUnoccupiedWithSectorExpandEx(app::appScene_s* scene, const ml::mlVec* pos, float yaw, float step, int32_t steps, float near, float far, float radius, float height, const scene::sceneRegion_s* region, const scene::sceneRegion_s* ownRegion, ml::mlVec* out, uint32_t d, uint32_t flags, uint32_t tag, const astar::aStarSurfaceTable_s* surfaceTable, uint32_t closest);

// The avatar support (support_pinata_avatar): supportPinataAvatarGetGardenRegionAtPosition(avatar) (sub_8256F248),
// supportPinataAvatarFrontGetPosition(actor, avatar, pos, unused, useAvatarYaw) (sub_82563528) and
// supportPinataAvatarFrontGetApproachPositionUsingYaw(actor, avatar, yaw, pos, outDist) (sub_82563640). (The last two
// native in support_pinata_avatar.h; copied from their definitions.)
uint32_t supportPinataAvatarGetGardenRegionAtPosition(avatar::avatarInst_s* avatar);
void supportPinataAvatarFrontGetPosition(avatar::avatarInst_s* actor, avatar::avatarInst_s* avatar, ml::mlVec* pos, uint32_t unused, uint32_t useAvatarYaw);
void supportPinataAvatarFrontGetApproachPositionUsingYaw(avatar::avatarInst_s* actor, avatar::avatarInst_s* avatar, float yaw, ml::mlVec* pos, float* outDist);

// supportPinataSceneGetMinigameSlot(actor, base) (sub_825924A8, support_pinata_scene).
uint32_t supportPinataSceneGetMinigameSlot(avatar::avatarInst_s* actor, uint32_t base);

// supportSceneIsThisASubGardenScene(scene) (sub_8228D0F0, support_scene).
int32_t supportSceneIsThisASubGardenScene(const app::appScene_s* scene);

// The actor support (support_actor): supportActorBodyInputGetStickMainPolar(body, pad, angle, length) (sub_82285AB8)
// and supportActorMindGoalAdd_ClearGoalsIfExitStatus(mind) (sub_82285F30, the exit status 5 set inside). (Both native in
// support_core.h; copied from their definitions.)
void supportActorBodyInputGetStickMainPolar(actor::actorBodyInst_s* body, pad::padInfo_s* pad, float* angle, float* length);
actor::actorMindGoal_s* supportActorMindGoalAdd_ClearGoalsIfExitStatus(actor::actorMindInst_s* mind);

}  // namespace detip::native::support

// support_pinata_actor_strategy/support_pinata_actor_strategy_destination.cpp
namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;

}  // namespace detip::native::diggablesurface

namespace detip::native::avatar {

// The pinatabg's diggable ground (+3712 of the background avatar). Read inline. (As in avatar_pending.h.)
diggablesurface::diggablesurfaceInst_s* avatarInstGetDiggableSurface(const avatarInst_s* background);

}  // namespace detip::native::avatar

namespace detip::native::scene {

// sceneMainGetDiggableSurfaceAvatar. (As in avatar_pending.h.)
avatar::avatarInst_s* sceneMainGetDiggableSurfaceAvatar(const app::appScene_s* scene);

}  // namespace detip::native::scene
