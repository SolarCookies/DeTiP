#pragma once

// pinataactor accessories, speech and net sync, native: what the native accessory, speech bank, speech phrase and net
// sync files call that has no native version yet. Declared only, with the guest symbol each stands for; they get their
// definitions when their modules go native.
//
// Fields the original reads inline from structures that have no native layout yet (the avatar part of an actor, the
// entity pinata body past the pinata body's own fields, the scene, the stats, the model, the cursor, the live sessions)
// and guest globals other modules own are declared as accessors, with the offset or address the original uses.
// Declarations other pending headers already have are repeated here word for word. The actor and pinata actor
// support headers bring the body's and the actor's pending headers (actor_body_pending.h, actor_pending.h), whose
// avatar, scene, entity perch and op code run time accessors these files use too.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/actor/actor_pending.h"
#include "game/audio/audio.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal.h"  // entityBodyPinataAnimalSetVariantColour, entityBodyPinataAnimalSetIsWildcard
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animevent.h"
#include "game/pinataactor/pinataactor.h"  // _pinataactorSetRandy, _pinataactorSetFeeling14
#include "game/pinataactor/pinataactor_accessory_types.h"
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_sfx.h"
#include "game/stats/stats_types.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::anim {

struct animPose_s;  // a model's pose (game/anim)

}  // namespace detip::native::anim

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::cursor {

struct cursorInst_s;        // a player's cursor
struct cursorMain_s;        // the scene's cursors (+2280 of the pinata workspace)
struct cursorMarker_s;      // a cursor's marker
struct cursorTarget_s;      // what a cursor targets (game/cursor/cursor_types.h)

}  // namespace detip::native::cursor

namespace detip::native::db {

struct dbModel_s;          // a model asset (game/db)

}  // namespace detip::native::db

namespace detip::native::entity {

struct entityBodyPinataInst_s;  // an entity pinata body, which a pinata actor's body is in the game
struct entityHappyMeter_s;                    // a pinata body's happy meter (+1976)
struct entityBodyPinataAnimalInst_s;          // an entity pinata animal body (which starts with the pinata body)
struct entityBodyPinataAnimalFeelings_s;      // an animal body's feelings (+2592)
struct entityBodyPinataAnimalFeelingsUnit_s;  // one of them (12 bytes each)
struct entityAvatarFxExplodePartsParams_s;    // what an explode parts effect is made from

}  // namespace detip::native::entity

namespace detip::native::garden {

struct gardenMain_s;  // the garden being played

}  // namespace detip::native::garden

namespace detip::native::live {

struct liveSessionInst_s;          // a live session
struct liveSupportStringVerify_s;  // a string sent for the live service to check (pinataactor_types_pending.h)

}  // namespace detip::native::live

namespace detip::native::model {

struct modelInst_s;  // a model (glModel_s)

}  // namespace detip::native::model

namespace detip::native::player {

struct playerInst_s;  // a player

}  // namespace detip::native::player

namespace detip::native::scene {

struct sceneObjDrawParams_s;  // what an object is drawn with
struct sceneObjDrawView_s;    // a view an object is drawn for (draw params +16)
struct sceneObjDrawLight_s;   // the light of a shadow or reflection pass (draw params +20)
struct sceneSfxUnit_s;        // a sound of the scene's sound player

}  // namespace detip::native::scene

namespace detip::native::scenegraph {

struct scenegraphInst_s;

}  // namespace detip::native::scenegraph

namespace detip::native::support {

struct supportPinataSpeechPhrase_s;  // a speech phrase a pinata actor speaks (pinataactorSpeechPhrase_s)

}  // namespace detip::native::support

namespace detip::native::thread {

struct threadSpinLockNested_s;  // a spin lock the owning thread may take again

}  // namespace detip::native::thread

