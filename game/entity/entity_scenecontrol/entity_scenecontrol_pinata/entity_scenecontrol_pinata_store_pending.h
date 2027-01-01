#pragma once

// entity scenecontrol pinata store group, native: what the store, challenges and journal controllers (and the journal's
// page parameters) call that has no native version yet, beyond entity_scenecontrol_pending.h. Declared only, with the
// guest symbol each stands for; they get their definitions when their modules go native.
//
// Fields the original reads inline from structures that have no native layout yet (the garden and its budget, the
// player, the challenge requirements, the cursor, the live sessions, the entity avatars the entity agents convert, the
// ui's xui objects) and guest globals other modules own are declared as accessors with the offset or address the
// original uses. Declarations other pending headers already have are repeated word for word, or come from
// asset_pending.h (the live sessions, messages and net packs) and fs_pending.h (the asynchronous results).
//
// XUI is reached through ui:: calls of our own names (the brief's ui namespace); each names the Xui call it stands for.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/asset/asset_pending.h"
#include "game/ds/ds_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pending.h"
#include "game/fs/fs_pending.h"
#include "game/game_event/game_event_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_fwd.h"
#include "game/support/support_pinata_msg.h"
#include "ml/ml_types.h"
#include "platform/platform_win32.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::actor {

struct actorBodyInst_s;  // an actor's body (game/actor)

}  // namespace detip::native::actor

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::anim {

struct animPose_s;  // a model's pose (game/anim)

}  // namespace detip::native::anim

namespace detip::native::challenge {

struct challengeRequirementInst_s;  // a player's challenge requirements (stage 1 game/challenge)

}  // namespace detip::native::challenge

namespace detip::native::cursor {

struct cursorMain_s;    // a scene's cursors (+2280 of the pinata workspace)
struct cursorMarker_s;  // a cursor's marker
struct cursorTarget_s;  // a cursor's target info

}  // namespace detip::native::cursor

namespace detip::native::entity {

struct entityAvatarPinataEggDino_s;  // an egg avatar's dino data (+4860 of the egg; 8 bytes)

}  // namespace detip::native::entity

namespace detip::native::garden {

struct gardenBudgetWorkspace_s;  // the garden budget (0x83A5A8A8)
using gardenBudget_s = gardenBudgetWorkspace_s;
struct gardenBudgetLimits_s;  // the budget's limits (its +27192)

}  // namespace detip::native::garden

namespace detip::native::gl {

struct glModelTexOverride_s;  // a texture of a model replaced

}  // namespace detip::native::gl

namespace detip::native::model {

struct modelInst_s;  // a drawn model (glModel_s)

}  // namespace detip::native::model

namespace detip::native::platform::online {

struct liveMsgAddress_s;  // where a live message came from

}  // namespace detip::native::platform::online

namespace detip::native::player {

struct playerHistory_s;  // a player's history

}  // namespace detip::native::player

namespace detip::native::award {

struct awardManager_s;  // the awards a player waits for (game/award)

}  // namespace detip::native::award

namespace detip::native::support {

struct supportPinataGameEvent_s;  // a game event (its layout is the support module's)

}  // namespace detip::native::support

namespace detip::native::ui {

struct uiXuiSystem_s;       // the XUI system the ui draws its scenes with
struct uiXuiClass_s;        // an XUI class (ui_xui_types.h)
struct uiLocTextArgList_s;  // the arguments a localised text is filled with

}  // namespace detip::native::ui

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataChallengesRuntime_s;
struct entitySceneControlPinataJournalInst_s;
struct entitySceneControlPinataStoreInst_s;

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::app {

// appSceneSwitchToThread(sceneState) (sub_821CABE0).
int32_t appSceneSwitchToThread(int32_t id);

// appSceneGetActiveSceneId() (sub_821C9FA0): the active scene's app scene id.
uint32_t appSceneGetActiveSceneId();

// The current scene (the holder at g_appSceneWorkspace + 0xC64, 0x83D27BD4, its +4), null without a holder. Read
// inline.
appScene_s* appSceneGetCurrentScene();

}  // namespace detip::native::app

