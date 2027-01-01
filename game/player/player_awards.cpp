// player_awards, native: the awards a player has been given (stage 1 game/player/player_awards.cpp): remembering them
// (the player's gained award ids, keyed by their stats aid), taking the accepted ones off the award manager's queue, the
// points for each played hour and day, the award scripts, and testing the queued awards.

#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/app/app_scene.h"
#include "game/asset/asset.h"
#include "game/award/award.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/player/player.h"
#include "game/player/player_pending.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_game.h"
#include "ml/ml_fpu.h"

namespace detip::native::player {

namespace {

// The can do counter the borders hold (+20 of a set): the played time points wait while the set in use holds one.
constexpr uint32_t kCanDoBorder = 20;

constexpr int32_t kSecondsPerHour = 3600;
constexpr int32_t kSecondsPerDay = 86400;
constexpr uint32_t kGameEventDay = 10;              // supportPinataMsg_Send_GameEvent: a played day
constexpr uint32_t kGameEventMasterBreeder = 7;
constexpr uint32_t kStatMasterBreeder = 6;          // the auto player stat a master breeder award raises
constexpr uint32_t kCharacterTable = 383;           // the master breeder character line
constexpr uint32_t kCharacterLineMasterBreeder = 72;
constexpr uint32_t kNone = 0xFFFFFFFFu;

// The formats and names of the award assets.
constexpr char kFormatAwardAsset[] = "%s%s";                                  // 0x82111144
constexpr char kFormatJoined[] = "%s_%s";                                     // 0x8212AEC0
constexpr char kScriptPrefix[] = "aid_scriptpinata_pinata";                   // 0x8213BD70
constexpr char kMasterBreederMarker[] = "masterbreeder";                      // 0x8213BD54
constexpr char kFormatShortName[] = "Animal_%s";                              // 0x8213BD64
constexpr uint32_t kStaticBufferSize = 2048;                                  // glStringGetStaticBuffer's 0x83E9ECB0
constexpr uint32_t kAidTextSize = 128;

// Whether two award ids name the same award: their stats aids, the 64 bit key the original compares.
bool SameAward(const award::awardId_s* a, const award::awardId_s* b) {
  return std::memcmp(a->aid, b->aid, sizeof(a->aid)) == 0;
}

// The award script state (Me_280.pendingAward).
playerAwardScript_s* AwardScript() {
  return &playerAwardsGetWorkspace()->pendingAward;
}

// The award of the manager's queue with the award's key, null for none.
award::awardInst_s* FindQueued(award::awardManager_s* manager, const award::awardId_s* award) {
  for (ds::dsLinkedListNode_s* node = manager->awardListSentinel.nextPtr; node != nullptr; node = node->nextPtr) {
    award::awardInst_s* queued = reinterpret_cast<award::awardInst_s*>(node);
    if (SameAward(&queued->id, award)) {
      return queued;
    }
  }
  return nullptr;
}

// The active player's award of the award's key taken off its award manager's queue, when the player is the active one.
void RemoveQueuedAward(playerInst_s* player, const award::awardId_s* award) {
  if (player != playerInstGetCurrentPlayer()) {
    return;
  }
  award::awardManager_s* manager = player->awMan;
  award::awardInst_s* queued = FindQueued(manager, award);
  if (queued != nullptr) {
    award::meRemoveAward(manager, queued);
  }
}

// The award script state given the award (cleared for none) and its player.
void SetScriptAward(playerAwardScript_s* script, const award::awardId_s* award) {
  if (award != nullptr) {
    award::awardIdCopy(&script->award, award);
  } else {
    gl::glMemClear1(&script->award, 0, sizeof(script->award));
  }
}

// The points of a played hour or day (bonus, 0 for none): straight to the points while they are valid, else added to the
// pending points.
void AddTimePoints(playerInst_s* player, uint32_t bonus) {
  if (bonus == 0) {
    return;
  }
  if (player->pointsValid != 0) {
    meSetPlayerPoints(player, player->points + bonus, 0u);
  } else {
    player->pendingPoints += bonus;
  }
}

}  // namespace

// The award points asset and the award script state (Me_280, 0x83DBECB8).
playerAwardsWorkspace_s* playerAwardsGetWorkspace() {
  static playerAwardsWorkspace_s* const workspace = New<playerAwardsWorkspace_s>();
  return workspace;
}

// playerAwardsRememberAndDequeue(player, award) (name proposed): the award remembered and, for the active player, taken
// off the award manager's queue.
void playerAwardsRememberAndDequeue(playerInst_s* player, const award::awardId_s* award) {
  meRememberAward(player, award);
  RemoveQueuedAward(player, award);
}
DETIP_NATIVE(sub_8252B078, playerAwardsRememberAndDequeue);

// meRememberAward(player, award): the award's id added to the player's gained awards unless it is there.
void meRememberAward(playerInst_s* player, const award::awardId_s* award) {
  ds::dsList2_s* list = &player->awardsGained;
  uint8_t* const top = list->top;
  for (uint8_t* entry = list->base; entry < top; entry += sizeof(award::awardId_s)) {
    if (SameAward(award, reinterpret_cast<const award::awardId_s*>(entry))) {
      return;
    }
  }
  award::awardIdCopy(static_cast<award::awardId_s*>(ds::dsList2Insert(list)), award);
}
DETIP_NATIVE(sub_8252B498, meRememberAward);

// meScriptFinishedCallback(script): the award script's award accepted for its player, taken off the queue for the
// active player, and the script state cleared.
void meScriptFinishedCallback(playerAwardScript_s* script) {
  meAcceptAward(script->player, &script->award);
  RemoveQueuedAward(script->player, &script->award);
  gl::glMemClear1(script, 0, sizeof(*script));
}
DETIP_NATIVE(sub_8252B5F8, meScriptFinishedCallback);

// playerAwardsCreateAwards(player, enabled): with award categories loaded, the first category's name set for the
// generator, and every award the generator yields that the player has not been given queued at the end of the player's
// award manager (a new award instance linked last). The generator's loaded asset ids are freed afterwards.
void playerAwardsCreateAwards(playerInst_s* player, int32_t enabled) {
  if (!player->awMan || enabled == 0) {
    return;
  }
  const award::awardCategoryWorkspace_s* categories = award::awardCategoryGetWorkspace();
  if (!(categories->numCategories > 0)) {
    return;
  }
  award::awardIdGeneratorWorkspace_s* generator = award::awardIdGeneratorGetWorkspace();
  award::awardId_s award{};
  const award::awardCategory_Insert_Structure_s* first = categories->categories;
  libcmt::sprintf_s(generator->catId.string, award::kCategoryIdSize, kFormatJoined, first->category.c_str(), first->subcategory.c_str());
  award::meSetNewCategory();
  while (award::awardIdGeneratorGetNext(&award) != 0) {
    award::awardCategoryGetRosetteTexture(award.catId.string);
    bool given = false;
    uint8_t* const top = player->awardsGained.top;
    for (uint8_t* entry = player->awardsGained.base; entry < top; entry += sizeof(award::awardId_s)) {
      if (SameAward(&award, reinterpret_cast<const award::awardId_s*>(entry))) {
        given = true;
        break;
      }
    }
    if (given) {
      continue;
    }
    award::awardInst_s* inst = award::awardInstAlloc(&award);
    ds::dsLinkedListNode_s* last = &player->awMan->awardListSentinel;
    while (last->nextPtr) {
      last = last->nextPtr;
    }
    last->nextPtr = &inst->node;
    inst->node.prevPtr = last;
    inst->node.nextPtr = nullptr;
  }
  if (generator->assetsInCategory) {
    // The award module types the generator's array as table::assetIdArray_s, laid out as the asset module's.
    asset::assetIdArrayFree(reinterpret_cast<asset::assetIdArray_s*>(generator->assetsInCategory.get()));
    generator->assetsInCategory = nullptr;
  }
}
DETIP_NATIVE(sub_8252AF70, playerAwardsCreateAwards);

// playerAwardsGive(award): the award script that was running for this award finished: the award remembered for the
// script's player and, for a local player, taken off the award manager's queue; then the script state cleared.
void playerAwardsGive(const award::awardId_s* award) {
  playerAwardScript_s* script = AwardScript();
  if (award == nullptr) {
    // Retail quirk: an award id of the original's frame is cleared and never read.
    award::awardId_s cleared;
    gl::glMemClear1(&cleared, 0, sizeof(cleared));
  } else if (SameAward(&script->award, award) && script->running != 0) {
    meRememberAward(script->player, award);
    playerInst_s* player = script->player;
    if (playerInstIsLocal(player) != 0) {
      award::awardManager_s* manager = player->awMan;
      award::awardInst_s* queued = FindQueued(manager, award);
      if (queued != nullptr) {
        award::meRemoveAward(manager, queued);
      }
    }
  }
  gl::glMemClear1(script, 0, sizeof(*script));
}
DETIP_NATIVE(sub_8252B2B8, playerAwardsGive);

// meCheckMasterBreederAwarded(award): an award whose stats name a master breeder award counts the species it is for:
// the species' base tag found from the award's short name, the auto player stat 6 raised for it, the game event 7 sent,
// and the master breeder character line played.
void meCheckMasterBreederAwarded(const award::awardId_s* award) {
  char statsName[kAidTextSize];
  asset::assetIdPrintf(statsName, kFormatAwardAsset, award::kReqsAidPrefix, award->string);
  const char* name = asset::assetIdGetStringMinusDomainAndProject(statsName);
  if (std::strstr(name, kMasterBreederMarker) == nullptr) {
    return;
  }
  const char* tail = asset::assetIdGetTailString(statsName);
  char* shortName = gl::glStringGetStaticBuffer();
  libcmt::sprintf_s(shortName, kStaticBufferSize, kFormatShortName, tail);
  const int32_t tag = support::supportPinataTagGetFromShortName(shortName);
  const int32_t baseTag = support::supportPinataAnimalGetBaseTag(tag);
  support::supportPinataMsg_Send_IncDecAutoPlayerStat(kStatMasterBreeder, baseTag, 1);
  support::supportPinataGameEvent_s event{};
  event.alert[0] = static_cast<uint32_t>(baseTag);
  event.type = kGameEventMasterBreeder;
  support::supportPinataMsg_Send_GameEvent(&event);
  game::gameEventSendCharacterFromTableEx(kCharacterTable, kCharacterLineMasterBreeder, kNone, 0u, 0u, 0u, 0u, 0u, nullptr, 0u, 0u, 0u, 1u, kNone, 0u, kNone);
}
DETIP_NATIVE(sub_8252B390, meCheckMasterBreederAwarded);

// meExecuteAwardScript(player, id): the award's script (its stats asset, found from the award's stats name) started for
// the player when it exists, with the award copied into the script state (or cleared for none) and
// meScriptFinishedCallback to run when it ends. Returns 1 when the script was started.
int32_t meExecuteAwardScript(playerInst_s* player, const award::awardId_s* id) {
  uint8_t scriptAsset[16] = {};
  char statsName[kAidTextSize];
  char scriptName[kAidTextSize];
  asset::assetIdPrintf(statsName, kFormatAwardAsset, award::kReqsAidPrefix, id->string);
  const char* name = asset::assetIdGetStringMinusDomainAndProject(statsName);
  asset::assetIdPrintf(scriptName, kFormatJoined, kScriptPrefix, name);
  asset::statsCommonGetStatsAidFromTag(scriptName, scriptAsset);
  if (asset::assetDbExists(scriptAsset) == 0) {
    return 0;
  }
  playerAwardScript_s* script = AwardScript();
  SetScriptAward(script, id);
  script->player = player;
  script->running = 1;
  script->points = 0;
  const auto finished = [](void* data) { meScriptFinishedCallback(static_cast<playerAwardScript_s*>(data)); };
  support::supportPinataMsg_Send_RunScriptEx(scriptAsset, finished, script);
  return 1;
}
DETIP_NATIVE(sub_8252B500, meExecuteAwardScript);

// playerAwardsTick(player): the points for each new played hour and day (a new day also sends game event 10) while the
// player counts time in the main garden with no award script running, the happy meter's events not frozen, no ui set
// counting and the live game not waiting; then, for this machine's player, the award manager's queue cursor moved on by
// one award, which is tested.
void playerAwardsTick(playerInst_s* player) {
  const int32_t seconds = ml::fpu::ConvertToInt32TowardZero(static_cast<double>(player->time.playedPinataSecs));
  if (player->update == 0) {
    return;
  }
  if (support::supportPinataGetHappyMeterEventsFrozen() != 0 || !player->awMan || AwardScript()->running != 0) {
    return;
  }
  const app::appSceneUnit_s* drawn = app::appSceneGetWorkspace()->reallyActiveScene;
  if (support::supportSceneIsThisTheMainGardenScene(drawn != nullptr ? drawn->scene.get() : nullptr) == 0) {
    return;
  }
  if (ui::uiStateGetWord(kCanDoBorder) > 0 || game::gameLiveMainGetWaiting() != 0) {
    return;
  }
  const playerAwardPoints_s* points = playerAwardsGetWorkspace()->awardInfoData;
  const int32_t hours = seconds / kSecondsPerHour;
  if (hours > static_cast<int32_t>(player->playedHours)) {
    AddTimePoints(player, points->hour);
    player->playedHours = static_cast<uint32_t>(hours);
  }
  const int32_t days = seconds / kSecondsPerDay;
  if (days > static_cast<int32_t>(player->playedDays)) {
    AddTimePoints(player, points->day);
    player->playedDays = static_cast<uint32_t>(days);
    support::supportPinataGameEvent_s event{};
    event.alert[0] = static_cast<uint32_t>(days);
    event.type = kGameEventDay;
    support::supportPinataMsg_Send_GameEvent(&event);
  }
  if (playerInstIsLocal(player) == 0) {
    return;
  }
  // The original's loop runs once.
  award::awardManager_s* manager = player->awMan;
  award::awardInst_s* const cursor = manager->currentNodePtr;
  award::awardInst_s* next = nullptr;
  if (cursor != nullptr) {
    next = reinterpret_cast<award::awardInst_s*>(cursor->node.nextPtr.get());
    manager->currentNodePtr = next;
  }
  if (next == nullptr) {
    manager->currentNodePtr = reinterpret_cast<award::awardInst_s*>(manager->awardListSentinel.nextPtr.get());
  }
  award::awardInst_s* award = manager->currentNodePtr;
  if (award != nullptr) {
    award::meTestAward(manager, player, award);
  }
}
DETIP_NATIVE(sub_8252AD88, playerAwardsTick);

// meAcceptAward(player, id): an award that gives points (by its kind, from the award points) starts its award script
// state for the player and reports it accepted, 0; one that gives none (or whose category says so, before or after the
// master breeder check) is reported not accepted where it had points to give, then remembered, 1.
int32_t meAcceptAward(playerInst_s* player, const award::awardId_s* id) {
  const award::awardCategory_Insert_Structure_s* info = award::awardCategoryGetRosetteTexture(id->catId.string);
  if (info == nullptr || info->rosette == 0) {
    const award::awardCategory_Insert_Structure_s* kindInfo = award::awardCategoryGetRosetteTexture(id->catId.string);
    const uint32_t kind = kindInfo != nullptr ? kindInfo->kind : 0u;
    const uint32_t points = kind < kAwardKinds ? playerAwardsGetWorkspace()->awardInfoData->byKind[kind] : 0u;
    meCheckMasterBreederAwarded(id);
    const award::awardCategory_Insert_Structure_s* after = award::awardCategoryGetRosetteTexture(id->catId.string);
    if (after == nullptr || after->rosette == 0) {
      if (static_cast<int32_t>(points) > 0) {
        playerAwardScript_s* script = AwardScript();
        SetScriptAward(script, id);
        script->player = player;
        script->points = points;
        script->running = 1;
        game::gameEventSendPinataScript(id, 1u, 0u);
        return 0;
      }
      game::gameEventSendPinataScript(id, 0u, 0u);
    }
  }
  meRememberAward(player, id);
  return 1;
}
DETIP_NATIVE(sub_8252B128, meAcceptAward);

}  // namespace detip::native::player