namespace detip::native::avatar {

struct avatarParams_s;  // what an avatar is made from

// The avatar's body (+2416), the entity body a pinata actor's body is. Read inline. (Also in pinatajuice_pending.h.)
entity::entityBodyPinataInst_s* avatarInstGetBody(const avatarInst_s* avatar);

// The avatar's matrix (+656). (Also in pinatajuice_pending.h.)
const ml::mlMtx44* avatarInstGetMtx(const avatarInst_s* avatar);

// The avatar's state (+136). (Also in generator2_pending.h.)
int32_t avatarInstGetState(const avatarInst_s* avatar);

// The avatar's draw colour (+444, its four bytes red first), and the bit per view that sees it (+432,
// _draw.visibilityFlags). Read inline.
ml::mlColour_s* avatarInstGetDrawColour(avatarInst_s* avatar);
uint32_t* avatarInstGetDrawVisibilityFlags(avatarInst_s* avatar);

// The avatar's sound unit (+1012), its speech cue at the unit's +8. Read inline.
scene::sceneSfxUnit_s* avatarInstGetSfxUnit(avatarInst_s* avatar);

// The avatar's maturity (+144). Written inline.
void avatarInstSetIsMature(avatarInst_s* avatar, uint32_t mature);

// avatarModelIsSwitchPresent(model, index) (sub_822259D8). (As in avatar.h.)
int32_t avatarModelIsSwitchPresent(model::modelInst_s* model, uint32_t index);

// avatarModelMembraneConstruct(model, membranes, scale) (sub_821E7DC8), avatarModelMembraneDestruct(membranes)
// (sub_821E8538), avatarModelMembraneTickFromGraphicsThread(avatar, model, membranes, light, view) (sub_821E8738) and
// avatarModelMembraneTickWithComponents(model, pose, membranes, basis, invBasis, scale, time, isAvatarViewer)
// (sub_821E87F0). (As in avatar.h.)
void avatarModelMembraneConstruct(const db::dbModel_s* model, avatarModelMembrane_s* membranes, const ml::mlVec* scale);
void avatarModelMembraneDestruct(avatarModelMembrane_s* membranes);
void avatarModelMembraneTickFromGraphicsThread(avatarInst_s* avatar, model::modelInst_s* model, avatarModelMembrane_s* membranes, const scene::sceneObjDrawLight_s* light, const scene::sceneObjDrawView_s* view);
void avatarModelMembraneTickWithComponents(model::modelInst_s* drawModel, const anim::animPose_s* pose, avatarModelMembrane_s* membranes, const ml::mlMtx44* basisMtx, const ml::mlMtx44* inverseBasisMtx, const ml::mlVec* modelScale, float elapsedTime, uint32_t isAvatarViewer);

// avatarEmitterInsertFromAidVolumes(avatar, aid, volume, flags, runTime) (sub_821E1930) and
// avatarEmitterReleaseFromRef(avatar, id) (sub_821E1A48). (As in avatar.h.)
uint32_t avatarEmitterInsertFromAidVolumes(avatarInst_s* inst, const uint8_t* aid, uint32_t volume, uint32_t flags, const dbOpCodeRunTime_s* runTime);
int32_t avatarEmitterReleaseFromRef(avatarInst_s* inst, uint32_t id);

// avatarParamsSetModelAid(params, aid) (sub_821EB668). (Also in marker_pending.h.) The params' model scale (+212) and
// position (+184), written inline.
void avatarParamsSetModelAid(avatarParams_s* params, const uint8_t* aid);
float* avatarParamsGetModelScale(avatarParams_s* params);
ml::mlVec* avatarParamsGetPosition(avatarParams_s* params);

}  // namespace detip::native::avatar