namespace detip::native::challenge {

// challengeRequirementInstOpenLatestForCountry(reqs, country) (sub_822BF5B8),
// challengeRequirementInstOpenLatestTutorial(reqs) (sub_822BF900: the tutorial requirement opened, -1 for none) and
// challengeRequirementInstUpdateContinentCompleted(reqs, continent) (sub_822BF740).
void challengeRequirementInstOpenLatestForCountry(challengeRequirementInst_s* reqs, uint32_t country);
int32_t challengeRequirementInstOpenLatestTutorial(challengeRequirementInst_s* reqs);
void challengeRequirementInstUpdateContinentCompleted(challengeRequirementInst_s* reqs, int32_t continent);

}  // namespace detip::native::challenge

namespace detip::native::cursor {

// cursorNetSyncCompressCursorAndSceneFrom(buffer, bit, cursor) (sub_822E3E10): a cursor read from a message; the next
// bit. cursorNetSyncCompressCursorAndSceneTo(buffer, cursor, bit) (sub_822E3DB8): one written; the bits written.
uint32_t cursorNetSyncCompressCursorAndSceneFrom(const uint8_t* buffer, uint32_t bit, cursorInst_s** cursor);
uint32_t cursorNetSyncCompressCursorAndSceneTo(uint8_t* buffer, cursorInst_s* cursor, uint32_t bit);

// cursorMarkerNetSyncSendAck(cursor) (sub_822D67C0), cursorMarkerSetWaitingForLiveReply(marker, waiting, a)
// (sub_822E05D0), cursorMarkerSetMarkerMode(marker, mode, a) (sub_822DBA30), cursorMarkerGetActiveToken(marker)
// (sub_822DF958) and cursorMarkerCarry(marker, avatar, a, b, c) (sub_822DEDC8).
void cursorMarkerNetSyncSendAck(cursorInst_s* cursor);
void cursorMarkerSetWaitingForLiveReply(cursorMarker_s* marker, uint32_t waiting, uint32_t a);
void cursorMarkerSetMarkerMode(cursorMarker_s* marker, uint32_t mode, uint32_t a);
avatar::avatarInst_s* cursorMarkerGetActiveToken(cursorMarker_s* marker);
void cursorMarkerCarry(cursorMarker_s* marker, avatar::avatarInst_s* avatar, uint32_t a, uint32_t b, uint32_t c);

// cursorMainGetCursor(cursors, key) (sub_822CC598): the cursor of a session key, null for none. (As in
// pinataactor_accessory_pending.h.)
cursorInst_s* cursorMainGetCursor(cursorMain_s* cursors, uint8_t key);

// meFillTargetInfoStructureEx(target, avatar, a, b, c) (sub_822E60A0).
uint32_t meFillTargetInfoStructureEx(cursorTarget_s* targets, avatar::avatarInst_s* avatar, const ml::mlVec* pos, uint32_t suckMarker, uint32_t force);

// cursorInstSetPosAndRot(cursor, pos, rot, a) (sub_822C9F98).
void cursorInstSetPosAndRot(cursorInst_s* cursor, const ml::mlVec* pos, const ml::mlRot_s* rot, uint32_t a);

// A cursor's session member (+172, a signed byte), its target info (+220), its marker (+224) and its drop point
// (+3924). Read inline.
int32_t cursorInstGetSessionMember(const cursorInst_s* cursor);
cursorTarget_s* cursorInstGetTarget(cursorInst_s* cursor);
cursorMarker_s* cursorInstGetMarker(cursorInst_s* cursor);
const ml::mlVec* cursorInstGetDropPosition(cursorInst_s* cursor);

}  // namespace detip::native::cursor

