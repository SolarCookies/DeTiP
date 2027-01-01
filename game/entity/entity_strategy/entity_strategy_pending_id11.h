#pragma once

// entity strategy, native: what the id11 part's strategy files (entity_strategy_pinata_animal_id,
// subgardenselectbehaviour to unpack) call that is not native yet (one part of the module's pending declarations,
// gathered into entity_strategy_pending.h when the module is done). Each is declared with its stage 1 symbol, the
// fields other modules have not pinned yet with the offset the original reads them at.

#include <cstdint>

#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_happymeter.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_trapped.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_doctor.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_tinker.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/game_event/game_event_netsync.h"
#include "game/pinataobj/pinataobj.h"
#include "game/player/player.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_world.h"
#include "ml/ml_types.h"

namespace detip::native::avatar {

struct dbOpCodeRunTime_s;  // what an effect's op codes are run with

}  // namespace detip::native::avatar

namespace detip::native::actor {

struct actorMindInst_s;
struct actorBodyInst_s;

}  // namespace detip::native::actor

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::fx {

struct fxNextGenSceneWorkspace_s;  // a scene's particle emitters

}  // namespace detip::native::fx

namespace detip::native::garden {

struct gardenMain_s;  // a garden's main workspace

}  // namespace detip::native::garden

namespace detip::native::generator2 {

struct generator2Generator_s;  // the animal generator

}  // namespace detip::native::generator2

namespace detip::native::player {

struct playerInst_s;  // a player

}  // namespace detip::native::player

namespace detip::native::ui {

struct uiLocTextArgList_s;  // the arguments a localised text is filled with

// The ui game's can do sets (g_uiGameCanDoSets, 0x83DC23E8): the set in use and a set's count by its byte offset (+244
// the set's total). (As game/ui/ui_game.h declares them; its types header cannot be included beside this one's.)
int32_t uiGameCanDoGetCurrentSet();
int32_t* uiGameCanDoGetCount(int32_t set, uint32_t offset);

}  // namespace detip::native::ui

namespace detip::native::entity {

struct entityMindPinataAnimalInst_s;
struct entityBodyPinataInst_s;  // an entity pinata body (game/entity's pending name)
struct entityHappyMeter_s;   // its happy meter (game/entity's pending name)

// The garden helpers' scene controls (game/entity/entity_scenecontrol): the tinker's (entitySceneControlPinataTinker,
// the garden's +19416) and the doctor's (the garden's +19408).
using scenecontrol::entitySceneControlPinataTinkerInst_s;
using scenecontrol::entitySceneControlPinataDoctorInst_s;

}  // namespace detip::native::entity

namespace detip::native::cursor {

struct cursorInst_s;    // a player's cursor (stage 1 game/cursor)
struct cursorMarker_s;  // a cursor's marker

// A cursor's marker (+224). Read inline. (As in entity_body_pincam_pending.h.)
cursorMarker_s* cursorInstGetMarker(const cursorInst_s* cursor);

// The cursor's flag that a talking animal holds it (+3696) and the count of what holds it (+3832). Read inline.
int32_t* cursorInstGetHeldByTalk(cursorInst_s* cursor);
int32_t* cursorInstGetHoldCount(cursorInst_s* cursor);

// cursorMarkerGetPickedUp(marker) (sub_822D3E78 in stage 1's guest names): the avatar the marker holds, null for none.
avatar::avatarInst_s* cursorMarkerGetPickedUp(cursorMarker_s* marker);

}  // namespace detip::native::cursor

namespace detip::native::app {

// The garden of a scene: the word at +2276 of its pinata workspace at +18944. Read inline (through a null scene too).
// (As in award_pending.h.)
garden::gardenMain_s* appSceneGetGarden(const appScene_s* scene);

// The local cursor of a scene's pinata game: the word at +20 of its pinata workspace's cursor targets (+18944, +2280),
// null without a scene. Read inline.
cursor::cursorInst_s* appSceneGetPinataCursor(const appScene_s* scene);

// The animal generator of a scene's pinata game (+18944, +2488). Read inline.
generator2::generator2Generator_s* appSceneGetGenerator(const appScene_s* scene);

// The scene's particle emitters at +3072 (768 words in). Read inline. (As in actor_body_pending.h.)
fx::fxNextGenSceneWorkspace_s* appSceneGetFxNextGen(appScene_s* scene);

// The scene of the scene slots' active unit (the slots at 0x83D27BD4, their +3172 the active unit, its +4 the scene),
// null without one. Read inline.
appScene_s* appSceneGetActiveSlotScene();

}  // namespace detip::native::app