namespace detip::native::app {

// appSceneGetActiveScene() (sub_821C9F78): the active unit's scene, null without one. (Also in obj_pending.h.)
appScene_s* appSceneGetActiveScene();

// appSceneIsThreadId(scene, id) (sub_821CACD0): whether the scene's thread id is id. (Also in scene_astar_pending.h.)
bool appSceneIsThreadId(const appScene_s* scene, int32_t id);

// The scene's pinata workspace at +18944. (Also in bif_pending.h.)
scene::scenePinata_s* appSceneGetPinata(const appScene_s* scene);

// The scene's sound units at +3504. Read inline.
scene::sceneSfx_s* appSceneGetSfx(appScene_s* scene);

// The app's scene units (appSceneWorkspace_s at 0x83D26F70): five of 504 bytes from +144, a unit's scene at +4 and its
// scene type at +16. Read inline. (Also in obj_pending.h.)
appScene_s* appSceneWorkspaceGetUnitScene(uint32_t unit);
int32_t appSceneWorkspaceGetUnitType(uint32_t unit);

}  // namespace detip::native::app

namespace detip::native::audio {

// audioCueSetPreparedCallback, audioCueSetStoppedCallback, audioCueGetDuration, audioCueIsPaused and
// audioCueGetPlayingStatus are native in game/audio/audio.h (a cue is the engine's sound handle).

}  // namespace detip::native::audio

namespace detip::native::cursor {

// cursorMainGetCursor(cursors, key) (sub_822CC598): the cursor of a session key, null for none.
cursorInst_s* cursorMainGetCursor(cursorMain_s* cursors, uint8_t key);

// A cursor's active word (+108), its marker (+224) and its targets (+220, cursorInst_s.target). Read inline.
int32_t cursorInstGetActive(const cursorInst_s* cursor);
cursorMarker_s* cursorInstGetMarker(cursorInst_s* cursor);
cursorTarget_s* cursorInstGetTarget(cursorInst_s* cursor);

// meFillTargetInfoStructureEx(targets, avatar, pos, suckMarker, force) (sub_822E60A0; as game/cursor/cursor.h has it)
// and cursorMarkerSetMarkerMode(marker, mode, a) (sub_822DBA30).
uint32_t meFillTargetInfoStructureEx(cursorTarget_s* targets, avatar::avatarInst_s* avatar, const ml::mlVec* pos, uint32_t suckMarker, uint32_t force);
void cursorMarkerSetMarkerMode(cursorMarker_s* marker, uint32_t mode, uint32_t a);

// cursorMainCarryNewRemoteItem(key, avatar, item, scene) (sub_822CC7B8): the cursor of key carries the avatar again.
void cursorMainCarryNewRemoteItem(uint8_t key, avatar::avatarInst_s* avatar, uint32_t item, app::appScene_s* scene);

}  // namespace detip::native::cursor

namespace detip::native::d3dx {

// D3DXMatrixScaling(out, x, y, z) (sub_827118F8, render_D3DXMatrixScaling) and D3DXMatrixMultiply(out, a, b)
// (sub_827113F0, render_D3DXMatrixMultiply): a times b; out may be either. (Also in avatar_pending.h.)
ml::mlMtx44* D3DXMatrixScaling(ml::mlMtx44* out, float x, float y, float z);
ml::mlMtx44* D3DXMatrixMultiply(ml::mlMtx44* out, const ml::mlMtx44* a, const ml::mlMtx44* b);

}  // namespace detip::native::d3dx


