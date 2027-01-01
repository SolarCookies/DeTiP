#pragma once

// support pinata world, native: what the world support files (the A* support, the trapped fill, the targets, the
// helpers and Dastardos, the bif support) call that has no native version yet. Declared only, with the guest symbol
// each stands for; they get their definitions when their modules go native.
//
// Fields the original reads inline from structures that have no native layout yet (the garden, the stats records past
// what stats_types.h pins, the vertex path asset, the Dastardos workspace, the cursors, the players, the bif plant's
// stats) are declared as accessors with the offset or address the original uses. Declarations other pending headers
// already have are repeated here word for word.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/game_event/game_event_types.h"
#include "game/obj/obj_types.h"
#include "game/pinataobj/pinataobj.h"
#include "game/scene/scene_control_types.h"
#include "game/scene/scene_fwd.h"
#include "game/support/support_pinata/support_pinata_create_ida.h"
#include "game/support/support_pinata_msg.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::ui {

struct uiLocTextArgList_s;  // the arguments a localised text is filled with (gameEventSendCharacter)

}  // namespace detip::native::ui

namespace detip::native::astar {

struct aStarData_s;
struct aStarInst_s;
struct aStarNodeList_s;
struct aStarSurfaceTable_s;

// Me_24.ticks (the guest word at 0x82C34528): the game's tick counter, which the path search history records. (As in
// astar_pending.h.)
uint32_t GameTicks();

}  // namespace detip::native::astar

namespace detip::native::actor {

struct actorMindInst_s;
struct actorStrategyInst_s;

// actorStrategyInstSetStrategyId(strategy, id) (native in game/actor, actor_mind.h): its native signature, copied
// because actor_mind.h brings in actor_body_pending.h, which cannot sit beside the scene headers.
void actorStrategyInstSetStrategyId(actorStrategyInst_s* strategy, uint32_t id);

}  // namespace detip::native::actor

namespace detip::native::avatar {

struct avatarInst_s;

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08): the avatar's world position. (As in avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::anim {

struct animPose_s;
struct animMixer_s;
struct animMixerStreamParams_s;
struct animBase;  // an animation asset (the anim library's)

// animMixerStartStream(mixer, streamId, params, aid, anim) (sub_821C24C0): a stream started from an asset or an
// animation of the caller's. (As in avatar_pending.h and bif_pending.h.)
uint32_t animMixerStartStream(animMixer_s* mixer, uint32_t streamId, const animMixerStreamParams_s* params, const uint8_t* aid, const animBase* anim);

}  // namespace detip::native::anim

namespace detip::native::model {

struct modelInst_s;  // a drawn model (glModel_s)

}  // namespace detip::native::model

namespace detip::native::db {

struct dbVertexPath_s;  // a model's vertex path (game/db/db_types.h)

}  // namespace detip::native::db

namespace detip::native::gl {

// glModelGetPose(model) (sub_82225890): the pose of the active scene's buffer, its override when set. (As in
// avatar_pending.h.) glModelGetDbVertexPath(model) (sub_822258E8): the model's vertex path asset.
anim::animPose_s* glModelGetPose(model::modelInst_s* model);
const db::dbVertexPath_s* glModelGetDbVertexPath(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::cursor {

struct cursorInst_s;  // a player's cursor

// cursorInstGetPartnerCursor(cursor) (sub_822CBB08): the other cursor of the same player box. (As in
// entity_strategy_pending_id01.h.)
cursorInst_s* cursorInstGetPartnerCursor(cursorInst_s* cursor);

// A cursor's camera's avatar (the camera at +216, its avatar at +0, null without a camera) and whether it is driven
// remotely (+1280). Read inline. (As in entity_strategy_pending_id01.h.)
avatar::avatarInst_s* cursorInstGetCameraAvatar(const cursorInst_s* cursor);
int32_t cursorInstGetRemote(const cursorInst_s* cursor);

// The cursor's link mode (+3848; 8 asks the avatar whether it is linked). Read inline.
int32_t cursorInstGetLinkMode(const cursorInst_s* cursor);

}  // namespace detip::native::cursor

namespace detip::native::ui {

struct uiLocTextArgList_s;  // the arguments a localised text is filled with

// The ui system's signed in user (the word at 0x83DBD4C0 +44). Read inline.
uint32_t uiSystemGetSignedInUser();

}  // namespace detip::native::ui

namespace detip::native::live {

// A user of the live user group (g_meLiveUserGroup, 0x82C4AC70, 72 bytes a user): its gamertag (+28) and its xuid
// (+64). Read inline. (As in live_access.cpp.)
const char16_t* liveUserGroupGetUserName(uint32_t user);
uint64_t liveUserGroupGetUserXuid(uint32_t user);

}  // namespace detip::native::live

namespace detip::native::app {

// The scene workspace's units (0x83D26F70, five of 504 bytes from +144): a unit's scene (+4) and its scene type
// (appSceneId_e, +16). Read inline. (As in pinataactor_pending.h.)
appScene_s* appSceneWorkspaceGetUnitScene(uint32_t unit);
int32_t appSceneWorkspaceGetUnitType(uint32_t unit);

}  // namespace detip::native::app

namespace detip::native::game {

// gameEventSendCharacterFromTableEx(character, line, r5 to r10, then eight stack words) (sub_824CB760): a character's
// line said with text arguments (the ninth argument). (As in bif_pending.h.)
uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f, ui::uiLocTextArgList_s* args, uint32_t g, uint32_t h, uint32_t i, uint32_t j, uint32_t k, uint32_t l, uint32_t m);

}  // namespace detip::native::game

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_822395B8): 0xFFFFFFFF when the box key of save's session is a signed in local user.
// (As in actor_pending.h.)
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

