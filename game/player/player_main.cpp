// player_main, native: the players of the game (stage 1 game/player/player_main.cpp): up to four, the local one and the
// tutorial player, and the records the workspace keeps over them (highest level, score, credits and play time). Also
// playerInstGetFromKey, which stage 1 keeps with the live session's object sync (game/live/live_session/
// live_session_objsync.cpp) but which only reads the players.

#include <algorithm>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/award/award.h"
#include "game/ds/ds_list.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/player/player.h"
#include "game/player/player_pending.h"
#include "game/player/player_support.h"

namespace detip::native::player {

namespace {

// The player params asset's tag (0x8213BD44); its record is playerParams_s (player_types.h).
constexpr char kPlayerParamsLabel[] = "playerparams";

constexpr uint32_t kMaxLevel = kJustForFunLevel;
constexpr float kPresenceStart = 10.0f;  // 0x8210A9F4

// A dsList_s emptied in place.
void EmptyList(ds::dsList_s* list) {
  list->listSize = 0;
  list->top = list->base.get();
}

// The player params asset opened (it stays open).
const playerParams_s* OpenParams() {
  uint8_t aid[8] = {};
  game::gameAssetRefGetAid(kPlayerParamsLabel, aid);
  return static_cast<const playerParams_s*>(asset::assetManOpen_821D1CD0(aid));
}

}  // namespace

// The players (0x83DBED4C).
playerInstWorkspace_s* playerGetWorkspace() {
  static playerInstWorkspace_s* const workspace = New<playerInstWorkspace_s>();
  return workspace;
}

// playerInstReset(player, awardsEnabled) (name proposed; IDA calls it playerMainGetLocalPlayer, which it is not): a
// player back to a new game: no awards, history, tools or points, level 1, a fresh profile id, no coins, the per game
// data cleared and the activities reset.
void playerInstReset_8252C200(playerInst_s* player, uint32_t awardsEnabled) {
  ds::dsList2_s& gained = player->awardsGained;
  gained.listSize = 0;
  gained.top = gained.base.get();
  if (player->awMan) {
    award::awardManagerReset(player->awMan);
  }
  EmptyList(player->history->events);
  playerToolReset(player);
  player->points = 0;
  player->pointsValid = 1;
  player->pendingPoints = 0;
  playerLevelReset(player);
  playerInstWorkspace_s* workspace = playerGetWorkspace();
  if (player->pointsValid != 0 && player->points > workspace->highestScore) {
    workspace->highestScore = player->points;
  }
  profileInst_s* profile = player->profile;
  playerProfileWipe(profile, 1u);
  xnet::XNetRandom(profile->id, sizeof(profile->id));
  playerAwardsCreateAwards(player, static_cast<int32_t>(awardsEnabled));
  pinatascript::pinatascriptPlayerActivityInst_s* activity = player->activity;
  player->unknown_1E68 = 0;
  const uint32_t first = 1;
  activity->current = 1;
  EmptyList(activity->activities);
  ds::dsListInsertAndSetBlock(&activity->activities, &first);
  player->flags = 0;
  game::gameDigitalObjectsClearList();
  const bool hadCredits = player->credits != 0;
  if (!(workspace->justForFunFlag != 0 && workspace->tutorialPlayer.get() == player)) {
    player->credits = 0;
    if (hadCredits) {
      playerMainUpdateHighestAndLowestCredits(player);
    }
  }
  gl::glMemClear1(&player->vision, 0, sizeof(player->vision));
  player->presenceMode = 0;
  player->presenceValue = 0xFFFFFFFFu;
  player->presenceTimer = kPresenceStart;
  playerInstUpdatePresence(player);
}
DETIP_NATIVE(sub_8252C200, playerInstReset_8252C200);

// playerMainInit(): once: the level titles and points tables opened (the params asset they come from stays open each
// time), the award points opened (the params closed once after it), no award script running and no players.
void playerMainInit() {
  playerInstWorkspace_s* workspace = playerGetWorkspace();
  if (workspace->initialised != 0) {
    return;
  }
  workspace->initialised = 1;
  Ptr<const loc::locText_s>* levelTitles = playerTitleGetLevelTitles();
  if (!*levelTitles) {
    *levelTitles = static_cast<const loc::locText_s*>(asset::assetManOpen(OpenParams()->levelTitles.c_str()));
  }
  Ptr<const playerLevelTable_s>* pointsTable = playerLevelGetPointsTable();
  if (!*pointsTable) {
    *pointsTable = static_cast<const playerLevelTable_s*>(asset::assetManOpen(OpenParams()->levelPoints.c_str()));
  }
  playerAwardsWorkspace_s* awards = playerAwardsGetWorkspace();
  const playerParams_s* params = OpenParams();
  awards->awardInfoData = static_cast<const playerAwardPoints_s*>(asset::assetManOpen(params->awardPoints.c_str()));
  asset::assetManCloseUnitX(asset::meFindUnitByData(params));
  gl::glMemClear1(&awards->pendingAward, 0, sizeof(awards->pendingAward));
  workspace->localPlayer = nullptr;
  workspace->justForFunFlag = 0;
  workspace->tutorialPlayer = nullptr;
  workspace->tutorialFlag = 0;
  for (Ptr<playerInst_s>& slot : workspace->players) {
    slot = nullptr;
  }
  playerMainReassessHighScores();
}
DETIP_NATIVE(sub_8252E9C0, playerMainInit);

// playerMainTickAllPlayers(garden): the tutorial player, or in a live session every player once, or the local player:
// their garden value worked out, then their tick.
void playerMainTickAllPlayers(garden::gardenMain_s* garden) {
  const playerInstWorkspace_s* workspace = playerGetWorkspace();
  playerInst_s* player = workspace->tutorialPlayer;
  const bool tutorialRuns = (workspace->tutorialFlag != 0 || workspace->justForFunFlag != 0) && player != nullptr;
  if (!tutorialRuns) {
    if (live::liveSessionInstIsActive(0u) != 0) {
      playerInst_s* previous = nullptr;
      for (int32_t key = 0; key < kPlayerKeys; ++key) {
        playerInst_s* current = playerInstGetFromKey(static_cast<uint32_t>(key));
        if (current != nullptr && previous != current) {
          playerInstCalculateGardenValue(current);
          playerTick(current, garden);
        }
        previous = current;
      }
      return;
    }
    player = workspace->localPlayer;
    if (player == nullptr) {
      return;
    }
  }
  playerInstCalculateGardenValue(player);
  playerTick(player, garden);
}
DETIP_NATIVE(sub_8252EAD0, playerMainTickAllPlayers);

// playerMainNew(key, isLocal): a new player in the first free slot (the local one when asked); the records reassessed.
playerInst_s* playerMainNew(uint8_t key, uint32_t isLocal) {
  playerInst_s* player = playerInstAlloc(key, 0u);
  playerInstWorkspace_s* workspace = playerGetWorkspace();
  if (isLocal != 0) {
    workspace->localPlayer = player;
  }
  for (Ptr<playerInst_s>& slot : workspace->players) {
    if (!slot) {
      slot = player;
      break;
    }
  }
  playerMainReassessHighScores();
  return player;
}
DETIP_NATIVE(sub_8252EBA8, playerMainNew);

// playerMainDelete(player): the player out of its slot (and no longer the local one) and freed; the tutorial player is
// never deleted here.
void playerMainDelete(playerInst_s* player) {
  playerInstWorkspace_s* workspace = playerGetWorkspace();
  if (player == nullptr || player == workspace->tutorialPlayer.get()) {
    return;
  }
  for (Ptr<playerInst_s>& slot : workspace->players) {
    if (slot && slot.get() == player) {
      if (slot.get() == workspace->localPlayer.get()) {
        workspace->localPlayer = nullptr;
      }
      slot = nullptr;
    }
  }
  playerMainReassessHighScores();
  playerInstFree(player);
}
DETIP_NATIVE(sub_8252EC38, playerMainDelete);

// playerMainGetHost(): the player who hosts: this machine's own player unless it is a client of a running session of
// group 0; a client answers the tutorial player or the first player whose key is 0 or less (none: null).
playerInst_s* playerMainGetHost() {
  const live::liveSessionInst_s* session = live::liveSessionsGetGroupZero();
  if (session == nullptr || live::liveSessionInstGetState(session) == 0 || live::liveSessionInstGetIsHost(session) != 0) {
    return playerInstGetCurrentPlayer();
  }
  const playerInstWorkspace_s* workspace = playerGetWorkspace();
  if ((workspace->tutorialFlag != 0 || workspace->justForFunFlag != 0) && workspace->tutorialPlayer) {
    return workspace->tutorialPlayer;
  }
  for (const Ptr<playerInst_s>& slot : workspace->players) {
    if (slot && static_cast<int8_t>(slot->key) <= 0) {
      return slot;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_8252ECD0, playerMainGetHost);

// playerMainReassessHighScores(): the records worked out again: from the tutorial player alone while the tutorial or
// the just for fun mode runs (9999 as the just for fun level), else from every player with permissions; then each
// player's credit records.
void playerMainReassessHighScores() {
  playerInstWorkspace_s* workspace = playerGetWorkspace();
  workspace->highestTime = 0.0f;
  workspace->highestLevel = 0;
  workspace->highestScore = 0;
  workspace->highestCredits = 0;
  workspace->lowestCredits = 0xFFFFFFFFu;
  playerInst_s* tutorial = workspace->tutorialPlayer;
  if ((workspace->tutorialFlag != 0 || workspace->justForFunFlag != 0) && tutorial != nullptr) {
    if (workspace->justForFunFlag != 0) {
      workspace->highestLevel = kMaxLevel;
    } else if (tutorial->level != 0) {
      workspace->highestLevel = tutorial->level;
    }
    if (tutorial->pointsValid != 0 && tutorial->points != 0) {
      workspace->highestScore = tutorial->points;
    }
    const float time = tutorial->time.playedRealSecs;
    if (time > 0.0f) {
      workspace->highestTime = time;
    }
    playerMainUpdateHighestAndLowestCredits(tutorial);
    return;
  }
  for (uint32_t slot = 0; slot < kPlayerKeys; ++slot) {
    const playerInst_s* player = workspace->players[slot];
    if (player == nullptr) {
      continue;
    }
    if (player->permissions != 0) {
      const uint32_t level = (workspace->justForFunFlag != 0 && workspace->tutorialPlayer.get() == player) ? kMaxLevel : player->level;
      workspace->highestLevel = std::max(workspace->highestLevel, level);
      if (player->pointsValid != 0 && player->points > workspace->highestScore) {
        workspace->highestScore = player->points;
      }
    }
    const float time = player->time.playedRealSecs;
    workspace->highestTime = std::max(workspace->highestTime, time);
    playerMainUpdateHighestAndLowestCredits(player);
  }
}
DETIP_NATIVE(sub_8252EE00, playerMainReassessHighScores);

// playerMainUpdateHighestAndLowestCredits(player): the workspace's highest and lowest credits widened by the player's
// credits; the just for fun mode's tutorial player counts as 999999999.
void playerMainUpdateHighestAndLowestCredits(const playerInst_s* player) {
  playerInstWorkspace_s* workspace = playerGetWorkspace();
  uint32_t credits = player->credits;
  if (workspace->justForFunFlag != 0 && workspace->tutorialPlayer.get() == player) {
    credits = kJustForFunCredits;
  }
  workspace->highestCredits = std::max(workspace->highestCredits, credits);
  workspace->lowestCredits = std::min(workspace->lowestCredits, credits);
}
DETIP_NATIVE(rex_player_playerMainUpdateHighestAndLowestCredits_8252EDA0, playerMainUpdateHighestAndLowestCredits);

// playerInstGetFromKey(key) (name proposed): the player of a session key: the tutorial player while the tutorial or the
// just for fun mode runs and its key matches; for -1 the active player; else the player of that key among the four,
// null for none. Stage 1 keeps it in game/live/live_session/live_session_objsync.cpp.
playerInst_s* playerInstGetFromKey(uint32_t key) {
  const playerInstWorkspace_s* workspace = playerGetWorkspace();
  playerInst_s* tutorial = workspace->tutorialPlayer;
  const bool tutorialRuns = workspace->tutorialFlag != 0 || workspace->justForFunFlag != 0;
  const int32_t wanted = static_cast<int8_t>(key);
  if (tutorialRuns && tutorial != nullptr && static_cast<int8_t>(tutorial->key) == wanted) {
    return tutorial;
  }
  if (wanted == -1) {
    if (tutorialRuns && tutorial != nullptr) {
      return tutorial;
    }
    return workspace->localPlayer;
  }
  for (const Ptr<playerInst_s>& slot : workspace->players) {
    if (slot && static_cast<int8_t>(slot->key) == wanted) {
      return slot;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_8223C0F8, playerInstGetFromKey);

}  // namespace detip::native::player