namespace detip::native::entity {

// entityBodyPinataAddHappyMeterEvent(body, meter, event, amount) (sub_82386EC0). (Also in pinatajuice_pending.h.)
void entityBodyPinataAddHappyMeterEvent(entityBodyPinataInst_s* body, entityHappyMeter_s* meter, uint32_t event, uint32_t amount);

// An entity pinata body's fields past the pinata body's own, read and written inline: its happiness (+2040), the pest
// state and its copy (+2176, +2184), its speed (+2372), its two initial speeds blocks (56 bytes each from +2376), the
// feelings (+2592), a reconstruct float (+2784, 10 by default) and word (+2788, the pinata
// explodes and is built again when it is not above 0), its birth time (+2808, a double), colour (+2912), scale (+2928),
// the dragon's override texture name (+2952, 128 bytes), two flag words (+4112) and its two keys (+4144, 4 bytes each).
uint32_t* entityBodyGetHappiness(entityBodyPinataInst_s* body);
uint32_t* entityBodyGetPestState(entityBodyPinataInst_s* body);
uint32_t* entityBodyGetPestStateCopy(entityBodyPinataInst_s* body);
float* entityBodyGetSpeed(entityBodyPinataInst_s* body);
uint8_t* entityBodyGetInitialSpeeds(entityBodyPinataInst_s* body);
entityBodyPinataAnimalFeelings_s* entityBodyGetFeelings(entityBodyPinataAnimalInst_s* body);
float* entityBodyGetReconstructFloat(entityBodyPinataInst_s* body);
int32_t* entityBodyGetReconstructWord(entityBodyPinataInst_s* body);
double* entityBodyGetBirthTime(entityBodyPinataInst_s* body);
uint32_t* entityBodyGetColour(entityBodyPinataInst_s* body);
float* entityBodyGetScale(entityBodyPinataInst_s* body);
char* entityBodyGetDragonTextures(entityBodyPinataInst_s* body);
uint32_t* entityBodyGetFlagWords(entityBodyPinataInst_s* body);
uint8_t* entityBodyGetKeys(entityBodyPinataInst_s* body);


// entityBodyPinataAnimalFeelingsSet(body, feelings, feeling, time, scene) (sub_8237E668; also in pinataactor_pending.h)
// and meUnitExpire(body, unit, feeling, arg) (sub_8237E310), native in entity_body_pinata_animal_feelings.cpp on the
// animal body, and entityBodyPinataAnimalSetNetSyncSwitches(actor, switches) (sub_82559CF0).
// entityBodyPinataPathNetSyncExecute (sub_823885B8) is in entity_body_pinata_path_netsync.h and
// entityBodyPinataAnimalDragonApplyOverrideTextures (sub_82559E98) in entity_body_pinata_animal.h.
void entityBodyPinataAnimalFeelingsSet(entityBodyPinataAnimalInst_s* body, entityBodyPinataAnimalFeelings_s* feelings, uint32_t feeling, float time, app::appScene_s* scene);
void meUnitExpire(entityBodyPinataAnimalInst_s* body, entityBodyPinataAnimalFeelingsUnit_s* unit, uint32_t feeling, uint32_t arg);
void entityBodyPinataAnimalSetNetSyncSwitches(avatar::avatarInst_s* actor, const uint32_t* switches);

// entityBodyPinataFeelingsNetSyncSendClearFeeling(actor, feeling, a) (sub_8237E1A0): the other box told a feeling
// cleared. It packs guest network bits (not native with the entity module's net sync).
void entityBodyPinataFeelingsNetSyncSendClearFeeling(avatar::avatarInst_s* actor, uint32_t feeling);


}  // namespace detip::native::entity

