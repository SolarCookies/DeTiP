#pragma once

// game_live, native: the game's side of the live module (stage 1 game/game_live and game/game_session.cpp): its tick,
// the game's message sizes and searches, the wait for joining players, the game live sessions, the session properties
// and the joins they run, the co-op session sync and the game session.

#include <cstdint>

#include "game/game_live/game_live_types.h"

namespace detip::native::avatar::netsync {

struct avatarNetSyncScene_s;

}  // namespace detip::native::avatar::netsync

namespace detip::native::garden {

struct gardenMain_s;

}  // namespace detip::native::garden

namespace detip::native::obj {

struct objNetSyncCreateParams_s;

}  // namespace detip::native::obj

namespace detip::native::game {

using gameLiveJoin_s = avatar::netsync::avatarNetSyncScene_s;  // a joining box's record (the properties' "join")

// The workspaces (native allocations of the guest's statics).
gameLiveSearch_s* gameLiveSearchGetWorkspace();
// The garden value bands' limits (the search values asset's thresholds, 0x83A59020), zeros before the asset is open.
const uint32_t* gameLiveSearchGetValues();
gameLiveMainWait_s* gameLiveMainGetWaitWorkspace();
gameLiveSessionPropertiesState_s* gameLiveSessionPropertiesGetState();
gameLiveSession_s* gameLiveSessionGetSessions();  // kGameLiveSessions of them, by session key
gameLiveSessionSync_s* gameLiveSessionSyncGetWorkspace();
gameLiveSessionNet_s* gameLiveSessionGetNet();
gameLiveHandlers_s* gameLiveGetHandlers();
gameSession_s* gameSessionGetWorkspace();

// What other modules read inline: the wait's mode, session 1 (the competition's), whether this box was booted from
// the game (session 0's word) and the game session's mode.
int32_t gameLiveMainGetWaiting();
void gameLiveMainForgetAll();
gameLiveSession_s* gameLiveSessionGetCompetition();
int32_t gameLiveSessionGetBootedFromGame();
int32_t gameSessionGetMode();

// game_live_main.cpp
void gameLiveMainTick();
uint32_t gameLiveMainGetMsgSizeFromData(const uint8_t* data, uint32_t bit);
uint32_t gameLiveMainGetMsgSize(uint32_t id);
void gameLiveMainBeginSearch(uint32_t network, uint32_t mode, uint32_t kind, const uint32_t* params);
void gameLiveMainBeginCustomSearch(const uint32_t* params);
// A context a session search goes out with (the search workspace's, index 0 to 3) set: its id and value.
void gameLiveSearchSetContext(uint32_t index, uint32_t contextId, uint32_t value);
void gameLiveMainBeginGameTypeSearch(uint32_t mode);
void gameLiveMainWaitTick();
gameLiveAnnouncement_s* gameLiveMainAnnounce(uint32_t value);
void gameLiveMainWithdraw(uint32_t value);
uint32_t gameLiveMainWaitMessageHandler(live::liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const live::liveNetworkAddress_s* address, void* context);
void gameLiveMainForgetMember(uint32_t key);
void gameLiveMainSetWaitMode(uint32_t mode);
gameLiveAnnouncement_s* gameLiveMainFindAnnouncement(ds::dsList2_s* list, const gameLiveAnnouncement_s* announcement);
void gameLiveMainPropertiesTick();
void gameLiveMainInit();

// game_live_session.cpp
void gameLiveSessionSetTime(garden::gardenMain_s* garden, const float* days, int32_t flag);
void gameLiveSessionShutdown(uint32_t sessionKey);
int32_t gameLiveSessionIsActive(uint32_t sessionKey);
uint32_t gameLiveSessionIsInactive(uint32_t sessionKey);
gameLiveSession_s* gameLiveSessionGet(uint32_t sessionKey);
uint32_t gameLiveSessionGetKind(const gameLiveSession_s* session);
uint32_t gameLiveSessionCanSetup(live::liveSessionInst_s* inst);
void gameLiveSessionLeave(gameLiveSession_s* session);
gameLiveSession_s* gameLiveSessionGetFull(uint32_t sessionKey);
uint32_t* gameLiveSessionGetJoinKind(gameLiveSession_s* session);
float* gameLiveSessionGetUpdateTimer(gameLiveSession_s* session);
void gameLiveSessionLeaveWithReason(uint32_t sessionKey, uint32_t reason);
void gameLiveSessionMemberLeft(live::liveSessionInst_s* inst, live::liveSessionGroup_s* group, uint32_t memberKey, const char16_t* gamertag, uint32_t value);
void gameLiveSessionUpdateSendBudget();
uint32_t gameLiveSessionInit();
uint32_t gameLiveSessionTick();
void gameLiveSessionSetMode(gameLiveSession_s* session, uint32_t mode);
uint32_t gameLiveSessionIsUserInLobby(const gameLiveSession_s* session, uint32_t user, uint32_t skipFirst, uint32_t* isCursorUser);
uint32_t gameLiveSessionSendLobbyState(const gameLiveSession_s* session);
void gameLiveSessionSetup(uint32_t sessionKey, uint32_t hostArgument, uint32_t user, uint32_t kind, uint32_t value, uint32_t privateSlots, void* last);
void meGameLiveSessionRemovePlayer(live::liveSessionInst_s* inst, uint32_t memberKey, uint32_t reason);
void gameProfileBuildOnlineStatsData(uint8_t* data);

// game_live_session_properties.cpp
void gameLiveSessionPropertiesReceiveServices(gameLiveJoin_s* join, const uint8_t* msg, uint32_t msgOffset);
void gameLiveSessionPropertiesReceiveTerrain(gameLiveJoin_s* join, const uint8_t* msg, uint32_t msgOffset);
void gameLiveSessionPropertiesRequestTerrainBlocks(gameLiveJoin_s* join);
void gameLiveSessionPropertiesFinish();
void gameLiveSessionPropertiesReceiveJoinAvatars(gameLiveJoin_s* join, const uint8_t* msg, uint32_t msgOffset);
void gameLiveSessionPropertiesReceiveJoinServiceAvatars(gameLiveJoin_s* join, const uint8_t* msg, uint32_t msgOffset);
uint32_t gameLiveSessionPropertiesGameModeMessageHandler(live::liveSessionUser_s* user, const uint8_t* msg, uint32_t msgOffset, const live::liveNetworkAddress_s* address, void* context);
void gameLiveSessionPropertiesReceiveMember(const uint8_t* msg, uint32_t msgOffset, const live::liveNetworkAddress_s* from);
uint32_t gameLiveSessionPropertiesMessageHandler(live::liveSessionUser_s* user, const uint8_t* msg, uint32_t msgOffset, const live::liveNetworkAddress_s* from, void* context);
void gameLiveSessionPropertiesReceiveJoinAccepted(const uint8_t* msg, uint32_t msgOffset);
void gameLiveSessionPropertiesStart(uint32_t owner);
uint32_t gameLiveSessionPropertiesLeave(uint32_t force);
void gameLiveSessionPropertiesSendEnd();
void gameLiveSessionPropertiesAnnounceVisit(const uint8_t* msg, uint32_t msgOffset, const live::liveNetworkAddress_s* address);
void gameLiveSessionPropertiesRefresh();
void gameLiveSessionPropertiesUnpackForSystemLink(void* owner, const void* buffer, void* info);
void gameLiveSessionPropertiesPackForSystemLink(uint8_t* buffer, uint32_t* bits);
void gameLiveSessionPropertiesJoinSendRequest(gameLiveJoin_s* join);
void gameLiveSessionPropertiesUnpackForLive(void* owner, const void* result, void* info);
void gameLiveSessionPropertiesReceiveGarden(gameLiveJoin_s* join, const uint8_t* msg, uint32_t msgOffset);
uint32_t gameLiveSessionPropertiesCheckJoinRequest(uint8_t* request);
void gameLiveSessionPropertiesSendMembers(const uint8_t* msg, uint32_t msgOffset, const live::liveNetworkAddress_s* from);
uint32_t gameLiveSessionPropertiesCanAcceptInvite(uint32_t userIndex);
uint32_t gameLiveSessionPropertiesCanStart();
void gameLiveSessionPropertiesJoinSetState(gameLiveJoin_s* join, int32_t state);
void gameLiveSessionPropertiesSetDefaultSessionPropertiesAndContexts(uint32_t unused);
uint32_t gameLiveSessionPropertiesGetJoinability();
void gameLiveSessionPropertiesSetDynamicSessionPropertiesAndContexts();
uint32_t gameLiveSessionPropertiesGetJoinCode();
void gameLiveSessionPropertiesRemoveRecord(gameLiveJoin_s* record, const obj::objNetSyncCreateParams_s* params);
uint32_t gameLiveSessionPropertiesReceiveJoinRequest(const uint8_t* msg, uint32_t msgOffset, const live::liveNetworkAddress_s* from);
uint32_t gameLiveSessionPropertiesReceiveJoinReply(const uint8_t* msg, uint32_t msgOffset, const live::liveNetworkAddress_s* from);
int32_t gameLiveSessionPropertiesJoinTick(gameLiveJoin_s* join, float secs);
void gameLiveSessionPropertiesSetMode(uint32_t mode);

// game_live_session_sync.cpp
uint32_t gameLiveSessionSyncCanJoinMember(uint32_t key);
void gameLiveSessionSyncInit();
void gameLiveSessionSyncBegin();
void gameLiveSessionSyncTick();
uint32_t meGameLiveSessionSyncSendToAvatar(live::liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const live::liveNetworkAddress_s* address, void* context);
uint32_t meGameLiveSessionSyncSendToSceneController(live::liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const live::liveNetworkAddress_s* address, void* context);
uint32_t meGameLiveSessionSyncGardenMsgHandler(live::liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const live::liveNetworkAddress_s* address, void* context);
uint32_t gameLiveSessionSyncJoinMsgHandler(live::liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const live::liveNetworkAddress_s* address, void* context);
void meRemoteSyncHandle_Garden_Dig(const uint8_t* data, uint32_t bit, const live::liveNetworkAddress_s* address);
void meRemoteSyncHandle_Garden_Grass(const uint8_t* data, uint32_t bit, const live::liveNetworkAddress_s* address);
void meRemoteSyncHandle_Time_Update(const uint8_t* data, uint32_t bit);
void gameLiveSessionSyncSendGardenSize(garden::gardenMain_s* garden);
void gameLiveSessionSyncHandleAvatarOwner(const uint8_t* data, uint32_t bit);
void gameLiveSessionSyncSendGardenBool(uint32_t value);

// game_session/game_session.cpp
void gameSessionTick();
void meGameSessionSetMode(uint32_t mode);

}  // namespace detip::native::game