namespace detip::native::garden {

struct gardenMain_s;  // a garden's main workspace

}  // namespace detip::native::garden

namespace detip::native::scene {

struct sceneRegionWorkspace_s;
struct scenePinataFencePanels_s;
struct scenePinataFenceGatesWorkspace_s;

}  // namespace detip::native::scene

namespace detip::native::stats {

struct statsCommon_s;

}  // namespace detip::native::stats

namespace detip::native::garden {

// The garden's scene (+0). Read inline. (As in avatar_pending.h.)
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

// The garden's fence (+19196): its panels at its +4 (as in entity_mind_pinata_animal_pending.h) and its gates at its
// +12. Read inline.
scene::scenePinataFencePanels_s* gardenMainGetFencePanels(const gardenMain_s* garden);
scene::scenePinataFenceGatesWorkspace_s* gardenMainGetFenceGates(const gardenMain_s* garden);

// gardenBudgetGetIsTagAvailable(tag, tagClass) (sub_824DC2B8): nonzero when the garden's budget allows another of the
// tag. (As in bif_pending.h.)
int32_t gardenBudgetGetIsTagAvailable(int32_t tag, int32_t tagClass);

// gardenRegionContainsPosition(regions, pos, region) (sub_8226A270): nonzero when pos lies in a region of the kind. (As
// in entity_mind_pinata_animal_achievegoal_pending.h.)
int32_t gardenRegionContainsPosition(scene::sceneRegionWorkspace_s* regions, const ml::mlVec* pos, uint32_t region);

}  // namespace detip::native::garden

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataTinkerInst_s;  // the tinker's scene control

// The tag the tinker is told a crate went home with (+1468 of his control). Written inline.
int32_t* entitySceneControlPinataTinkerGetSentTag(entitySceneControlPinataTinkerInst_s* tinker);

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::entity {

struct entityStrategyPinataAnimalInst_s;

// A pinata avatar's target nodes (+4052, what its target group's update fills) and their count (+4092, kept for a
// local one). Read and written inline.
int32_t* entityAvatarPinataGetTargetNodes(avatar::avatarInst_s* avatar);
uint32_t* entityAvatarPinataGetTargetNodeCount(avatar::avatarInst_s* avatar);

// A produce's wanted mode (+3788) and notify on rest flag (+3796), which a transmute into a produce sets in place.
// (Native in entity_avatar_pinata_class_fields.cpp, as in entity_strategy_pending_id04.h.)
int32_t* entityAvatarPinataProduceWantedMode(avatar::avatarInst_s* produce);
uint32_t* entityAvatarPinataProduceNotifyOnRest(avatar::avatarInst_s* produce);

}  // namespace detip::native::entity


namespace detip::native::db {

struct dbModel_s;

}  // namespace detip::native::db

namespace detip::native::model {

// A drawn model's fade (+680 the amount, +676 on). Read and written inline. (As in
// entity_scenecontrol_pinata_mate_pending.h.)
float* glModelGetFadeAmount(modelInst_s* model);
uint32_t* glModelGetFadeOn(modelInst_s* model);

}  // namespace detip::native::model