namespace detip::native::entity {

// entityAvatarPinataJournal_meSetJournalMode(journal, mode) (sub_8234CBC0), entityAvatarPinataJournalRefreshOverrides
// (journal) (sub_8234D0A0) and entityAvatarPinataJournalSetNextPage(journal, texture, a, flip) (sub_8234CF70).
void entityAvatarPinataJournal_meSetJournalMode(avatar::avatarInst_s* journal, int32_t mode);
void entityAvatarPinataJournalRefreshOverrides(avatar::avatarInst_s* journal);
void entityAvatarPinataJournalSetNextPage(avatar::avatarInst_s* journal, void* texture, uint32_t a, uint32_t flip);

// The crate avatar's (entityAvatarPinataCrate) fields: its state (+3776), its pinatas (their count at +3820, the array
// at +3828, 32 bytes an entry, the pinata first) and whether it starts open (+3824). Read and written inline.
int32_t entityAvatarPinataCrateGetState(const avatar::avatarInst_s* crate);
uint32_t entityAvatarPinataCrateGetPinataCount(const avatar::avatarInst_s* crate);
avatar::avatarInst_s* entityAvatarPinataCrateGetPinata(const avatar::avatarInst_s* crate, uint32_t index);
void entityAvatarPinataCrateSetOpen(avatar::avatarInst_s* crate, uint32_t open);

// entityAvatarPinataCrateInstSend(crate, xuid, gamertag, a) (sub_8232D018).
uint32_t entityAvatarPinataCrateInstSend(avatar::avatarInst_s* crate, uint64_t xuid, const char16_t* gamertag, uint32_t flags);

// entityAvatarPinataEggSetMode(egg, mode, a) (sub_82335830), the egg's dino data (+4860) and
// entityAvatarPinataEggDino_Serialise(stream, dino) (sub_823383E0).
void entityAvatarPinataEggSetMode(avatar::avatarInst_s* egg, uint32_t mode, uint32_t a);
entityAvatarPinataEggDino_s* entityAvatarPinataEggGetDino(avatar::avatarInst_s* egg);
int32_t entityAvatarPinataEggDino_Serialise(serialise::serialiseStream_s* stream, entityAvatarPinataEggDino_s* dino);

// An animal strategy's party time (+0x1480, seconds away at a party). Written inline.
float* entityStrategyPinataAnimalGetPartyTime(actor::actorStrategyInst_s* strategy);

}  // namespace detip::native::entity

namespace detip::native::game {


// gameEventSendCharacter(character, aid, avatar, params, subject, args, c, d, e, f, g) (sub_824CB2B8): a character line
// event, its pip by asset id. (As game_event_send.h declares it.)
uint32_t gameEventSendCharacter(uint32_t character, const uint8_t* aid, avatar::avatarInst_s* avatar, gameEventCharacterParams_s* params, void* subject, ui::uiLocTextArgList_s* args, uint32_t c, int32_t d, uint32_t e, int32_t f, uint32_t g);

// gameEventSendCharacterFromTableEx(character, line, r5 to r10, then eight stack words) (sub_824CB760), as the store
// and the challenges call it: the avatar it is about in r6 and an object in r7 (bif_pending.h declares the same call
// with plain words).
uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t a, avatar::avatarInst_s* avatar, void* about, uint32_t d, uint32_t e, uint32_t f, ui::uiLocTextArgList_s* args, uint32_t g, uint32_t h, uint32_t i, uint32_t j, uint32_t k, uint32_t l, uint32_t m);

// gameEventSendCharacterFromTableArgListAButton(a, line, b, value, c, callback, context, d) (sub_824CB6F8).
uint32_t gameEventSendCharacterFromTableArgListAButton(uint32_t a, uint32_t line, uint32_t b, void* value, uint32_t c, void* callback, void* context, uint32_t d);

// gameAssetRefGetAid(label, aid) (sub_822215D8). (As in asset_pending.h.)
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);

// gameIdFindOwner(id, a, b) (sub_82221FE8): the instance that owns the game id, null for none. (As in
// avatar_pending.h.)
avatar::avatarInst_s* gameIdFindOwner(const obj::gameIdComplete_s* id, uint32_t a, uint32_t b);

}  // namespace detip::native::game

