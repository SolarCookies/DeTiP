// player_level, native: a player's level from their points (stage 1 game/player/player_level.cpp): the points table,
// then a fixed number of points per level past level 190, and its category. A level change is sent to the session and
// shown on the gamer tags.

#include "core/native.h"

#include <algorithm>
#include "core/native_alloc.h"
#include "game/player/player.h"
#include "game/player/player_pending.h"
#include "game/player/player_support.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_live/ui_xui_ingame_live_coop/ui_xui_ingame_live_coop_hud_types.h"

namespace detip::native::player {

namespace {

constexpr int32_t kMaxLevel = 9999;
constexpr uint32_t kTopCategory = 9;
constexpr uint32_t kPointsPerStep = 12;
constexpr uint32_t kStepsPerLevelScale = 13;
constexpr uint32_t kMsgPlayerLevel = 318;

const std::vector<playerLevelRow_s>& PointsTable() {
  return (*playerLevelGetPointsTable())->levels;
}

// The category of a level: the table's, or the top one past it.
uint32_t CategoryOf(int32_t level) {
  return level >= kPlayerTableLevels ? kTopCategory : PointsTable()[level].category;
}

// 12 / the experience bar's wedges per level, an unsigned division. A zero divisor traps in the original; stage 1
// divides to 0 first, as the generated code does, and so does this.
uint32_t StepsPerLevel() {
  const uint32_t wedges = ui::uiGameGetExperienceBarWedgesPerLevel();
  return wedges != 0 ? kPointsPerStep / wedges : 0u;
}

}  // namespace

// The level points table (Me_282.pointsTable, 0x83DBED48).
Ptr<const playerLevelTable_s>* playerLevelGetPointsTable() {
  static Ptr<const playerLevelTable_s>* const table = New<Ptr<const playerLevelTable_s>>();
  return table;
}

// playerLevelReset(player): the level from the player's points (9999 for the just for fun player), capped at 9999,
// with its category; the highest level of the players goes up to it. Answers the level before the cap.
int32_t playerLevelReset(playerInst_s* player) {
  const bool justForFun = IsJustForFunPlayer(player);
  const int32_t level = justForFun ? kMaxLevel : static_cast<int32_t>(playerLevelGetFromPoints(player->points));
  player->level = static_cast<uint32_t>(level);
  if (level > kMaxLevel) {
    player->level = kMaxLevel;
  }
  uint32_t current = player->level;
  player->category = CategoryOf(static_cast<int32_t>(current));
  if (justForFun) {
    current = kMaxLevel;
  }
  playerInstWorkspace_s* workspace = playerGetWorkspace();
  workspace->highestLevel = std::max(workspace->highestLevel, current);
  return level;
}
DETIP_NATIVE(sub_8252E5C0, playerLevelReset);

// playerLevelGetFromPoints(points): the level points reach, at least 1.
uint32_t playerLevelGetFromPoints(uint32_t points) {
  const std::vector<playerLevelRow_s>& table = PointsTable();
  int32_t level = 1;
  for (size_t row = 1; row < table.size() && table[row].points <= points; ++row) {
    ++level;
    if (level > kPlayerTableLevels) {
      break;
    }
  }
  const int32_t reached = level - 1;
  if (reached < 1) {
    return 1;
  }
  if (reached < kPlayerTableLevels) {
    return static_cast<uint32_t>(reached);
  }
  const uint32_t beyond = points - table[kPlayerTableLevels].points;
  const uint32_t perLevel = StepsPerLevel() * kStepsPerLevelScale;
  return (perLevel != 0 ? beyond / perLevel : 0u) + kPlayerTableLevels;
}
DETIP_NATIVE(sub_8252E6A0, playerLevelGetFromPoints);

// playerLevelSetFromPoints(player, points): the player's level set from points (9999 for the just for fun player).
void playerLevelSetFromPoints(playerInst_s* player, uint32_t points) {
  const uint32_t level = IsJustForFunPlayer(player) ? static_cast<uint32_t>(kMaxLevel) : playerLevelGetFromPoints(points);
  playerLevelSet(player, static_cast<int32_t>(level));
}
DETIP_NATIVE(sub_8252E720, playerLevelSetFromPoints);

// playerLevelSet(player, level): the level (capped at 9999) and its category; a change is sent to the session for the
// local player, or shown on a remote player's gamer tags, and raises the highest level. The just for fun player's level
// never changes. The category comes from the level asked for, before the cap. (The original's third argument is not
// read.)
void playerLevelSet(playerInst_s* player, int32_t level) {
  if (IsJustForFunPlayer(player)) {
    return;
  }
  const uint32_t old = player->level;
  player->level = static_cast<uint32_t>(level);
  if (level > kMaxLevel) {
    player->level = kMaxLevel;
  }
  const uint32_t current = player->level;
  player->category = CategoryOf(level);
  if (current == old) {
    return;
  }
  if (playerInstIsLocal(player) != 0) {
    const int8_t key = static_cast<int8_t>(player->key);
    playerMsgRecord_s message{};
    message.key = static_cast<uint8_t>(key);
    StoreWordBigEndian(message.value, IsJustForFunPlayer(player) ? static_cast<uint32_t>(kMaxLevel) : current);
    if (key > -1) {
      live::liveSessionGroupSendMessage(live::liveSessionsGetGroupZero(), kSendToAll, 0xFFFFFFFFu, 1u, kMsgPlayerLevel, kMsgChannel, &message, nullptr, 0u, 0u);
    }
  } else {
    int32_t index = static_cast<int32_t>(ui::uiGamePadHudGetCount()) - 1;
    index = std::max(index, 0);
    // The pad huds are co-op huds; each of its gamer tags showing this player has its rank redrawn.
    ui::uiCoOpHud_s* hud = reinterpret_cast<ui::uiCoOpHud_s*>(ui::uiGamePadHudGet(static_cast<uint32_t>(index)));
    if (hud != nullptr) {
      const int8_t key = static_cast<int8_t>(player->key);
      for (const Ptr<ui::uiXuiGamerTag_s>& tag : hud->tags) {
        if (tag->user == key) {
          ui::XuiClassPinataGamerTag__SetRank(tag.get());
        }
      }
    }
  }
  const uint32_t highest = IsJustForFunPlayer(player) ? static_cast<uint32_t>(kMaxLevel) : player->level;
  playerInstWorkspace_s* workspace = playerGetWorkspace();
  workspace->highestLevel = std::max(workspace->highestLevel, highest);
}
DETIP_NATIVE(sub_8252E798, playerLevelSet);

// playerLevelGetPointsForLevel(level): the points that reach level; -1 below level 1.
uint32_t playerLevelGetPointsForLevel(int32_t level) {
  if (level >= 1 && level < kPlayerTableLevels) {
    return PointsTable()[level].points;
  }
  if (static_cast<uint32_t>(level) < static_cast<uint32_t>(kPlayerTableLevels)) {
    return 0xFFFFFFFFu;
  }
  return StepsPerLevel() * static_cast<uint32_t>(level - kPlayerTableLevels) * kStepsPerLevelScale + PointsTable()[kPlayerTableLevels].points;
}
DETIP_NATIVE(sub_8252E958, playerLevelGetPointsForLevel);

}  // namespace detip::native::player
