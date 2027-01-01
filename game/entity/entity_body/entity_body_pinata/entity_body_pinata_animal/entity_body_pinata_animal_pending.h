#pragma once

// entity body pinata animal, native: what the native animal body files call that has no native version yet, by the
// stage 1 symbol each stands for. Fields of other modules' structures that the native structures keep as padding go
// through accessors here, with the guest offset they stand for. Raw asset records the animal body reads (the animal
// impact table, the stats data) are behind accessors a native loader fills.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/actor/actor_body_types.h"
#include "game/actor/actor_types.h"
#include "game/entity/entity_body_types.h"
#include "game/ml/ml_types.h"
#include "game/obj/obj_types.h"
#include "game/support/support_pinata_msg.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::cursor {

struct cursorInst_s;  // a player's cursor (stage 1 game/cursor)

}  // namespace detip::native::cursor

namespace detip::native::garden {

struct gardenMain_s;  // the pinata garden (stage 1 game/garden)

}  // namespace detip::native::garden

namespace detip::native::live {

struct liveSessionInst_s;  // a live session

}  // namespace detip::native::live

namespace detip::native::model {

struct modelInst_s;  // a drawn model (glModel_s, stage 1 game/gl)

}  // namespace detip::native::model

namespace detip::native::pad {

struct padInfo_s;

}  // namespace detip::native::pad

namespace detip::native::player {

struct playerInst_s;

}  // namespace detip::native::player

namespace detip::native::scenegraph {

struct scenegraphInst_s;

}  // namespace detip::native::scenegraph

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::stats {

struct statsCommon_s;
struct statsActorMovement_s;

}  // namespace detip::native::stats

namespace detip::native::entity {

// Entity functions converted alongside (the other entity forks' files), declared with the signatures their native
// versions take: the pinata body (entity_body_pinata.cpp and its parts), and the perform trick state.

// entityBodyPinataClassFuncInit(funcs) (sub_8238AD58): the pinata body class's table.
void entityBodyPinataClassFuncInit(entityBodyPinataFunc_s* funcs);

// _entityBodyPinataPreAnimUpdate(body, pad) (sub_8238BA68), _entityBodyPinataPostAnimBuild(body) (sub_8238BD38) and
// _entityBodyPinataMessageHandler(body, msg) (sub_8238B438): the pinata body's table slots.
void _entityBodyPinataPreAnimUpdate(actor::actorBodyInst_s* body, pad::padInfo_s* pad);
void _entityBodyPinataPostAnimBuild(actor::actorBodyInst_s* body);
uint32_t _entityBodyPinataMessageHandler(entityBodyPinataInst_s* body, obj::objMsg_s* msg);

// entityBodyPinataAddHappyMeterEvent(body, meter, event, value) (sub_82386EC0) and
// entityBodyPinataHappyMeterGetMode(body) (sub_82387130).
void entityBodyPinataAddHappyMeterEvent(entityBodyPinataInst_s* body, entityBodyPinataHappyMeter_s* meter, uint32_t event, int32_t value);
int32_t entityBodyPinataHappyMeterGetMode(entityBodyPinataInst_s* body);

// entityBodyPinataHaloShow(halo, aid, time, scene) (sub_82386678) and entityBodyPinataHaloDestruct(halo, scene)
// (sub_823867C8): a halo shown for a time (-1 for good) in the scene (null for the actor's), and taken down.
void entityBodyPinataHaloShow(entityBodyPinataHalo_s* halo, const char* aid, float time, app::appScene_s* scene);
void entityBodyPinataHaloDestruct(entityBodyPinataHalo_s* halo, app::appScene_s* scene);

// entityBodyPinata_meSetMovementAnimSpeeds(speeds, movementType, style, min, max) (sub_8238C3D8) and
// entityBodyPinata_meGetMovementAnimSpeeds(speeds, style, min, max, movementType) (sub_8238C4A0): a movement style's
// anim speed range set in or read from a speeds table.
void entityBodyPinata_meSetMovementAnimSpeeds(stats::statsActorMovementAnimSpeeds_s* speeds, int32_t movementType, uint32_t style, float minAnimSpeed, float maxAnimSpeed);
void entityBodyPinata_meGetMovementAnimSpeeds(const stats::statsActorMovementAnimSpeeds_s* speeds, int32_t style, float* minAnimSpeed, float* maxAnimSpeed, uint32_t movementType);

// entityStatePinataPerformTrickInstSendTrickId(actor, trick) (sub_8242BE00): every session member told the actor's
// trick (a live message; packs network bits).
void entityStatePinataPerformTrickInstSendTrickId(avatar::avatarInst_s* actor, uint32_t trick);

// A paving slab's lit count (the word at +3784 of an entityAvatarPinataPaving avatar, tag class 24): the pinata bodies
// standing on it. Read inline.
uint32_t entityAvatarPinataPavingGetLitCount(const avatar::avatarInst_s* paving);

}  // namespace detip::native::entity