namespace detip::native::garden {

// gardenMainGetGarden() (sub_824E10D8) and gardenMainGetTopMostGardenScene() (sub_824E1158).
gardenMain_s* gardenMainGetGarden();
app::appScene_s* gardenMainGetTopMostGardenScene();

// The garden's store controller (+0x4BE0, 19424) and its challenges' runtime (+0x4BC8, 19400). Read and written inline.
entity::scenecontrol::entitySceneControlPinataStoreInst_s* gardenMainGetStore(const gardenMain_s* garden);
void gardenMainSetStore(gardenMain_s* garden, entity::scenecontrol::entitySceneControlPinataStoreInst_s* store);
void gardenMainSetChallenges(gardenMain_s* garden, entity::scenecontrol::entitySceneControlPinataChallengesRuntime_s* challenges);

// gardenBudgetGetIsTagAvailable(tag, tagClass) (sub_824DC2B8) and gardenBudgetIsSubGardenOrLangstonShowing() (sub_824DC0E8).
int32_t gardenBudgetGetIsTagAvailable(int32_t tag, int32_t tagClass);
int32_t gardenBudgetIsSubGardenOrLangstonShowing();

// The garden budget (0x83A5A8A8) and the fields the factory's crate check reads inline: its items (+68, their count at
// +692), its memory in use (+36), its reserved memory (+40), its loaded memory (+8), its item count (+12) and limit
// (+32), whether the memory to load is known (+764), its limits (+27192: the most objects at +120, the reserved memory
// at +124, the memory needed at +128), its object count (+27236), its kind count (+27556), its scene entries (+27604, 8
// bytes an app scene id), its exception state (+27996) and its share of the garden in use (+28028, a float); and what
// it writes: a refusal (+28000 the tag, +28004 the kind, +28008 the reason), the reason cleared, and the pending
// object (+27596 the tag, +27600 the kind).
gardenBudget_s* gardenBudgetGet();
void* gardenBudgetGetItems(gardenBudget_s* budget);
uint32_t gardenBudgetItemsGetCount(const void* items);
uint32_t gardenBudgetGetMemoryUsed(const gardenBudget_s* budget);
uint32_t gardenBudgetGetMemoryReserved(const gardenBudget_s* budget);
uint32_t gardenBudgetGetLoadedMemory(const gardenBudget_s* budget);
uint32_t gardenBudgetGetItemCount(const gardenBudget_s* budget);
uint32_t gardenBudgetGetItemLimit(const gardenBudget_s* budget);
uint32_t gardenBudgetGetMemoryKnown(const gardenBudget_s* budget);
gardenBudgetLimits_s* gardenBudgetGetLimits(gardenBudget_s* budget);
uint32_t gardenBudgetLimitsGetMostObjects(const gardenBudgetLimits_s* limits);
uint32_t gardenBudgetLimitsGetReserved(const gardenBudgetLimits_s* limits);
uint32_t gardenBudgetLimitsGetNeeded(const gardenBudgetLimits_s* limits);
uint32_t gardenBudgetGetObjectCount(const gardenBudget_s* budget);
uint32_t gardenBudgetGetKindCount(const gardenBudget_s* budget);
int32_t gardenBudgetGetSceneEntry(const gardenBudget_s* budget, uint32_t sceneId);
int32_t gardenBudgetGetExceptionState(const gardenBudget_s* budget);
float gardenBudgetGetFullShare(const gardenBudget_s* budget);
void gardenBudgetSetRefusal(gardenBudget_s* budget, int32_t tag, uint32_t kind, uint32_t reason);
void gardenBudgetClearRefusalReason(gardenBudget_s* budget);
void gardenBudgetSetPending(gardenBudget_s* budget, int32_t tag, uint32_t kind);

}  // namespace detip::native::garden

namespace detip::native::avatar {

// avatarAnimPostAttachUpdate(avatar) (sub_821DE4D8), native in game/avatar; declared here as avatar.h has it, since
// avatar.h and the actor's pending headers the shared helpers bring in cannot be included together.
void avatarAnimPostAttachUpdate(avatarInst_s* inst);

}  // namespace detip::native::avatar

namespace detip::native::gl {

// glModelGetPose(model) (sub_82225890). (As in avatar_pending.h.)
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

// glModelTexOverrideReplaceTexture(override, texture, frame) (sub_82224328). (As in asset_pending.h.) The texture an
// override shows (+8). Read inline.
void glModelTexOverrideReplaceTexture(glModelTexOverride_s* override, void* texture, uint32_t frame);
const void* glModelTexOverrideGetTexture(const glModelTexOverride_s* override);

}  // namespace detip::native::gl

namespace detip::native::live {

// meLiveSessionGroupSendToSingleBox(session, a, address, b, msgId, channel, header, buffer, bits, c) (sub_822342A0),
// as the pinata messages call it with a data buffer (asset_pending.h declares the same call with plain words).
uint32_t meLiveSessionGroupSendToSingleBox(liveSessionInst_s* session, uint32_t a, void* address, uint32_t b, uint32_t msgId, uint32_t channel, const void* header, const void* buffer, uint32_t bits, uint32_t c);

// liveSessionInstIsHosting(session) (sub_821C2158) and liveSessionInstIsMultiplayerGame(session) (sub_8223A0D0). (As in
// pinataactor_pending.h and entity_scenecontrol_misc_pending.h.)
uint32_t liveSessionInstIsHosting(uint32_t session);
int32_t liveSessionInstIsMultiplayerGame(uint32_t session);

// A session's fields the pinata code reads inline: whether it plays (+492), whether it is ending (+484) and the host's
// member index (+508, a signed byte).
int32_t liveSessionInstGetPlaying(const liveSessionInst_s* session);
int32_t liveSessionInstGetEnding(const liveSessionInst_s* session);
int32_t liveSessionInstGetHostMember(const liveSessionInst_s* session);

}  // namespace detip::native::live

