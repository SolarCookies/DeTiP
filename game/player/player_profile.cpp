// player_profile, native: a player's profile (stage 1 game/player/player_profile.cpp): making, wiping and freeing it,
// keeping its most valuable pinata lists up to date, which tools its script stats unlock, reading an integer setting of
// the signed in user's profile, and its serialiser.

#include <cstring>

#include "core/native.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pinatascript/pinatascript_player/pinatascript_player_stat/pinatascript_player_stat_mods.h"
#include "game/player/player.h"
#include "game/player/player_pending.h"
#include "game/player/player_support.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_label.h"

namespace detip::native::player {

using serialise::serialiseStream_s;

namespace {

constexpr uint32_t kStatSpadeA = 9027;
constexpr uint32_t kStatSpadeB = 9028;
constexpr uint32_t kStatSpadeC = 9029;

// The tools whose use the profile's script stats unlock.
constexpr uint32_t kStatToolShovel = 9025;
constexpr uint32_t kStatToolWateringCan = 9026;
constexpr uint32_t kStatToolWand = 9171;
constexpr uint32_t kStatToolPacket = 9181;
constexpr uint32_t kToolNoLevel = 6;
constexpr uint32_t kSpadeTool = 2;  // the tool whose downgrade locks the spades

// The lists a new profile makes: its lines (132 byte items, growing by 50), its alerts (growing by 10) and its most
// valuable pinata lists (120 byte entries, growing by 10).
constexpr int32_t kConversationsGrowth = 50;
constexpr int32_t kAlertsGrowth = 10;
constexpr int32_t kMVPGrowth = 10;

// The setting type of an integer profile setting (the top nibble of its id).
constexpr uint32_t kSettingTypeInt = 1;

// The challenge requirements of the just for fun mode, the demo and the full game, by name.
constexpr char kNameJffChallengeReqs[] = "jffChallengeReqs";    // 0x8213C020
constexpr char kNameDemoChallengeReqs[] = "demoChallengeReqs";  // 0x8213C034
constexpr char kNameChallengeReqs[] = "challengeReqs";          // 0x8213C048

// The node types of the profile's structures.
constexpr int32_t kNodeStats = -23534;
constexpr int32_t kNodeConversations = -19496;
constexpr int32_t kNodeAlerts = -19497;
constexpr uint32_t kNodeLabelRawData = 0xFFFFB404u;  // -19452 as the original passes it
constexpr int32_t kNodeMVP = -19489;
constexpr uint32_t kNodeWildcard = 0xFFFFB3E3u;      // -19485 as the original passes it
constexpr int32_t kNodeChallengeReqs = -19532;

// The default label a profile starts with: cleared, its flags the default label's.
void ResetLabel(support::supportPinataLabelRawData_s* label) {
  gl::glMemClear1(label, 0, sizeof(*label));
  label->flags = support::kLabelFlagDefault;
}

// Whether the second spade tool of the player is downgraded, which locks the spades.
bool SpadesDowngraded(const playerInst_s* player) {
  return player->toolConfiscated[kSpadeTool].downGraded != 0;
}

}  // namespace

// playerProfileWipe(profile, clearTools): every record of the profile cleared (stats, lines heard, alerts, most valuable
// pinatas), the high scores reassessed, the label and garden width reset, and its challenge requirements made fresh
// from their own aid.
void playerProfileWipe(profileInst_s* profile, uint32_t clearTools) {
  pinatascript::pinatascriptPlayerStatInstClear(profile->stats, clearTools);
  playerConversations_s* conversations = profile->conversations;
  uint8_t* const first = conversations->speechbubbleItems.base;
  conversations->speechbubbleItems.listSize = 0;
  conversations->speechbubbleItems.top = first;
  conversations->pipItems.top = conversations->pipItems.base.get();
  conversations->pipItems.listSize = 0;
  playerAlertsClear(profile->alerts);
  playerMVPClear(profile->mvp);
  playerMainReassessHighScores();
  ResetLabel(&profile->label);
  profile->gardenWidth = -1;
  challenge::challengeRequirementInst_s* requirements = profile->challengeReqs;
  challenge::meReleaseReqsInst(requirements);
  challenge::meInitReqsInst(requirements, reinterpret_cast<const uint8_t*>(requirements));
}
DETIP_NATIVE(sub_82532748, playerProfileWipe);

// playerProfileNotifyAnimalValueChanged(profile, animal, changed): for an animal that counts, its value passed to the
// most valuable lists when it changed, else its entry cleared.
void playerProfileNotifyAnimalValueChanged(profileInst_s* profile, avatar::avatarInst_s* animal, int32_t changed) {
  playerMVPInst_s* mvp = profile->mvp;
  if (mePlayerMVPCanCountAnimal(animal) == 0) {
    return;
  }
  if (changed != 0) {
    playerMVPAnimalValueChanged(mvp, animal);
    return;
  }
  playerMVPEntry_s* entry = playerMVPGetAnimalEntry(mvp, animal);
  if (entry == nullptr) {
    return;
  }
  gl::glMemClear1(entry->globalId, 0, sizeof(entry->globalId));
  entry->gameId.id = 0;
  entry->gameId.key = 0xFF;
  entry->gameId.unknown_03 = 0;
  entry->gameId.save = 0;
}
DETIP_NATIVE(sub_825327E8, playerProfileNotifyAnimalValueChanged);

// playerProfileGetXSettingInt(setting): the integer value of the signed in user's profile setting (one of the integer
// type), 0 when it cannot be read. (The original's first argument is not read.)
uint32_t playerProfileGetXSettingInt(uint32_t setting) {
  platform::online::ProfileSetting_s result{};
  if (platform::online::ReadProfileSetting(0u, setting, &result) != 0) {
    return 0;
  }
  if (((setting >> 28) & 0xFu) != kSettingTypeInt) {
    return 0;
  }
  if (result.source == 0) {
    return 0;
  }
  return static_cast<uint32_t>(result.value);
}
DETIP_NATIVE(sub_82532870, playerProfileGetXSettingInt);

// playerProfileGetSpadeLevels(profile, player, a, b, c, full) (name from IDA): the three spade levels (each output may
// be null): 5, 6 and 1 in full mode, 1, 1 and 0 while the player's spades are downgraded, else the stats 9027 to 9029.
// The third is 0 while the happy meter events are held.
void playerProfileGetSpadeLevels(profileInst_s* profile, playerInst_s* player, uint32_t* a, uint32_t* b, uint32_t* c, uint32_t full) {
  if (full != 0) {
    if (a != nullptr) {
      *a = 5;
    }
    if (b != nullptr) {
      *b = 6;
    }
    if (c == nullptr) {
      return;
    }
    *c = 1;
  } else if (SpadesDowngraded(player)) {
    if (a != nullptr) {
      *a = 1;
    }
    if (b != nullptr) {
      *b = 1;
    }
    if (c == nullptr) {
      return;
    }
    *c = 0;
  } else {
    if (a != nullptr) {
      *a = pinatascript::pinatascriptPlayerStatInstGetStat(profile->stats, kStatSpadeA);
    }
    if (b != nullptr) {
      *b = pinatascript::pinatascriptPlayerStatInstGetStat(profile->stats, kStatSpadeB);
    }
    if (c == nullptr) {
      return;
    }
    *c = pinatascript::pinatascriptPlayerStatInstGetStat(profile->stats, kStatSpadeC);
  }
  if (entity::entityBodyPinataGetHappyMeterEventsHeld() != 0) {
    *c = 0;
  }
}
DETIP_NATIVE(sub_82532648, playerProfileGetSpadeLevels);

// playerProfileKill(profilePtr): the profile and everything it holds freed: its script stats (their first and third bit
// arrays), its line lists, alerts, shop unlockables, most valuable pinatas and challenge requirements; the pointer
// cleared.
void playerProfileKill(Ptr<profileInst_s>* profilePtr) {
  pinatascript::pinatascriptPlayerStatInst_s* stats = (*profilePtr)->stats;
  if (stats->arrays[0]) {
    pinatascript::ModStatsForget(stats->arrays[0]);
    gl::glMemFree(stats->arrays[0]);
  }
  ds::dsBitArray_s* const third = stats->arrays[2];
  stats->arrays[0] = nullptr;
  stats->arrays[1] = nullptr;
  if (third != nullptr) {
    pinatascript::ModStatsForget(third);
    gl::glMemFree(third);
  }
  stats->arrays[2] = nullptr;
  gl::glMemFree(stats);
  playerConversations_s* conversations = (*profilePtr)->conversations;
  ds::dsList2Destruct(&conversations->speechbubbleItems);
  ds::dsList2Destruct(&conversations->pipItems);
  gl::glMemFree(conversations);
  playerAlerts_s* alerts = (*profilePtr)->alerts;
  playerAlertsClear(alerts);
  gl::glMemFree(alerts->items);
  gl::glMemFree(alerts);
  ui::uiGameShopUnlockablesManagerInst_s* unlockables = (*profilePtr)->unlockables;
  if (unlockables != nullptr) {
    ui::uiGameShopUnlockablesManagerInstRelease(unlockables);
    (*profilePtr)->unlockables = nullptr;
  }
  playerMVPKill(&(*profilePtr)->mvp);
  challenge::challengeRequirementInst_s* requirements = (*profilePtr)->challengeReqs;
  if (requirements != nullptr) {
    challenge::meReleaseReqsInst(requirements);
    gl::glMemFree(requirements);
    (*profilePtr)->challengeReqs = nullptr;
  }
  gl::glMemFree(profilePtr->get());
  *profilePtr = nullptr;
}
DETIP_NATIVE(sub_825323E8, playerProfileKill);

// playerProfileGetToolIsUseable(profile, player, any, tool) (name proposed; IDA's playerGetToolIsUseable): whether the
// player may use the tool by the profile's script stats: 0 the shovel (its level, 6 for any), 1 the spade (any, or
// downgraded, or the two spade stats together more than 1), 2 the watering can and 4 the wand (any, or their stat), 3
// never, 5 the seed packet (its stat), 6 always. Retail quirk: a tool past 6 traps, as the original's jump table does.
uint32_t playerProfileGetToolIsUseable(profileInst_s* profile, playerInst_s* player, uint32_t any, uint32_t tool) {
  pinatascript::pinatascriptPlayerStatInst_s* stats = profile->stats;
  switch (tool) {
    case 0:
      return any != 0 ? kToolNoLevel : pinatascript::pinatascriptPlayerStatInstGetStat(stats, kStatToolShovel);
    case 1: {
      uint32_t first = 5;
      uint32_t second = 6;
      if (any == 0) {
        if (SpadesDowngraded(player)) {
          first = 1;
          second = 1;
        } else {
          first = pinatascript::pinatascriptPlayerStatInstGetStat(stats, kStatSpadeA);
          second = pinatascript::pinatascriptPlayerStatInstGetStat(stats, kStatSpadeB);
        }
      }
      return first + second > 1 ? 1u : 0u;
    }
    case 2:
      if (any != 0) {
        return 1;
      }
      return pinatascript::pinatascriptPlayerStatInstGetStat(stats, kStatToolWateringCan) != 0 ? 1u : 0u;
    case 3:
      return 0;
    case 4:
      if (any != 0) {
        return 1;
      }
      return pinatascript::pinatascriptPlayerStatInstGetStat(stats, kStatToolWand) != 0 ? 1u : 0u;
    case 5:
      return pinatascript::pinatascriptPlayerStatInstGetStat(stats, kStatToolPacket);
    case 6:
      return 1;
    default:
      __builtin_trap();
  }
}
DETIP_NATIVE(sub_82532500, playerProfileGetToolIsUseable);

// playerProfileInit(profilePtr, full): a new profile: its script stats, line lists, alerts, default label, most
// valuable pinata lists (cleared), no save slot or garden width, a random id and its four words; a full profile also
// gets its shop unlockables and the challenge requirements of its mode (just for fun, demo or the full game). The fixed
// wildcards are picked last.
void playerProfileInit(Ptr<profileInst_s>* profilePtr, uint32_t full) {
  *profilePtr = static_cast<profileInst_s*>(gl::glMemAlloc(sizeof(profileInst_s)));
  (*profilePtr)->stats = pinatascript::pinatascriptPlayerStatInstInit();
  playerConversations_s* conversations = static_cast<playerConversations_s*>(gl::glMemAlloc(sizeof(playerConversations_s)));
  ds::dsList2ConstructX(&conversations->speechbubbleItems, sizeof(playerConversationsItem_s), kConversationsGrowth, 0);
  ds::dsList2ConstructX(&conversations->pipItems, sizeof(playerConversationsItem_s), kConversationsGrowth, 0);
  (*profilePtr)->conversations = conversations;
  playerAlerts_s* alerts = static_cast<playerAlerts_s*>(gl::glMemAlloc(sizeof(playerAlerts_s)));
  alerts->items = ds::dsListAllocX(sizeof(playerAlertEntry_s), kAlertsGrowth);
  alerts->mailCount = 0;
  (*profilePtr)->alerts = alerts;
  ResetLabel(&(*profilePtr)->label);
  profileInst_s* profile = *profilePtr;
  profile->mvp = static_cast<playerMVPInst_s*>(gl::glMemAlloc(sizeof(playerMVPInst_s)));
  for (playerMVPList_s& list : profile->mvp->lists) {
    list.requiresLeaderboardUpdate = 0;
    ds::dsList2ConstructX(&list.entries, sizeof(playerMVPEntry_s), kMVPGrowth, 0);
  }
  playerMVPClear(profile->mvp);
  (*profilePtr)->saveSlot = -1;
  (*profilePtr)->gardenWidth = -1;
  xnet::XNetRandom((*profilePtr)->id, sizeof(profile->id));
  profileInst_s* made = *profilePtr;
  made->unknown_08 = 1;
  made->unknown_0C = 1;
  made->unknown_10 = 0;
  made->unknown_14 = 0;
  (*profilePtr)->unlockables = nullptr;
  if (full == 0) {
    (*profilePtr)->challengeReqs = nullptr;
    meSelectFixedWildcards(&(*profilePtr)->wildcards);
    return;
  }
  (*profilePtr)->unlockables = ui::uiGameShopUnlockablesManagerInstInit();
  const char* name = kNameChallengeReqs;
  if (playerGetWorkspace()->justForFunFlag != 0) {
    name = kNameJffChallengeReqs;
  } else if (app::appMainGetDemoMode() != 0) {
    name = kNameDemoChallengeReqs;
  }
  uint8_t aid[8] = {};
  game::gameAssetRefGetAid(name, aid);
  challenge::challengeRequirementInst_s* requirements = static_cast<challenge::challengeRequirementInst_s*>(gl::glMemAlloc(challenge::challengeRequirementInstSize()));
  if (static_cast<void*>(requirements) != static_cast<void*>(aid)) {
    std::memcpy(requirements, aid, sizeof(aid));
  }
  challenge::meInitReqsInst(requirements, aid);
  (*profilePtr)->challengeReqs = requirements;
  meSelectFixedWildcards(&(*profilePtr)->wildcards);
}
DETIP_NATIVE(sub_825321A0, playerProfileInit);

// playerProfileInst_Serialise(stream, profile): the profile's members. A read also makes its id random, takes its four
// words and its save slot from the local player's profile when there is one, and makes a new unlockables manager.
// Returns 1.
int32_t playerProfileInst_Serialise(serialiseStream_s* stream, profileInst_s* profile) {
  playerInst_s* local = playerGetWorkspace()->localPlayer;
  const profileInst_s* localProfile = local != nullptr ? local->profile.get() : nullptr;
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(profileInst_s));
  if (IsReading(stream)) {
    xnet::XNetRandom(profile->id, sizeof(profile->id));
  }
  if (IsReading(stream) && localProfile != nullptr) {
    profile->unknown_14 = localProfile->unknown_14;
    profile->unknown_10 = localProfile->unknown_10;
    profile->unknown_08 = localProfile->unknown_08;
    profile->unknown_0C = localProfile->unknown_0C;
  }
  SerialiseOwnedStructure(stream, &profile->stats, "stats", kNodeStats, sizeof(pinatascript::pinatascriptPlayerStatInst_s), pinatascript::pinatascriptPlayerStatInst_Serialise);
  SerialiseOwnedStructure(stream, &profile->conversations, "conversations", kNodeConversations, sizeof(playerConversations_s), playerConversations_Serialise);
  SerialiseOwnedStructure(stream, &profile->alerts, "alerts", kNodeAlerts, sizeof(playerAlerts_s), playerAlerts_Serialise);
  serialise::RWStructure(stream, &profile->label, "labeldata", kNodeLabelRawData, 1u, support::supportPinataLabelRawData_Serialise);
  SerialiseOwnedStructure(stream, &profile->mvp, "mvpList", kNodeMVP, sizeof(playerMVPInst_s), playerMVPInst_Serialise);
  serialise::RWStructure(stream, &profile->wildcards, "wildcard", kNodeWildcard, 1u, rendermanager::playerProfileWildcard_Serialise);
  if (IsReading(stream) && localProfile != nullptr) {
    profile->saveSlot = localProfile->saveSlot;
  }
  serialise::RWInt(stream, &profile->gardenWidth, "gardenWidth");
  if (IsReading(stream)) {
    profile->unlockables = ui::uiGameShopUnlockablesManagerInstInit();
  }
  SerialiseOwnedStructure(stream, &profile->challengeReqs, kNameChallengeReqs, kNodeChallengeReqs, challenge::challengeRequirementInstSize(), challenge::meReqsInst_Serialise);
  return 1;
}
DETIP_NATIVE(sub_82532918, playerProfileInst_Serialise);

}  // namespace detip::native::player
