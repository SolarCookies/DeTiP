#pragma once

// support pinata_msg group, native: the pinata messages (supportPinataMsg_Send_* and the helpers beside them), the tags
// and their classes and groups, what is asked of any pinata object, the model variants, the garden clock and the time
// controls, the surface grid and the small helpers of the fence, fertiliser, hunt, influence map, meeting and house
// block files, by the stage 1 file they mirror (stage 1 game/support/support_pinata). Each is marked with its guest
// symbol where it is defined.
//
// Native only and unmarked (the guest reads its constant tables inline): supportPinataTagName, supportPinataTagNames,
// supportPinataTagClassName, supportPinataTagClassFirstTag, supportPinataTagClassLastTag, supportPinataTagClassObjType,
// supportPinataTagClassGetTables, supportPinataTagClassifyGetClassDataTags and supportPinataObstacleTags. For mod tags,
// native only too: supportPinataTagGetResourceName.
//
// The message senders send to an object through its class's message handler (obj::objInstSendMsg), as the original
// does through the object's function table.

#include <cstdint>

#include "game/support/support_pinata_msg_types.h"

namespace detip::native::astar {

struct aStarSurfaceTable_s;

}  // namespace detip::native::astar

namespace detip::native::bif {

struct bifSpecInst_s;
struct dbBifSpecItem_s;
struct bifWatermeter_s;  // a plant's water meter

}  // namespace detip::native::bif

namespace detip::native::cursor {

struct cursorInst_s;  // a player's cursor (stage 1 game/cursor)

}  // namespace detip::native::cursor

namespace detip::native::ds {

struct dsHandleUnit_s;

}  // namespace detip::native::ds

namespace detip::native::game {

// What a popup or a character's line calls when it is done, with the context it was given. (As in
// entity_scenecontrol_pinata_frontend_pending.h.)
using gameEventPopupFunc = void (*)(void* context);

}  // namespace detip::native::game

namespace detip::native::imap {

struct imapInst_s;
struct imapCoord_s;

}  // namespace detip::native::imap

namespace detip::native::requirements {

struct reqAnimal_Structure_s;

}  // namespace detip::native::requirements

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::stats {

struct statsCommon_s;

}  // namespace detip::native::stats

namespace detip::native::ui {

struct uiShopDisplayBox_s;  // a shop's display box (ShopDisplayBox), which the two XUI setters fill

}  // namespace detip::native::ui