namespace detip::native::net {

// netPackPinataCompressBoolFrom(buffer, value, bit) (sub_824F9E78): a flag read; the bits read.
// netPackCommonCompressSessionKeyFrom(buffer, key, bit) (sub_8224E8C8): a session key; the bits read.
// netPackCommonAvatarFrom(buffer, id, bit, a) (sub_822228D0): a game id read; the bits read. (As in
// pinataactor_pending.h.)
uint32_t netPackPinataCompressBoolFrom(const uint8_t* buffer, uint32_t* value, uint32_t bit);
uint32_t netPackCommonCompressSessionKeyFrom(const uint8_t* buffer, uint8_t* key, uint32_t bit);
uint32_t netPackCommonAvatarFrom(const uint8_t* buffer, obj::gameIdComplete_s* id, uint32_t bit, uint32_t a);

// netPackPinataCompressBoolTo(buffer, value, bit) (sub_824F9E18): a flag written; the bits written.
// netPackCommonAvatarTo(buffer, id, extraOffset, global) (sub_822227E8): a game id written; the bits written.
uint32_t netPackPinataCompressBoolTo(uint8_t* buffer, uint32_t value, uint32_t bit);
uint32_t netPackCommonAvatarTo(uint8_t* buffer, const obj::gameIdComplete_s* id, uint32_t extraOffset, uint32_t global);

// The pinata net workspace's bool pack (0x83DBE370 + 80) and count pack (+448), the cursor member pack (0x83D3CC18),
// and the bits the first entry of a pack takes (its netPackEntry_s +4).
live::netPackInst_s* netPackPinataGetBoolPack();
live::netPackInst_s* netPackPinataGetCountPack();
live::netPackInst_s* netPackGetCursorMemberPack();
uint32_t netPackInstGetFirstEntryBits(const live::netPackInst_s* pack);

}  // namespace detip::native::net

namespace detip::native::obj {

// objNetSyncUnpackDOV2CreateParams(data, pos, dest) (sub_82250E30): the create params a packed object holds, allocated
// when dest is null; objNetSyncPackDOV2Create(avatar, buffer, written) (sub_82250DC0). (As in obj_netsync_support.h.)
objNetSyncCreateParams_s* objNetSyncUnpackDOV2CreateParams(const uint8_t* data, uint32_t* pos, objNetSyncCreateParams_s* dest);
uint32_t objNetSyncPackDOV2Create(objInst_s* inst, uint8_t* buffer, uint32_t* written);

}  // namespace detip::native::obj

namespace detip::native::pinatajuice {

// pinatajuiceNetSyncSendMarked(avatar, marked) (sub_82565278) and pinatajuiceNetSyncSendBatchGardenB(buffer, bits)
// (sub_82521938): they pack guest network bits.
void pinatajuiceNetSyncSendMarked(avatar::avatarInst_s* avatar, uint32_t marked);
void pinatajuiceNetSyncSendBatchGardenB(const uint8_t* buffer, uint32_t bits);

// pinatajuiceNetSyncSendProperty(avatar, properties) (sub_82521588). (As in pinataactor_pending.h.)
void pinatajuiceNetSyncSendProperty(avatar::avatarInst_s* avatar, uint32_t properties);

}  // namespace detip::native::pinatajuice

namespace detip::native::pinataobj {

// pinataobjSetInteractionPossible(avatar, possible) (sub_82523790).
void pinataobjSetInteractionPossible(avatar::avatarInst_s* avatar, uint32_t possible);

}  // namespace detip::native::pinataobj

