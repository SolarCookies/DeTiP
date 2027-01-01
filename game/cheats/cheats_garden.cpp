// cheats, native only: Full Sized Garden, All Totems, Unlock the Ban Board, Skip the Romance Maze (cheats.h,
// cheats_garden.h, docs/native_cheats.md). Stage 1's src/modding/cheats/cheats_garden.cpp, at the same points of the
// game's logic.
//
// Full Sized Garden. The garden's plot grows with the player: level up scripts (pinatascriptCallback_Garden_SetWidth,
// which only ever grows it) call gardenMainUpdateGardenWidth, which sets the width, half width and area, the forest,
// the perimeter stones and the regions, recounts the ground and writes the width to the player's profile, where the
// next load takes it from. The largest width is the garden's gardenMaxWidth, the diggable surface's own. While on, the
// garden's frame makes that call with the largest width, as the top level does. It only grows: the game never shrinks
// a garden (what stands in the outer ring would be left outside the plot), so turned off the garden stays as large as
// it is, and the profile keeps it. Not in the tutorial's garden, which grows by its own script.
//
// All Totems. The totem pole's twelve heads (tags 860 to 867 and 799 to 802) are props stacked on the pole (the
// garden's totemPole, its heads in its avatarStack). Having one is a player stat (9137 to 9148), which
// gardenTotemPoleTryAddHeads reads to put the heads earned on the pole; earning one (the shop, a cocoon) is
// gardenTotemPoleTryAddHead with its setStat flag, which spawns the head and sets the stat. While on, the heads' stats
// read as had (supportPinataMsg_Send_QueryPlayerStatForPlayer asks cheatsPlayerStatAnswer), so the pole wears every
// head and the shops sell no totem piece, but no stat is written: the award the game makes for a head only the cheat
// put up is left out, and a real award for a head already up still sets its stat. The heads are props, saved with the
// garden. Turned off, the heads the player has not earned come off (the stack from the top down to the lowest of them,
// then the earned heads that stood above it put back), and so do those of a garden loaded while off that was saved
// with them.
//
// Unlock the Ban Board. The garden keeps three flags a species, tags 3 to 168 (gardenBouncerBoardWorkspace_s): whether
// it can be on the ban board at all (unlockable: usable, not a pest, not one only a requirement brings), whether it is
// on it (unlocked) and whether it is banned (allowed, which keeps the generator from bringing it). The first two are
// worked out again whenever the garden takes its board (gardenBudgetSetAvatar: on it once the player has the species'
// auto stat 6, 3 in just for fun), and only the bans are saved. While on, every species that can be on the board is,
// and the board's Ban action (ability 189) is on, as gardenBudgetUnlockSpecies does it, the bans left as they are.
// Turned off, the flags are worked out again the game's way, and the ban of any species the player has not put on the
// board themselves is lifted, as it would stay banned with no way to see it; so is such a ban in a garden loaded while
// off.
//
// Skip the Romance Maze. A romance's mate controller (entitySceneControlPinataMate) goes from its flirt to mode 13,
// then 14, the maze; the maze's result sends it to 8 when won (7 when lost), from where the pair go home, dance and lay
// the egg. In the just for fun game the game itself sends mode 14 straight on to 8; the cheat does the same everywhere.

#include "game/cheats/cheats_garden.h"

#include <cstdint>
#include <vector>

#include "game/avatar/avatar_types.h"
#include "game/cheats/cheats.h"
#include "game/cheats/cheats_groups.h"
#include "game/ds/ds_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_prop/entity_avatar_pinata_prop_types.h"
#include "game/garden/garden.h"
#include "game/garden/garden_types.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/scene/scene_obj.h"
#include "game/support/support_pinata/support_pinata_msg_ida.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"
#include "platform/platform_log.h"