namespace detip::native::garden {

// gardenBudgetAddTag(tag, tagClass) (sub_824DCCA8) and gardenBudgetRemoveTag(tag, tagClass) (sub_824DCEE8). (Also in
// generator2_pending.h.)
void gardenBudgetAddTag(int32_t tag, int32_t tagClass);
void gardenBudgetRemoveTag(int32_t tag, int32_t tagClass);

// gardenMainGetGarden() (sub_824E10D8): the garden being played. (Also in avatar_pending.h.)
gardenMain_s* gardenMainGetGarden();

// gardenMainGetTopMostGardenScene() (sub_824E1158) and gardenTotemPoleGetHeadFromTag(garden, tag) (sub_824E90D8).
app::appScene_s* gardenMainGetTopMostGardenScene();
avatar::avatarInst_s* gardenTotemPoleGetHeadFromTag(gardenMain_s* garden, int32_t tag);

// The garden's played seconds (+19964). (Also in generator2_pending.h.) Read inline.
float gardenMainGetPlayedSeconds(const gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::gl {

// glModelGetPose(model) (sub_82225890). (Also in avatar_pending.h.)
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

// glModelMake(aid, a) (sub_822245A0) and glModelKill(model) (sub_82224F30). (Also in avatar_pending.h.)
model::modelInst_s* glModelMake(const uint8_t* aid, uint32_t a);
void glModelKill(model::modelInst_s* model);

// glModelSetColourDisplacementBlendByName(model, name, blend) (sub_822263D0), glModelSetAllVisible(model, mtx, a, view)
// (sub_82224E18) and glModelDrawWithInvBasisMtx(model, basis, invBasis, pass, view) (sub_82225218). (Also in
// avatar_pending.h and fx_pending.h.)
void glModelSetColourDisplacementBlendByName(model::modelInst_s* model, const char* name, float blend);
void glModelSetAllVisible(model::modelInst_s* model, const ml::mlMtx44* mtx, uint32_t a, const ml::mlVec* view);
void glModelDrawWithInvBasisMtx(model::modelInst_s* model, const ml::mlMtx44* basis, const ml::mlMtx44* invBasis, uint32_t pass, const scene::sceneObjDrawView_s* view);

// glModel_Serialise(stream, model) (sub_822265B8). (Also in avatar_pending.h.)
int32_t glModel_Serialise(serialise::serialiseStream_s* stream, model::modelInst_s* model);

// A model's model asset (+8), poses (an 8 byte entry per pose buffer from +16, its standard pose first), solid colour
// switch (+192), solid colour (+196, RGBA with red in the high byte), switch states (+212, two bits a switch) and
// scenegraph instance (+324). (Also in avatar_pending.h.) Its second solid colour switch (the byte at +577) and colour
// (+580), and the helper's state byte (+221). Read and written inline.
const db::dbModel_s* glModelGetDbModel(const model::modelInst_s* model);
anim::animPose_s* glModelGetPoseStandard(model::modelInst_s* model, uint32_t buffer);
uint32_t* glModelGetSolidColourEnabled(model::modelInst_s* model);
uint32_t* glModelGetSolidColour(model::modelInst_s* model);
uint8_t* glModelGetSwitchStates(model::modelInst_s* model);
scenegraph::scenegraphInst_s* glModelGetScenegraphInst(model::modelInst_s* model);
uint8_t* glModelGetSolidColourEnabledAlt(model::modelInst_s* model);
uint32_t* glModelGetSolidColourAlt(model::modelInst_s* model);
uint8_t* glModelGetHelperStateByte(model::modelInst_s* model);

// The bytes of a glModel_s (736 on the guest), which a read stream allocates for an accessory's model.
uint32_t glModelInstSize();

}  // namespace detip::native::gl

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340): at most count characters of src into dst of size bytes, terminated;
// an errno. (Also in actor_mind_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);

}  // namespace detip::native::libcmt

namespace detip::native::live {

// The live sessions (g_liveSessions, 0x82C4A4D8): the session of each key from +20 (key 0 holds the box's own). A
// session's state at +12 (0 idle) and its word at +484 (set on the box that hosts it). Read inline. (Also in
// avatar_pending.h.)
liveSessionInst_s* liveSessionsGetByKey(uint32_t key);
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
int32_t liveSessionInstGetIsHost(const liveSessionInst_s* session);

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session. (Also in
// pinataactor_body_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);

// Whether the user group's slot of a user holds a user, and liveUserGroupGetSessionKey(user, sessionKey)
// (sub_8223EA30). (Also in asset_pending.h.)
int32_t liveUserGroupIsUserSet(uint32_t user);
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t sessionKey);

// The live net workspace's string verify mode (the word at 0x83D3C8A0; 2 verifies at once). Read inline.
int32_t liveNetGetStringVerifyMode();

// meExecuteStringVerify(verify) (sub_8223E420): the strings sent to the live service.
uint32_t meExecuteStringVerify(liveSupportStringVerify_s* verify);

// A string put in a string verify's list, as _pinataactorNetSyncCreateExecute inlines it: a block of the list holding
// the string's length (+0) and a copy of it made with glMemAlloc (+2). The record is live support's (a 6 byte guest
// block holding a guest address), so its layout stays with that module.
uint32_t liveSupportStringVerifyAddString(liveSupportStringVerify_s* verify, const char16_t* text);

}  // namespace detip::native::live