namespace detip::native::player {

// playerMainGetHost() (sub_8252ECD0): the host's player, null for none.
playerInst_s* playerMainGetHost();

// playerCreditsCredit(player, amount, a) (sub_8252B960) and playerCreditsDebit(player, amount, a) (sub_8252B9C0).
void playerCreditsCredit(playerInst_s* player, uint32_t amount);
void playerCreditsDebit(playerInst_s* player, uint32_t amount);

// playerHistoryAddEventEx(history, event, tag, count) (sub_8252BB50) and the player's history (+64). (As in
// generator2_pending.h.)
void playerHistoryAddEventEx(playerHistory_s* history, uint32_t event, int32_t tag, uint32_t count);
playerHistory_s* playerInstGetHistory(const playerInst_s* player);

// playerInstSendMessage(player, msg) (sub_8252C6B8). (As in pinataactor_body_pending.h.)
uint32_t playerInstSendMessage(playerInst_s* player, void* msg);

// playerNetSyncSendOpenPartyMap(player, address, a) (sub_82531268). (As in avatar_pending.h.)
void playerNetSyncSendOpenPartyMap(const playerInst_s* player, void* address, uint32_t joining);

// playerNetSyncSendIncDecPinataAutoScriptStat(stat, tag, change, a) (sub_82530E88).
void playerNetSyncSendIncDecPinataAutoScriptStat(uint32_t stat, int32_t tag);

// meSetPlayerPoints(player, points, a, b) (sub_82532088) and mePlayAccessDeniedSound() (sub_82532030).
void meSetPlayerPoints(playerInst_s* player, uint32_t points, uint32_t instant);
void mePlayAccessDeniedSound();

// A player's fields read inline: whether its points are synced (+8), its pending points (+12), its total points
// (+16), its level (+20), its awards (+7772) and its challenge requirements (+7792, then +728).
int32_t playerInstGetPointsSynced(const playerInst_s* player);
uint32_t* playerInstGetPendingPoints(playerInst_s* player);
uint32_t playerInstGetTotalPoints(const playerInst_s* player);
uint32_t playerInstGetLevel(const playerInst_s* player);
award::awardManager_s* playerInstGetAwards(playerInst_s* player);
challenge::challengeRequirementInst_s* playerInstGetChallengeReqs(playerInst_s* player);

}  // namespace detip::native::player

namespace detip::native::scene {

// A cursor of the ui game block (+0x8E8 of the pinata workspace): slot 0 the one at its +20, slot 1 the one at its
// +24, defined in scene_pinata_access.cpp; scene_pinata.h declares it too, but that header brings in scene_types.h.
cursor::cursorInst_s* scenePinataGetUiGameCursor(const sceneMainPinataWorkspace_s* pinata, uint32_t slot);

// The pinata workspace's cursors (+2280). Read inline.
cursor::cursorMain_s* scenePinataGetCursors(sceneMainPinataWorkspace_s* pinata);

// scenePinataSearchGroupFindAnimalsInRange(scene, unused x5, list) (sub_82546318), as the challenges tutorial calls it
// (every animal in the scene; the origin, filter and radius the original passes are never read).
int32_t scenePinataSearchGroupFindAnimalsInRange(app::appScene_s* scene, uint32_t unused1, uint32_t unused2, uint32_t unused3, uint32_t unused4, uint32_t unused5, ds::dsList2_s* list);

}  // namespace detip::native::scene

namespace detip::native::spawn {

// spawn_supportPinataCreateGeneralEx (rex_spawn_supportPinataCreateGeneralEx_82575C30) and
// spawn_supportPinataCreateGeneral (rex_spawn_supportPinataCreateGeneral_82575AB8). (As in marker_pending.h and
// pinataactor_accessory_pending.h.)
avatar::avatarInst_s* spawn_supportPinataCreateGeneralEx(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, int32_t tag, uint32_t a, uint32_t b, float scale, float scale2);
avatar::avatarInst_s* spawn_supportPinataCreateGeneral(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, float scale, int32_t tag, float scale2, uint32_t flags);

}  // namespace detip::native::spawn

namespace detip::native::support {

// The columns of each leaderboard (0x820D4BB8, 24 bytes a board, support_pinata_label_types.h): the journal's
// leaderboard page opens the scene for the board's column count. (As in support_pinata_label_pending.h.)
struct supportPinataLeaderboardColumns_s;
const supportPinataLeaderboardColumns_s* supportPinataLeaderboardsGetColumns();

// supportPinataAnimalGetBaseTag(tag) (sub_8255A4E8). (As in bif_pending.h and the others.)
int32_t supportPinataAnimalGetBaseTag(int32_t tag);

// supportPinataPermissions_meIsTagUnlocked(tag) (sub_8258D6E8).
int32_t supportPinataPermissions_meIsTagUnlocked(int32_t tag);

// supportSceneIsThisASubGardenScene(scene) (sub_8228D0F0). (As in diggablesurface_pending.h.)
int32_t supportSceneIsThisASubGardenScene(const app::appScene_s* scene);

// QueryPlayerStatForPlayer (sub_8258ABE8). (As in generator2_pending.h.) The other pinata messages are native
// (support_pinata_msg.h).
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

}  // namespace detip::native::support