namespace detip::native::libcmt {

// sprintf_s(buffer, size, format, ...) (the guest's CRT): a formatted string into buffer. (As in other pending headers.)
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);

}  // namespace detip::native::libcmt

namespace detip::native::frame_rate {

// stage 1 support/frame_rate.h (no guest function): whether the frame rate fixes are on and how many console frames
// (30 Hz) a step of seconds is. (As in support_pinata_sweet_pending.h.)
bool Enabled();
float ConsoleFrames(float seconds);

}  // namespace detip::native::frame_rate

// What the helper files call (support_pinata_helper.cpp and support_pinata_helper_dastardos.cpp).

namespace detip::native::pad {

struct padInfo_s;  // a pad (stage 1 game/pad)

// The user a pad's class reports (its function at +260 called with the pad). Called inline.
uint32_t padInfoGetUser(padInfo_s* pad);

}  // namespace detip::native::pad

namespace detip::native::player {

struct playerInst_s;  // a player (stage 1 game/player)

// playerInstGetCurrentPlayer() (inlined from the player workspace, 0x83DBED4C): the tutorial player when there is one,
// else the first. (As in other pending headers.)
playerInst_s* playerInstGetCurrentPlayer();

// playerCreditsDebit(player, amount, a) (sub_8252B0E8). (As in other pending headers.)
void playerCreditsDebit(playerInst_s* player, uint32_t amount);

// A player's float at +36 (the play time the out of work alert is spaced by). Read inline. (As in
// entity_scenecontrol_misc_pending.h, which calls it the demo value.)
float playerInstGetDemoValue(const playerInst_s* player);

}  // namespace detip::native::player

namespace detip::native::cursor {

// A cursor's pad (the object at +212, its +8) and its count of holds (+3832). (As in
// entity_scenecontrol_misc_pending.h.) Its dialog flag (+3760), set while a dialog holds it. Read and written inline.
pad::padInfo_s* cursorInstGetPad(const cursorInst_s* cursor);
int32_t* cursorInstGetCameraLockCount(cursorInst_s* cursor);
int32_t* cursorInstGetInDialog(cursorInst_s* cursor);

}  // namespace detip::native::cursor

namespace detip::native::live {

struct liveSessionInst_s;  // a session of the session workspace

// The live sessions (g_liveSessions, 0x82C4A4D8): the session of each key from +20 (key 0 holds the box's own). Read
// inline. (As in avatar_pending.h.)
liveSessionInst_s* liveSessionsGetByKey(uint32_t key);

// A session's state (+12) and its flag at +484 (set as it ends). (As in support_pinata_actor_pending.h.)
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
uint32_t* liveSessionInstGetEnding(liveSessionInst_s* session);

// liveSessionInstIsClient(session) (sub_821C21A8). (As in avatar_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);

// meLiveMsgsInstGetDataBuffer(clear) (sub_8222ED40) and the buffer let go (inlined). (As in asset_pending.h.)
void* meLiveMsgsInstGetDataBuffer(uint32_t clear);
void meLiveMsgsInstReleaseDataBuffer(void* buffer);

// liveSessionGroupSendMessage(session, mode, target, a, msgId, channel, header, buffer, bits, b): a message sent to the
// session's boxes (mode 2 every box, 1 the target alone). (As in support_pinata_label_pending.h.)
uint32_t liveSessionGroupSendMessage(liveSessionInst_s* session, uint32_t mode, uint32_t target, uint32_t a, uint32_t msgId, uint32_t channel, const void* header, const void* buffer, uint32_t bits, uint32_t b);

}  // namespace detip::native::live

namespace detip::native::net {

// netPackCommonAvatarTo(buffer, id, extraOffset, global) (sub_822227E8): an object's game id; the bits written. (As in
// avatar_pending.h.) netPackPinataCompressXUIDTo(buffer, xuid, bit) (stage 1 net): an xuid packed at bit; its bits.
uint32_t netPackCommonAvatarTo(uint8_t* buffer, const obj::gameIdComplete_s* id, uint32_t extraOffset, uint32_t global);
uint32_t netPackPinataCompressXUIDTo(uint8_t* buffer, uint64_t xuid, uint32_t bit);

}  // namespace detip::native::net

namespace detip::native::pinatajuice {

// pinatajuiceNetSyncSendInteractionPossible(avatar, possible, a) (stage 1 game/pinatajuice). (As in other pending
// headers.)
void pinatajuiceNetSyncSendInteractionPossible(avatar::avatarInst_s* avatar, uint32_t possible, uint32_t a);

}  // namespace detip::native::pinatajuice

