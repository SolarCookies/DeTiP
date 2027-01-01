// generator2_peek, native: the history of animals that left (its list of remembered animals, which the original makes
// with generator2PeekCreate), an animal remembered and given back to a new visitor, and the peek's tick that may create
// an animal of a level, and their serialisers.

#include <algorithm>
#include <cstdint>

#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal.h"
#include "game/generator2/generator2.h"
#include "game/generator2/generator2_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/requirements/requirements.h"
#include "game/serialise/serialise.h"
#include "ml/ml_fpu.h"
#include "core/native.h"

namespace detip::native::generator2 {

namespace {

namespace fpu = ml::fpu;

constexpr float kSecondsPerDay = 86400.0f;  // 0x821611B0
constexpr float kSecondsPerHour = 3600.0f;  // 0x8216144C
constexpr float kNoTime = -1.0f;            // a free entry's stamp, 0x820F5ABC
constexpr uint32_t kStatPeekedReturn = 9321;  // the player stat set when a remembered animal comes back
constexpr uint8_t kWildcardBit = 0x80;
constexpr uint8_t kSwitchIdMask = 0x7F;

// The most candidates generator2PeekApplyToAnimal keeps: what its frame has room for (from +96 of 224 bytes).
constexpr uint32_t kMaxCandidates = 32;

// The two species a player must have reached a stage of first (the player message 646 asks for stat 9180, 3 or more).
constexpr int32_t kTagGated = 65;
constexpr int32_t kTagGatedOther = 140;
constexpr uint32_t kMsgPlayerStat = 646;
constexpr uint32_t kStatGatedSpecies = 9180;
constexpr uint32_t kGatedStage = 3;

// A tag's requirement that is set only for a variant (the manager unit's +100).
constexpr uint32_t kReqVariant = 25;

// A peeked visitor's create list kinds: walking on, or peeking.
constexpr uint32_t kKindWalkOn = 1;
constexpr uint32_t kKindPeek = 2;

// Whether animals of a species are remembered. A mod's are not (PeekSpeciesIndex has no number for them): one that leaves
// is forgotten, and every visitor of the species is a new one.
bool IsRemembered(int32_t tag) {
  return tag < tags::kBaseEnd;
}

// The first entry of a species in the history.
generator2PeekAnimalInfo_s* SpeciesEntries(const generator2History_s* history, int32_t tag) {
  const uint32_t index = PeekSpeciesIndex(tag);
  const uint32_t offset = index * static_cast<uint32_t>(history->animalInfoList.blockSize) * static_cast<uint32_t>(history->maxEntriesPerAnimalClass);
  return reinterpret_cast<generator2PeekAnimalInfo_s*>(history->animalInfoList.base.get() + offset);
}

// A species' level as the tick counts it: at most 10.
int32_t LevelOf(const generator2ActivationData_s& species) {
  return std::min(static_cast<int32_t>(kPeekLevels), species.animalLevel);
}

}  // namespace

// generator2PeekCreate(settings): a new history from its settings: the two chances and the entries per species
// copied, the played seconds an entry must be old (days and hours), and its list of entries made (the entries per
// species times the scene's scale), every entry free.
generator2History_s* generator2PeekCreate(const generator2HistorySettings_s* settings) {
  auto* history = static_cast<generator2History_s*>(gl::glMemAlloc(sizeof(generator2History_s)));
  history->returningAnimalProbability = settings->returningAnimalProbability;
  history->fullClassReplacementProbability = settings->fullClassReplacementProbability;
  const int32_t entriesPer = settings->maxEntriesPerAnimalClass;
  history->maxEntriesPerAnimalClass = entriesPer;
  const float days = static_cast<float>(settings->days);
  const float hours = static_cast<float>(settings->hours);
  const uint32_t count = static_cast<uint32_t>(entriesPer) * PeekEntryScale();
  history->timeDelayPlayedSecs = hours * kSecondsPerHour + days * kSecondsPerDay;
  ds::dsList2ConstructX(&history->animalInfoList, sizeof(generator2PeekAnimalInfo_s), static_cast<int32_t>(count), 1);
  auto* entry = reinterpret_cast<generator2PeekAnimalInfo_s*>(history->animalInfoList.base.get());
  auto* top = reinterpret_cast<generator2PeekAnimalInfo_s*>(history->animalInfoList.top.get());
  for (; entry < top; ++entry) {
    entry->timestampPlayedSecs = kNoTime;
  }
  return history;
}
DETIP_NATIVE(sub_824EDF40, generator2PeekCreate);

// generator2PeekAddAnimal(history, scene, tag, name, unused, isWildcard, switchId, variantColour, creationPlayedTime)
// (name proposed): an animal that left remembered in its species' entries: the first free one, else (by the
// replacement chance) a random one, stamped with the garden's played seconds, its name, creation time, wildcard and
// colour. Retail quirk kept: the random entry is counted from the end of the species' entries, not their start, so it
// lands in the next species' entries (past the list for the last species).
void generator2PeekAddAnimal(generator2History_s* history, const app::appScene_s* scene, int32_t tag, const char16_t* name, uint32_t unused, uint32_t isWildcard, uint32_t switchId, uint32_t variantColour, float creationPlayedTime) {
  static_cast<void>(unused);
  if (!IsRemembered(tag)) {
    return;
  }
  generator2PeekAnimalInfo_s* first = SpeciesEntries(history, tag);
  generator2PeekAnimalInfo_s* end = first + history->maxEntriesPerAnimalClass;
  generator2PeekAnimalInfo_s* entry = first;
  generator2PeekAnimalInfo_s* found = nullptr;
  for (; entry < end; ++entry) {
    if (entry->timestampPlayedSecs == kNoTime) {
      found = entry;
      break;
    }
  }
  if (found == nullptr) {
    const float roll = RandomUnit();
    if (roll > history->fullClassReplacementProbability) {
      return;
    }
    const float count = static_cast<float>(history->maxEntriesPerAnimalClass);
    const float pick = RandomUnit();
    found = entry + fpu::ConvertToInt32TowardZero(pick * count);
  }
  found->timestampPlayedSecs = garden::gardenMainGetPlayedSeconds(scene::scenePinataGetGardenMain(app::appSceneGetPinata(scene)));
  libcmt::wcsncpy_s(found->userDefinedName, kPeekNameChars, name, kPeekNameChars - 1);
  const uint32_t packed = (switchId & kSwitchIdMask) | ((isWildcard << 7) & 0xFFFFFF80u);
  found->creationPlayedTime = creationPlayedTime;
  found->wildcard = static_cast<uint8_t>(packed);
  found->variantColour = static_cast<int8_t>(variantColour);
}
DETIP_NATIVE(sub_824EE030, generator2PeekAddAnimal);

// generator2PeekApplyToAnimal(history, gardenMain, avatar) (name proposed): by the history's returning chance, a new
// visitor becomes one that left before: a random one of its species' entries old enough gives it its name, creation
// time, wildcard and variant colour, is freed, and sets the player stat of a returning animal. Natively at most 32
// candidates are kept, as many as the original's frame has room for; past that the original writes over its own frame.
void generator2PeekApplyToAnimal(generator2History_s* history, const garden::gardenMain_s* gardenMain, avatar::avatarInst_s* avatar) {
  if (!IsRemembered(avatar::avatarInstGetTag(avatar))) {
    return;
  }
  const float roll = RandomUnit();
  if (roll > history->returningAnimalProbability) {
    return;
  }
  generator2PeekAnimalInfo_s* first = SpeciesEntries(history, avatar::avatarInstGetTag(avatar));
  generator2PeekAnimalInfo_s* end = first + history->maxEntriesPerAnimalClass;
  generator2PeekAnimalInfo_s* candidates[kMaxCandidates];
  uint32_t count = 0;
  for (generator2PeekAnimalInfo_s* entry = first; entry < end && count < kMaxCandidates; ++entry) {
    const float stamp = entry->timestampPlayedSecs;
    if (stamp == kNoTime) {
      continue;
    }
    if (garden::gardenMainGetPlayedSeconds(gardenMain) - stamp < history->timeDelayPlayedSecs) {
      continue;
    }
    candidates[count] = entry;
    ++count;
  }
  if (count == 0) {
    return;
  }
  const float choices = static_cast<float>(static_cast<int32_t>(count));
  const float pick = RandomUnit();
  pinatajuice::pinatajuiceInst_s* juice = avatar::avatarInstGetJuice(avatar);
  auto* body = reinterpret_cast<entity::entityBodyPinataAnimalInst_s*>(avatar::avatarInstGetBody(avatar));
  generator2PeekAnimalInfo_s* chosen = candidates[fpu::ConvertToInt32TowardZero(pick * choices)];
  pinatajuice::pinatajuiceSetUserDefinedName(juice, chosen->userDefinedName);
  juice->creationPlayedTime = chosen->creationPlayedTime;
  if ((chosen->wildcard & kWildcardBit) != 0) {
    entity::entityBodyPinataAnimalSetIsWildcard(body, chosen->wildcard & kSwitchIdMask);
  }
  const int32_t colour = chosen->variantColour;
  if (colour >= 0) {
    entity::entityBodyPinataAnimalSetVariantColour(body, colour);
    pinataactor::PinataActorOf(avatar)->variantColBlendTimer = 1.0f;
  }
  chosen->timestampPlayedSecs = kNoTime;
  support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatPeekedReturn);
}
DETIP_NATIVE(sub_824EE1E0, generator2PeekApplyToAnimal);