namespace detip::native::garden {

// The garden's tinker and doctor scene controls (+19416 and +19408). Read inline.
entity::entitySceneControlPinataTinkerInst_s* gardenMainGetTinkerControl(gardenMain_s* garden);
entity::entitySceneControlPinataDoctorInst_s* gardenMainGetDoctorControl(gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::entity {

// The tinker scene control's fields the strategies read (stage 1 entitySceneControlPinataTinker): its helper (+164),
// the marked avatars' count (+184, a half word), the job under way (+188), the kind of tinkering the player chose
// (+196), whether Tinker is busy (+204) and his work time (+208, seconds). Read inline.
avatar::avatarInst_s* entitySceneControlPinataTinkerGetHelper(entitySceneControlPinataTinkerInst_s* tinker);
uint16_t entitySceneControlPinataTinkerGetMarkedCount(entitySceneControlPinataTinkerInst_s* tinker);
uint32_t entitySceneControlPinataTinkerGetJob(entitySceneControlPinataTinkerInst_s* tinker);
uint32_t entitySceneControlPinataTinkerGetKind(entitySceneControlPinataTinkerInst_s* tinker);
uint32_t* entitySceneControlPinataTinkerGetBusy(entitySceneControlPinataTinkerInst_s* tinker);
float entitySceneControlPinataTinkerGetWorkTime(entitySceneControlPinataTinkerInst_s* tinker);

// The doctor scene control's fields the strategies read: its helper (+164), the patient list (a dsList2_s at +168:
// empty when its top, +172, is its base) and the patient under way (+208). Read inline.
avatar::avatarInst_s* entitySceneControlPinataDoctorGetHelper(entitySceneControlPinataDoctorInst_s* doctor);
ds::dsList2_s* entitySceneControlPinataDoctorGetPatientList(entitySceneControlPinataDoctorInst_s* doctor);
uint32_t entitySceneControlPinataDoctorGetPatient(entitySceneControlPinataDoctorInst_s* doctor);

// entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(mind, will) (sub_82396488). (As in
// entity_mind_pinata_animal_achievegoal_pending.h.)
void entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(entityMindPinataAnimalInst_s* mind, uint32_t will);

// entityMindPinataAnimalPathIgnoreAdd(mind, avatar): the avatar ignored by the animal's paths.
void entityMindPinataAnimalPathIgnoreAdd(entityMindPinataAnimalInst_s* mind, avatar::avatarInst_s* avatar);

// meTurnToCamera(strategy, mind) (sub_824B2B70): the animal turns to the camera. Owned by the animal part
// (entity_strategy_pinata_animal_talktoplayer.cpp).
void meTurnToCamera(entityStrategyPinataAnimalInst_s* strategy, actor::actorMindInst_s* mind);

}  // namespace detip::native::entity

namespace detip::native::avatar {

// avatarGetFxRunTime(): the op code runtime effects are started with (native only: the guest's static at 0x83EA04C0)
// and avatarExtentGetApproxCentre(avatar, centre) (sub_821E31A8 in stage 1's guest names), native in game/avatar;
// avatar.h declares them too, but it clashes with actor_body_pending.h, which the actor support brings in.
dbOpCodeRunTime_s* avatarGetFxRunTime();
void avatarExtentGetApproxCentre(avatarInst_s* inst, ml::mlVec* centre);

}  // namespace detip::native::avatar

namespace detip::native::game {

// gameEventSendCharacterFromTable(character, line, avatar, allsObj, subject, c) (sub_824CB440): the Unpack passes an
// avatar in the word bif_pending.h declares as an integer (r7). (As in entity_strategy_pending_id03.h.)
uint32_t gameEventSendCharacterFromTable(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, avatar::avatarInst_s* subject, uint32_t c);

// gameEventSendCharacterFromTableArgList(character, line, avatar, ingame, subject, args, keepOpen) (sub_824CB508): a
// character's line said with its text arguments; the alert it shows. (As in game_event_send.h.)
uint32_t gameEventSendCharacterFromTableArgList(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, void* ingame, void* subject, ui::uiLocTextArgList_s* args, uint32_t keepOpen);

}  // namespace detip::native::game

namespace detip::native::live {

struct liveSessionInst_s;  // a live session

// The live sessions (g_liveSessions, 0x82C4A4D8): the session of each key from +20; a session's state at +12 (0 idle)
// and its word at +484 (set on the box that hosts it). Read inline. (As in avatar_pending.h.)
liveSessionInst_s* liveSessionsGetByKey(uint32_t key);
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
int32_t liveSessionInstGetIsHost(const liveSessionInst_s* session);

// liveSessionInstIsUserLocal(session, key) (sub_821C2210). (As in pinatajuice_pending.h.)
uint32_t liveSessionInstIsUserLocal(uint32_t session, uint32_t key);

// liveSessionInstIsHosting(session) (sub_821C2158). (As in bif_pending.h.)
uint32_t liveSessionInstIsHosting(uint32_t session);

// liveUserGroupGetSessionKey(user, sessionKey) (sub_8223EA30). (As in asset_pending.h.)
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t sessionKey);

// The signed in user of the ui system (the word at 0x83DBD4EC), and whether a user of the user groups (0x82C4AC80, 72
// bytes a user) is signed in. Read inline. (As in entity_scenecontrol_pending.h.)
uint32_t liveUiSystemGetUser();
int32_t liveUserGroupIsSignedIn(uint32_t user);

}  // namespace detip::native::live

namespace detip::native::pinataactor {

// pinataactorNetSyncSendTinkerFX(actor, on, target, kind): Tinker's effect told to the other boxes.
void pinataactorNetSyncSendTinkerFX(avatar::avatarInst_s* actor, uint32_t on, avatar::avatarInst_s* target, int32_t kind);

}  // namespace detip::native::pinataactor

namespace detip::native::pinatajuice {

// pinatajuiceNetSyncSendInteractionPossible(avatar, possible, a) (sub_82520A68) and pinatajuiceNetSyncSendProperty
// (sub_82521588). (As in pinataactor_accessory_pending.h.)
void pinatajuiceNetSyncSendInteractionPossible(avatar::avatarInst_s* avatar, uint32_t possible, uint32_t a);
void pinatajuiceNetSyncSendProperty(avatar::avatarInst_s* avatar, uint32_t properties);

}  // namespace detip::native::pinatajuice

namespace detip::native::player {

// playerMainGetHost() (sub_8252ECD0): the host's player, null for none. (As in scene_pinata_foodsource_pending.h.)
playerInst_s* playerMainGetHost();

// The player workspace at 0x83DBED4C: the local player (+4), the tutorial player (+24), the tutorial flag (+48) and the
// just for fun flag (+52). (As in entity_scenecontrol_pending.h.)
playerInst_s* playerInstGetLocalPlayer();
playerInst_s* playerInstGetTutorialPlayer();
int32_t playerInstGetTutorialFlag();
int32_t playerInstGetJustForFunFlag();

// The helpers talking to the player, one bit each by minigame slot (the word at 0x83DBEDA8, the player workspace's +92).
// Written inline.
uint32_t* playerGetHelpersTalkingFlags();

// playerCreditsDebit(player, amount) (sub_8252B9C0, as in entity_scenecontrol_pinata_mateminigame_pending.h).
void playerCreditsDebit(playerInst_s* player, uint32_t amount);

}  // namespace detip::native::player

namespace detip::native::scene {

// sceneAvatarRemoveInstX(avatar) (sub_8225D888), native in scene_avatar.cpp; scene_obj.h declares it too, but that
// header brings in scene_types.h. (As in entity_scenecontrol_pending.h.)
void sceneAvatarRemoveInstX(avatar::avatarInst_s* avatar);

struct scenePathObject_s;  // what an avatar occupies the A* graph with

// A path object's avoid list (+124, scenePathObject_s.avoidList in scene_region_types.h, which clashes with the actor
// pending headers here): scenePathObjectAvoidUnit_s blocks. Read inline.
ds::dsList2_s* scenePathObjectGetAvoidList(scenePathObject_s* pathObject);

// sceneObjMsgSendToAllInScene(scene, msg) (sub_822666E8). (As in actor_pending.h.)
void sceneObjMsgSendToAllInScene(app::appScene_s* scene, obj::objMsg_s* msg);

struct sceneControlObjInst_s;  // a scene control object (game/scene)

// The scene's controllers, as the original walks them inline: the first one's node at +240 of the scene (the node 112
// bytes into each controller), the next at +4 of a node. Null after the last.
sceneControlObjInst_s* appSceneGetFirstController(app::appScene_s* scene);
sceneControlObjInst_s* sceneControlObjGetNextInScene(sceneControlObjInst_s* control);

}  // namespace detip::native::scene

namespace detip::native::stats {

// statsActorMovementGetAnimAid3(stats, aid) (0x8254AD00, which the linker folded with the trapped animal's check): the
// check the trapped animal gives meSendAlert (support_pinata_world.h). It copies 8 bytes from the stats into aid;
// stats_actor_movement_runtime_speeds.cpp says why it has no native version yet.
int32_t statsActorMovementGetAnimAid3(const statsCommon_s* stats, uint8_t* aid);

}  // namespace detip::native::stats

namespace detip::native::support {

// supportPinataAvatarGetGardenRegionAtPosition(avatar) (sub_8256F248). (As in entity_strategy_pending_id09.h.)
uint32_t supportPinataAvatarGetGardenRegionAtPosition(avatar::avatarInst_s* avatar);

// supportSceneIsThisASubGardenScene(scene) (sub_8228D0F0). (As in diggablesurface_pending.h.)
int32_t supportSceneIsThisASubGardenScene(const app::appScene_s* scene);

// supportPinataMsg_Send_AbilityModify(avatar, ability, state) (sub_82588BF8). (As in pinataactor_accessory_pending.h.)
uint32_t supportPinataMsg_Send_AbilityModify(avatar::avatarInst_s* avatar, uint32_t ability, uint32_t state);

// supportPinataSceneGetMinigameSlot(avatar, base): the avatar's slot among the helpers from base.
uint32_t supportPinataSceneGetMinigameSlot(avatar::avatarInst_s* avatar, uint32_t base);

// supportPinataActorStrategyStandQuick(strategy): the animal stands up at once.
actor::actorMindGoal_s* supportPinataActorStrategyStandQuick(entity::entityStrategyPinataAnimalInst_s* strategy);

// supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, avatar, time) and supportPinataActorMindGoalAdd_TurnToFacePointX
// (mind, pos, flag) (sub_82550720). (As in entity_strategy_pending_id01.h.)
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_TurnToFaceAvatarX(actor::actorMindInst_s* mind, avatar::avatarInst_s* avatar, float time);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_TurnToFacePointX(actor::actorMindInst_s* mind, const ml::mlVec* pos, uint32_t flag);

// supportPinataActorStrategyDestinationSelectNearPoint(strategy, out, pos, wait, self, a, b, c, near, far, source): a
// safe point between near and far of pos found for the animal; nonzero when found. The original passes the address
// of a 5.0 constant as wait and its ninth word (source) on the stack.
uint32_t supportPinataActorStrategyDestinationSelectNearPoint(entity::entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out, const ml::mlVec* point, uint32_t exclusive, int32_t region, uint32_t enabled, uint32_t source, float speed, float radius);

// supportPinataActorStrategyDestinationSelectOutsideTrap(strategy, out): a point outside the animal's trap.
uint32_t supportPinataActorStrategyDestinationSelectOutsideTrap(entity::entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out);

// supportPinataTagClassify(tag) (sub_825A0818). (As in bif_pending.h.)
int32_t supportPinataTagClassify(int32_t tag);

// supportPinataTagIsHiredHelp(tag) (sub_825A1CF8). (As in pinataactor_pending.h.)
uint32_t supportPinataTagIsHiredHelp(int32_t tag);

// supportPinataTag_meIsDefaultName(tag) (sub_825A1E80). (As in pinatajuice_pending.h.)
uint32_t supportPinataTag_meIsDefaultName(int32_t tag);

// supportPinataMsg_Send_HelperTrapped(actor): the player told a helper is trapped.
uint32_t supportPinataMsg_Send_HelperTrapped(avatar::avatarInst_s* actor);

// supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(actor, unavailable).
uint32_t supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(avatar::avatarInst_s* actor, uint32_t unavailable);

// supportPinataMsg_Send_ImpactInstantDestruction(target, from, pos) (sub_8258A0F8). (As in actor_mind_pending.h.)
uint32_t supportPinataMsg_Send_ImpactInstantDestruction(avatar::avatarInst_s* target, avatar::avatarInst_s* from, const ml::mlVec* pos);

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8). (As in generator2_pending.h.)
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

// supportPinataMsg_Send_JournalEntryUnlock(tag) (sub_8258B240). (As in bif_pending.h.)
void supportPinataMsg_Send_JournalEntryUnlock(int32_t tag);

// supportPinataMsg_Send_TurnOn(avatar): message to turn the avatar on.
uint32_t supportPinataMsg_Send_TurnOn(avatar::avatarInst_s* avatar);

// supportPinataMsg_Send_CalculateValue(avatar, a, b) (sub_8258A1C0). (As in pinatajuice_pending.h.)
int32_t supportPinataMsg_Send_CalculateValue(avatar::avatarInst_s* avatar, uint32_t a, uint32_t b);

// supportPinataBootyCreateMoneyAtPos(scene, pos, value, time): money worth value made at pos for time seconds.
uint32_t supportPinataBootyCreateMoneyAtPos(app::appScene_s* scene, const ml::mlVec* pos, uint32_t value, float time);

// The shop's tinker calls: whether a tag is on the service's list, marking and unmarking an avatar for a callout,
// whether one can really be marked, the tinker controller, and the quote sent over the net.
int32_t supportPinataShop_meIsTagAvailableWithList(uint32_t service, avatar::avatarInst_s* avatar);
void supportPinataShopMarkAvatarForCallout(avatar::avatarInst_s* avatar, uint32_t marks);
void supportPinataShopUnmarkAvatarForCallout(avatar::avatarInst_s* avatar, uint32_t marks);
int32_t supportPinataShopCanItemReallyBeMarkedForCallout(avatar::avatarInst_s* avatar, uint32_t service);
scene::sceneControlObjInst_s* supportPinataSceneGetTinkerController();
void supportPinataShopNetSyncHelpersSendQuote(uint32_t player, uint32_t service, uint32_t cost, avatar::avatarInst_s* avatar);  // sub_825966E0

// supportPinataAlertCreateAlertWithAvatarNameAsArg(line, character, avatar) (sub_82558EB0).
void supportPinataAlertCreateAlertWithAvatarNameAsArg(uint32_t line, uint32_t character, avatar::avatarInst_s* avatar);

}  // namespace detip::native::support