namespace detip::native::game {


// What the money dialog calls when it closes: the context it was given and the dialog's result.
using gameEventResultFunc = void (*)(void* context, uint32_t result);

// gameEventSendCharacterFromTableEx (sub_824CB760) with an avatar as its fourth argument (as in
// entity_body_pinata_pending.h), and with an owner, a callback and its context as its fifth, seventh and eighth (as
// entity_scenecontrol_pinata_frontend_pending.h has it, the callback taking the dialog's result).
uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t a, avatar::avatarInst_s* actor, uint32_t c, uint32_t d, uint32_t e, uint32_t f, ui::uiLocTextArgList_s* args, uint32_t g, uint32_t h, uint32_t i, uint32_t j, uint32_t k, uint32_t l, uint32_t m);
uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t a, uint32_t b, void* owner, uint32_t c, gameEventResultFunc callback, void* context, ui::uiLocTextArgList_s* args, uint32_t g, uint32_t h, uint32_t i, uint32_t j, uint32_t k, uint32_t l, uint32_t m);

// gameEventSendCharacter(character, aid, avatar, params, subject, args, c, d, e, f, g) (stage 1 game/gameevent): a character's
// line of an aid. (As in other pending headers.)
uint32_t gameEventSendCharacter(uint32_t character, const uint8_t* aid, avatar::avatarInst_s* avatar, gameEventCharacterParams_s* params, void* subject, ui::uiLocTextArgList_s* args, uint32_t c, int32_t d, uint32_t e, int32_t f, uint32_t g);

}  // namespace detip::native::game

