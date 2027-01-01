// player_points, native: a player's experience points (stage 1 game/player/player_points.cpp); a change moves the level,
// raises the game event and is sent to the session.

#include "core/native.h"

#include <algorithm>
#include "game/audio/audio.h"
#include "game/player/player.h"
#include "game/player/player_pending.h"
#include "game/player/player_support.h"
#include "game/support/support_pinata_msg.h"
#include "lib/fwaudio/audiosystemwrapper.h"

namespace detip::native::player {

namespace {

constexpr char kAccessDeniedCue[] = "XACT_SOUNDBANK_ALERTS_ACCESSDENIED";  // 0x820DA8C0
constexpr float kFullVolume = 1.0f;                                       // 0x8215C734
constexpr uint32_t kGameEventPlayerPointsChange = 13;
constexpr uint32_t kMsgPlayerPoints = 317;

}  // namespace

// mePlayAccessDeniedSound() (name proposed): the access denied alert, played in 2D at full volume.
void mePlayAccessDeniedSound() {
  const uint32_t token = audio::audioCueIdGetToken(kAccessDeniedCue);
  const uint32_t cue = audio::audioPrepare2d(token, 0u);
  if (cue == 0) {
    return;
  }
  audio::audioCueSetVolume(cue, kFullVolume);
  audio::audioCuePlayPrepared(cue);
}
DETIP_NATIVE(sub_82532030, mePlayAccessDeniedSound);

// meSetPlayerPoints(player, points, instant): the points set; instantly the local player's level follows. A change of
// the local player's points raises the points change event and goes to the session (the points while they are valid,
// else 0); valid points raise the highest score.
void meSetPlayerPoints(playerInst_s* player, uint32_t points, uint32_t instant) {
  const bool changed = player->points != points;
  player->points = points;
  if (instant != 0 && playerInstIsLocal(player) != 0) {
    playerLevelSetFromPoints(player, points);
  }
  if (!changed) {
    return;
  }
  if (playerInstIsLocal(player) != 0) {
    support::supportPinataGameEvent_s event{};
    event.alert[1] = instant;
    event.type = kGameEventPlayerPointsChange;
    event.alert[0] = player->points;
    support::supportPinataMsg_Send_GameEvent(&event);
    const uint8_t key = player->key;
    playerMsgRecord_s message{};
    message.key = key;
    StoreWordBigEndian(message.value, player->pointsValid != 0 ? player->points : 0u);
    if (static_cast<int8_t>(key) > -1) {
      live::liveSessionGroupSendMessage(live::liveSessionsGetGroupZero(), kSendToAll, 0xFFFFFFFFu, 1u, kMsgPlayerPoints, kMsgChannel, &message, nullptr, 0u, 0u);
    }
  }
  if (player->pointsValid != 0) {
    playerInstWorkspace_s* workspace = playerGetWorkspace();
    workspace->highestScore = std::max(workspace->highestScore, player->points);
  }
}
DETIP_NATIVE(sub_82532088, meSetPlayerPoints);

}  // namespace detip::native::player