// generator2PeekTickCreateAnimal(gardenMain, generator, peek, activeList): by the peek's chance (not just for fun), a
// visitor put on the create list: a level picked by the weights of the levels that have a usable species not yet
// activated, then from a random species on, the first usable one of that level that is not a variant of its base
// species. Species 65 and 140 also need the local player's stat 9180 at 3 or more. It walks on or peeks (an even
// chance). Returns 1 once a species is picked (also when the stat holds it back or there is no local player), else 0.
//
// Retail quirk: a species of level 0 or less is counted at its level less one, below the counts in the original's frame
// (where the words it adds to are the frame's own); natively those counts are dropped.
uint32_t generator2PeekTickCreateAnimal(garden::gardenMain_s* gardenMain, generator2Generator_s* generator, const generator2Peek_s* peek, const generator2ActiveList_s* activeList) {
  const float chance = RandomUnit();
  if (chance > peek->peekChance) {
    return 0;
  }
  if (player::playerInstGetJustForFunFlag() != 0) {
    return 0;
  }
  int32_t counts[kPeekLevels] = {};
  for (const generator2ActivationData_s& species : ActiveSpecies(activeList)) {
    if (species.isUsable == 0 || species.isActivated != 0) {
      continue;
    }
    const int32_t level = LevelOf(species) - 1;
    if (level >= 0) {
      ++counts[level];
    }
  }
  int32_t total = 0;
  for (uint32_t level = 0; level < kPeekLevels; ++level) {
    if (counts[level] != 0) {
      total += peek->levelChances[level];
    }
  }
  if (total <= 0) {
    return 0;
  }
  const float weightTotal = static_cast<float>(total);
  int32_t remaining = fpu::ConvertToInt32TowardZero(RandomUnit() * weightTotal);
  int32_t chosen = -1;
  do {
    ++chosen;
    if (counts[chosen] != 0) {
      remaining -= peek->levelChances[chosen];
    }
  } while (remaining >= 0);

  const int32_t start = fpu::ConvertToInt32TowardZero(RandomUnit() * SpeciesCountFloat());
  int32_t index = start;
  const generator2ActivationData_s* species = nullptr;
  bool found = false;
  do {
    species = &activeList->activeData[index];
    if (species->isUsable != 0 && chosen == LevelOf(*species) - 1) {
      requirements::requirementsManagerUnit_s* unit = requirements::requirementsManagerOpen(species->tag);
      if (unit == nullptr) {
        found = true;
        break;
      }
      const int32_t speciesTag = unit->tag;
      const bool variant = support::supportPinataAnimalGetBaseTag(speciesTag) == speciesTag && unit->requirements[kReqVariant] != nullptr;
      --unit->refCount;
      if (!variant) {
        found = true;
        break;
      }
    }
    ++index;
    if (index >= static_cast<int32_t>(tags::SpeciesCount())) {
      index = 0;
    }
  } while (index != start);
  if (!found) {
    return 0;
  }

  const int32_t tag = species->tag;
  if (tag == kTagGated || tag == kTagGatedOther) {
    player::playerInst_s* player = player::playerInstGetLocalPlayer();
    if (player == nullptr) {
      return 1;
    }
    generator2QueryMsg_s msg;
    obj::objMsgInit(&msg.header, kMsgPlayerStat);
    msg.subject = kStatGatedSpecies;
    msg.answer = 0;
    player::playerInstSendMessage(player, &msg);
    if (msg.answer < kGatedStage) {
      return 1;
    }
  }
  const float roll = RandomUnit();
  const uint32_t kind = roll < 0.5f ? kKindWalkOn : kKindPeek;
  generator2CreateListAdd(generator, gardenMain, tag, kind);
  return 1;
}
DETIP_NATIVE(sub_824EE898, generator2PeekTickCreateAnimal);