namespace detip::native::pinataactor {

// The pinata actor's net sync sends, which pack network bits (left out of native pinataactor):
// pinataactorNetSyncSendVariantColour(actor, colour) (sub_8250EAA0), pinataactorNetSyncSendFlagWithKey(actor, flag,
// key) (sub_8250FAB8) and pinataactorNetSyncSendHealth(actor, health, fromNetwork) (sub_8250E590).
void pinataactorNetSyncSendVariantColour(avatar::avatarInst_s* actor, int32_t colour);
void pinataactorNetSyncSendFlagWithKey(avatar::avatarInst_s* actor, uint32_t flag, uint32_t key);
void pinataactorNetSyncSendHealth(avatar::avatarInst_s* actor, float health, uint32_t fromNetwork);

}  // namespace detip::native::pinataactor

namespace detip::native::support {

// supportPinataAnimalSetReadyToProduce(actor, ready) (sub_8255D3E8) and supportPinataActorExplodeAndReconstruct(actor)
// (sub_82558368). (As in pinataactor_pending.h.) The pinata messages and tag queries are native (support_pinata_msg.h).
void supportPinataAnimalSetReadyToProduce(avatar::avatarInst_s* actor, uint32_t ready);
void supportPinataActorExplodeAndReconstruct(avatar::avatarInst_s* actor);

// supportPinataSpecialAbilityGetAbilityId(actor) (sub_8255C7E8), supportPinataSpecialAbilityCanProduceRequirementsCheck
// (actor, a) (sub_8255C9A0) and supportPinataSpecialAbilityIsTargetSuitable(actor, target) (sub_8255BB28).
int32_t supportPinataSpecialAbilityGetAbilityId(avatar::avatarInst_s* actor);
int32_t supportPinataSpecialAbilityCanProduceRequirementsCheck(avatar::avatarInst_s* actor, uint32_t a);
int32_t supportPinataSpecialAbilityIsTargetSuitable(avatar::avatarInst_s* actor, avatar::avatarInst_s* target);

// supportPinataAnimalTricksIsTrickPerformer(actor) (sub_8255CE38), supportPinataAnimalSetTextureVariant(actor, body,
// actions) (sub_8255A210; actions from the stats, its own record), supportPinataAnimalDinosaurReleaseTextures(actor)
// (sub_825597C0), supportPinataAnimalDinosaurGetColourIndex(actor) (sub_825594D0),
// supportPinataAnimalDinosaurSetColourIndex(actor, colour) (sub_82559420) and
// supportPinataAnimalSetBlendShapesForFrown(actor) (sub_8255D370).
uint32_t supportPinataAnimalTricksIsTrickPerformer(avatar::avatarInst_s* actor);
void supportPinataAnimalSetTextureVariant(avatar::avatarInst_s* actor, entity::entityBodyPinataAnimalInst_s* body, uint32_t variant);
void supportPinataAnimalDinosaurReleaseTextures(avatar::avatarInst_s* actor);
uint32_t supportPinataAnimalDinosaurGetColourIndex(avatar::avatarInst_s* actor);
void supportPinataAnimalDinosaurSetColourIndex(avatar::avatarInst_s* actor, uint32_t colour);
void supportPinataAnimalSetBlendShapesForFrown(avatar::avatarInst_s* actor);

// supportPinataRewardPlayerForAction(action, player, cursor, actor, a) (sub_82591160),
// supportPinataBootyCreateMoneyAtPos(scene, pos, amount, time) (sub_82572D00), supportPinataImpactNetSyncSendHitPoints
// (actor, points) (sub_8257E7C8), supportPinataImpactNetSyncSendImpactSfx(actor, sfx, sessionKey) (sub_8257EB38) and
// supportPinataAvatarNetSyncCalloutExec(actor, callout) (sub_82564B58).
void supportPinataRewardPlayerForAction(uint32_t action, uint32_t player, cursor::cursorInst_s* cursor, avatar::avatarInst_s* actor, uint32_t a);
uint32_t supportPinataBootyCreateMoneyAtPos(app::appScene_s* scene, const ml::mlVec* pos, uint32_t amount, float radius);
void supportPinataImpactNetSyncSendHitPoints(avatar::avatarInst_s* avatar, uint32_t hitPoints);
void supportPinataImpactNetSyncSendImpactSfx(avatar::avatarInst_s* actor, uint32_t sfx, uint32_t sessionKey);
void supportPinataAvatarNetSyncCalloutExec(avatar::avatarInst_s* actor, uint32_t callout);

// supportSceneIsThisASubGardenScene(scene) (sub_8228D0F0), supportPinataScriptTutorialPreventsSickness(tag, scene)
// (sub_825938C0), supportPinataMemoryAddExperience(actor, kind, a, b) (sub_82586CF0),
// supportPinataActorIsOnSurfaceWithPreference(actor, preference) (rex_supportPinataActorIsOnSurfaceWithPreference_82558D28),
// supportPinataActorPathAvoidAvatar(body, path, movement, avatar, data, cache) (sub_82551790; data is the asking
// message's words from +8) and supportPinataHelperSendHomeEarly(helper, reason) (sub_8257C2D8).
int32_t supportSceneIsThisASubGardenScene(const app::appScene_s* scene);
int32_t supportPinataScriptTutorialPreventsSickness(int32_t tag, app::appScene_s* scene);
void supportPinataMemoryAddExperience(avatar::avatarInst_s* actor, uint32_t kind, uint32_t a, uint32_t b);
uint32_t supportPinataActorIsOnSurfaceWithPreference(avatar::avatarInst_s* actor, uint32_t preference);
void supportPinataActorPathAvoidAvatar(actor::actorBodyInst_s* body, const entity::entityBodyPinataPath_s* path, entity::entityBodyPinataPathMovement_s* avoid, avatar::avatarInst_s* avatar, const ml::mlVec* pos, int32_t* cache);
void supportPinataHelperSendHomeEarly(avatar::avatarInst_s* helper, uint32_t reason);

}  // namespace detip::native::support

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_822395B8): 0xFFFFFFFF when the box key of save's session is a signed in local user.
// (As in actor_pending.h.)
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (sub_821EBC08). (As in actor_body_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::pinatajuice {

// pinatajuiceNetSyncSendProperty(avatar, properties) (sub_82521588), which packs network bits. (As in
// pinataactor_pending.h.)
void pinatajuiceNetSyncSendProperty(avatar::avatarInst_s* avatar, uint32_t properties);

}  // namespace detip::native::pinatajuice

namespace detip::native::player {

// The player the pinata messages count for: the current one, else the local player (the player workspace at
// 0x83DBED4C). Inlined by the original. (As in pinataactor_body_pending.h.)
playerInst_s* playerInstGetCurrentPlayer();

}  // namespace detip::native::player

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340, the CRT's). (As in pinataactor_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);

}  // namespace detip::native::libcmt

