// support_pinata_tag, native: the pinata tags (supportPinataTag_e): their names, the families of tags the gameplay code
// asks about (pests, hired help, totem pieces, lamps, gates, butterflies, bait, ruffian minions) and whether a tag's
// assets are in the game at all. The name table is in support_pinata_tag/support_pinata_tag_names.cpp.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/stats/stats.h"
#include "game/stats/stats_support.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_pending.h"
#include "game/support/support_pinata_msg_support.h"
#include "game/tags/tags.h"

namespace detip::native::support {

using namespace pinata_msg;

namespace {

constexpr uint32_t kTagNameCount = 2258;  // the names glStringIndexOfStringI searches, from tag 2 on
constexpr const char* kTagPrefix = "supportPinataTag_";  // 0x82149A68
constexpr uint32_t kTagPrefixLength = 17;
constexpr const char* kNameUnknown = "Unknown";  // 0x8213F5FC
constexpr const char* kNameNull = "Null";        // 0x821163EC
constexpr const char* kFormatString = "%s";      // 0x8212E204
constexpr const char* kFormatJoin = "%s_%s";     // 0x8212AEC0
constexpr const char* kSeedName = "Seed";        // 0x8212C870
constexpr const char* kProjectileModel = "aid_model_pinata_avatar_projectile_%s_default";  // 0x82149AB4
constexpr const char* kBaitTagGroup = "baitTagGroup";  // 0x82149AA4

constexpr uint32_t kNameBufferSize = 256;
constexpr uint32_t kAidTextSize = 128;
constexpr uint32_t kAudioCueSize = 128;

// supportPinataTagClass_e values these functions test.
constexpr int32_t kClassAccessory = 4;
constexpr int32_t kClassBifPlant = 5;
constexpr int32_t kClassBifTree = 6;
constexpr int32_t kClassEgg = 12;
constexpr int32_t kClassGate = 13;
constexpr int32_t kClassFertiliser = 14;
constexpr int32_t kClassHouseBlock = 19;
constexpr int32_t kClassProjectile = 26;
constexpr int32_t kClassTotemPiece = 27;
constexpr int32_t kClassSeed = 28;
constexpr int32_t kClassShopKeeper = 30;
constexpr int32_t kClassVegetable = 36;

// The base tag statsAvatarAccessoryGetModelAid gives the default model.
constexpr int32_t kDefaultModelTag = 1;

// Whether a string starts with "supp", a tag name not yet turned into its tag (the original compares its first word
// with 0x73757070), and with "aid_", an aid name written (0x6169645F).
bool StartsWith4(const char* text, const char* prefix) {
  return std::memcmp(text, prefix, 4) == 0;
}

// statsCommonGetIsUsingOwnModel of stats (0 with no stats).
bool UsesOwnModel(const stats::statsCommon_s* stats) {
  return stats::statsCommonGetIsUsingOwnModel(stats) != 0;
}

// The model named by an aid name exists: statsCommonGetStatsAidFromTag(name, aid) then assetDbExists(aid). False when
// nothing was written ("aid_" is how each name starts).
uint32_t ModelExists(const char* name, uint8_t* aid) {
  if (!StartsWith4(name, "aid_")) {
    return 0;
  }
  asset::statsCommonGetStatsAidFromTag(name, aid);
  return asset::assetDbExists(aid) != 0 ? 1u : 0u;
}

// Both parts of a tag made of two others (its stats' two part tags) use models of their own. Retail quirks: a first
// part whose unit has no stats is not closed, and a second part with no unit at all counts as usable.
int32_t BothPartsUsable(const stats::statsCommon_s* stats) {
  stats::statsManagerUnit_s* const first = StatsOpen(stats::statsCommonGetPartTagA(stats));
  if (first == nullptr || first->common == nullptr) {
    return 0;
  }
  const int32_t firstUsable = stats::statsCommonGetIsUsingOwnModel(first->common);
  StatsClose(first);
  if (firstUsable == 0) {
    return 0;
  }
  stats::statsManagerUnit_s* const second = StatsOpen(stats::statsCommonGetPartTagB(stats));
  if (second == nullptr) {
    return firstUsable;
  }
  int32_t usable = firstUsable;
  if (second->common != nullptr) {
    usable = stats::statsCommonGetIsUsingOwnModel(second->common);
  }
  StatsClose(second);
  return usable;
}

// A tag that has a model of its own, and whose part (its stats' part tag) has one too.
int32_t TagAndPartUsable(const stats::statsCommon_s* stats) {
  if (!UsesOwnModel(stats)) {
    return 0;
  }
  stats::statsManagerUnit_s* const part = StatsOpen(stats::statsCommonGetPartTag(stats));
  if (part == nullptr) {
    return 0;
  }
  if (part->common == nullptr) {
    StatsClose(part);
    return 0;
  }
  const int32_t usable = stats::statsCommonGetIsUsingOwnModel(part->common);
  StatsClose(part);
  return usable;
}

}  // namespace

// supportPinataTagGetShortestName(tag): the part of the tag's name after its last '_' ("Unknown" for tag 0, "Null"
// for the null tag). Retail quirk: a name without '_' loses its first character; a mod tag's keeps it.
const char* supportPinataTagGetShortestName(int32_t tag) {
  if (tag == 0) {
    return kNameUnknown;
  }
  if (tag == kTagNull) {
    return kNameNull;
  }
  const char* const name = supportPinataTagName(tag);
  if (tag >= tags::kBaseEnd && std::strchr(name, '_') == nullptr) {
    return name;
  }
  uint32_t lastUnderscore = 0;
  for (uint32_t i = 0; name[i] != '\0'; ++i) {
    if (name[i] == '_') {
      lastUnderscore = i;
    }
  }
  return name + lastUnderscore + 1;
}
DETIP_NATIVE(sub_825A1B58, supportPinataTagGetShortestName);

// supportPinataTagGetResourceName(tag) (native only, unmarked): the short name the game's files, sounds and texts for a
// tag are named with: the tag's own, or for a mod tag that of the tag it is modelled on, whose files it uses.
const char* supportPinataTagGetResourceName(int32_t tag) {
  return supportPinataTagGetShortestName(tags::BehaviourTag(tag));
}

// supportPinataTagGetFromName(name): the tag a "supportPinataTag_<name>" string names, written over the string's first
// word so a second call only reads it back (the null tag when no tag has that name). Natively the word is written and
// read in host order, so a string turned once reads back the same. A name no tag of the game has is looked for among
// the mods' (tags::FindModTagByName).
int32_t supportPinataTagGetFromName(char* name) {
  if (StartsWith4(name, "supp")) {
    const int32_t index = gl::glStringIndexOfStringI(kTagNameCount, supportPinataTagNames() + 1, name + kTagPrefixLength);
    const int32_t modTag = index == -1 ? tags::FindModTagByName(name + kTagPrefixLength) : tags::kNoTag;
    const int32_t tag = index != -1 ? index + 2 : (modTag != tags::kNoTag ? modTag : kTagNull);
    std::memcpy(name, &tag, sizeof(tag));
  }
  int32_t tag = 0;
  std::memcpy(&tag, name, sizeof(tag));
  return tag;
}
DETIP_NATIVE(sub_825A1BD8, supportPinataTagGetFromName);

// supportPinataTagGetFromShortName(shortName): the tag of "supportPinataTag_" followed by shortName.
int32_t supportPinataTagGetFromShortName(const char* shortName) {
  char name[kNameBufferSize];
  libcmt::strncpy_s(name, kNameBufferSize, kTagPrefix, kNameBufferSize - 1);
  libcmt::strncat_s(name, kNameBufferSize, shortName, kNameBufferSize - 1);
  return supportPinataTagGetFromName(name);
}
DETIP_NATIVE(sub_825A1C48, supportPinataTagGetFromShortName);

// supportPinataTagIsPest(tag): a sour pinata: an animal of the game whose name has "pest" in it, or a mod's marked sour.
int32_t supportPinataTagIsPest(int32_t tag) {
  if (supportPinataTagClassify(tag) != 0) {
    return 0;
  }
  return tags::IsSour(tag) ? 1 : 0;
}
DETIP_NATIVE(sub_825A1CA8, supportPinataTagIsPest);

// supportPinataTagIsHiredHelp(tag): one of the six helpers the player can hire.
uint32_t supportPinataTagIsHiredHelp(int32_t tag) {
  switch (tag) {
    case 382:
    case 386:
    case 389:
    case 397:
    case 398:
    case 399:
      return 1;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_825A1CF8, supportPinataTagIsHiredHelp);

// supportPinataTagIsTotemPiece(tag): a tag of the totem class whose stats mark it a totem piece. Retail quirk: without
// a stats unit the original reads guest address 860 and lowers the word at address 8; natively that reads as no piece.
uint32_t supportPinataTagIsTotemPiece(int32_t tag) {
  if (supportPinataTagClassify(tag) != kClassTotemPiece) {
    return 0;
  }
  stats::statsManagerUnit_s* const unit = StatsOpen(tag);
  const stats::statsCommon_s* const stats = StatsData(unit);
  const uint32_t result = stats != nullptr ? stats::statsCommonGetIsTotemPiece(stats) : 0u;
  StatsClose(unit);
  return result;
}
DETIP_NATIVE(sub_825A1D70, supportPinataTagIsTotemPiece);

// supportPinataTagGetNumberOfLamps(tag): nonzero for the lamp tags (2224, 2228 to 2236 and 2249). Natively
// for a mod tag modelled on one too.
uint32_t supportPinataTagGetNumberOfLamps(int32_t tag) {
  switch (tags::BehaviourTag(tag)) {
    case 2224:
    case 2228:
    case 2229:
    case 2230:
    case 2231:
    case 2232:
    case 2233:
    case 2234:
    case 2235:
    case 2236:
    case 2249:
      return 1;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_825A1DE0, supportPinataTagGetNumberOfLamps);

// supportPinataTag_meIsDefaultName(tag): the tag's short name has "zz1" or "zz2" in it (a placeholder), which is
// how the Pinarctic's and the Dessert Desert's species are told; a mod's species is of the region its data names.
uint32_t supportPinataTag_meIsDefaultName(int32_t tag) {
  return tags::RegionOf(tag) != tags::Region::kMain ? 1u : 0u;
}
DETIP_NATIVE(sub_825A1E80, supportPinataTag_meIsDefaultName);

// supportPinataTagIsGardenFamilyHelper(tag): one of the four helpers who live in the garden with their family.
uint32_t supportPinataTagIsGardenFamilyHelper(int32_t tag) {
  switch (tag) {
    case 383:
    case 385:
    case 387:
    case 402:
      return 1;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_825A1EE8, supportPinataTagIsGardenFamilyHelper);

// An ordinary item (name guessed): a usable tag that is not a character (garden helpers, ruffian minions and the other
// story characters), not a totem piece, and not of the classes the original leaves out (3, 7, 23, 26, 29, 31 to 33,
// 37, 38, 41, 43 and 44).
uint32_t supportPinataTag_meIsOrdinaryItem(int32_t tag) {
  if (supportPinataTagIsUsable(tag) == 0) {
    return 0;
  }
  if (tag >= 641 && tag <= 644) {
    return 0;
  }
  if (supportPinataTagIsGardenFamilyHelper(tag) != 0) {
    return 0;
  }
  if ((tag >= 390 && tag <= 393) || tag == 403) {
    return 0;
  }
  if (tag > 917) {
    const int32_t sign = tags::BehaviourTag(tag);
    if (tag == 2162 || (sign > 2167 && sign <= 2169)) {
      return 0;
    }
  } else if (tag == 917 || tag == 173 || tag == 859 || tag == 906) {
    return 0;
  }
  if (supportPinataTagIsTotemPiece(tag) != 0) {
    return 0;
  }
  switch (supportPinataTagClassify(tag)) {
    case 3:
    case 7:
    case 23:
    case 26:
    case 29:
    case 31:
    case 32:
    case 33:
    case 37:
    case 38:
    case 41:
    case 43:
    case 44:
      return 0;
    default:
      return 1;
  }
}
DETIP_NATIVE(sub_825A1F68, supportPinataTag_meIsOrdinaryItem);

// supportPinataTagGetRuffianMinionTypeNumber(tag): the minion type (1 to 4) of a ruffian minion tag, 0 otherwise.
int32_t supportPinataTagGetRuffianMinionTypeNumber(int32_t tag) {
  switch (tag) {
    case 390:
      return 3;
    case 391:
      return 1;
    case 392:
      return 2;
    case 393:
      return 4;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_825A2110, supportPinataTagGetRuffianMinionTypeNumber);

// supportPinataTagIsUsable(tag): the tag's assets are in the game: a valid tag with stats whose model (or the models of
// the tags it is made of) exists. Each class checks it its own way. The stats aid is built first and not used, as in
// the original. Valid is a registry id (tags::IsTag: 1 to tags::End() - 1 but the sentinel 2,260; the original's
// 1 to 2,259).
int32_t supportPinataTagIsUsable(int32_t tag) {
  if (!tags::IsTag(tag)) {
    return 0;
  }
  stats::statsManagerUnit_s* const unit = StatsOpen(tag);
  const stats::statsCommon_s* const stats = StatsData(unit);
  char statsAid[kAidTextSize];
  stats::statsCommonGetStatsAidFromTag(tag, statsAid);
  int32_t usable = 0;
  if (stats != nullptr) {
    switch (supportPinataTagClassify(tag)) {
      case kClassAccessory: {
        char modelName[kAidTextSize];
        uint8_t aid[kAidSize];
        stats::statsAvatarAccessoryGetModelAid(stats::StatsAs<stats::statsAvatarAccessory_s>(stats), kDefaultModelTag, modelName);
        usable = static_cast<int32_t>(ModelExists(modelName, aid));
        break;
      }
      case kClassBifPlant:
      case kClassBifTree:
        usable = UsesOwnModel(stats) ? 1 : 0;
        break;
      case kClassEgg:
        usable = BothPartsUsable(stats);
        break;
      case kClassFertiliser:
      case kClassHouseBlock:
        usable = 1;
        break;
      case kClassProjectile: {
        char modelName[kAidTextSize];
        uint8_t aid[kAidSize];
        stats::statsCommonGetAid(stats, modelName, kProjectileModel);
        usable = static_cast<int32_t>(ModelExists(modelName, aid));
        break;
      }
      case kClassSeed:
        usable = TagAndPartUsable(stats);
        break;
      case kClassShopKeeper:
      case kClassVegetable:
        usable = libcmt::strstr(stats->assetModel, stats->name) != nullptr ? 1 : 0;
        break;
      default:
        usable = stats::statsCommonGetIsUsingOwnModel(stats);
        break;
    }
  }
  if (unit != nullptr) {
    StatsClose(unit);
  }
  return usable;
}
DETIP_NATIVE(sub_825A2168, supportPinataTagIsUsable);

// supportPinataTagChangeTagClass(tag): the seed of a tag: the tag named "supportPinataTag_Seed_<short name>". Retail
// quirk: the full name is printed through sprintf_s as its own format.
int32_t supportPinataTagChangeTagClass(int32_t tag) {
  char fullName[kNameBufferSize];
  char shortName[kNameBufferSize];
  char classAndName[kNameBufferSize];
  char result[kNameBufferSize];
  libcmt::sprintf_s(shortName, kNameBufferSize, kFormatString, supportPinataTagGetShortestName(tag));
  libcmt::sprintf_s(fullName, kNameBufferSize, kTagPrefix);
  libcmt::sprintf_s(classAndName, kNameBufferSize, kFormatJoin, kSeedName, shortName);
  libcmt::strncat_s(fullName, kNameBufferSize, classAndName, kNameBufferSize - 1);
  libcmt::sprintf_s(result, kNameBufferSize, fullName);
  return supportPinataTagGetFromName(result);
}
DETIP_NATIVE(sub_825A2440, supportPinataTagChangeTagClass);

// supportPinataTagIsGate(tag): one of the four gates of the gate class.
uint32_t supportPinataTagIsGate(int32_t tag) {
  if (supportPinataTagClassify(tag) != kClassGate) {
    return 0;
  }
  return tag == 974 || tag == 978 || tag == 987 || tag == 979 ? 1u : 0u;
}
DETIP_NATIVE(sub_825A24D8, supportPinataTagIsGate);

// supportPinataTagIsButterfly(tag): one of the ten butterfly animals.
uint32_t supportPinataTagIsButterfly(int32_t tag) {
  switch (tag) {
    case 10:
    case 12:
    case 14:
    case 55:
    case 83:
    case 93:
    case 95:
    case 100:
    case 131:
    case 137:
      return 1;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_825A2540, supportPinataTagIsButterfly);

// The tag counts towards the garden's tag limit (name guessed; the budget checks, the shops and the item makers ask).
// Natively a mod tag does as the one it is modelled on.
uint32_t supportPinataTag_meCountsTowardsTagLimit(int32_t tag) {
  switch (tags::BehaviourTag(tag)) {
    case 730:
    case 751:
    case 760:
    case 761:
    case 763:
    case 764:
    case 771:
    case 772:
    case 830:
    case 831:
    case 844:
    case 885:
    case 903:
    case 912:
    case 919:
    case 923:
    case 925:
    case 2224:
    case 2228:
    case 2230:
    case 2232:
    case 2234:
    case 2249:
      return 1;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_825A2778, supportPinataTag_meCountsTowardsTagLimit);

// supportPinataTagGetFirstSightingAudioCue(cue, tag): the audio cue played when the tag is first seen, copied to cue
// (128 characters), which is returned. Retail quirk: a tag without a stats unit reads guest address 2144 and lowers
// the word at 8; natively the cue is emptied then.
char* supportPinataTagGetFirstSightingAudioCue(char* cue, int32_t tag) {
  stats::statsManagerUnit_s* const unit = StatsOpen(tag);
  const stats::statsCommon_s* const stats = StatsData(unit);
  if (stats != nullptr) {
    libcmt::strncpy_s(cue, kAudioCueSize, stats::statsCommonGetFirstSightingAudioCue(stats), kAudioCueSize - 1);
  } else {
    cue[0] = '\0';
  }
  StatsClose(unit);
  return cue;
}
DETIP_NATIVE(sub_825A2B18, supportPinataTagGetFirstSightingAudioCue);

// supportPinataTagIsBait(tag): the tag is in the bait tag group (opened, asked and given back its use).
uint32_t supportPinataTagIsBait(int32_t tag) {
  uint8_t aid[kAidSize];
  game::gameAssetRefGetAid(kBaitTagGroup, aid);
  supportPinataTagGroup_Unit_s* const group = supportPinataTagGroupOpenAssetEx(aid, 1u);
  const int32_t inGroup = supportPinataTagGroupIsTagInGroup(tag, &group->tagGroup, 0xFFFFFFFFu);
  --group->referenceCount;
  return static_cast<uint32_t>(inGroup);
}
DETIP_NATIVE(sub_825A2B90, supportPinataTagIsBait);

// supportPinataTagDoesAnimalLikeBait(animalTag, baitTag): the bait is one of the targets of the animal's bait
// requirement.
int32_t supportPinataTagDoesAnimalLikeBait(int32_t animalTag, int32_t baitTag) {
  const requirements::reqAnimal_Structure_s* bait = nullptr;
  requirements::requirementsManagerUnit_s* const unit = requirements::requirementsManagerOpen(animalTag);
  if (unit != nullptr) {
    bait = unit->requirements[kReqBait];
    RequirementsClose(unit);
  }
  return requirements::requirementGetIsItemATargetOf(bait, baitTag, 0u);
}
DETIP_NATIVE(sub_825A2C00, supportPinataTagDoesAnimalLikeBait);

// supportPinataTag_meCanAppear(tag, ignoreStats): in the just for fun mode, an animal with no just for fun requirement
// may appear when ignoreStats is set or its stats do not ask for one. Retail quirk: without stats the original reads
// guest address 2300; natively that reads as not asking.
uint32_t supportPinataTag_meCanAppear(int32_t tag, uint32_t ignoreStats) {
  if (player::playerInstGetJustForFunFlag() == 0) {
    return 0;
  }
  if (supportPinataTagClassify(tag) != 0) {
    return 0;
  }
  requirements::requirementsManagerUnit_s* const unit = requirements::requirementsManagerOpen(tag);
  if (unit != nullptr) {
    const bool hasAny = unit->justForFun5 != nullptr;
    RequirementsClose(unit);
    if (hasAny) {
      return 0;
    }
  }
  if (ignoreStats != 0) {
    return 1;
  }
  stats::statsManagerUnit_s* const statsUnit = StatsOpen(tag);
  const stats::statsCommon_s* const stats = StatsData(statsUnit);
  const int32_t appears = stats != nullptr ? stats::statsCommonGetAppearsWithoutRequirement(stats) : 0;
  StatsClose(statsUnit);
  return appears == 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_825A2C60, supportPinataTag_meCanAppear);

// A tag group's fields other modules read inline (native only): its use count (+8), its tags (+12, a
// supportPinataTagGroupEntry_s each) with their size (+24) and count (+28), and the value its asset sets (+52).
uint32_t* supportPinataTagGroupGetUses(supportPinataTagGroup_Unit_s* group) {
  return reinterpret_cast<uint32_t*>(&group->referenceCount);
}

const uint8_t* supportPinataTagGroupGetTags(const supportPinataTagGroup_Unit_s* group) {
  return group->tagGroup.base;
}

uint16_t supportPinataTagGroupGetTagSize(const supportPinataTagGroup_Unit_s* group) {
  return group->tagGroup.blockSize;
}

uint16_t supportPinataTagGroupGetTagCount(const supportPinataTagGroup_Unit_s* group) {
  return group->tagGroup.listSize;
}

int32_t supportPinataTagGroupGetCurrent(const supportPinataTagGroup_Unit_s* group) {
  return group->linkIndex;
}

const ds::dsList2_s* supportPinataTagGroupUnitGetGroup(const supportPinataTagGroup_Unit_s* group) {
  return &group->tagGroup;
}

}  // namespace detip::native::support