namespace detip::native::cheats {

namespace {

using avatar::avatarInst_s;
using garden::gardenMain_s;

// All Totems.

// The heads' tags and the stats that say the player has them: tags 860 to 867 are stats 9137 to 9144, tags 799 to 802
// stats 9145 to 9148 (the table at 820E63B4).
constexpr int32_t kFirstHeadTag = 860;
constexpr int32_t kLastHeadTag = 867;
constexpr int32_t kFirstLateHeadTag = 799;
constexpr int32_t kLastLateHeadTag = 802;
constexpr uint32_t kFirstHeadStat = 9137;
constexpr uint32_t kFirstLateHeadStat = 9145;
constexpr uint32_t kLastHeadStat = 9148;

// The pole the cheat put every head on (null for none), whether a head went on a pole while it is off, and whether
// this file is asking the player for a head's real stat.
struct Totems {
  const avatarInst_s* pole = nullptr;
  bool headAttached = false;
  bool askingReal = false;
};

Totems& CurrentTotems() {
  static Totems totems;
  return totems;
}

bool IsHeadStat(uint32_t stat) {
  return stat >= kFirstHeadStat && stat <= kLastHeadStat;
}

bool IsHeadTag(int32_t tag) {
  return (tag >= kFirstHeadTag && tag <= kLastHeadTag) || (tag >= kFirstLateHeadTag && tag <= kLastLateHeadTag);
}

uint32_t StatOfHead(int32_t tag) {
  return tag >= kFirstHeadTag ? kFirstHeadStat + static_cast<uint32_t>(tag - kFirstHeadTag) : kFirstLateHeadStat + static_cast<uint32_t>(tag - kFirstLateHeadTag);
}

// Whether the player has earned the head, as the save says.
bool Earned(int32_t tag) {
  player::playerInst_s* const player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return false;
  }
  Totems& totems = CurrentTotems();
  totems.askingReal = true;
  const uint32_t has = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(StatOfHead(tag), player);
  totems.askingReal = false;
  return has != 0;
}

int32_t TagOf(const avatarInst_s* avatar) {
  return avatar->_pinata.tag;
}

// The heads on the garden's pole, bottom first.
std::vector<avatarInst_s*> Heads(const gardenMain_s* garden) {
  std::vector<avatarInst_s*> heads;
  const avatarInst_s* const pole = garden->totemPole;
  if (pole == nullptr) {
    return heads;
  }
  const ds::dsList2_s& stack = entity::PropOf(pole)->avatarStack;
  for (const uint8_t* entry = stack.base; entry < stack.top.get(); entry += sizeof(Ptr<avatarInst_s>)) {
    heads.push_back(reinterpret_cast<const Ptr<avatarInst_s>*>(entry)->get());
  }
  return heads;
}

// Every head the player has not earned taken off the pole and out of the garden. Each head stands on the one below it,
// so the stack comes off from the top down to the lowest unearned head, and the earned heads that stood above it go
// back up, without the game's line or award. How many came off for good.
int32_t TakeOffUnearnedHeads(gardenMain_s* garden) {
  const std::vector<avatarInst_s*> heads = Heads(garden);
  size_t lowest = 0;
  while (lowest < heads.size() && Earned(TagOf(heads[lowest]))) {
    ++lowest;
  }
  std::vector<int32_t> earnedAbove;
  for (size_t index = heads.size(); index > lowest; --index) {
    avatarInst_s* const head = heads[index - 1];
    const int32_t tag = TagOf(head);
    if (Earned(tag)) {
      earnedAbove.push_back(tag);
    }
    garden::gardenTotemPoleRemoveHead(garden, head);
    scene::sceneAvatarRemoveInstX(head);
  }
  for (auto tag = earnedAbove.rbegin(); tag != earnedAbove.rend(); ++tag) {
    garden::gardenTotemPoleTryAddHead(garden, *tag, nullptr, 0, 0);
  }
  return static_cast<int32_t>(heads.size() - lowest - earnedAbove.size());
}

void TickTotems(gardenMain_s* garden) {
  Totems& totems = CurrentTotems();
  const avatarInst_s* const pole = garden->totemPole;
  if (cheatsOn(Cheat::kAllTotems)) {
    if (pole != nullptr && totems.pole != pole) {
      garden::gardenTotemPoleTryAddHeads(garden);
      totems.pole = pole;
      platform::LogInfo("cheats: All Totems: the totem pole wears {} heads", entity::PropOf(pole)->avatarStack.listSize);
    }
    totems.headAttached = false;
    return;
  }
  if (totems.pole == nullptr && !totems.headAttached) {
    return;
  }
  const int32_t taken = TakeOffUnearnedHeads(garden);
  if (taken > 0) {
    platform::LogInfo("cheats: All Totems: {} heads the player has not earned taken off the totem pole", taken);
  }
  totems.pole = nullptr;
  totems.headAttached = false;
}

// Full Sized Garden.

void TickFullGarden(gardenMain_s* garden) {
  if (!cheatsOn(Cheat::kFullGarden) || player::playerGetWorkspace()->tutorialFlag != 0 || garden->perimeter.widthThresholds == nullptr) {
    return;
  }
  const int32_t width = garden->gardenWidth;
  const int32_t largest = garden->gardenMaxWidth;
  if (largest <= 0 || width >= largest) {
    return;
  }
  platform::LogInfo("cheats: Full Sized Garden: the garden grows from width {} to its largest, {}", width, largest);
  garden::gardenMainUpdateGardenWidth(garden, largest);
}

// Unlock the Ban Board.

// The board's Ban action, which gardenBudgetUnlockSpecies turns on.
constexpr uint32_t kAbilityBan = 189;

// The board the cheat put every species on (null for none), and the last board whose bans were looked at while off.
struct BanBoard {
  const avatarInst_s* applied = nullptr;
  const avatarInst_s* checked = nullptr;
};

BanBoard& CurrentBanBoard() {
  static BanBoard banBoard;
  return banBoard;
}

void TickBanBoard(gardenMain_s* garden) {
  avatarInst_s* const avatar = garden->bouncerBoard.board;
  if (avatar == nullptr) {
    return;
  }
  BanBoard& state = CurrentBanBoard();
  if (cheatsOn(Cheat::kBanBoard)) {
    garden::gardenSpeciesFlags_s& board = garden::gardenBouncerBoardFlags(&garden->bouncerBoard);
    int32_t putOn = 0;
    for (uint32_t species = 0; species < tags::SpeciesCount(); ++species) {
      if (board.unlockable[species] != 0 && board.unlocked[species] == 0) {
        board.unlocked[species] = 1;
        ++putOn;
      }
    }
    if (putOn > 0) {
      support::supportPinataMsg_Send_AbilityModify(avatar, kAbilityBan, 1u);
      platform::LogInfo("cheats: Unlock the Ban Board: {} species put on the ban board", putOn);
    }
    state.applied = avatar;
    state.checked = nullptr;
    return;
  }
  if (state.applied == avatar) {
    garden::gardenBudgetSetAvatar(garden, avatar);
    platform::LogInfo("cheats: Unlock the Ban Board: the ban board worked out again from the player's stats");
  } else if (state.checked == avatar) {
    return;
  }
  state.applied = nullptr;
  state.checked = avatar;
  const garden::gardenSpeciesFlags_s& board = garden::gardenBouncerBoardFlags(&garden->bouncerBoard);
  int32_t lifted = 0;
  for (uint32_t species = 0; species < tags::SpeciesCount(); ++species) {
    if (board.unlocked[species] == 0 && board.allowed[species] != 0) {
      garden::gardenBudgetSetSpeciesAllowed(garden, tags::SpeciesTag(species), 0u);
      ++lifted;
    }
  }
  if (lifted > 0) {
    platform::LogInfo("cheats: Unlock the Ban Board: {} bans of species not on the ban board lifted", lifted);
  }
}

// Skip the Romance Maze.

// The mate controller's modes: the maze, and the maze won.
constexpr uint32_t kMateModeMaze = 14;
constexpr uint32_t kMateModeMazeWon = 8;

}  // namespace