// generator2Peek_Serialise(stream, peek): the chance, then the ten level chances in a serialising loop. Returns 1.
int32_t generator2Peek_Serialise(serialise::serialiseStream_s* stream, generator2Peek_s* peek) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(generator2Peek_s));
  RWFloat(stream, &peek->peekChance, "peekChance");
  stream->isSerialisingLoop = 1;
  for (int32_t& chance : peek->levelChances) {
    RWInt(stream, &chance, "levelChances");
  }
  stream->isSerialisingLoop = 0;
  return 1;
}
DETIP_NATIVE(sub_824EEC18, generator2Peek_Serialise);

// generator2PeekAnimalInfo_Serialise(stream, info): the stamp, the name as a block of big endian wide characters (its
// result not kept), the creation time, and the wildcard flag, switch id and variant colour as 1, 7 and 8 bits of the
// guest's half word (the wildcard byte high, the colour low). Returns 1.
int32_t generator2PeekAnimalInfo_Serialise(serialise::serialiseStream_s* stream, generator2PeekAnimalInfo_s* info) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(generator2PeekAnimalInfo_s));
  RWFloat(stream, &info->timestampPlayedSecs, "timestampPlayedSecs");
  RWBlockArray(stream, info->userDefinedName, kPeekNameChars, "userDefinedName");
  RWFloat(stream, &info->creationPlayedTime, "creationPlayedTime");
  uint32_t bits = (static_cast<uint32_t>(info->wildcard) << 8) | static_cast<uint8_t>(info->variantColour);
  const uint32_t wildcard = serialiseStreamRW_BitsX(stream, bits >> 15, 1, "isWildcard");
  bits = (bits & 0x7FFFu) | ((wildcard << 15) & 0x8000u);
  const uint32_t switchId = serialiseStreamRW_BitsX(stream, (bits >> 8) & 0x7Fu, 7, "wildcardSwitchId");
  bits = (bits & 0x80FFu) | ((switchId << 8) & 0x7F00u);
  info->wildcard = static_cast<uint8_t>(bits >> 8);
  const uint32_t colour = serialiseStreamRW_BitsX(stream, bits & 0xFFu, 8, "variantColour");
  info->variantColour = static_cast<int8_t>(static_cast<uint8_t>(colour));
  return 1;
}
DETIP_NATIVE(sub_824EE718, generator2PeekAnimalInfo_Serialise);