namespace detip::native::support {

struct supportPinataBifJournalData_s;  // the bif journal (support_pinata_bif group)
struct supportPinataEntrance_s;        // a home's entrance (support_pinata_entrance)
struct supportPinataQueue_s;           // a home's queue (support_pinata_queue)

// support_pinata_msg.cpp
uint32_t supportPinataMsg_Send_EggHatched(avatar::avatarInst_s* target, uint32_t value);
void supportPinataMsg_Send_LeaveGarden(avatar::avatarInst_s* actor, const int32_t* tag);
uint32_t supportPinataMsg_Send_SetParentalProducePoint(avatar::avatarInst_s* target, supportPinataAvatarProducePoint_s* point);
avatar::avatarInst_s* supportPinataMsg_Send_GetParentAttachedTo(avatar::avatarInst_s* target, uint32_t value);
int32_t supportPinataMsg_Send_GetCurrentGrowthStage(avatar::avatarInst_s* target);
uint32_t supportPinataMsg_Send_BifPartBudFinishedSprouting(bif::bifPartInst_s* part, uint32_t a, uint32_t b);
int32_t supportPinataMsg_Send_IsHappy(avatar::avatarInst_s* target);
int32_t supportPinataMsg_Send_IsPestSour(avatar::avatarInst_s* target);
uint32_t supportPinataMsg_Send_GiveMoney(avatar::avatarInst_s* target, uint32_t amount);
uint32_t supportPinataMsg_Send_QueryCanCancelCallout(avatar::avatarInst_s* target, avatar::avatarInst_s* avatar);
bif::bifPartInst_s* supportPinataMsg_Send_GetBifTrunk(avatar::avatarInst_s* target);
bif::bifPartInst_s* supportPinataMsg_Send_GetBifBranchFromAnim(avatar::avatarInst_s* target, const uint8_t* aid);
uint32_t supportPinataMsg_Send_GetNumFlowerHeads(avatar::avatarInst_s* target, uint32_t* heads, uint32_t* other);
uint32_t supportPinataMsg_Send_Wilt(avatar::avatarInst_s* target, float amount);
uint32_t supportPinataMsg_Send_Die(avatar::avatarInst_s* target, uint32_t cause, float delay);
uint32_t supportPinataMsg_Send_Catalyst(avatar::avatarInst_s* target, uint32_t catalyst, uint32_t a, app::appScene_s* scene, int32_t stage);
bif::bifWatermeter_s* supportPinataMsg_Send_GetWaterMeter(avatar::avatarInst_s* target);
void supportPinataMsg_Send_GetBifSpecAid(avatar::avatarInst_s* target, uint8_t* aid);
uint32_t supportPinataMsg_Send_AddToOwnersValue(avatar::avatarInst_s* target, int32_t value);
uint32_t supportPinataMsg_Send_NotifyOwnerToExposePerchPath(avatar::avatarInst_s* target, int32_t uid);
uint32_t supportPinataMsg_Send_GetNumWantedSeeds(avatar::avatarInst_s* target, int32_t* wanted, int32_t* other);
uint32_t supportPinataMsg_Send_GetNumProdPoints(avatar::avatarInst_s* target, uint32_t* points, uint32_t* other);
uint32_t supportPinataMsg_Send_IsPastGrowthSpurt(avatar::avatarInst_s* target, uint32_t value);
uint32_t supportPinataMsg_Send_SetAnimDuration(avatar::avatarInst_s* target, float duration, uint32_t anim);
uint32_t supportPinataMsg_Send_WaterMeterInDangerLevels(avatar::avatarInst_s* target, uint32_t value);
float supportPinataMsg_Send_BifGetSafeApproachDistance(avatar::avatarInst_s* target);
uint32_t supportPinataMsg_Send_KnockProduceOff(avatar::avatarInst_s* target, uint32_t a, uint32_t b);
uint32_t supportPinataMsg_Send_SetProduceWillFallNext(avatar::avatarInst_s* parent, scene::scenePinataFoodSource_s* produce);
bif::bifPartInst_s* supportPinataMsg_Send_GetBifPartByUid(avatar::avatarInst_s* target, uint32_t uid);
uint32_t supportPinataMsg_Send_SetFullyGrown(avatar::avatarInst_s* target, uint32_t value);
uint32_t supportPinataMsg_Send_PauseProduce(obj::objInst_s* item, uint32_t pause);
uint32_t supportPinataMsg_Send_ReversingGrowth(obj::objInst_s* manager);
uint32_t supportPinataMsg_Send_WaterFromRemote(avatar::avatarInst_s* target, float amount, uint32_t a, uint32_t b, uint32_t flag, cursor::cursorInst_s* cursor);
uint32_t supportPinataMsg_Send_SetAge(avatar::avatarInst_s* target, float age);
float supportPinataMsg_Send_GetAge(avatar::avatarInst_s* target);
uint32_t supportPinataMsg_Send_WasTamedFromPest(avatar::avatarInst_s* target, uint32_t* out);
uint32_t supportPinataMsg_Send_SetOwner(avatar::avatarInst_s* target, int32_t owner);
int32_t supportPinataMsg_Send_GetOwner(avatar::avatarInst_s* target);
uint32_t supportPinataMsg_Send_StartHarvesting(avatar::avatarInst_s* target, avatar::avatarInst_s* harvester);
uint32_t supportPinataMsg_Send_Water(avatar::avatarInst_s* target, const ml::mlVec* pos, uint32_t unused, uint32_t kind, player::playerInst_s* player);
scene::scenePinataFoodSource_s* supportPinataMsg_Send_GetFoodSource(avatar::avatarInst_s* target);
uint32_t supportPinataMsg_Send_SetHealth(avatar::avatarInst_s* target, float health, uint32_t a, uint32_t b);
void supportPinataMsg_Send_SetResident(avatar::avatarInst_s* actor, uint32_t resident, uint32_t value);
uint32_t supportPinataMsg_Send_SetVisited(avatar::avatarInst_s* target);
uint32_t supportPinataMsg_Send_TurnOn(avatar::avatarInst_s* target);
uint32_t supportPinataMsg_Send_TurnOff(avatar::avatarInst_s* target);
uint32_t supportPinataMsg_Send_GetTurnedOn(avatar::avatarInst_s* target);
uint32_t supportPinataMsg_Send_Open(avatar::avatarInst_s* target, uint32_t value);
uint32_t supportPinataMsg_Send_Close(avatar::avatarInst_s* target);
int32_t supportPinataMsg_Send_GetIsOpen(avatar::avatarInst_s* target, uint32_t* out);
uint32_t supportPinataMsg_Send_CanBePlaced(avatar::avatarInst_s* target, app::appScene_s* scene, uint32_t* first, uint32_t* second, uint32_t notify, ds::dsList2_s* blockers, const ds::dsList2_s* ignore, uint32_t budgetChecked);
int32_t supportPinataMsg_Send_AbilityQuery(avatar::avatarInst_s* target, uint32_t ability, uint32_t a, player::playerInst_s* player);
uint32_t supportPinataMsg_Send_AbilityModify(avatar::avatarInst_s* target, uint32_t ability, uint32_t state);
uint32_t supportPinataMsg_Send_ActionPreExecute(avatar::avatarInst_s* target, supportPinataActionExec_s* action, uint32_t targetOnly, uint32_t flag, uint32_t secondPlayer);
uint32_t meSendActionExecuteMessageWithTrigger(avatar::avatarInst_s* target, supportPinataActionExec_s* action, avatar::avatarInst_s* trigger, uint32_t targetOnly, uint32_t flag, uint32_t secondPlayer);
uint32_t supportPinataMsg_Send_ActionCancelled(avatar::avatarInst_s* target, supportPinataActionExec_s* action, avatar::avatarInst_s* trigger, uint32_t targetOnly, uint32_t secondPlayer);
int32_t supportPinataMsg_Send_ActionQuery(avatar::avatarInst_s* target, uint32_t group, uint32_t slot, uint32_t* action);
int32_t supportPinataMsg_Send_ActionModify(avatar::avatarInst_s* target, uint32_t group, uint32_t slot, const uint32_t* action);
uint32_t supportPinataMsg_Send_CursorHasNewTargetEx(cursor::cursorInst_s* cursor, avatar::avatarInst_s* target, avatar::avatarInst_s* previous, uint32_t interfaceId, uint32_t sceneType);
uint32_t supportPinataMsg_Send_CursorHotSwapTool(app::appScene_s* scene, uint32_t tool, uint32_t secondPlayer);
uint32_t supportPinataMsg_Send_CursorHotSwapToolLevel(app::appScene_s* scene, uint32_t tool, uint32_t level);
uint32_t supportPinataMsg_Send_CursorSelect(obj::objInst_s* target, uint32_t selected, cursor::cursorInst_s* cursor);
uint32_t supportPinataMsg_Send_CursorTarget(app::appScene_s* scene, obj::objInst_s* target, cursor::cursorInst_s* cursor, uint32_t shown, uint32_t flag);
uint32_t supportPinataMsg_Send_CursorSetToolConfiscated(app::appScene_s* scene, uint32_t which, uint32_t tool, uint32_t value);
uint32_t supportPinataMsg_Send_CursorSetToolDownGraded(app::appScene_s* scene, uint32_t which, uint32_t tool, uint32_t value);
void supportPinataMsg_Send_CursorItemMenuHasClosed(avatar::avatarInst_s* item, uint32_t menu);
void supportPinataMsg_Send_CursorRefreshBagDisplay();
void supportPinataMsg_Send_CursorToolStopTasks(uint32_t first, uint32_t second);
uint32_t supportPinataMsg_Send_CreatedByTransmute(avatar::avatarInst_s* target, int32_t tag);
uint32_t supportPinataMsg_Send_SetSubjectOfSpecialAbility(avatar::avatarInst_s* target, uint32_t subject);
uint32_t supportPinataMsg_Send_DirectedTowardsAvatar(avatar::avatarInst_s* target, avatar::avatarInst_s* avatar, uint32_t flag);
uint32_t supportPinataMsg_Send_DirectedTowardsPosition(avatar::avatarInst_s* target, const ml::mlVec* pos, uint32_t flag);
uint32_t supportPinataMsg_Send_SetScared(avatar::avatarInst_s* target, const ml::mlVec* pos, avatar::avatarInst_s* source, uint32_t kind, float amount);
uint32_t supportPinataMsg_Send_GetScared(avatar::avatarInst_s* target, ml::mlVec* pos);
uint32_t supportPinataMsg_Send_SetBurning(avatar::avatarInst_s* target, const ml::mlVec* pos);
uint32_t supportPinataMsg_Send_SetAngry(avatar::avatarInst_s* target, float amount);
int32_t supportPinataMsg_Send_GetAngry(avatar::avatarInst_s* target, float* out);
uint32_t supportPinataMsg_Send_SetDizzy(avatar::avatarInst_s* target, float amount);
int32_t supportPinataMsg_Send_GetDizzy(avatar::avatarInst_s* target, float* out);
uint32_t supportPinataMsg_Send_SetCheered(avatar::avatarInst_s* target, float amount, avatar::avatarInst_s* source);
int32_t supportPinataMsg_Send_GetSick(avatar::avatarInst_s* target, float* out);
uint32_t supportPinataMsg_Send_SetWhacked(avatar::avatarInst_s* target, float amount);
uint32_t supportPinataMsg_Send_SetHeartbroken(avatar::avatarInst_s* target, float amount);
int32_t supportPinataMsg_Send_GetHeartbroken(avatar::avatarInst_s* target);
int32_t supportPinataMsg_Send_CanHunterFetchDragon(avatar::avatarInst_s* target);
uint32_t supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(avatar::avatarInst_s* target, uint32_t value);
uint32_t supportPinataMsg_Send_SetXZ(avatar::avatarInst_s* target, const ml::mlVec* pos, const ml::mlRot_s* rot);
void supportPinataMsg_Send_ProjectileHit(avatar::avatarInst_s* target, avatar::avatarInst_s* projectile, uint32_t damages, const ml::mlVec* position, const ml::mlVec* normal, uint32_t strength);
uint32_t supportPinataMsg_Send_SetFightState(avatar::avatarInst_s* target, uint32_t state);
int32_t supportPinataMsg_Send_GetFightState(avatar::avatarInst_s* target);
uint32_t supportPinataMsg_Send_AdjustAttackProb(avatar::avatarInst_s* target, float amount);
uint32_t supportPinataMsg_Send_Impact(avatar::avatarInst_s* target, avatar::avatarInst_s* from, const ml::mlVec* pos, uint32_t unused, uint32_t c, uint32_t d, uint32_t flag, cursor::cursorInst_s* cursor);
uint32_t supportPinataMsg_Send_ImpactInstantDestruction(avatar::avatarInst_s* target, avatar::avatarInst_s* from, const ml::mlVec* pos);
int32_t supportPinataMsg_Send_IsActorMyChild(avatar::avatarInst_s* target, avatar::avatarInst_s* actor);
int32_t supportPinataMsg_Send_CalculateValue(avatar::avatarInst_s* object, uint32_t a, uint32_t b);
uint32_t supportPinataMsg_Send_GetLogicalSize(avatar::avatarInst_s* target);
uint32_t supportPinataMsg_Send_AddColouredAccessory(avatar::avatarInst_s* target, int32_t accessory, uint32_t colour);
uint32_t supportPinataMsg_Send_RemoveAccessory(avatar::avatarInst_s* target, int32_t accessory);
uint32_t supportPinataMsg_Send_SetOpponent(avatar::avatarInst_s* target, avatar::avatarInst_s* opponent);
avatar::avatarInst_s* supportPinataMsg_Send_GetOpponent(avatar::avatarInst_s* target);
uint32_t supportPinataMsg_Send_GetDistressedMask(avatar::avatarInst_s* target);
uint32_t supportPinataMsg_Send_GameEvent(const supportPinataGameEvent_s* event);
uint32_t supportPinataMsg_Send_CanBeTrampledByActor(avatar::avatarInst_s* target, avatar::avatarInst_s* actor);
void supportPinataMsg_Send_LoudNoise(const ml::mlVec* pos, app::appScene_s* scene);
uint32_t supportPinataMsg_Send_ShakeAttachedObject(avatar::avatarInst_s* object, Ptr<avatar::avatarInst_s>* begin, Ptr<avatar::avatarInst_s>* end);
int32_t supportPinataMsg_Send_IsAvailableToMeet(avatar::avatarInst_s* target);
ds::dsHandleUnit_s* supportPinataMsg_Send_GetTargetGroup(avatar::avatarInst_s* target);
void supportPinataMsg_Send_DiggableSurface_Modified(app::appScene_s* scene, int32_t x0, int32_t z0, int32_t x1, int32_t z1);
uint32_t supportPinataMsg_Send_ActorGetOutOfMyWay(avatar::avatarInst_s* target, avatar::avatarInst_s* actor, const ml::mlVec* pos, float radius, uint32_t* out);
uint32_t supportPinataMsg_Send_TalkToPlayerStart(avatar::avatarInst_s* target, const char* speech, uint32_t wanted, uint32_t a, uint32_t b, cursor::cursorInst_s* marker);
uint32_t supportPinataMsg_Send_TalkToPlayerStop(avatar::avatarInst_s* target, obj::objInst_s* other);
int32_t supportPinataMsg_Send_GetBabyCount(avatar::avatarInst_s* target);
int32_t supportPinataMsg_Send_IsAvailableForInteraction(avatar::avatarInst_s* target);
uint32_t supportPinataMsg_Send_IsAvailableForCursorInteraction(avatar::avatarInst_s* target);
void supportPinataMsg_Send_SetClearPlayerStatForPlayer(uint32_t stat);
uint32_t supportPinataMsg_Send_QueryAutoPlayerStat(uint32_t stat, int32_t tag, player::playerInst_s* player);
void supportPinataMsg_Send_IncDecAutoPlayerStat(uint32_t stat, int32_t tag, int32_t increment);
void supportPinataMsg_Send_SetClearPlayerStat(uint32_t stat, uint32_t set);
void supportPinataMsg_Send_CheekilySetPlayerStat(uint32_t stat, uint32_t value);
void supportPinataMsg_IncPlayerStat(uint32_t stat, uint32_t amount);
uint32_t supportPinataMsg_RaisePlayerStat(uint32_t stat, uint32_t value);
void supportPinataMsg_Send_CheekilySetAutoPlayerStat(uint32_t stat, int32_t tag, uint32_t value);
int32_t supportPinataMsg_meReqsAwareStat(uint32_t type);
void supportPinataMsg_Send_ReqsAwareSet(int32_t tag, uint32_t type, uint32_t bit);
uint32_t supportPinataMsg_meUnlockJournalSection(int32_t section);
void supportPinataMsg_Send_JournalEntryUnlock(int32_t tag);
void supportPinataMsg_Send_SetPlayerActivity(uint32_t activity, uint32_t set);
int32_t supportPinataMsg_Send_QueryPlayerActivity();
void supportPinataMsg_Send_AlertViewed(uint32_t alert);
int32_t supportPinataMsg_Send_ProposeAlertsBarSwitch(app::appScene_s* scene, uint32_t a, uint32_t b);
uint32_t supportPinataMsg_Send_AvatarPacked(avatar::avatarInst_s* avatar);
uint32_t supportPinataMsg_Send_AvatarUnmarked(avatar::avatarInst_s* avatar);
void supportPinataMsg_BroadcastToScene_AvatarSmashed(avatar::avatarInst_s* avatar);
uint32_t supportPinataMsg_BroadcastToScene_AvatarPacked(avatar::avatarInst_s* avatar, avatar::avatarInst_s* crate);
uint32_t supportPinataMsg_Send_WeatherSetTime(app::appScene_s* scene, float time);
uint32_t supportPinataMsg_Send_SickStateNotifyDastardos(avatar::avatarInst_s* animal, uint32_t sick, uint32_t poisoned);
uint32_t supportPinataMsg_Send_HelperTrapped(avatar::avatarInst_s* helper);
uint32_t supportPinataMsg_Send_HelperBeingGivenMoney(avatar::avatarInst_s* helper);
uint32_t supportPinataMsg_Send_PlayerFocused(avatar::avatarInst_s* target, player::playerInst_s* player);
uint32_t supportPinataMsg_Send_GetTrappedWalkOutPosition(avatar::avatarInst_s* target, ml::mlVec* pos);
uint32_t supportPinataMsg_Send_ActorInteruptDastardos(avatar::avatarInst_s* actor, float time);
void supportPinataMsg_Send_ForceAvatarUnSquashAndLand(avatar::avatarInst_s* avatar);
supportPinataEntrance_s* supportPinataMsg_Send_GetEntrance(avatar::avatarInst_s* target);
supportPinataQueue_s* supportPinataMsg_Send_GetQueue(avatar::avatarInst_s* target);
uint32_t supportPinataMsg_Send_HideProduce(avatar::avatarInst_s* target, uint32_t hide);
void supportPinataMsg_Send_SceneTriggerActivated(avatar::avatarInst_s* target, scene::scenePinataTrigger_s* trigger, avatar::avatarInst_s* triggerAvatar, avatar::avatarInst_s* activatorAvatar);
int32_t supportPinataMsg_Send_IsActorFighting(avatar::avatarInst_s* actor);
avatar::avatarInst_s* supportPinataMsg_Send_GetTargetHome(avatar::avatarInst_s* target);
uint32_t supportPinataMsg_Send_FinishedTalking(avatar::avatarInst_s* target, uint32_t value);
uint32_t supportPinataMsg_Send_HasCocoonAndCanBeDestroyed(avatar::avatarInst_s* target);
int32_t supportPinataMsg_Send_CheckVacancies(avatar::avatarInst_s* home, avatar::avatarInst_s* avatar, uint32_t a);
void supportPinataMsg_Send_ValueChanged(avatar::avatarInst_s* actor);
uint32_t supportPinataMsg_Send_CompetitionStart();
uint32_t supportPinataMsg_Send_HouseBlockBought(avatar::avatarInst_s* block);
uint32_t supportPinataMsg_Send_SendHelperFromShopToGarden(uint32_t helper, uint32_t flag);
uint32_t supportPinataMsg_Send_TrapBought(avatar::avatarInst_s* trap);
void supportPinataMsg_Send_ActorMarkedForHeal(avatar::avatarInst_s* actor);
uint32_t supportPinataMsg_Send_BuilderHBUnreachable();
uint32_t supportPinataMsg_Send_RunScriptEx(const uint8_t* script, supportPinataRunScriptEndFunc endCallback, void* endCallbackData);
uint32_t supportPinataMsg_Send_CountActiveFeelings(avatar::avatarInst_s* target);
uint32_t supportPinataMsg_Send_TryScareRuffian(avatar::avatarInst_s* actor, const ml::mlVec* pos, uint32_t a);
uint32_t supportPinataMsg_Send_ForceDropFruitAvatarFromSlot(avatar::avatarInst_s* target);
void supportPinataMsg_Send_FightEnded(avatar::avatarInst_s* winner, avatar::avatarInst_s* loser);
void* supportPinataMsg_Send_GetSweetData(avatar::avatarInst_s* target);
void supportPinataMsg_Send_StartLiveController();
uint32_t _meSendMessageToJournal(obj::objMsg_s* msg);
uint32_t supportPinataMsg_Send_JournalOpenForTag(int32_t tag, uint32_t a);
uint32_t supportPinataMsg_Send_JournalOpenMenu(uint32_t section);
uint32_t supportPinataMsg_Send_JournalOpenContents(uint32_t section, uint32_t a);
uint32_t supportPinataMsg_Send_JournalOpenComputerRecords(uint32_t a);
uint32_t supportPinataMsg_Send_JournalOpenHowTo(uint32_t topic);
uint32_t supportPinataMsg_Send_JournalOpenAwards(uint32_t page, uint32_t a, uint32_t b);
uint32_t supportPinataMsg_Send_JournalOpenPlayerStatus();
uint32_t supportPinataMsg_Send_JournalOpenPlayerLog(uint32_t a);
uint32_t supportPinataMsg_Send_JournalOpenResidentsList(uint32_t a);
uint32_t supportPinataMsg_Send_JournalOpenSpace(uint32_t a);
uint32_t supportPinataMsg_Send_OpenLeaderboardList();
uint32_t supportPinataMsg_Send_JournalOpenPage17(uint32_t section, uint32_t a);
uint32_t supportPinataMsg_Send_JournalNavigateBack(uint32_t a, uint32_t b);
uint32_t supportPinataMsg_Send_Paralyse(avatar::avatarInst_s* actor);
int32_t supportPinataMsg_Send_PlayMessage(avatar::avatarInst_s* target, uint32_t event, avatar::avatarInst_s* sender);
uint32_t supportPinataMsg_Send_StoreMark(avatar::avatarInst_s* target, uint32_t mark);
uint32_t supportPinataMsg_Send_InteractionStatus(avatar::avatarInst_s* target, uint32_t status);
uint32_t supportPinataMsg_Send_LeavingCompetition(app::appScene_s* scene, uint32_t unused, avatar::avatarInst_s* competitor);
void supportPinataMsg_Send_CrateSent(avatar::avatarInst_s* actor);
void supportPinataMsg_meShowLiveError(obj::objMsg_s* error, uint32_t* popup, uint32_t* pip, void* owner, game::gameEventPopupFunc callback, void* context);
void supportPinataXuiTextSetFormatted(ui::uiShopDisplayBox_s* box, int32_t value);
uint32_t supportPinataXuiImageSetAsset(ui::uiShopDisplayBox_s* box, const uint8_t* aid);

// support_pinata_tag.cpp
const char* supportPinataTagGetShortestName(int32_t tag);
const char* supportPinataTagGetResourceName(int32_t tag);
int32_t supportPinataTagGetFromName(char* name);
int32_t supportPinataTagGetFromShortName(const char* shortName);
int32_t supportPinataTagIsPest(int32_t tag);
uint32_t supportPinataTagIsHiredHelp(int32_t tag);
uint32_t supportPinataTagIsTotemPiece(int32_t tag);
uint32_t supportPinataTagGetNumberOfLamps(int32_t tag);
uint32_t supportPinataTag_meIsDefaultName(int32_t tag);
uint32_t supportPinataTagIsGardenFamilyHelper(int32_t tag);
uint32_t supportPinataTag_meIsOrdinaryItem(int32_t tag);
int32_t supportPinataTagGetRuffianMinionTypeNumber(int32_t tag);
int32_t supportPinataTagIsUsable(int32_t tag);
int32_t supportPinataTagChangeTagClass(int32_t tag);
uint32_t supportPinataTagIsGate(int32_t tag);
uint32_t supportPinataTagIsButterfly(int32_t tag);
uint32_t supportPinataTag_meCountsTowardsTagLimit(int32_t tag);
char* supportPinataTagGetFirstSightingAudioCue(char* cue, int32_t tag);
uint32_t supportPinataTagIsBait(int32_t tag);
int32_t supportPinataTagDoesAnimalLikeBait(int32_t animalTag, int32_t baitTag);
uint32_t supportPinataTag_meCanAppear(int32_t tag, uint32_t ignoreStats);

// support_pinata_tag/support_pinata_tag_names.cpp (native only): the name of a tag past "supportPinataTag_"
// (Me_tag2String[tag - 1], the guest table at 0x82BA18B8, which starts at the null tag).
const char* supportPinataTagName(int32_t tag);

// The whole tag name table from the null tag on (Me_tag2String), for the name search supportPinataTagGetFromName makes.
const char* const* supportPinataTagNames();

// support_pinata_tag/support_pinata_tag_names.cpp (native only): the name of a requirement by reqAnimalSet_e (the guest
// table at 0x82BA6D68), the end of its requirement asset's name.
const char* supportPinataReqName(uint32_t req);

// support_pinata_tag/support_pinata_tag_classify.cpp
const char* supportPinataTagClassifyGetClassNameEx(int32_t tagClass, uint32_t inlineName);
const char* supportPinataTagClassifyGetClassObjType(int32_t tagClass);
int32_t supportPinataTagClassify(int32_t tag);
int32_t supportPinataTagClassifyGetLastTag(int32_t tagClass);
uint32_t supportPinataTagClassifyGetOffsetFromStartOfClass(int32_t tag);
void meQuickSortTagClassData(supportPinataTagClassData_s* data, int32_t first, int32_t last);
int32_t supportPinataTagClassifyGetFirstUsableTag(int32_t tagClass);
const char16_t* supportPinataTagClassifyGetLocName(int32_t tagClass);
void supportPinataTagClassify_meAddClassData(bif::bifSpecInst_s* spec, const bif::dbBifSpecItem_s* item, supportPinataBifJournalData_s* done);
int32_t supportPinataTagClassDb_Serialise(serialise::serialiseStream_s* stream, char* text);

// The class tables (native only, read inline by the original): a class's name (ClassNames, 0x82BA3C20), its first and
// last marker tags (0x820D3538, 0x820D3628), the object type its tags are made as (ClassTypes, 0x820D36F0: 1 actor, 2
// background, 3 avatar), the inline names and the class data meInitSundry sorts, and the produce tags the class data
// handler collects (the dsList2_s at 0x83DC235C). Defined in support_pinata_tag/support_pinata_tag_names.cpp.
const char* supportPinataTagClassName(int32_t tagClass);
int32_t supportPinataTagClassFirstTag(int32_t tagClass);
int32_t supportPinataTagClassLastTag(int32_t tagClass);
int32_t supportPinataTagClassObjType(uint32_t tagClass);
supportPinataTagClassTables_s* supportPinataTagClassGetTables();
ds::dsList2_s* supportPinataTagClassifyGetClassDataTags();

// support_pinata_tag/support_pinata_tag_group.cpp
void mePopulateEatTag(ds::dsList2_s* tags, const supportPinataTagGroupItem_s* item);
void mePopulateUseHome(ds::dsList2_s* tags, const supportPinataTagGroupItem_s* item);
void meAllUsableClass(ds::dsList2_s* tags, const supportPinataTagGroupItem_s* item);
void meReadAsset(const uint8_t* aid, supportPinataTagGroup_Unit_s* group, ds::dsList2_s* tags, ds::dsList2_s* classes, uint32_t flags);
supportPinataTagGroup_Unit_s* meAddNodeToList(const uint8_t* aid);
supportPinataTagGroup_Unit_s* supportPinataTagGroupOpenAssetEx(const uint8_t* aid, uint32_t removeDuplicates);
supportPinataTagGroup_Unit_s* supportPinataTagGroup_meOpenForTag(int32_t tag);
int32_t meFindTagMatch(void* entry, void* key);
int32_t meFindTagClassMatch(void* entry, void* key);
int32_t supportPinataTagGroupIsTagInGroup(int32_t tag, const ds::dsList2_s* tags, uint32_t flags);
int32_t supportPinataTagGroupIsTagInTagClassGroup(int32_t tag, const ds::dsList2_s* classes);
void supportPinataTagGroupRelease();
uint32_t* supportPinataTagGroupGetUses(supportPinataTagGroup_Unit_s* group);
const uint8_t* supportPinataTagGroupGetTags(const supportPinataTagGroup_Unit_s* group);
uint16_t supportPinataTagGroupGetTagSize(const supportPinataTagGroup_Unit_s* group);
uint16_t supportPinataTagGroupGetTagCount(const supportPinataTagGroup_Unit_s* group);
int32_t supportPinataTagGroupGetCurrent(const supportPinataTagGroup_Unit_s* group);
const ds::dsList2_s* supportPinataTagGroupUnitGetGroup(const supportPinataTagGroup_Unit_s* group);
int32_t supportPinataTagGroupGetRandomTag(const supportPinataTagGroup_Unit_s* group);
int32_t supportPinataTagGroup_meCompareByWeight(const void* a, const void* b);
int32_t supportPinataTagGroup_meIsSearchedClass(uint32_t tagClass);

// support_pinata_tag/support_pinata_tag_group/support_pinata_tag_group_autogroup.cpp
void meAddToAutoGroupEatProduce(ds::dsList2_s* tags, int32_t tag, const requirements::reqAnimal_Structure_s* eats, uint32_t flags, const uint8_t* specAid);
void meEatTagProduce(ds::dsList2_s* tags, const supportPinataTagGroupItem_s* item);
void mePopulateTagEat(ds::dsList2_s* tags, const supportPinataTagGroupItem_s* item);

// support_pinata_obj.cpp
int32_t supportPinataObjGetResidency(avatar::avatarInst_s* object);
uint32_t supportPinataObjGetMaturity(avatar::avatarInst_s* object);
uint32_t supportPinataObjIsDecoy(avatar::avatarInst_s* object);
uint32_t supportPinataObjHasReactionTo(avatar::avatarInst_s* object, avatar::avatarInst_s* other, uint32_t mask);
int32_t supportPinataObjGetWorth(avatar::avatarInst_s* object, uint32_t skipContents, uint32_t anyOwner);
void supportPinataObstacleRemovalInit();

// The tags an obstacle removal clears (a byte per tag at 0x82BB9558, set by supportPinataObstacleRemovalInit; native
// only, read inline by the original).
uint8_t* supportPinataObstacleTags();

// An entry of the obstacle removal table (0x83DC1B3C + 268 * removal; native only, read inline by the original).
const supportPinataObstacleRemovalEntry_s& supportPinataObstacleRemovalGetEntry(uint32_t removal);

// support_pinata_model.cpp
void supportPinataModelSelectAlternativeModel(char* name);
void supportPinataModelChangeModelSpecificById(avatar::avatarInst_s* avatar, uint32_t id);
void meSupportPinataModelSetNewAid(avatar::avatarInst_s* avatar, const char* name, uint32_t unused);
uint32_t meSupportPinataModelConvertToDefault(const char* name, char* out, const char* suffix);

// support_pinata_time.cpp
void supportPinataTimeTick(pinata::pinataClockState_s* clock);
int32_t supportPinataTimeGetJustPassedTime(const pinata::pinataClockState_s* clock, float day);
int32_t supportPinataTimeIsBetweenHours(const pinata::pinataClockState_s* clock, float from, float to);
void supportPinataSendTimeAsEvent(const pinata::pinataClockState_s* clock);
int32_t supportPinataTimeStaticWorkspace_Serialise(serialise::serialiseStream_s* stream, uint32_t* sendUpdate);
int32_t supportPinataTimeWorkspace_Serialise(serialise::serialiseStream_s* stream, pinata::pinataClockState_s* clock);

// support_pinata_timectrl.cpp
uint32_t supportPinataTimeCtrl_meCheckEvent(supportPinataTimeCtrl_s* ctrl, uint32_t unused, const anim::animEvent_Common_Structure_s* event, float now);
void supportPinataTimeCtrlCatchUp(supportPinataTimeCtrl_s* ctrl, uint32_t unused, uint32_t mode, float now);
void supportPinataTimeCtrlInit(supportPinataTimeCtrl_s* ctrl, const char* aid, void* owner);
void supportPinataTimeCtrlTick(supportPinataTimeCtrl_s* ctrl, float time);
void supportPinataTimeCtrlAlloc(supportPinataTimeCtrl_s* ctrl, float time);
uint32_t supportPinataTimeCtrl_meGetEventTime(supportPinataTimeCtrl_s* ctrl, uint32_t unused, int32_t value, float* out);
int32_t supportPinataTimeCtrl_Serialise(serialise::serialiseStream_s* stream, supportPinataTimeCtrl_s* ctrl);
int32_t supportPinataTag_meGetLinkedTag(int32_t tag, const stats::statsCommon_s* stats);
int32_t supportPinataTag_meGetLinkedTagOfTag(int32_t tag);

// support_pinata_surface.cpp
uint32_t supportPinataSurfaceGetDiggableSurfaceTypeAtPosition(app::appScene_s* scene, const ml::mlVec* pos, uint32_t excludedType);
int32_t supportPinataSurfaceGetTagFromType(uint32_t type);
uint32_t supportPinataSurfaceSnapPosition(const garden::gardenMain_s* garden, ml::mlVec* pos);
uint32_t supportPinataSurfaceSnapEdgePosition(ml::mlVec* pos, uint32_t edge, float width, float offset);
uint32_t supportPinataSurfaceSnapToGridCorner(const garden::gardenMain_s* garden, ml::mlVec* pos);
uint32_t supportPinataSurfaceGetTypeFromTag(uint32_t tag);

// support_pinata_houseblock.cpp
uint32_t supportPinataHouseBlockCanIgnoreAvatarWhenBeingPlaced(avatar::avatarInst_s* other);

// support_pinata_fence.cpp
uint32_t supportPinataFencePushOutWp(const garden::gardenMain_s* garden, ml::mlVec* pos, uint32_t edge);

// support_pinata_fertiliser.cpp
void supportPinataFertiliseArea(garden::gardenMain_s* garden, const ml::mlVec* pos, uint32_t unused, uint32_t a, uint32_t b, cursor::cursorInst_s* cursor, float radius);

// support_pinata_hunt.cpp
avatar::avatarInst_s* supportPinataHuntCreateController(avatar::avatarInst_s* hunter, avatar::avatarInst_s* prey);

// support_pinata_imap.cpp
int32_t supportPinataIMapCellGetUnoccupiedAStarWp(const imap::imapInst_s* imap, const imap::imapCoord_s* cell, ml::mlVec* outWp, uint32_t regionId, float radius, const astar::aStarSurfaceTable_s* surfaceTable, app::appScene_s* scene);

// support_pinata_meet.cpp
uint32_t supportPinataMeetGetResponse(avatar::avatarInst_s* actor, uint32_t kind, avatar::avatarInst_s* other);
uint32_t supportPinataMeet_meExtractRandomIdFromMask(uint32_t mask);

}  // namespace detip::native::support

namespace detip::native::pinata {

// The garden clock's fields other modules read inline in the original (support_pinata_time.cpp; native only and
// unmarked: the original has no functions for them): the time of day in seconds (+4), the time of day before this tick
// (+8), the seconds this tick moved it (+12, read as the clock's delta and as its tick seconds), and the clock seconds
// per real second (+16, which the readers name the day length, the time scale and the game hours per second).
float pinataClockStateGetSecondsOfDay(const pinataClockState_s* state);
float pinataClockStateGetSecondsOfDayBefore(const pinataClockState_s* state);
float pinataClockStateGetSecondsDelta(const pinataClockState_s* state);
float pinataClockStateGetTickSeconds(const pinataClockState_s* state);
float pinataClockStateGetDayLength(const pinataClockState_s* state);
float pinataClockStateGetTimeScale(const pinataClockState_s* clock);
float pinataClockStateGetGameHoursPerSecond(const pinataClockState_s* state);

}  // namespace detip::native::pinata
