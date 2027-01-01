// achievement_main, native: the per controller queues of achievements (stage 1 game/achievement/achievement_main.cpp),
// written to the online service one at a time.

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/achievement/achievement.h"
#include "game/achievement/achievement_pending.h"
#include "game/player/player.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_game.h"

namespace detip::native::achievement {

namespace {

constexpr uint32_t kErrorIoPending = 997;
constexpr uint32_t kAchievementWithCutscene = 118;  // the one achievement that also plays a character line
constexpr uint32_t kStatAchievementCutsceneSeen = 9345;
constexpr uint32_t kGamerPictureOfCutscene = 52;
constexpr uint32_t kCharacterAlls = 383;
constexpr uint32_t kCharacterLine = 223;

}  // namespace

achievementWorkspace_s* achievementGetWorkspace() {
  static achievementWorkspace_s* const workspace = New<achievementWorkspace_s>();
  return workspace;
}

// achievementMainTick(): finishes the writes that completed and starts each controller's next one. Nonzero while a
// write is still pending on some controller. Achievement 118 also plays its character line, once per player.
int32_t achievementMainTick() {
  int32_t pending = 0;
  for (uint32_t index = 0; index < kAchievementQueues; ++index) {
    achievementQueue_s& queue = achievementGetWorkspace()->queue[index];
    if (queue.isBusy == 0) {
      continue;
    }
    if (queue.overlapped.internalLow == kErrorIoPending) {
      pending = 1;
      continue;
    }
    if (platform::AsyncGetResult(&queue.overlapped, nullptr, 0) == 0 && queue.achievementInfo.achievementId == kAchievementWithCutscene) {
      player::playerInst_s* player = player::playerInstGetCurrentPlayer();
      if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatAchievementCutsceneSeen, player) == 0) {
        platform::online::UserAwardGamerPicture(ui::uiSystemInstGetUserIndex(), kGamerPictureOfCutscene, 0, nullptr);
        avatar::avatarInst_s* alls = static_cast<avatar::avatarInst_s*>(ui::uiGameGetIngameAllsObj());
        game::gameEventSendCharacterFromTable(kCharacterAlls, kCharacterLine, nullptr, alls, nullptr, 1);
        support::supportPinataMsg_Send_SetClearPlayerStat(kStatAchievementCutsceneSeen, 1);
      }
    }
    meWriteNextAchievement(static_cast<uint8_t>(index));
  }
  return pending;
}
DETIP_NATIVE(sub_821A0000, achievementMainTick);

// meWriteNextAchievement(index): writes the first queued achievement of controller index that belongs to the player
// signed in there now; entries of other players are dropped on the way. isBusy tells whether a write started.
void meWriteNextAchievement(uint8_t index) {
  uint64_t signedIn = 0;
  platform::online::UserGetXuid(index, &signedIn);
  achievementQueue_s& queue = achievementGetWorkspace()->queue[index];
  for (uint32_t entry = 0; entry < kAchievementQueueEntries; ++entry) {
    achievementQueueEntry_s& next = queue.list[entry];
    if (next.toBeAwarded == 0) {
      continue;
    }
    if (next.playerXUID != signedIn) {
      next.toBeAwarded = 0;
      continue;
    }
    queue.achievementInfo.userIndex = index;
    queue.achievementInfo.achievementId = next.achievementId;
    platform::online::UserWriteAchievements(1, &queue.achievementInfo, &queue.overlapped);
    next.toBeAwarded = 0;
    queue.isBusy = 1;
    return;
  }
  queue.isBusy = 0;
}
DETIP_NATIVE(sub_821A0118, meWriteNextAchievement);

bool achievementQueueAdd(uint32_t index, uint32_t achievementId, uint64_t xuid) {
  for (achievementQueueEntry_s& entry : achievementGetWorkspace()->queue[index].list) {
    if (entry.toBeAwarded != 0) {
      continue;
    }
    entry.toBeAwarded = 1;
    entry.achievementId = achievementId;
    entry.playerXUID = xuid;
    return true;
  }
  return false;
}

uint32_t achievementQueueIsBusy(uint32_t index) {
  return achievementGetWorkspace()->queue[index].isBusy;
}

}  // namespace detip::native::achievement