namespace detip::native::ui {

// The ui system instance's XUI system (MeUiSystemInst +0x28, 0x83DBD4E8) and the index of the signed in user (+0x2C,
// 0x83DBD4EC). Read inline. (As in scene_pinata_pending.h; stage 1's journal calls the second its xui parent.)
uiXuiSystem_s* uiSystemInstGetXuiSystem();
uint32_t uiSystemInstGetUserIndex();

// XuiSystem_c::OpenScene(system, id, data, user, owner, a, b, c, d, e, f) (sub_82299FF8): a ui scene opened. (As in
// scene_pinata_pending.h.)
uint32_t uiXuiSystemOpenScene(uiXuiSystem_s* system, uint32_t id, const void* data, uint32_t user, void* owner, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f);

// XuiSystem_c::CreateScene(system, id, created, init, a, b) (sub_82299D58): a ui scene made from its create block
// (ui_xui_types.h, uiXuiSceneCreateInit_s), its element's handle in created; the scene's id. (As ui_xui_access.cpp
// defines it.)
uint32_t uiXuiSystemCreateScene(uiXuiSystem_s* system, uint32_t id, uint32_t* created, const void* init, uint32_t a, uint32_t b);

// The object of a handle in the system's handle manager (XuiHandleManager_c_GetObj(system +84, handle), sub_82297CC8),
// XuiSystem_c::GetInstance(system +84, handle) (sub_82297D28) and the system's root object (+8, the parent of the first
// scenes).
void* uiXuiSystemGetObject(uiXuiSystem_s* system, uint32_t handle);
void* uiXuiSystemGetInstance(uiXuiSystem_s* system, uint32_t handle);
void* uiXuiSystemGetRootPointer(uiXuiSystem_s* system);

// A scene's own handle (+376) and its object in its system's handle manager (its system +32), read inline.
uint32_t uiXuiSceneGetHandle(const void* scene);
void* uiXuiSceneGetOwnObject(void* scene);

// XuiClass_Scene___MeCloseFromHandle(scene) (sub_822933B8), XuiClass_Scene__Close(scene) (sub_82293290),
// XuiClass_Scene__NavigateToScene(scene, next) (sub_82293158) and XuiClass_Scene___MeEnsureXuiClass_Scene()
// (sub_8228EB28).
void uiXuiSceneMeCloseFromHandle(void* scene);
void uiXuiSceneClose(void* scene);
void uiXuiSceneNavigateToScene(void* scene, uint32_t next);
void uiXuiSceneMeEnsureXuiClassScene();

// XuiSceneInterruptTransitions(scene) (sub_826B36E0), XuiDestroyObject(object) (sub_826A9990), XuiFindClass(name)
// (sub_826A7A08) and XuiSceneNavigateFirst(parent, scene, user) (sub_826B35A8).
void uiXuiSceneInterruptTransitions(void* scene);
void uiXuiDestroyObject(void* object);
uiXuiClass_s* uiXuiFindClass(const char16_t* name);
void uiXuiSceneNavigateFirst(void* parent, void* scene, uint32_t user);

// An xui scene's render texture (+392) and whether it has one (+400). Read inline.
void* uiXuiSceneGetRenderTexture(void* scene);
int32_t uiXuiSceneHasRenderTexture(const void* scene);

// XuiClass_Scene_Pinata__GetObjectFromHandle(handle) (sub_823D0940) and XuiClass_Scene_Pinata__ModifyAbility(scene,
// ability, enable) (sub_825C5838).
void* uiScenePinataGetObjectFromHandle(void* handle);
void uiScenePinataModifyAbility(void* scene, uint32_t ability, uint32_t enable);

// The can do sets (0x83DC23E8): the set in use and a set's counter by its byte offset. (As game/ui/ui_game.h declares
// them; its types header can not be included beside this one's.)
int32_t uiGameCanDoGetCurrentSet();
int32_t* uiGameCanDoGetCount(int32_t set, uint32_t offset);

// uiGameGetIngameAllsObj() (sub_825B4C30): the in game ui's object. (As in scene_pinata_pending.h.)
void* uiGameGetIngameAllsObj();

// uiGameShowCutsceneRemoteCamera (sub_825B3E80) and uiGameShowMateRemoteCamera (sub_825B3FA0): the cutscene and the
// mate dance remote cameras shown; their scenes' handles. (As in ui_game.h.)
using uiCutsceneDoneFunc = void (*)(void* context);
uint32_t uiGameShowCutsceneRemoteCamera(app::appScene_s* scene, void* owner, const uint8_t* cutscene, const char* cue, float volume, uint32_t canLeave, uiCutsceneDoneFunc done, void* context, uint32_t binoculars, uint32_t unused, const char16_t* text, uint32_t closes, int32_t castTag, uint32_t tagKind);
uint32_t uiGameShowMateRemoteCamera(void* owner, avatar::avatarInst_s* mateA, avatar::avatarInst_s* mateB, int32_t tag, uint32_t canLeave, uint32_t unused8, uint32_t unused9, uint32_t closes, avatar::avatarInst_s* house, uint32_t viewing, uint32_t alone);

// uiGameGetFirstSightingCutscene(tag, cutscene) (sub_825B4A60): the 8 byte cutscene bundle of a first sighting.
int32_t uiGameGetFirstSightingCutscene(int32_t tag, uint8_t* cutscene);

// uiSystemPinataCloseJournal(scene, a, b) (sub_825B63A8).
void uiSystemPinataCloseJournal(app::appScene_s* scene, uint32_t a, uint32_t b);

// UiSystemPinata::GetGuideTextScene() (sub_825B6E78) and UiSystemPinata::OpenGuideTextScene() (sub_825B6D80).
void* uiSystemPinataGetGuideTextScene();
void uiSystemPinataOpenGuideTextScene();

// uiGameShowSaving(owner) (sub_825B4118) and uiGameCloseSaving(handle) (sub_825B4170). (As in
// scene_pinata_saving_pending.h.)
uint32_t uiGameShowSaving(void* owner);
void uiGameCloseSaving(uint32_t handle);

// Store::PopulateList(store) (sub_8263E6B8, as in ui_xui_ingame_store.h): its list of items refreshed.
struct uiStore_s;
void Store__PopulateList(uiStore_s* self);

// uiLocTextArgListInit() (sub_825B4F30), uiLocTextArgListAddTextArg(list, text, length) (sub_825B5128) and
// uiLocTextArgListRelease(list) (sub_825B4F78). (As in bif_pending.h.)
uiLocTextArgList_s* uiLocTextArgListInit();
uint32_t uiLocTextArgListAddTextArg(uiLocTextArgList_s* list, const char16_t* text, uint32_t length);
void uiLocTextArgListRelease(uiLocTextArgList_s* list);

// uiLocTextGetTextById(locText, tag, name) (sub_8228DA40): a text of a loc text asset by its tag and name.
const char16_t* uiLocTextGetTextById(const uint8_t* locText, const char* tag, const char* name);

}  // namespace detip::native::ui

