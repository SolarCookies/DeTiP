// player_tick, native: the players' tick (stage 1 game/player/player_tick.cpp): the play time counters, and the
// presence of this machine's player.

#include "core/native.h"

#include <algorithm>
#include "game/app/app_scene.h"
#include "game/cursor/cursor.h"
#include "game/garden/garden_main_ida.h"
#include "game/garden/garden_types.h"
#include "game/player/player.h"
#include "game/player/player_pending.h"
#include "game/scene/scene_types.h"

namespace detip::native::player {

namespace {

constexpr float kPresenceMinimum = 0.001f;    // 0x8204A4A0
constexpr float kPresenceInterval = 10.0f;    // 0x8210A9F4
constexpr int32_t kUserStateOnline = 2;
constexpr int32_t kMaxCursors = 4;

// The cursors of a scene's pinata workspace, null for no scene.
cursor::cursorMain_s* SceneCursors(app::appScene_s* scene) {
  return scene != nullptr ? scene::scenePinataGetCursorMain(scene->game) : nullptr;
}

// How many of the four session keys have a cursor.
int32_t CountCursors(cursor::cursorMain_s* cursors) {
  int32_t count = 0;
  for (int32_t key = 0; key < kMaxCursors; ++key) {
    if (cursor::cursorMainGetCursor(cursors, static_cast<uint8_t>(key)) != nullptr) {
      ++count;
    }
  }
  return count;
}

}  // namespace

// playerTick(player, garden): the player's play time counted (the clock's, garden, couch, online and full session
// seconds, and the highest time of all players), this machine's player's awards and presence ticked, then its tools
// and its remembered names; the activity's word cleared. Returns the remembered names' count.
uint32_t playerTick(playerInst_s* player, garden::gardenMain_s* garden) {
  playerInstWorkspace_s* workspace = playerGetWorkspace();
  const pinata::pinataClockState_s* clock = garden->time;
  if (clock != nullptr && player->updateTime != 0) {
    app::appScene_s* active = garden::gardenMainGetGardenScene();
    // Retail quirk: with no active scene the original reads the pause and speed from guest address 0 plus their
    // offsets; natively no scene counts no garden seconds.
    float delta = 0.0f;
    if (active != nullptr && !(active->timer.pauseTimer > 0.0f)) {
      delta = active->timer.scale * gl::glTickerGetSecs();
    }
    playerInstTime_s& time = player->time;
    const float step = pinata::pinataClockStateGetSecondsDelta(clock);
    const float gardenSecs = time.playedRealSecs + delta;
    time.playedPinataSecs += step;
    time.playedRealSecs = gardenSecs;
    if (CountCursors(SceneCursors(active)) > 0) {
      if (active != nullptr) {
        const cursor::cursorMain_s* cursors = SceneCursors(active);
        if (cursors != nullptr && cursors->couch) {
          time.playedRealSecsCouchSocial += delta;
        }
      }
      const live::liveSessionInst_s* session = live::liveSessionsGetGroupZero();
      if (session != nullptr && live::liveSessionInstGetMultiplayer(session) != 0) {
        const float sessionSecs = time.playedRealSecsCurrentSessionOnline + delta;
        time.playedRealSecsOnline += delta;
        time.playedRealSecsCurrentSessionOnline = sessionSecs;
        const float longest = time.playedRealSecsLongestSessionOnline;
        if (sessionSecs > longest) {
          time.playedRealSecsLongestSessionOnline = sessionSecs;
        }
        if (live::liveSessionInstGetTimed(session) != 0 && CountCursors(SceneCursors(garden::gardenMainGetGardenScene())) >= kMaxCursors) {
          time.playedRealSecsOnlineFullGarden += delta;
        }
      }
    }
    workspace->highestTime = std::max(workspace->highestTime, gardenSecs);
  }
  if (player == playerInstGetCurrentPlayer()) {
    playerAwardsTick(player);
    mePlayerTickPresence(player);
  }
  playerToolTick(player);
  const uint32_t result = playerRememberedNamesCount(player);
  pinatascript::pinatascriptPlayerActivityInst_s* activity = player->activity;
  if (activity->current != 0) {
    activity->current = 0;
  }
  return result;
}
DETIP_NATIVE(sub_82532F00, playerTick);

// playerTickPresenceOfActivePlayer() (name proposed): the presence of the player of each of the four keys ticked when
// it is the active player (as the workspace said when the tick began).
void playerTickPresenceOfActivePlayer() {
  const playerInstWorkspace_s* workspace = playerGetWorkspace();
  const uint32_t justForFun = workspace->justForFunFlag;
  const uint32_t tutorial = workspace->tutorialFlag;
  playerInst_s* const tutorialPlayer = workspace->tutorialPlayer;
  playerInst_s* const localPlayer = workspace->localPlayer;
  for (int32_t key = 0; key < kPlayerKeys; ++key) {
    playerInst_s* player = playerInstGetFromKey(static_cast<uint32_t>(key));
    if (player == nullptr) {
      continue;
    }
    playerInst_s* active = ((tutorial != 0 || justForFun != 0) && tutorialPlayer != nullptr) ? tutorialPlayer : localPlayer;
    if (player == active) {
      mePlayerTickPresence(player);
    }
  }
}
DETIP_NATIVE(sub_82533178, playerTickPresenceOfActivePlayer);

// mePlayerTickPresence(player): while the box's user is signed in online, the presence timer run down by the frame and
// the presence updated (and the timer set to 10 seconds) once it is out.
void mePlayerTickPresence(playerInst_s* player) {
  const int32_t user = live::liveGetLocalUserGroup();
  if (user == -1) {
    return;
  }
  if (live::liveUserGroupGetUserState(static_cast<uint32_t>(user)) != kUserStateOnline) {
    return;
  }
  float timer = player->presenceTimer;
  if (timer > 0.0f) {
    timer -= gl::glTickerGetSecs();
    player->presenceTimer = timer;
    if (!(timer > 0.0f)) {
      player->presenceTimer = 0.0f;
    }
  }
  if (player->presenceTimer < kPresenceMinimum) {
    playerInstUpdatePresence(player);
    player->presenceTimer = kPresenceInterval;
  }
}
DETIP_NATIVE(sub_825331F0, mePlayerTickPresence);

}  // namespace detip::native::player
