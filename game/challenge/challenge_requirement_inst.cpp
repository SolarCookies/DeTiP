// challenge_requirement_inst, native: a player's challenge requirements: the countries' requirement assets opened as
// the player progresses, the tutorial entries likewise, the requirements asset read into them, and a continent's
// award once its countries are passed.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/asset/asset_aid.h"
#include "game/challenge/challenge_requirement_inst.h"
#include "game/ds/ds_list2.h"
#include "game/game/game.h"
#include "game/game_event/game_event_send.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/live/live.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/support/support_pinata/support_pinata_msg_ida.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_loctext.h"

namespace detip::native::challenge {

namespace {

constexpr uint32_t kCountryStatBase = 5172;    // the player stat of a country's progress, by country
constexpr uint32_t kTutorialStat = 9180;       // the tutorial's progress
constexpr uint32_t kContinentStatBase = 5529;  // the stat set once a continent is completed, by continent
constexpr uint32_t kAidListBlockSize = 128;    // a country's aid lists' blocks
constexpr uint32_t kAidArraySize = 128;
constexpr int32_t kTutorialAllocSize = 20;

// The continent completed event and the line the character says.
constexpr uint32_t kEventContinentCompleted = 173;
constexpr uint32_t kCharacterContinentCompleted = 203;
constexpr uint32_t kContinentNameLength = 2048;
constexpr char kTextLoctextRef[] = "challengeCountryLoctext";
constexpr char kTextContinentGroup[] = "continent";

// The continents' names (0x82BA48EC), by continent.
constexpr const char* kContinentNames[kChallengeContinents] = {"MIN", "Region1", "Region2", "Region3", "Region4", "Region5", "Region6", "Region7"};

// The countries' names in the countries' loc text (0x82BA61F8), by country.
constexpr const char* kCountryNames[kChallengeCountries] = {"MIN", "Peru", "Australia", "SouthPole", "USA", "Egypt", "Kenya", "Congo", "UK", "France", "Germany", "Holland", "Italy", "Spain", "Turkey", "Transylvania", "Russia", "India", "China", "Japan", "Canada", "Hawaii", "Korea"};

// A dsList2's blocks let go and its fields cleared, as the original inlines it.
void ReleaseList(ds::dsList2_s* list) {
  if (list->base != nullptr && ds::meKeepSpareList(list) == 0) {
    gl::glMemFree(list->base);
  }
  *list = ds::dsList2_s{};
}

// A country's aid list built from an asset db list: one block per entry, the stats aid of the entry's name.
void BuildAidList(ds::dsList2_s* list, const asset::assetIdArray_s* array) {
  const uint32_t count = array->aidList.listSize;
  ds::dsList2ConstructX(list, static_cast<int32_t>(kAidListBlockSize), static_cast<int32_t>(count), 1);
  for (uint32_t i = 0; i < count; ++i) {
    uint8_t* out = list->base.get() + list->blockSize * i;
    const char* name = reinterpret_cast<const char*>(array->aidList.base.get() + array->aidList.blockSize * i);
    asset::statsCommonGetStatsAidFromTag(name, out);
  }
}

// A country's aid list from the asset db list the pattern names, through an asset id array made and freed for it.
void ReadAidList(ds::dsList2_s* list, const char* pattern) {
  asset::assetIdArray_s* array = asset::assetIdArrayAllocX(kAidArraySize, 0);
  asset::assetDbGetList(array, pattern);
  BuildAidList(list, array);
  asset::assetIdArrayFree(array);
}

}  // namespace

// challengeRequirementCountryOpen(index, country) (name proposed): the country's entry at index opened (its asset and
// its aid), unless it is not past the one open; past the last entry the country is marked as all passed.
void challengeRequirementCountryOpen(uint32_t index, challengeRequirementCountry_s* country) {
  const int32_t open = country->openIndex;
  if (open != -1 && index <= static_cast<uint32_t>(open)) {
    return;
  }
  if (country->openAsset != nullptr) {
    asset::assetManCloseData(country->openAsset.get());
    country->openAsset = nullptr;
  }
  if (!(index < country->aids.listSize)) {
    std::memset(country->openAid, 0, sizeof(country->openAid));
    country->openIndex = -1;
    country->allPassed = 1;
    return;
  }
  const uint8_t* aid = country->aids.base.get() + country->aids.blockSize * index;
  country->openAsset = asset::assetManOpen_821D1CD0(aid);
  if (index < country->names.listSize) {
    asset::CopyAid(country->openAid, country->names.base.get() + country->names.blockSize * index);
  }
  country->openIndex = static_cast<int32_t>(index);
}
DETIP_NATIVE(sub_822BF648, challengeRequirementCountryOpen);

// meReleaseReqsInst(reqs): every country in use released (its two lists, its open asset, its open entry), every
// tutorial entry's asset closed, the tutorial list let go, and no tutorial entry open.
void meReleaseReqsInst(challengeRequirementInst_s* reqs) {
  for (challengeRequirementCountry_s& country : reqs->countries) {
    if (country.inUse == 0) {
      continue;
    }
    ds::dsList2Destruct(&country.aids);
    ds::dsList2Destruct(&country.names);
    if (country.openAsset != nullptr) {
      asset::assetManCloseData(country.openAsset.get());
      country.openAsset = nullptr;
    }
    std::memset(country.openAid, 0, sizeof(country.openAid));
    country.openIndex = -1;
    country.inUse = 0;
  }
  ds::dsList2_s* list = &reqs->tutorials;
  for (uint8_t* block = list->base; block < list->top.get(); block += sizeof(challengeRequirementTutorial_s)) {
    auto* entry = reinterpret_cast<challengeRequirementTutorial_s*>(block);
    if (entry->asset != nullptr) {
      asset::assetManCloseData(entry->asset.get());
      entry->asset = nullptr;
    }
  }
  ReleaseList(list);
  reqs->open = -1;
}
DETIP_NATIVE(sub_822BF4B8, meReleaseReqsInst);

// meInitReqsInst(reqs, aid): the countries, continents and tutorial list cleared, then the requirements asset's records
// added (countries numbered in order). Unless this box is the client of a running session, each continent's completed
// award is checked.
void meInitReqsInst(challengeRequirementInst_s* reqs, const uint8_t* aid) {
  std::memset(static_cast<void*>(reqs->countries), 0, sizeof(reqs->countries));
  ds::dsList2ConstructX(&reqs->tutorials, static_cast<int32_t>(sizeof(challengeRequirementTutorial_s)), kTutorialAllocSize, 0);
  std::memset(reqs->continentNeeds, 0, sizeof(reqs->continentNeeds));
  reqs->open = -1;
  const auto* data = static_cast<const challengeRequirementList_s*>(asset::assetManOpen_821D1CD0(aid));
  int32_t number = 0;
  for (const challengeRequirementRecord_s& record : data->records) {
    if (record.kind == kChallengeRecordCountry) {
      meAddCountryReq(reqs, &record.country, number);
      ++number;
    } else if (record.kind == kChallengeRecordTutorial) {
      meAddTutorialReq(reqs, &record.tutorial);
    }
  }
  // liveSessionInstIsHosting(0), inlined: no session, one in no mode, or one this box hosts.
  if (live::liveSessionInstIsHosting(0u) != 0) {
    for (int32_t continent = 1; continent < static_cast<int32_t>(kChallengeContinents); ++continent) {
      challengeRequirementInstUpdateContinentCompleted(reqs, continent);
    }
  }
  asset::assetManCloseData(data);
}
DETIP_NATIVE(sub_822BEDD8, meInitReqsInst);

// meAddCountryReq(reqs, record, number): the country entry the record names taken into use: its number, its continent
// (which now needs one more country), the record's +272, and its two lists of stats aids from the asset db lists the
// record names; nothing of it open and not all passed.
void meAddCountryReq(challengeRequirementInst_s* reqs, const challengeRequirementCountryRecord_s* record, int32_t number) {
  challengeRequirementCountry_s& country = reqs->countries[record->country];
  country.inUse = 1;
  country.number = number;
  country.continent = record->continent;
  country.value = record->value;
  country.allPassed = 0;
  reqs->continentNeeds[record->continent] += 1;
  ReadAidList(&country.aids, record->aidsPattern.c_str());
  ReadAidList(&country.names, record->namesPattern.c_str());
  country.openAsset = nullptr;
  country.openIndex = -1;
  std::memset(country.openAid, 0, sizeof(country.openAid));
}
DETIP_NATIVE(sub_822BEEF8, meAddCountryReq);

// meAddTutorialReq(reqs, record): a tutorial entry added from a record: its aid, the aid at +16, the four optional aids
// at +24, +40, +32 and +48 (0 when the record has none), the aid at +64 and the word at +56; its asset not open.
void meAddTutorialReq(challengeRequirementInst_s* reqs, const challengeRequirementTutorialRecord_s* record) {
  auto* entry = static_cast<challengeRequirementTutorial_s*>(ds::dsList2Insert(&reqs->tutorials));
  entry->asset = nullptr;
  asset::CopyAid(entry->aid, record->aid);
  asset::CopyAid(entry->aid10, record->aid10);
  const auto optional = [](uint8_t* to, const uint8_t* from) {
    if (asset::AidIsSet(from)) {
      asset::CopyAid(to, from);
    } else {
      std::memset(to, 0, kChallengeAidSize);
    }
  };
  optional(entry->aid18, record->aid18);
  optional(entry->aid28, record->aid28);
  optional(entry->aid20, record->aid20);
  optional(entry->aid30, record->aid30);
  asset::CopyAid(entry->aid40, record->aid40);
  entry->word38 = record->word38;
}
DETIP_NATIVE(sub_822BF230, meAddTutorialReq);

// challengeRequirementInstUpdateContinentCompleted(reqs, continent): a continent not yet completed whose countries
// passed (counted by their stats) reach what it needs is completed: its stat set and the continent completed event
// sent with the continent's name.
void challengeRequirementInstUpdateContinentCompleted(challengeRequirementInst_s* reqs, int32_t continent) {
  const uint32_t needs = reqs->continentNeeds[continent];
  if (needs == 0) {
    return;
  }
  const uint32_t stat = static_cast<uint32_t>(continent) + kContinentStatBase;
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player::playerInstGetCurrentPlayer()) != 0) {
    return;
  }
  uint32_t passed = 0;
  for (uint32_t i = 1; i < kChallengeCountries; ++i) {
    const challengeRequirementCountry_s& country = reqs->countries[i];
    const int32_t its = country.inUse != 0 ? country.continent : 0;
    if (continent == its && support::supportPinataMsg_Send_QueryPlayerStatForPlayer(i + kCountryStatBase, player::playerInstGetCurrentPlayer()) != 0) {
      ++passed;
    }
  }
  if (passed < needs) {
    return;
  }
  support::supportPinataMsg_Send_SetClearPlayerStat(stat, 1);
  ui::uiLocTextArgList_s* args = ui::uiLocTextArgListInit();
  uint8_t textAid[kChallengeAidSize];
  game::gameAssetRefGetAid(kTextLoctextRef, textAid);
  const char16_t* text = ui::uiLocTextGetTextById(textAid, kTextContinentGroup, kContinentNames[continent]);
  ui::uiLocTextArgListAddTextArg(args, text, kContinentNameLength);
  game::gameEventSendCharacterFromTableEx(kEventContinentCompleted, kCharacterContinentCompleted, 0xFFFFFFFFu, nullptr, nullptr, nullptr, nullptr, nullptr, args, 0, 0, 0, 1, 0xFFFFFFFFu, 0, 0xFFFFFFFFu);
  ui::uiLocTextArgListRelease(args);
}
DETIP_NATIVE(sub_822BF740, challengeRequirementInstUpdateContinentCompleted);

