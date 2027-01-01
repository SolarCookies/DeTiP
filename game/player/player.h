#pragma once

// player, native (stage 2): the player module's functions (stage 1 game/player) and the reads of its structures other
// native modules make inline in the original (declared as accessors in their pending headers before the player went
// native; native only and unmarked, each with the offset it stands for, defined in player_access.cpp).

#include <cstdint>

#include "core/native_ptr.h"
#include "game/player/player_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::garden {

struct gardenMain_s;  // a garden (game/garden)

}  // namespace detip::native::garden

namespace detip::native::live {

struct liveMsg_s;  // a received live message (stage 1 game/live)

}  // namespace detip::native::live

namespace detip::native::desc {

struct descList_s;  // a save's description, the list its components are added to (stage 1 game/desc)

}  // namespace detip::native::desc

namespace detip::native::loc {

struct locText_s;  // an open loctext asset (game/loc/loc_types.h)

}  // namespace detip::native::loc

namespace detip::native::player {

// The players (the guest's playerInstWorkspace_s at 0x83DBED4C): a native allocation made on first use.
playerInstWorkspace_s* playerGetWorkspace();

// The player module's other statics, native allocations made on first use: the award points asset and award script
// state (Me_280 at 0x83DBECB8), the level points table (Me_282.pointsTable, 0x83DBED48) and the open level titles asset
// (Me_285.levelTitles, 0x83DBED88).
playerAwardsWorkspace_s* playerAwardsGetWorkspace();
Ptr<const playerLevelTable_s>* playerLevelGetPointsTable();
Ptr<const loc::locText_s>* playerTitleGetLevelTitles();

// The player module's bytes before Me_280: the session key of the player a prompt was shown for (0x83DBECB4) and the
// player pinata's variant (g_player_pinata_variant, 0x83DBECB5); and the helpers talking to the player or hit, a bit
// each by minigame slot (the word at 0x83DBEDA8, past the workspace). Native allocations made on first use.
uint8_t* playerGetPromptPlayerKey();
uint8_t* playerGetPlayerPinataVariant();
uint32_t* playerGetHelpersTalkingFlags();

// The player the game treats as this machine's own: the tutorial player while the tutorial or the just for fun mode
// runs and one exists, else the local player (inlined at every call site in the original).
playerInst_s* playerInstGetCurrentPlayer();

// The workspace's fields: the local player (+4), the tutorial player (+0x18), the tutorial flag (+0x30) and the just
// for fun flag (+0x34).
playerInst_s* playerInstGetLocalPlayer();
playerInst_s* playerInstGetTutorialPlayer();
int32_t playerInstGetTutorialFlag();
int32_t playerInstGetJustForFunFlag();

// A player's stage (+28: 0 none, 1 the starter stage, 2 full permissions), history (+64) and profile (+7792).
int32_t playerInstGetStage(const playerInst_s* player);
playerHistory_s* playerInstGetHistory(const playerInst_s* player);
profileInst_s* playerInstGetProfile(const playerInst_s* player);

// player_alerts.cpp
void playerAlertsClear(playerAlerts_s* alerts);
void playerAlertsAddAlert(playerAlerts_s* alerts, const ui::uiGameAlertSaved_s* alert);
int32_t playerAlert_Serialise(serialise::serialiseStream_s* stream, playerAlertEntry_s* entry);
int32_t playerAlerts_Serialise(serialise::serialiseStream_s* stream, playerAlerts_s* alerts);
void playerAlertsSave(playerAlerts_s* alerts, desc::descList_s* desc);

// player_awards.cpp
void playerAwardsRememberAndDequeue(playerInst_s* player, const award::awardId_s* award);
void meRememberAward(playerInst_s* player, const award::awardId_s* award);
void meScriptFinishedCallback(playerAwardScript_s* script);
void playerAwardsCreateAwards(playerInst_s* player, int32_t enabled);
void playerAwardsGive(const award::awardId_s* award);
void meCheckMasterBreederAwarded(const award::awardId_s* award);
int32_t meExecuteAwardScript(playerInst_s* player, const award::awardId_s* id);
void playerAwardsTick(playerInst_s* player);
int32_t meAcceptAward(playerInst_s* player, const award::awardId_s* id);

// player_conversations.cpp
void playerConversationsSave(playerConversations_s* conversations, desc::descList_s* desc);
void playerConversationsAddItem(playerConversations_s* conversations, const char* loctextId, int32_t talkerTag, uint32_t fromPip);
int32_t playerConversationsGetAlreadyHeard(const playerConversations_s* conversations, const char* loctextId, int32_t talkerTag, uint32_t fromPip);
int32_t playerConversations_Serialise(serialise::serialiseStream_s* stream, playerConversations_s* conversations);

// player_credits.cpp
void playerCreditsCredit(playerInst_s* player, uint32_t amount);
void playerCreditsDebit(playerInst_s* player, uint32_t amount);
void playerCreditsSetBalance(playerInst_s* player, uint32_t balance);
int32_t playerCreditsGetCanAfford(playerInst_s* player, uint32_t cost);

// player_history.cpp
void playerHistoryAddEventEx(playerHistory_s* history, uint32_t event, int32_t tag, uint32_t count);
uint32_t playerHistoryGetEventCount(const playerHistory_s* history, uint32_t event, int32_t tag);
int32_t meQuickSort(const void* a, const void* b);
int32_t playerHistory_meBinarySearch(void* unit, void* search);
void meSaveEvents(void* unit, void* save);
int32_t playerHistory_Unit_Serialise(serialise::serialiseStream_s* stream, playerHistory_Unit_s* unit);
int32_t playerHistory_Serialise(serialise::serialiseStream_s* stream, playerHistory_s* history);

// player_inst.cpp
void playerInstFree(playerInst_s* player);
int32_t playerInstIsLocal(const playerInst_s* player);
void playerInstHandlePermissionPipResult(uint32_t a, uint32_t b, uint32_t result);
void playerInstHandlePurchasePipResult(uint32_t a, uint32_t result);
int32_t playerInstValue_Serialise(serialise::serialiseStream_s* stream, uint32_t* value);
void XtsNoOpDestroy(void* self);
void Contextual_set_Context(uint8_t* self, uint32_t context);
void playerInstSetTime(playerInst_s* player, float time);
void playerInstCalculateGardenValue(playerInst_s* player);
void playerInstHandleKickPipResult(uint32_t a, uint32_t b, uint32_t result);
void meSplitPlayedTime(float seconds, float* days, float* hours, float* minutes, float* wholeSeconds);
int32_t playerInstTime_Serialise(serialise::serialiseStream_s* stream, playerInstTime_s* time);
int32_t playerInst_Serialise(serialise::serialiseStream_s* stream, playerInst_s* player);
uint32_t playerInstUpdatePresence(playerInst_s* player);
playerInst_s* playerInstAlloc(uint8_t key, uint32_t dummy);
void playerInstSaveToProfile(playerInst_s* player, desc::descList_s* desc);
void playerInstReset_82593398();
void playerInstSetPermissions(playerInst_s* player, uint32_t permissions);
uint32_t playerInstSendMessage(playerInst_s* player, void* msg);

// player_level.cpp
int32_t playerLevelReset(playerInst_s* player);
uint32_t playerLevelGetFromPoints(uint32_t points);
void playerLevelSetFromPoints(playerInst_s* player, uint32_t points);
void playerLevelSet(playerInst_s* player, int32_t level);
uint32_t playerLevelGetPointsForLevel(int32_t level);

// player_main.cpp (and playerInstGetFromKey, stage 1 game/live/live_session/live_session_objsync.cpp)
void playerInstReset_8252C200(playerInst_s* player, uint32_t awardsEnabled);
void playerMainInit();
void playerMainTickAllPlayers(garden::gardenMain_s* garden);
playerInst_s* playerMainNew(uint8_t key, uint32_t isLocal);
void playerMainDelete(playerInst_s* player);
playerInst_s* playerMainGetHost();
void playerMainReassessHighScores();
void playerMainUpdateHighestAndLowestCredits(const playerInst_s* player);
playerInst_s* playerInstGetFromKey(uint32_t key);

// player_mvp.cpp
void playerMVPClear(playerMVPInst_s* mvp);
void playerMVPAnimalValueChanged(playerMVPInst_s* mvp, avatar::avatarInst_s* animal);
int32_t meCompareMVPListEntriesMaxBest(const void* a, const void* b);
int32_t meCompareMVPListEntriesMinBest(const void* a, const void* b);
int32_t meCompareMVPListEntriesMaxBestFloat(const void* a, const void* b);
int32_t meCompareMVPListEntriesMinBestFloat(const void* a, const void* b);
playerMVPEntry_s* playerMVPGetAnimalEntry(playerMVPInst_s* mvp, const avatar::avatarInst_s* animal);
playerMVPEntry_s* mePlayerMVPGetAnimalEntry(playerMVPList_s* list, const avatar::avatarInst_s* animal);
void playerMVPKill(Ptr<playerMVPInst_s>* mvp);
void playerMVPSave(const playerMVPInst_s* mvp, desc::descList_s* desc);
void playerMVPAddSavedEntry(playerMVPInst_s* mvp, const playerMVPSavedList_s* saved);
void mePlayerMVPValueChanged(playerMVPInst_s* mvp, uint32_t leaderboard, int32_t value, avatar::avatarInst_s* animal);
void playerMVPFloatValueChanged(playerMVPInst_s* mvp, uint32_t leaderboard, uint32_t extra, float value);
void mePlayerMVPSortList(playerMVPList_s* list, uint32_t leaderboard);
int32_t mePlayerMVPCanCountAnimal(const avatar::avatarInst_s* animal);
int32_t playerMVPFloatEntry_Serialise(serialise::serialiseStream_s* stream, playerMVPFloatEntry_s* entry);
int32_t playerMVPUnit_Serialise(serialise::serialiseStream_s* stream, playerMVPList_s* list);
int32_t playerMVPInst_Serialise(serialise::serialiseStream_s* stream, playerMVPInst_s* mvp);
void mePlayerMVPEntrySet(playerMVPEntry_s* entry, uint32_t leaderboard, avatar::avatarInst_s* animal, int32_t value, playerMVPList_s* list);
int32_t playerMVPEntry_Serialise(serialise::serialiseStream_s* stream, playerMVPEntry_s* entry);
void playerNetSyncSendDetails(uint32_t key, void* address);
uint32_t playerNetSyncHandleDetails(live::liveMsg_s* msg, uint32_t msgOffset, uint8_t* keyOut);

// player_netsync.cpp
void playerNetSyncCompressStat(const playerInst_s* player, uint32_t stat, uint8_t* buffer, uint32_t* offset);
void playerNetSyncDecompressStat(playerInst_s* player, int32_t stat, const uint8_t* buffer, uint32_t* offset);
void meHandlePinataScriptMsg(live::liveMsg_s* msg, uint32_t msgOffset);
void meHandleIncDecPinataAutoScriptMsg(live::liveMsg_s* msg, uint32_t msgOffset);
void playerNetSyncSendPermissions(const playerInst_s* player);
void meHandlePermissions(live::liveMsg_s* msg, uint32_t msgOffset);
void playerNetSyncSendAddPlayerHistoryEvent(uint32_t event);
void playerNetSyncSendPinataScriptStat(const playerInst_s* player, uint32_t stat);
void meHandleOpenPartyMapMsg(live::liveMsg_s* msg, uint32_t msgOffset);
void playerNetSyncSendIncDecPinataAutoScriptStat(uint32_t stat, int32_t tag);
void meHandlePlayerHistoryEvent(live::liveMsg_s* msg, uint32_t msgOffset);
void meHandleToolConfiscatedMsg(live::liveMsg_s* msg, uint32_t msgOffset);
void playerNetSyncSendToolConfiscated(const playerInst_s* player, uint32_t tool, uint32_t downGraded);
void playerNetSyncSendEggStats(int32_t tag, uint32_t countA, uint32_t countB);
void meHandleEggStatsMsg(live::liveMsg_s* msg, uint32_t msgOffset);
void playerNetSyncSendOpenPartyMap(const playerInst_s* player, void* address, uint32_t joining);
uint32_t mePlayerNetSyncMsgHandler(uint32_t unused, live::liveMsg_s* msg, uint32_t msgOffset);

// player_netsync/player_netsync_startup.cpp
void playerNetSyncStartupGetPackets(playerInst_s* player, uint32_t* perPacket, uint32_t* total, uint32_t* packets);
void playerNetSyncStartupCreate(uint32_t key, uint32_t amount);
void meHandleAwardMsg(live::liveMsg_s* msg, uint32_t msgOffset);
uint32_t playerNetSyncStartupSendAwards(uint32_t key, void* address, uint32_t packet);

// player_points.cpp
void mePlayAccessDeniedSound();
void meSetPlayerPoints(playerInst_s* player, uint32_t points, uint32_t instant);

// player_profile.cpp
void playerProfileWipe(profileInst_s* profile, uint32_t clearTools);
void playerProfileNotifyAnimalValueChanged(profileInst_s* profile, avatar::avatarInst_s* animal, int32_t changed);
uint32_t playerProfileGetXSettingInt(uint32_t setting);
void playerProfileGetSpadeLevels(profileInst_s* profile, playerInst_s* player, uint32_t* a, uint32_t* b, uint32_t* c, uint32_t full);
void playerProfileKill(Ptr<profileInst_s>* profilePtr);
uint32_t playerProfileGetToolIsUseable(profileInst_s* profile, playerInst_s* player, uint32_t any, uint32_t tool);
void playerProfileInit(Ptr<profileInst_s>* profilePtr, uint32_t full);
int32_t playerProfileInst_Serialise(serialise::serialiseStream_s* stream, profileInst_s* profile);

// player_tick.cpp
uint32_t playerTick(playerInst_s* player, garden::gardenMain_s* garden);
void playerTickPresenceOfActivePlayer();
void mePlayerTickPresence(playerInst_s* player);

// player_title.cpp
int32_t playerTitleGetTextForCategory(uint32_t category, char16_t* text, uint32_t size);

// player_tool.cpp
void playerToolReset(playerInst_s* player);
void playerToolSetConfiscated(playerInst_s* player, uint32_t tool, float time);
void playerToolSetFlag(playerInst_s* player, uint32_t tool, float time);
uint32_t playerGetToolLevel(playerInst_s* player, int32_t tool, uint32_t any);
int32_t playerGetToolIsUseable(playerInst_s* player, int32_t tool, uint32_t any);
int32_t playerGetPacketIsUseable(playerInst_s* player, uint32_t packet);
int32_t playerHasSpecialPacket(playerInst_s* player);
int32_t playerGetBagIsUseable(playerInst_s* player, int32_t bag);
void playerRememberedNameAdd(playerInst_s* player, const char* name, double seconds);
uint32_t playerRememberedNamesCount(playerInst_s* player);
void playerToolTick(playerInst_s* player);
int32_t playerToolConfiscated_Serialise(serialise::serialiseStream_s* stream, playerToolConfiscated_s* state);

// player_wildcard.cpp
void meSelectFixedWildcards(playerProfileWildcards_s* flags);
uint32_t playerWildcardFixedForModTag(int32_t tag);  // native only
int32_t playerWildcardCard_Serialise(serialise::serialiseStream_s* stream, playerWildcardCard_s* card);
int32_t playerWildcards_Serialise(serialise::serialiseStream_s* stream, playerWildcards_s* wildcards);

}  // namespace detip::native::player
