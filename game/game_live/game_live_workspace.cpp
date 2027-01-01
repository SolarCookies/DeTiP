// game_live_workspace, native: the game live module's statics (the guest's block from 0x83A58FCC to the game session at
// 0x83A5A880, and the session net block at 0x83DBE280) as native allocations behind accessors.

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/game_live/game_live.h"

namespace detip::native::game {

gameLiveSearch_s* gameLiveSearchGetWorkspace() {
  static gameLiveSearch_s* const search = New<gameLiveSearch_s>();  // 0x83A58FD0
  return search;
}

const uint32_t* gameLiveSearchGetValues() {
  static constexpr uint32_t kNone[kGameLiveLevelThresholds] = {};
  const gameLiveSearchValues_s* const values = gameLiveSearchGetWorkspace()->values;
  return values != nullptr ? values->thresholds : kNone;
}

void gameLiveSearchSetContext(uint32_t index, uint32_t contextId, uint32_t value) {
  gameLiveSearchGetWorkspace()->contexts[index] = {contextId, value};
}

gameLiveMainWait_s* gameLiveMainGetWaitWorkspace() {
  static gameLiveMainWait_s* const wait = New<gameLiveMainWait_s>();  // 0x83A59028
  return wait;
}

gameLiveSessionPropertiesState_s* gameLiveSessionPropertiesGetState() {
  static gameLiveSessionPropertiesState_s* const state = New<gameLiveSessionPropertiesState_s>();  // 0x83A59068
  return state;
}

gameLiveSession_s* gameLiveSessionGetSessions() {
  static gameLiveSession_s* const sessions = NewArray<gameLiveSession_s>(kGameLiveSessions);  // 0x83A5A7A8
  return sessions;
}

gameLiveSessionSync_s* gameLiveSessionSyncGetWorkspace() {
  static gameLiveSessionSync_s* const sync = New<gameLiveSessionSync_s>();  // 0x83A5A770
  return sync;
}

gameLiveSessionNet_s* gameLiveSessionGetNet() {
  static gameLiveSessionNet_s* const net = New<gameLiveSessionNet_s>();  // 0x83DBE280
  return net;
}

gameLiveHandlers_s* gameLiveGetHandlers() {
  static gameLiveHandlers_s handlers{};  // 0x83A58FCC, 0x83A5A818 and 0x83A5A81C
  return &handlers;
}

gameSession_s* gameSessionGetWorkspace() {
  static gameSession_s* const session = New<gameSession_s>();  // 0x83A5A880
  return session;
}

int32_t gameLiveMainGetWaiting() {
  return gameLiveMainGetWaitWorkspace()->mode;
}

gameLiveSession_s* gameLiveSessionGetCompetition() {
  return &gameLiveSessionGetSessions()[1];
}

int32_t gameLiveSessionGetBootedFromGame() {
  return static_cast<int32_t>(gameLiveSessionGetSessions()[0].booted);
}

int32_t gameSessionGetMode() {
  return gameSessionGetWorkspace()->mode;
}

// The session fields other modules read and write inline: whether the session properties' state machine runs, the word
// of a session the frontend clears (+44), and session 0's mode (+8) and instance (+4).
int32_t gameLiveSessionPropertiesInUse() {
  return gameLiveSessionPropertiesGetState()->mode;
}

int32_t* gameLiveSessionPropertiesMode() {
  return &gameLiveSessionPropertiesGetState()->mode;
}

uint32_t* gameLiveSessionPropertiesOwner() {
  return &gameLiveSessionPropertiesGetState()->owner;
}

uint8_t* gameLiveSessionPropertiesOnline() {
  return &gameLiveSessionPropertiesGetState()->sessionKey;
}

uint32_t* gameLiveSessionPropertiesJoinFlag() {
  return &gameLiveSessionPropertiesGetState()->hostArgument;
}

uint32_t* gameLiveSessionPropertiesSignInChanged() {
  return &gameLiveSessionPropertiesGetState()->endRequested;
}

uint32_t* gameLiveSessionPropertiesJoining() {
  return &gameLiveSessionPropertiesGetState()->hosted;
}

void gameUserStateClearWord2C(uint32_t user) {
  gameLiveSessionGetSessions()[user].booted = 0;
}

int32_t gameLiveSessionGetMode() {
  return gameLiveSessionGetSessions()[0].mode;
}

live::liveSessionInst_s* gameLiveSessionGetSession() {
  return gameLiveSessionGetSessions()[0].session;
}

// The game session's words as the loading border writes them inline.
uint32_t& gameSessionFlags() {
  return gameSessionGetWorkspace()->flags;
}

uint32_t& gameSessionUser() {
  return gameSessionGetWorkspace()->user;
}

uint32_t& gameSessionMultiplayer() {
  return reinterpret_cast<uint32_t&>(gameSessionGetWorkspace()->joinMode);
}

uint32_t& gameSessionKind() {
  return gameSessionGetWorkspace()->kind;
}

}  // namespace detip::native::game