bool cheatsPlayerStatAnswer(uint32_t stat, uint32_t* answer) {
  if (!IsHeadStat(stat) || CurrentTotems().askingReal || !cheatsOn(Cheat::kAllTotems)) {
    return false;
  }
  *answer = 1;
  return true;
}

bool cheatsNoGardenLimits() {
  return cheatsOn(Cheat::kNoGardenLimits);
}

bool cheatsTotemPoleAwardsHead(int32_t tag) {
  return !cheatsOn(Cheat::kAllTotems) || Earned(tag);
}

void cheatsTotemPoleHeadAlreadyUp(int32_t tag, int32_t setStat) {
  if (setStat == 0 || !IsHeadTag(tag) || !cheatsOn(Cheat::kAllTotems) || player::playerInstGetCurrentPlayer() == nullptr || Earned(tag)) {
    return;
  }
  support::supportPinataMsg_Send_SetClearPlayerStat(StatOfHead(tag), 1u);
  platform::LogInfo("cheats: All Totems: head {} earned while already on the pole; its stat is set", tag);
}

void cheatsTotemPolePropAttached(const avatarInst_s* prop) {
  if (!cheatsOn(Cheat::kAllTotems) && IsHeadTag(TagOf(prop))) {
    CurrentTotems().headAttached = true;
  }
}

uint32_t cheatsRomanceMateMode(uint32_t mode) {
  if (mode != kMateModeMaze || !cheatsOn(Cheat::kSkipRomanceMaze)) {
    return mode;
  }
  platform::LogInfo("cheats: Skip the Romance Maze: the romance's maze counted as won");
  return kMateModeMazeWon;
}

void cheatsGardenGardenTick(garden::gardenMain_s* gardenMain) {
  if (gardenMain != garden::gardenMainGetGarden()) {
    return;
  }
  TickFullGarden(gardenMain);
  TickTotems(gardenMain);
  TickBanBoard(gardenMain);
}

}  // namespace detip::native::cheats