namespace detip::native::audio {

// assetIdText_Serialise(stream, aid) (sub_821D9D90): an asset id kept as its text (128 bytes) read or written. (As in
// actor_body_pending.h.)
int32_t assetIdText_Serialise(serialise::serialiseStream_s* stream, char* aid);

}  // namespace detip::native::audio

namespace detip::native::game {

// gameAssetRefGetAidString(label, aidText) (sub_822214B0), gameAssetRefGetAid(label, aid) (sub_822215D8) and
// gameEventSendCharacterFromTable(character, line, avatar, allsObj, subject, c) (sub_824CB440).
int32_t gameAssetRefGetAidString(const char* label, char* aidText);
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);
uint32_t gameEventSendCharacterFromTable(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, avatar::avatarInst_s* subject, uint32_t c);

}  // namespace detip::native::game

namespace detip::native::gl {

struct glModelTexOverride_s;

// glModelGetDoesColourDisplacementNameExist(model, name) (sub_822262B0), glModelTexOverrideAlloc(model, name)
// (sub_822241E0) and glModelTexOverrideReplaceTexture(override, texture, frame) (sub_82224328).
int32_t glModelGetDoesColourDisplacementNameExist(model::modelInst_s* model, const char* name);

// glModelSetColourDisplacementBlendByName(model, name, blend) (sub_822263D0). (As in avatar_pending.h.)
void glModelSetColourDisplacementBlendByName(model::modelInst_s* model, const char* name, float blend);

// glStringCompare(a, b) (sub_822276D0): 0 when the strings match. glStringCompareI(a, b) (sub_822271E0): 0 when they
// match in any case. (As in actor_body_pending.h.)
int32_t glStringCompare(const char* a, const char* b);
int32_t glStringCompareI(const char* a, const char* b);
glModelTexOverride_s* glModelTexOverrideAlloc(model::modelInst_s* model, const char* name);
void glModelTexOverrideReplaceTexture(glModelTexOverride_s* override, void* texture, uint32_t frame);

// The model's switch states (+212, two bits a switch; the byte at +221 holds the frown switch), its scenegraph
// instance (+324) and whether it reflects colour (the byte at +576). Read and written inline. (The first two also in
// avatar_pending.h.)
uint8_t* glModelGetSwitchStates(model::modelInst_s* model);
scenegraph::scenegraphInst_s* glModelGetScenegraphInst(model::modelInst_s* model);
uint8_t* glModelGetEnableReflectedColour(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session. The live sessions
// (g_liveSessions, 0x82C4A4D8): the session of each key from +20, its state at +12 and its word at +484 (set on the box
// that hosts it). Read inline. (As in pinataactor_accessory_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);
liveSessionInst_s* liveSessionsGetByKey(uint32_t key);

// liveSessionInstIsHosting(session) (sub_821C2158), whether the user group's slot of a user holds a user (the word at
// 0x82C4AC80 + user * 72; read inline) and liveUserGroupGetSessionKey(user, sessionKey) (sub_8223EA30). (As in
// pinataactor_pending.h.)
uint32_t liveSessionInstIsHosting(uint32_t session);
int32_t liveUserGroupIsUserSet(uint32_t user);
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t sessionKey);
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
int32_t liveSessionInstGetIsHost(const liveSessionInst_s* session);

}  // namespace detip::native::live