// challengeRequirementInstOpenLatestForCountry(reqs, country): the country's entry opened at the progress the active
// player has there, when the country is in use.
void challengeRequirementInstOpenLatestForCountry(challengeRequirementInst_s* reqs, uint32_t country) {
  const uint32_t progress = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(country + kCountryStatBase, player::playerInstGetCurrentPlayer());
  challengeRequirementCountry_s* entry = &reqs->countries[country];
  if (entry->inUse == 0) {
    return;
  }
  challengeRequirementCountryOpen(progress, entry);
}
DETIP_NATIVE(sub_822BF5B8, challengeRequirementInstOpenLatestForCountry);

// challengeRequirementInstOpenLatestTutorial(reqs): the tutorial entry the active player has reached opened; the open
// entry's index.
int32_t challengeRequirementInstOpenLatestTutorial(challengeRequirementInst_s* reqs) {
  const uint32_t progress = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kTutorialStat, player::playerInstGetCurrentPlayer());
  challengeRequirementInstOpenEntry(reqs, progress);
  return reqs->open;
}
DETIP_NATIVE(sub_822BF900, challengeRequirementInstOpenLatestTutorial);

// challengeRequirementInstOpenEntry(reqs, index) (name proposed): the open entry's asset closed and the index's opened
// instead (none past the last entry).
void challengeRequirementInstOpenEntry(challengeRequirementInst_s* reqs, uint32_t index) {
  const int32_t open = reqs->open;
  if (static_cast<int32_t>(index) == open) {
    return;
  }
  ds::dsList2_s* list = &reqs->tutorials;
  if (open != -1) {
    auto* entry = reinterpret_cast<challengeRequirementTutorial_s*>(list->base.get() + list->blockSize * static_cast<uint32_t>(open));
    asset::assetManCloseData(entry->asset.get());
    entry->asset = nullptr;
  }
  if (!(index < list->listSize)) {
    reqs->open = -1;
    return;
  }
  reqs->open = static_cast<int32_t>(index);
  auto* entry = reinterpret_cast<challengeRequirementTutorial_s*>(list->base.get() + list->blockSize * index);
  entry->asset = asset::assetManOpen_821D1CD0(entry->aid);
}
DETIP_NATIVE(sub_822BF970, challengeRequirementInstOpenEntry);

const char* challengeGetCountryName(uint32_t index) {
  return kCountryNames[index];
}

const char* challengeGetRegionName(uint32_t index) {
  return kContinentNames[index];
}

uint32_t challengeRequirementInstSize() {
  return static_cast<uint32_t>(sizeof(challengeRequirementInst_s));
}

uint8_t* challengeRequirementInstGetAid(challengeRequirementInst_s* reqs) {
  return reqs->aid;
}

uint32_t* challengeRequirementInstGetWord1900(challengeRequirementInst_s* reqs) {
  return reinterpret_cast<uint32_t*>(&reqs->open);
}

}  // namespace detip::native::challenge
