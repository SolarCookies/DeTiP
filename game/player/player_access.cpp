// player_access, native: the player's structures as other native modules read and write them (native only and
// unmarked: the original reads these fields inline), and the player's statics that are not a file's own.
//
// Not defined here, as they are not the player's fields or read the wrong structure (see the report of the player
// conversion): profileInstGetLeaderboardRows (the profile's mvp lists, which
// support_pinata_label_pending.h lays out with another size in 64 bit mode), and the uint32_t forms of
// playerWorkspaceGetTutorial and playerWorkspaceGetJustForFun (entity_strategy_pending_id03.h; the int32_t forms are
// defined).

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/player/player.h"
#include "game/player/player_access.h"
#include "game/player/player_pending.h"
#include "game/tags/tags.h"

namespace detip::native::player {

namespace {

// The player module's bytes and words other modules write in place.
struct playerStatics_s {
  uint8_t promptPlayerKey;      // 0x83DBECB4
  uint8_t playerPinataVariant;  // 0x83DBECB5 g_player_pinata_variant
  uint32_t helpersTalking;      // 0x83DBEDA8
};

playerStatics_s* Statics() {
  static playerStatics_s* const statics = New<playerStatics_s>();
  return statics;
}

// The tutorial or guest player while the tutorial or the just for fun mode runs and there is one, else the local
// player.
playerInst_s* ActivePlayer() {
  const playerInstWorkspace_s* workspace = playerGetWorkspace();
  if ((workspace->tutorialFlag != 0 || workspace->justForFunFlag != 0) && workspace->tutorialPlayer) {
    return workspace->tutorialPlayer;
  }
  return workspace->localPlayer;
}

}  // namespace

uint8_t* playerGetPromptPlayerKey() {
  return &Statics()->promptPlayerKey;
}

uint8_t* playerGetPlayerPinataVariant() {
  return &Statics()->playerPinataVariant;
}

uint32_t* playerGetHelpersTalkingFlags() {
  return &Statics()->helpersTalking;
}

// ---------------------------------------------------------------------------------------------------------------------
// The workspace
// ---------------------------------------------------------------------------------------------------------------------

playerInst_s* playerInstGetCurrentPlayer() {
  return ActivePlayer();
}

playerInst_s* playerInstGetLocalPlayer() {
  return playerGetWorkspace()->localPlayer;
}

playerInst_s* playerInstGetTutorialPlayer() {
  return playerGetWorkspace()->tutorialPlayer;
}

int32_t playerInstGetTutorialFlag() {
  return static_cast<int32_t>(playerGetWorkspace()->tutorialFlag);
}

int32_t playerInstGetJustForFunFlag() {
  return static_cast<int32_t>(playerGetWorkspace()->justForFunFlag);
}

playerInst_s* playerMainGetPlayer() {
  return playerGetWorkspace()->localPlayer;
}

playerInst_s* playerMainGetGuest() {
  return playerGetWorkspace()->tutorialPlayer;
}

uint32_t playerMainGetGuestGardenPlayed(uint32_t which) {
  const playerInstWorkspace_s* workspace = playerGetWorkspace();
  return which == 0 ? workspace->tutorialFlag : workspace->justForFunFlag;
}

playerInst_s* playerWorkspaceGetLocalPlayer() {
  return playerGetWorkspace()->localPlayer;
}

playerInst_s* playerWorkspaceGetTutorialPlayer() {
  return playerGetWorkspace()->tutorialPlayer;
}

playerInst_s* playerWorkspaceGetGuest() {
  return playerGetWorkspace()->tutorialPlayer;
}

playerInst_s* playerWorkspaceGetStoryPlayer() {
  return ActivePlayer();
}

int32_t playerWorkspaceGetTutorial() {
  return static_cast<int32_t>(playerGetWorkspace()->tutorialFlag);
}

int32_t playerWorkspaceGetJustForFun() {
  return static_cast<int32_t>(playerGetWorkspace()->justForFunFlag);
}

int32_t playerWorkspaceGetLevel() {
  return static_cast<int32_t>(playerGetWorkspace()->highestLevel);
}

uint32_t playerInstGetHighestLevel() {
  return playerGetWorkspace()->highestLevel;
}

uint32_t playerInstGetHighestScore() {
  return playerGetWorkspace()->highestScore;
}

uint32_t playerInstGetHighestCredits() {
  return playerGetWorkspace()->highestCredits;
}

uint32_t playerInstGetLowestCredits() {
  return playerGetWorkspace()->lowestCredits;
}

float playerInstGetHighestTime() {
  return playerGetWorkspace()->highestTime;
}

void playerInstSetTutorialPlayer(playerInst_s* player) {
  playerGetWorkspace()->tutorialPlayer = player;
}

void playerInstSetTutorialFlag(int32_t flag) {
  playerGetWorkspace()->tutorialFlag = static_cast<uint32_t>(flag);
}

void playerInstSetJustForFunFlag(int32_t flag) {
  playerGetWorkspace()->justForFunFlag = static_cast<uint32_t>(flag);
}

// Retail quirk: with no player the original reads the history from guest address 64; natively there is none.
playerHistory_s* playerInstGetCurrentHistory() {
  const playerInst_s* player = ActivePlayer();
  return player != nullptr ? player->history.get() : nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------
// A player's fields
// ---------------------------------------------------------------------------------------------------------------------

int32_t playerInstGetStage(const playerInst_s* player) {
  return static_cast<int32_t>(player->permissions);
}

playerHistory_s* playerInstGetHistory(const playerInst_s* player) {
  return player->history;
}

profileInst_s* playerInstGetProfile(const playerInst_s* player) {
  return player->profile;
}

uint8_t playerInstGetKey(const playerInst_s* player) {
  return player->key;
}

uint8_t playerInstGetPad(const playerInst_s* player) {
  return player->key;
}

uint32_t playerInstGetCredits(const playerInst_s* player) {
  return player->credits;
}

uint32_t playerInstGetMoney(const playerInst_s* player) {
  return player->credits;
}

uint32_t playerInstGetPointsBlock(const playerInst_s* player) {
  return player->pointsValid;
}

int32_t playerInstGetPointsSynced(const playerInst_s* player) {
  return static_cast<int32_t>(player->pointsValid);
}

uint32_t* playerInstGetPendingPoints(playerInst_s* player) {
  return &player->pendingPoints;
}

uint32_t playerInstGetPoints(const playerInst_s* player) {
  return player->points;
}

uint32_t playerInstGetTotalPoints(const playerInst_s* player) {
  return player->points;
}

uint32_t playerInstGetLevel(const playerInst_s* player) {
  return player->level;
}

uint32_t playerInstGetScore(const playerInst_s* player) {
  return player->level;
}

uint32_t playerInstGetGossipLevel(const playerInst_s* player) {
  return player->level;
}

float playerInstGetDemoValue(const playerInst_s* player) {
  return player->time.playedPinataSecs;
}

float playerInstGetLocalPlayTime(const playerInst_s* player) {
  return player->time.playedRealSecs;
}

float playerInstGetPlayTimeTicks(const playerInst_s* player) {
  return player->time.playedRealSecsCouchSocial;
}

float playerInstGetOnlinePlayTime(const playerInst_s* player) {
  return player->time.playedRealSecsOnlineFullGarden;
}

float* playerInstGetGardenTime(playerInst_s* player) {
  return &player->time.playedRealSecsCurrentSessionOnline;
}

const award::awardId_s* playerInstGetAwardsBase(const playerInst_s* player) {
  return reinterpret_cast<const award::awardId_s*>(player->awardsGained.base.get());
}

const award::awardId_s* playerInstGetAwardsTop(const playerInst_s* player) {
  return reinterpret_cast<const award::awardId_s*>(player->awardsGained.top.get());
}

award::awardManager_s* playerInstGetAwards(playerInst_s* player) {
  return player->awMan;
}

uint32_t playerInstGetGardenValue(const playerInst_s* player) {
  return player->gardenValue;
}

uint32_t playerInstGetSessionBoardValue(const playerInst_s* player) {
  return player->gardenValue;
}

int32_t* playerInstGetInGarden(playerInst_s* player) {
  return reinterpret_cast<int32_t*>(&player->updateTime);
}

int32_t* playerInstGetHasGarden(playerInst_s* player) {
  return reinterpret_cast<int32_t*>(&player->update);
}

void playerInstGiveViewBack(playerInst_s* player) {
  player->updateTime = 1;
  player->update = 1;
  player->time.playedRealSecsCurrentSessionOnline = 0.0f;
}

uint32_t playerInstGetSize() {
  return sizeof(playerInst_s);
}

// ---------------------------------------------------------------------------------------------------------------------
// The profile
// ---------------------------------------------------------------------------------------------------------------------

const uint32_t* playerInstGetProfileId(const playerInst_s* player) {
  return reinterpret_cast<const uint32_t*>(player->profile->id);
}

// The word at a guest offset of the profile, for the offsets the dummy player copies: the four words at +8 to +20, the
// save slot (+716) and the garden width (+720). Any other offset has no native field and stops the program.
uint32_t* playerInstSettingsWord(playerInst_s* player, uint32_t offset) {
  profileInst_s* profile = player->profile;
  switch (offset) {
    case 8:
      return &profile->unknown_08;
    case 12:
      return &profile->unknown_0C;
    case 16:
      return &profile->unknown_10;
    case 20:
      return &profile->unknown_14;
    case 716:
      return reinterpret_cast<uint32_t*>(&profile->saveSlot);
    case 720:
      return reinterpret_cast<uint32_t*>(&profile->gardenWidth);
    default:
      __builtin_trap();
  }
}

int32_t* playerInstGetSaveSlot(playerInst_s* player) {
  return &player->profile->saveSlot;
}

Ptr<ds::dsBitArray_s>* playerInstGetGardenPlayerStats(playerInst_s* player) {
  return &player->profile->stats->arrays[1];
}

const ds::dsList2_s* playerInstGetHeardGossip(const playerInst_s* player) {
  return &player->profile->conversations->speechbubbleItems;
}

playerAlerts_s* playerInstGetAlerts(playerInst_s* player) {
  return player->profile->alerts;
}

playerMVPInst_s* playerInstGetMVPStats(const playerInst_s* player) {
  return player->profile->mvp;
}

// The wildcard word of a tag (from tag 3), as the mate game reads it. The flags end with the game's tags, so a mod's
// species has its own answer.
uint32_t playerInstGetSpeciesRomances(const playerInst_s* player, int32_t tag) {
  if (tag >= tags::kFirstModTag) {
    return playerWildcardFixedForModTag(tag);
  }
  return player->profile->wildcards.flags[static_cast<uint32_t>(tag - 3)];
}

uint32_t playerInstGetMVPEntered(const playerInst_s* player, uint32_t stat) {
  if (stat >= static_cast<uint32_t>(tags::kFirstModTag)) {
    return playerWildcardFixedForModTag(static_cast<int32_t>(stat));
  }
  return player->profile->wildcards.flags[stat - 3];
}

ui::uiGameShopUnlockablesManagerInst_s* playerInstGetUnlockables(playerInst_s* player) {
  return player->profile->unlockables;
}

challenge::challengeRequirementInst_s* playerInstGetChallengeReqs(playerInst_s* player) {
  return player->profile->challengeReqs;
}

void* playerInstGetProfileUi(const playerInst_s* player) {
  return player->profile->challengeReqs;
}

support::supportPinataLabelRawData_s* profileInstGetLabel(profileInst_s* profile) {
  return &profile->label;
}

int32_t* profileInstGetGardenWidth(profileInst_s* profile) {
  return &profile->gardenWidth;
}

ui::uiGameShopUnlockablesManagerInst_s* profileInstGetUnlockablesManager(const profileInst_s* profile) {
  return profile->unlockables;
}

// ---------------------------------------------------------------------------------------------------------------------
// The award script state
// ---------------------------------------------------------------------------------------------------------------------

void* playerAwardsGetPendingAwardRecord() {
  return &playerAwardsGetWorkspace()->pendingAward;
}

const void* playerAwardsGetPendingAward() {
  const playerAwardScript_s* script = &playerAwardsGetWorkspace()->pendingAward;
  return script->running != 0 ? script : nullptr;
}

}  // namespace detip::native::player