namespace detip::native::entity::scenecontrol {

// The store's net sync and purchase messages (native in this module: stage 1 entity_scenecontrol_pinata_statusbar.cpp):
// the create set of the store's class table (sub_824077F0, sub_824078A0, sub_824077C8, sub_824077E8, sub_82407948),
// the update sent (sub_82407A70) and handled (sub_82407C50), and the purchase messages (sub_82407ED8, sub_82408160,
// sub_82408360).
void entitySceneControlPinataStoreNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* pos);
void entitySceneControlPinataStoreNetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* pos);
uint32_t entitySceneControlPinataStoreNetSyncGetCreateSize(const obj::objInst_s* inst);
uint32_t entitySceneControlPinataStoreNetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);
obj::objInst_s* entitySceneControlPinataStoreNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);
void entitySceneControlPinataStoreNetSyncSendUpdate(entitySceneControlPinataStoreInst_s* inst);
void entitySceneControlPinataStoreNetSyncHandleUpdate(live::liveMsg_s* msg, uint32_t msgOffset);
void entitySceneControlPinataStore_meHandleCursorPurchase(live::liveMsg_s* msg, uint32_t msgOffset);
void entitySceneControlPinataStore_meHandlePurchaseReply(live::liveMsg_s* msg, uint32_t size);  // entity_scenecontrol_pinata_statusbar.cpp
void entitySceneControlPinataStore_meHandleMarkerPurchase(live::liveMsg_s* msg, uint32_t msgOffset);

}  // namespace detip::native::entity::scenecontrol