namespace detip::native::pinataavatar {

// pinataavatarInstSetMature(avatar, mature) (sub_825654D8): the avatar's maturity set and sent to the session.
void pinataavatarInstSetMature(avatar::avatarInst_s* avatar, uint32_t mature);

}  // namespace detip::native::pinataavatar

namespace detip::native::pinatajuice {

// pinatajuiceNetSyncSendInteractionPossible(avatar, possible, a) (sub_82520A68) and pinatajuiceNetSyncSendProperty
// (sub_82521588): juice net sync sends, which pack network bits. (The second also in pinatajuice_pending.h.)
void pinatajuiceNetSyncSendInteractionPossible(avatar::avatarInst_s* avatar, uint32_t possible, uint32_t a);
void pinatajuiceNetSyncSendProperty(avatar::avatarInst_s* avatar, uint32_t properties);

}  // namespace detip::native::pinatajuice

namespace detip::native::player {

// The player workspace at 0x83DBED4C: the local player (+4), the tutorial player (+24), the tutorial flag (+48) and the
// just for fun flag (+52). (Also in generator2_pending.h and stats_pending.h.)
playerInst_s* playerInstGetLocalPlayer();
playerInst_s* playerInstGetTutorialPlayer();
int32_t playerInstGetTutorialFlag();
int32_t playerInstGetJustForFunFlag();

}  // namespace detip::native::player

namespace detip::native::requirements {

struct requirementsMemory_s;  // a requirement memory (requirements_types.h)

// requirementsManagerAddMemories(obj, memories, count) (sub_82535E50): the requirement memories a message carried
// given to the actor. (As in requirements.h.)
void requirementsManagerAddMemories(avatar::avatarInst_s* obj, const requirementsMemory_s* memories, uint32_t count);

}  // namespace detip::native::requirements

namespace detip::native::scene {

// sceneMainPinataStallUntilGraphicsThreadIdle(scene) (sub_8253B5E8). (As in scene_pinata.h.)
void sceneMainPinataStallUntilGraphicsThreadIdle(app::appScene_s* scene);

// The draw params' pass (+4), view (+16) and light (+20, null outside a light's pass) (also in avatar_pending.h), and
// the view index its visibility bit is (+0). Read inline.
uint32_t sceneObjDrawParamsGetPass(const sceneObjDrawParams_s* params);
const sceneObjDrawView_s* sceneObjDrawParamsGetView(const sceneObjDrawParams_s* params);
const sceneObjDrawLight_s* sceneObjDrawParamsGetLight(const sceneObjDrawParams_s* params);
uint32_t sceneObjDrawParamsGetVisibilityIndex(const sceneObjDrawParams_s* params);

// A draw view's camera position (+14548) and a draw light's basis (+4). (Also in avatar_pending.h.)
const ml::mlVec* sceneObjDrawViewGetCameraPos(const sceneObjDrawView_s* view);
const ml::mlMtx44* sceneObjDrawLightGetBasis(const sceneObjDrawLight_s* light);

// The pinata workspace's garden main (+2276) (also in generator2_pending.h) and its cursors (+2280). Read inline.
garden::gardenMain_s* scenePinataGetGardenMain(const scenePinata_s* pinata);
cursor::cursorMain_s* scenePinataGetCursorMain(scenePinata_s* pinata);

// sceneSfxUnitIsActive, sceneSfxUnitRelease, sceneSfxUnitInit, sceneSfxUnitRequestPlay and sceneSfxGetLock are native
// in game/scene/scene_sfx.h.

// Whether a unit is on an active list is native (scene_sfx.h's sceneSfxUnitIsOnActiveList).

}  // namespace detip::native::scene