// generator2History_Serialise(stream, history): the previous residents' history as a structure: its list of peek
// entries, each serialised, then the entries per class, the two probabilities and the delay. A failed begin clears a
// read history and fails the stream; the end's result is not kept. Returns 1.
int32_t generator2History_Serialise(serialise::serialiseStream_s* stream, generator2History_s* history) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(generator2History_s));
  if (serialiseStreamRW_BeginStructureX(stream, history, "previousResident", kNodeSubStructure, 0) == 0) {
    if (stream->streamType == kStreamRead && history != nullptr) {
      gl::glMemClear1(history, 0, sizeof(generator2History_s));
    }
    stream->success = 0;
    return 1;
  }
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(generator2History_s));
  for (uint8_t* info = ds::dsList2SerialiseInitX(stream, &history->animalInfoList, sizeof(generator2PeekAnimalInfo_s), "animalInfoList"); info != nullptr; info = ds::dsList2SerialiseLoopX(stream, &history->animalInfoList, info)) {
    generator2PeekAnimalInfo_Serialise(stream, reinterpret_cast<generator2PeekAnimalInfo_s*>(info));
  }
  RWInt(stream, &history->maxEntriesPerAnimalClass, "maxEntriesPerAnimalClass");
  RWFloat(stream, &history->fullClassReplacementProbability, "fullClassReplacementProbability");
  RWFloat(stream, &history->returningAnimalProbability, "returningAnimalProbability");
  RWFloat(stream, &history->timeDelayPlayedSecs, "timeDelayPlayedSecs");
  serialiseStreamRW_EndStructureX2(stream);
  return 1;
}
DETIP_NATIVE(sub_824EE4B8, generator2History_Serialise);

}  // namespace detip::native::generator2