namespace detip::native::audio {

// audioCueIdGetToken(name) (sub_821D9CD8): the token of a cue's name. (As in scene_sfx_pending.h.)
uint32_t audioCueIdGetToken(const char* name);

}  // namespace detip::native::audio

namespace detip::native::ui {

// uiSystemMessageHandler(msg) (sub_8228E258).
uint32_t uiSystemMessageHandler(void* msg);

// Whether the tutorial has released the game it froze (the guest word at 0x83DC25F0; while it has not, hits do not
// break an animal), and the signed in user of MeUiSystemInst (0x83DBD4C0 +0x2C). (As in pinataactor_pending.h.)
uint32_t uiTutorialGetReleased();
uint32_t uiSystemInstGetUserIndex();

}  // namespace detip::native::ui

namespace detip::native::cursor {

// cursorInstRunCallout(cursor, actor, callout, other) (sub_822C9ED0), and a cursor's session key (the byte at +172).
void cursorInstRunCallout(cursorInst_s* cursor, avatar::avatarInst_s* actor, uint32_t callout, avatar::avatarInst_s* other);
uint8_t cursorInstGetSessionKey(const cursorInst_s* cursor);

}  // namespace detip::native::cursor

namespace detip::native::garden {

// gardenMainGetGarden() (sub_824E10D8): the garden being played. The garden's scene (+0) and its time scale (its time
// at +19204, the scale at +16 of it). Read inline.
gardenMain_s* gardenMainGetGarden();
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);
float gardenMainGetTimeScale(const gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::ml {

// mlPulse_Serialise(stream, pulse) (sub_822492A8).
int32_t mlPulse_Serialise(serialise::serialiseStream_s* stream, mlPulse_s* pulse);

}  // namespace detip::native::ml

namespace detip::native::pinataavatar {

// pinataavatarInstSendPackedValue(avatar, value) (sub_825655B8): the avatar's packed value sent to the other boxes
// (packs network bits).
void pinataavatarInstSendPackedValue(avatar::avatarInst_s* avatar, float value);

}  // namespace detip::native::pinataavatar