namespace detip::native::ui {

// uiSystemMessageHandler(msg) (sub_8228E258). (As in award_pending.h.)
uint32_t uiSystemMessageHandler(void* msg);

// uiLocTextArgListInit() (sub_825B4F30), uiLocTextArgListAddTextArg(list, text, length) (sub_825B5128) and
// uiLocTextArgListRelease(list) (sub_825B4F78). (As in bif_pending.h.)
uiLocTextArgList_s* uiLocTextArgListInit();
uint32_t uiLocTextArgListAddTextArg(uiLocTextArgList_s* list, const char16_t* text, uint32_t length);
void uiLocTextArgListRelease(uiLocTextArgList_s* list);

// uiGameAlertCheckViewed(alert) (sub_825AD8E0). (As in bif_pending.h.)
int32_t uiGameAlertCheckViewed(uint32_t alert);

// The shop's tinker answers: the tag an avatar is bought as once tinkered, and the cost of a kind of tinkering.
int32_t uiGameShopTinkerGetTinkeredTag(avatar::avatarInst_s* avatar);
uint32_t uiGameShopTinkerGetCost(int32_t kind, avatar::avatarInst_s* avatar);

// uiGameAvatarNewVisitTest(actor): the new visitor shown when it is one.
void uiGameAvatarNewVisitTest(avatar::avatarInst_s* actor);

// The ui's shared text buffer (g_uiTextBuffer, 0x83E9F4B0, 2048 wide characters).
char16_t* uiGetTextBuffer();

}  // namespace detip::native::ui

namespace detip::native::xapi {

// lstrlenW(text). (As in bif_pending.h.)
int32_t lstrlenW(const char16_t* text);

}  // namespace detip::native::xapi

namespace detip::native::libcmt {

// wcsncpy_s(dst, size, src, count). (As in generator2_pending.h.)
int32_t wcsncpy_s(char16_t* dst, uint32_t size, const char16_t* src, uint32_t count);

}  // namespace detip::native::libcmt