namespace detip::native::spawn {

// spawn_supportPinataCreateGeneralEx(scene, pos, rot, tag, a, b, scale, scale2) (rex_spawn_supportPinataCreateGeneralEx_82575C30):
// a new pinata, or null. (Also in generator2_pending.h.)
avatar::avatarInst_s* spawn_supportPinataCreateGeneralEx(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, int32_t tag, uint32_t a, uint32_t b, float scale, float scale2);

}  // namespace detip::native::spawn

namespace detip::native::support {

// supportPinataCreateGeneralForNet(scene, pos, rot, gameScale, tag, creationPlayedTime, age, owner, gameId)
// (sub_82575B40): a pinata made for the net, owned by the create params' game id when given. (As in
// support_pinata_garden.h.)
avatar::avatarInst_s* supportPinataCreateGeneralForNet(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, float gameScale, int32_t tag, float creationPlayedTime, float age, int32_t owner, const obj::gameIdComplete_s* gameId);

}  // namespace detip::native::support

namespace detip::native::support {

// meGetGossip(tag, player, phrase, other) (sub_825793B0): nonzero with a piece of gossip in phrase.
uint32_t meGetGossip(int32_t tag, player::playerInst_s* player, char* phrase, uint32_t other);

// supportPinataTagClassify(tag) (sub_825A0818) and supportPinataTagGetShortestName(tag) (sub_825A1B58). (Also in
// bif_pending.h.)
int32_t supportPinataTagClassify(int32_t tag);
const char* supportPinataTagGetShortestName(int32_t tag);

// supportPinataMsg_Send_AbilityModify(avatar, ability, state) (sub_82588BF8). (Also in pinatajuice_pending.h.)
uint32_t supportPinataMsg_Send_AbilityModify(avatar::avatarInst_s* avatar, uint32_t ability, uint32_t state);

// The pinata messages the create executes send: supportPinataMsg_Send_CreatedByTransmute(avatar, tag) (sub_82589678),
// supportPinataMsg_Send_SetAge(actor, age) (sub_82588470), supportPinataMsg_Send_SetResident(avatar, resident, a)
// (sub_82588800), supportPinataMsg_Send_JournalEntryUnlock(tag) (sub_8258B240) and supportPinataMsg_Send_GetTurnedOn
// (avatar) (sub_82588978).
uint32_t supportPinataMsg_Send_CreatedByTransmute(avatar::avatarInst_s* avatar, int32_t tag);
uint32_t supportPinataMsg_Send_SetAge(avatar::avatarInst_s* actor, float age);
void supportPinataMsg_Send_SetResident(avatar::avatarInst_s* avatar, uint32_t resident, uint32_t a);
void supportPinataMsg_Send_JournalEntryUnlock(int32_t tag);
uint32_t supportPinataMsg_Send_GetTurnedOn(avatar::avatarInst_s* avatar);

// supportPinataModelChangeModelSpecificById(avatar, id) (sub_82587288), supportPinataActorExplodeAndReconstruct(actor)
// (sub_82558368), supportPinataAnimalSetReadyToProduce(actor, ready) (sub_8255D3E8),
// supportPinataHelperSetAButtonToTalk(avatar) (sub_8257CBF8), supportPinataAnimalDinosaurSetColourIndex(actor, index)
// (sub_82559420) and supportPinataAnimalDinosaurApplySwitches(actor, switches) (sub_825592B8).
void supportPinataModelChangeModelSpecificById(avatar::avatarInst_s* avatar, uint32_t id);
void supportPinataActorExplodeAndReconstruct(avatar::avatarInst_s* actor);
void supportPinataAnimalSetReadyToProduce(avatar::avatarInst_s* actor, uint32_t ready);
void supportPinataHelperSetAButtonToTalk(avatar::avatarInst_s* avatar);
void supportPinataAnimalDinosaurSetColourIndex(avatar::avatarInst_s* actor, uint32_t index);
void supportPinataAnimalDinosaurApplySwitches(avatar::avatarInst_s* actor, const uint32_t* switches);

// The original owner's label: supportPinataLabelSetOriginalOwnersLabel(avatar, label) (sub_82580548),
// supportPinataLabelGetCurrentTexture(avatar) (sub_825807B8), supportPinataLabelClearTextureOverrides(juice)
// (sub_82580898; also in pinatajuice_pending.h), supportPinataLabelCreateTextureOverride(avatar, texture)
// (sub_82580428) and supportPinataLabelNetSyncExecuteOrignalOwners(a) (sub_82654870).
struct supportPinataLabelRawData_s;  // a label as it is saved and sent (support_pinata_label_types.h)
void supportPinataLabelSetOriginalOwnersLabel(avatar::avatarInst_s* inst, const supportPinataLabelRawData_s* rawData);
db::dbTexture_s* supportPinataLabelGetCurrentTexture(avatar::avatarInst_s* inst);
void supportPinataLabelClearTextureOverrides(pinatajuice::pinatajuiceInst_s* juice);
gl::glModelTexOverride_s* supportPinataLabelCreateTextureOverride(avatar::avatarInst_s* inst, db::dbTexture_s* texture);
void supportPinataLabelNetSyncExecuteOrignalOwners();

// The listeners told of an inserted pinata: the totem's (tag 402, the word at 0x83DBDBF4), the pets' (state 2, at
// 0x83DBDC08) and the helpers' (tags 390 to 393 and 403, at 0x83DBDC30), each a scene controller or null. Read inline
// (support_pinata_insert_listener.cpp).
enum supportPinataInsertListener : uint32_t {
  kInsertListenerTotem = 0,
  kInsertListenerPet = 1,
  kInsertListenerHelper = 2,
};
obj::objInst_s* supportPinataGetInsertListener(uint32_t listener);

// supportMsg_Send_NotifyOfAvatarInserted(target, avatar) (sub_8228CE88).
uint32_t supportMsg_Send_NotifyOfAvatarInserted(obj::objInst_s* target, avatar::avatarInst_s* avatar);

}  // namespace detip::native::support

