// game_session, native: the game's live session, created, run and deleted through its modes (stage 1
// game/game_session.cpp). The game session's workspace is game_live's (gameSessionGetWorkspace).

#include "core/native.h"
#include "game/game_live/game_live.h"
#include "game/game_live/game_live_pending.h"
#include "game/live/live.h"
#include "game/pad/pad.h"
#include "game/pad/pad_types.h"
#include "game/player/player.h"
#include "game/support/support_pinata_competition.h"
#include "game/traps_manager/traps_manager.h"
#include "game/traps_manager/traps_manager_types.h"

namespace detip::native::game {

namespace {

// The game session's property flags the tick tests (names proposed).
constexpr uint32_t kPropertyWaitForLive = 2;
constexpr uint32_t kPropertyDeleteWhenLiveEnds = 4;
constexpr uint32_t kPermissionsSession = 2;
constexpr uint32_t kPadManagerLocked = 1;  // the pad manager the competition's pad lock holds

}  // namespace

// gameSessionTick(): a preparing session becomes active once its live session is (or deleting when the live session
// went away and the session should be deleted with it); a deleting session becomes inactive once one of the live
// session units is free (at once when it does not wait for live).
void gameSessionTick() {
  gameSession_s* session = gameSessionGetWorkspace();
  const int32_t mode = session->mode;
  if (mode == kGameSessionPreparing) {
    const uint32_t flags = session->flags;
    if ((flags & kPropertyWaitForLive) == 0) {
      meGameSessionSetMode(kGameSessionActive);
      return;
    }
    if (gameLiveSessionIsInactive(0) != 0) {
      const uint32_t cleared = flags & ~kPropertyWaitForLive;
      session->flags = cleared;
      session->kind = 0;
      if ((cleared & kPropertyDeleteWhenLiveEnds) == 0) {
        meGameSessionSetMode(kGameSessionActive);
        return;
      }
      meGameSessionSetMode(kGameSessionDeleting);
    }
    if (gameLiveSessionIsActive(0) != 0) {
      meGameSessionSetMode(kGameSessionActive);
    }
    return;
  }
  if (mode != kGameSessionDeleting) {
    return;
  }
  if ((session->flags & kPropertyWaitForLive) != 0) {
    bool unitFree = false;
    for (uint32_t unit = 0; unit < kGameLiveSessions && !unitFree; ++unit) {
      unitFree = gameLiveSessionGetSessions()[unit].mode == kGameLiveSessionIdle;
    }
    if (!unitFree) {
      return;
    }
  }
  meGameSessionSetMode(kGameSessionInactive);
}
DETIP_NATIVE(sub_824DABA8, gameSessionTick);

// meGameSessionSetMode(mode): the session's mode changed. Leaving active shuts both active live sessions down; leaving
// deleting clears the setup's value and private slots, the flags and the competition's join state (its player list
// emptied and its pad lock let go), updates the dynamic properties and clears the garden player's synced flag.
// Entering preparing waits for live and sets live session 0 up with the kept setup (session 0's timers reset);
// entering deleting gives the garden player the session permissions.
void meGameSessionSetMode(uint32_t mode) {
  gameSession_s* session = gameSessionGetWorkspace();
  const int32_t old = session->mode;
  if (old == static_cast<int32_t>(mode)) {
    return;
  }
  if (old == kGameSessionActive) {
    for (uint32_t key = 0; key < kGameLiveSessions; ++key) {
      gameLiveSession_s* unit = &gameLiveSessionGetSessions()[key];
      if (unit->mode == kGameLiveSessionActive) {
        gameLiveSessionSetMode(unit, kGameLiveSessionShutdown);
      }
    }
  } else if (old == kGameSessionDeleting) {
    session->choice = 0xFFFFFFFFu;
    session->privateSlots = 0;
    session->flags = 0;
    // The traps manager's trap list is emptied (its listSize first, as the original), the competition's join ended.
    support::supportPinataCompetitionWorkspace_s* competition = support::supportPinataCompetitionGetWorkspace();
    ds::dsList2_s* const traps = &traps::trapsManagerGetWorkspace()->trapList;
    traps->listSize = 0;
    competition->joining = 0;
    traps->top = traps->base;
    if (competition->padLocked != 0) {
      competition->padLocked = 0;
      pad::padManager_s* manager = &pad::padManagerGetWorkspace()[kPadManagerLocked];
      --manager->lock;
    }
    gameLiveSessionPropertiesSetDynamicSessionPropertiesAndContexts();
    player::playerInst_s* player = player::playerInstGetCurrentPlayer();
    if (player != nullptr) {
      player->syncedFlag = 0;
    }
  }
  session->mode = static_cast<int32_t>(mode);
  if (static_cast<int32_t>(mode) == kGameSessionPreparing) {
    session->flags |= kPropertyWaitForLive;
    gameLiveSessionSetup(0, session->kind, session->user, static_cast<uint32_t>(session->joinMode), session->choice, session->privateSlots, nullptr);
    live::liveSessionInst_s* running = live::liveSessionGetWorkspace()->instances[0];
    if (running != nullptr) {
      running->updateTimer = 0.0f;
      running->openForJoining = 0;
    }
    return;
  }
  if (static_cast<int32_t>(mode) == kGameSessionDeleting) {
    player::playerInst_s* player = player::playerInstGetCurrentPlayer();
    if (player != nullptr) {
      player::playerInstSetPermissions(player, kPermissionsSession);
    }
  }
}
DETIP_NATIVE(sub_824DACE8, meGameSessionSetMode);

}  // namespace detip::native::game
