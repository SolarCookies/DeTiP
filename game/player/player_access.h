#pragma once

// player, native: the reads and writes of the player's structures other native modules declared as accessors in their
// pending headers before the player went native (native only and unmarked, defined in player_access.cpp; each with the
// guest offset it stands for). They keep the signatures those headers give them, so the callers link; once the callers
// include the player's types they become plain field reads. Kept out of player.h, because a few of the callers'
// headers declare one of these names a second way (see player_access.cpp), which would clash where both are included.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/player/player_types.h"

namespace detip::native::player {

// The workspace (0x83DBED4C): the local player (+4), the tutorial or guest player (+24), the highest level (+28), score
// (+32) and credits (+36), the lowest credits (+40), the highest play time (+44), the tutorial flag (+48) and the just
// for fun flag (+52).
playerInst_s* playerMainGetPlayer();
playerInst_s* playerMainGetGuest();
uint32_t playerMainGetGuestGardenPlayed(uint32_t which);
playerInst_s* playerWorkspaceGetLocalPlayer();
playerInst_s* playerWorkspaceGetTutorialPlayer();
playerInst_s* playerWorkspaceGetGuest();
playerInst_s* playerWorkspaceGetStoryPlayer();
int32_t playerWorkspaceGetTutorial();
int32_t playerWorkspaceGetJustForFun();
int32_t playerWorkspaceGetLevel();
uint32_t playerInstGetHighestLevel();
uint32_t playerInstGetHighestScore();
uint32_t playerInstGetHighestCredits();
uint32_t playerInstGetLowestCredits();
float playerInstGetHighestTime();
void playerInstSetTutorialPlayer(playerInst_s* player);
void playerInstSetTutorialFlag(int32_t flag);
void playerInstSetJustForFunFlag(int32_t flag);

// The current player's history (+64 of the tutorial or local player).
playerHistory_s* playerInstGetCurrentHistory();

// A player's key (its first byte, also called its pad), credits (+4), points valid word (+8), pending points (+12),
// points (+16), level (+20, also read as its score and its gossip level), the clock's seconds (+36), the garden seconds
// (+40), the couch seconds (+44), the full garden online seconds (+52), the current session's seconds (+60), the awards
// (+7752 to +7756, and the manager at +7772) and the garden value (+7796).
uint8_t playerInstGetKey(const playerInst_s* player);
uint8_t playerInstGetPad(const playerInst_s* player);
uint32_t playerInstGetCredits(const playerInst_s* player);
uint32_t playerInstGetMoney(const playerInst_s* player);
uint32_t playerInstGetPointsBlock(const playerInst_s* player);
int32_t playerInstGetPointsSynced(const playerInst_s* player);
uint32_t* playerInstGetPendingPoints(playerInst_s* player);
uint32_t playerInstGetPoints(const playerInst_s* player);
uint32_t playerInstGetTotalPoints(const playerInst_s* player);
uint32_t playerInstGetLevel(const playerInst_s* player);
uint32_t playerInstGetScore(const playerInst_s* player);
uint32_t playerInstGetGossipLevel(const playerInst_s* player);
float playerInstGetDemoValue(const playerInst_s* player);
float playerInstGetLocalPlayTime(const playerInst_s* player);
float playerInstGetPlayTimeTicks(const playerInst_s* player);
float playerInstGetOnlinePlayTime(const playerInst_s* player);
float* playerInstGetGardenTime(playerInst_s* player);
const award::awardId_s* playerInstGetAwardsBase(const playerInst_s* player);
const award::awardId_s* playerInstGetAwardsTop(const playerInst_s* player);
award::awardManager_s* playerInstGetAwards(playerInst_s* player);
uint32_t playerInstGetGardenValue(const playerInst_s* player);
uint32_t playerInstGetSessionBoardValue(const playerInst_s* player);

// The words a garden sets while the player plays it (+32 updateTime and +7788 update), and the view given back after a
// cutscene (both set, the current session's seconds cleared).
int32_t* playerInstGetInGarden(playerInst_s* player);
int32_t* playerInstGetHasGarden(playerInst_s* player);
void playerInstGiveViewBack(playerInst_s* player);

// A player's size (7828 bytes on the guest), for the dummy player a load makes.
uint32_t playerInstGetSize();

// The profile's parts reached through a player (the profile at +7792): its random id (the first 8 bytes), the word at
// a guest offset of the profile (the four words at +8 to +20 and the save slot at +716), the save slot, the script
// stats' garden player stats (its +24, that one's +4), the lines heard as speech bubbles (its +28), the alerts (its
// +32), the most valuable pinata lists (its +48), a species' fixed wildcard word (from +52, a word per tag from 3; the
// mate game reads it as the romances of a species and the stats entered), the shop unlockables (its +724) and the
// challenge requirements (its +728).
const uint32_t* playerInstGetProfileId(const playerInst_s* player);
uint32_t* playerInstSettingsWord(playerInst_s* player, uint32_t offset);
int32_t* playerInstGetSaveSlot(playerInst_s* player);
Ptr<ds::dsBitArray_s>* playerInstGetGardenPlayerStats(playerInst_s* player);
const ds::dsList2_s* playerInstGetHeardGossip(const playerInst_s* player);
playerAlerts_s* playerInstGetAlerts(playerInst_s* player);
playerMVPInst_s* playerInstGetMVPStats(const playerInst_s* player);
uint32_t playerInstGetSpeciesRomances(const playerInst_s* player, int32_t tag);
uint32_t playerInstGetMVPEntered(const playerInst_s* player, uint32_t stat);
ui::uiGameShopUnlockablesManagerInst_s* playerInstGetUnlockables(playerInst_s* player);
challenge::challengeRequirementInst_s* playerInstGetChallengeReqs(playerInst_s* player);
void* playerInstGetProfileUi(const playerInst_s* player);

// A profile's label (+36), garden width (+720) and shop unlockables (+724).
support::supportPinataLabelRawData_s* profileInstGetLabel(profileInst_s* profile);
int32_t* profileInstGetGardenWidth(profileInst_s* profile);
ui::uiGameShopUnlockablesManagerInst_s* profileInstGetUnlockablesManager(const profileInst_s* profile);

// The award being shown: Me_280.pendingAward (0x83DBECC0, 136 bytes), and that record when its first word (set while
// an award's script runs) is set, null otherwise.
void* playerAwardsGetPendingAwardRecord();
const void* playerAwardsGetPendingAward();

}  // namespace detip::native::player