namespace detip::native::thread {

// threadSpinLockNestedLock(lock) (sub_8228D8C0), and its release (one level less, freed at the last), which the
// original inlines. (Also in avatar_pending.h.)
void threadSpinLockNestedLock(threadSpinLockNested_s* lock);
void threadSpinLockNestedUnlock(threadSpinLockNested_s* lock);

}  // namespace detip::native::thread

namespace detip::native::ui {

// uiGameAvatarGetDefaultNameForAvatar(avatar, a) (sub_825AEBA8): the name an unnamed pinata is given.
const char16_t* uiGameAvatarGetDefaultNameForAvatar(avatar::avatarInst_s* avatar, uint32_t a);

// The signed in user of MeUiSystemInst (0x83DBD4C0 +0x2C). (Also in asset_pending.h.)
uint32_t uiSystemInstGetUserIndex();

}  // namespace detip::native::ui

namespace detip::native::pinataactor {

// Not native (this module's own live message sends, which pack guest network bits; pinataactor_accessory.cpp):
// mePinataactorAccessorySendMessageWithTag(actor, tag, colour, animated) (sub_82500728),
// mePinataactorAccessorySendMessage(actor, removeAll, fromNetwork) (sub_82500958) and
// mePinataactorAccessorySendRemoveMessage(actor, tag, explode) (sub_82500A30).
void mePinataactorAccessorySendMessageWithTag(avatar::avatarInst_s* actor, int32_t tag, int32_t colour, uint32_t animated);
void mePinataactorAccessorySendMessage(avatar::avatarInst_s* actor, uint32_t removeAll, uint32_t fromNetwork);
void mePinataactorAccessorySendRemoveMessage(avatar::avatarInst_s* actor, int32_t tag, uint32_t explode);

}  // namespace detip::native::pinataactor