namespace detip::native::ui {

// uiGameShowCredits(second) (stage 1 game/ui), uiGameCloseCredits() and uiGameAddSubjectLineWarning(): the credits
// shown while a money dialog is open, and the warning a second player's dialog adds. (The first two as in other
// pending headers.)
void uiGameShowCredits(uint32_t a);
void uiGameCloseCredits();
void uiGameAddSubjectLineWarning();

}  // namespace detip::native::ui

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataDastardosWorkspace_s;  // the garden's Dastardos workspace

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::garden {

// gardenMainGetGarden() (sub_824E10D8): the garden being played. (As in avatar_pending.h.)
gardenMain_s* gardenMainGetGarden();

// The garden's clock state (+19204). (As in generator2_pending.h.)
pinata::pinataClockState_s* gardenMainGetClockState(const gardenMain_s* garden);

// The garden's Dastardos workspace (+19228), helpers controller (+19404), doctor controller (+19408) and tinker
// controller (+19416). Read inline. (All but the helpers controller as in other pending headers.)
entity::scenecontrol::entitySceneControlPinataDastardosWorkspace_s* gardenMainGetDastardosWorkspace(gardenMain_s* garden);
scene::sceneControl_s* gardenMainGetHelpersController(const gardenMain_s* garden);
scene::sceneControl_s* gardenMainGetDoctorController(const gardenMain_s* garden);
scene::sceneControl_s* gardenMainGetTinkerController(const gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataHelpersHelperTypeList_s;

struct entitySceneControlPinataDoctorInst_s;
struct entitySceneControlPinataTinkerInst_s;

// entitySceneControlPinataDoctor_meSetSubState(inst, subState) and entitySceneControlPinataTinker_meSetSubState(inst,
// subState) (native in entity_scenecontrol_pinata_doctor.cpp and _tinker.cpp): their native signatures, copied because
// their headers bring in actor_pending.h, which cannot sit beside the scene headers. For the same reason the doctor's
// and the tinker's actor (their controllers' +0xA4, doctorActor and tinkerActor) are read through these accessors until
// the headers can meet.
void entitySceneControlPinataDoctor_meSetSubState(entitySceneControlPinataDoctorInst_s* inst, int32_t subState);
void entitySceneControlPinataTinker_meSetSubState(entitySceneControlPinataTinkerInst_s* inst, int32_t subState);
avatar::avatarInst_s* entitySceneControlPinataDoctorGetActor(const entitySceneControlPinataDoctorInst_s* inst);
avatar::avatarInst_s* entitySceneControlPinataTinkerGetActor(const entitySceneControlPinataTinkerInst_s* inst);

// entitySceneControlPinataBuilderArrivedAtGreasySpoon(avatar) (native in entity_scenecontrol_pinata_builder.cpp): its
// native signature, copied because its header brings in actor_pending.h, which cannot sit beside the scene headers.
void entitySceneControlPinataBuilderArrivedAtGreasySpoon(avatar::avatarInst_s* avatar);

// meGetIndexFromHelperTag(lists, tag) (sub_823D9EA0) and meCheckTotals(lists) (sub_823DA1E0): native in
// entity_scenecontrol_pinata_helpers.cpp, but inside its unnamed namespace, so declared here with their native
// signatures until that file exports them.
int32_t meGetIndexFromHelperTag(entitySceneControlPinataHelpersHelperTypeList_s* lists, int32_t tag);
void meCheckTotals(entitySceneControlPinataHelpersHelperTypeList_s* lists);

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::stats {

// statsActorMovementGetAnimAid1(stats, aid) (sub_8254ABE0): the aid at +1792 of an actor's stats into aid; nonzero when
// it is set. The out of work alert's check.
int32_t statsActorMovementGetAnimAid1(const statsCommon_s* stats, uint8_t* aid);

}  // namespace detip::native::stats

namespace detip::native::support {

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8): a player's stat asked for. (As in
// support_pinata_msg_pending.h.)
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

// supportPinataActorStrategyDestinationSelectNearPoint(strategy, out, point, exclusive, region, enabled, source, speed,
// radius) (support A's actor strategy destination): a destination near point. (As in support_pinata_actor.h.)
uint32_t supportPinataActorStrategyDestinationSelectNearPoint(entity::entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out, const ml::mlVec* point, uint32_t exclusive, int32_t region, uint32_t enabled, uint32_t source, float speed, float radius);

// supportPinataActorInteractionNetSyncSendReleaseControl(actor, slot) and
// supportPinataActorInteractionNetSyncSendGiveCashRequest(actor, amount) (support A's actor interaction net sync).
// (As in support_pinata_actor.h.)
void supportPinataActorInteractionNetSyncSendReleaseControl(avatar::avatarInst_s* actor, uint32_t slot);
void supportPinataActorInteractionNetSyncSendGiveCashRequest(avatar::avatarInst_s* actor, uint32_t amount);

}  // namespace detip::native::support

namespace detip::native::support {

// Other support groups (merged at the end).

// supportPinataFencePushOutWp (sub_825A0130) is native in game/support/support_pinata_msg.h.

// supportSceneIsThisASubGardenScene(scene) (sub_8228D0F0).
int32_t supportSceneIsThisASubGardenScene(const app::appScene_s* scene);

// The tags, the pinata messages and the object queries (supportPinataTagClassify, supportPinataTag_meGetLinkedTagOfTag,
// supportPinataMsg_Send_ActionQuery, _ActionModify, _AbilityModify, _CreatedByTransmute, supportPinataObjIsDecoy,
// supportPinataObjGetMaturity, supportPinataTagGetNumberOfLamps and supportPinataTagClassObjType) are declared in
// support_pinata_msg.h, included above.

// supportPinataCrateSendInstantly(scene, a, b, sceneId, crateTag, content, count, accessoryTag, accessoryColour,
// transmutedFrom, note, receiver, receiverName, unused, surpriseType, resident, gift) (sub_82574E28): a crate sent to a
// garden. The transmutation passes the receiver's gamertag where stage 1 names a receiver box. (As in
// support_pinata_sweet.h.)
void supportPinataCrateSendInstantly(app::appScene_s* scene, uint32_t a, uint32_t b, uint32_t sceneId, uint32_t crateTag, int32_t content, uint32_t count, int32_t accessoryTag, uint32_t accessoryColour, int32_t transmutedFrom, const char16_t* note, uint64_t receiver, const char16_t* receiverName, uint32_t unused, uint32_t surpriseType, uint32_t resident, uint32_t gift);

// supportPinataSceneGetTinkerController() (sub_82592A50): the garden's tinker controller, or null (as
// support_pinata_garden.h has it).
scene::sceneControlObjInst_s* supportPinataSceneGetTinkerController();

struct supportPinataAvatarSweet_s;  // a sweet's part (support_pinata_sweet_types.h)

// supportPinataAvatarSweetSetInitialActionRestOnFloor(avatar, sweet, velocity, flag, value) (sub_8256DBA0): a sweet
// set resting on the floor. (As in support_pinata_sweet.h.)
void supportPinataAvatarSweetSetInitialActionRestOnFloor(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, const ml::mlVec* velocity, uint32_t flag, uint32_t value);

}  // namespace detip::native::support
