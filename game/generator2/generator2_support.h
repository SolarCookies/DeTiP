#pragma once

// generator2, native: what the visitor generator's files share beyond its types: the species lookup every function
// inlines, the thread's random unit, the player whose stats count, and the next slot time the generator and the visit
// both work out.

#include <algorithm>
#include <cstdint>
#include <span>

#include "game/app/app_trap_areas.h"
#include "game/generator2/generator2_pending.h"
#include "game/generator2/generator2_types.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "game/tags/tags.h"
#include "ml/ml_fpu.h"

namespace detip::native::generator2 {

namespace constant {

inline constexpr float kZero = 0.0f;    // 0x8215C724
inline constexpr float kOne = 1.0f;     // 0x8215C734
inline constexpr float kTwo = 2.0f;     // 0x820E6F80
inline constexpr float kMinute = 60.0f;  // 0x821611C0

}  // namespace constant

// The structure node types of the visitor generator's serialisers (the guest's serialiseTreeNodeTypeGetSerialiseFunction
// table), as the original loads them: negative numbers whose low half word is the type.
inline constexpr uint32_t kNodeActivationData = 0xFFFFB799;     // -18535
inline constexpr uint32_t kNodeResidentData = 0xFFFFB79A;       // -18534
inline constexpr uint32_t kNodeActiveList = 0xFFFFB79B;         // -18533
inline constexpr uint32_t kNodeActiveListRuntime = 0xFFFFB79C;  // -18532
inline constexpr uint32_t kNodeGenerator = 0xFFFFB79D;          // -18531
inline constexpr uint32_t kNodeGeneratorRuntime = 0xFFFFB79E;   // -18530
inline constexpr uint32_t kNodeHistoryMan = 0xFFFFB79F;         // -18529
inline constexpr uint32_t kNodePeekAnimalInfo = 0xFFFFB7A0;     // -18528
inline constexpr uint32_t kNodePeek = 0xFFFFB7A1;               // -18527
inline constexpr uint32_t kNodeSlot = 0xFFFFB7A2;               // -18526
inline constexpr uint32_t kNodeSlotLevelChances = 0xFFFFB7A3;   // -18525
inline constexpr uint32_t kNodeVisit = 0xFFFFB7A4;              // -18524
inline constexpr uint32_t kNodeVisitRuntime = 0xFFFFB7A5;       // -18523
inline constexpr uint32_t kNodeResidentMemory = 0xFFFFB3E6;     // -19482, a requirementsMemoryUnit_s
inline constexpr uint32_t kNodeSubStructure = 19;               // a structure inside its owner's, not registered
inline constexpr const char* kNameResidentMemory = "memory";

// supportPinataTagClassify's class of the animals, the only species the active list holds.
inline constexpr int32_t kClassAnimal = 0;

// The scene counter's filter for the visitors counted towards a slot time: the guest's empty filter at 0x820DA08C,
// which asks nothing.
inline constexpr scene::scenePinataSearchFlags_s kCountFilter = {0, 0, 0};

// An avatar as the object it is: its instance starts with its objInst_s.
inline obj::objInst_s* AsObjInst(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<obj::objInst_s*>(avatar);
}

// The generator runs the trap areas (docs/native_budget.md 2.7) as the beta ran its tutorial's scenes (starting animals,
// the worm and slot timers its runtime still names for the tutorial).
inline bool IsTrapAreaScene(int32_t sceneId) {
  return app::IsTrapArea(sceneId);
}

// Every species' activation data, by species index.
inline std::span<generator2ActivationData_s> ActiveSpecies(const generator2ActiveList_s* activeList) {
  return {activeList->activeData.get(), tags::SpeciesCount()};
}

// The number of species as the generator's random picks scale it (the guest's 166.0f at 0x82161CD8).
inline float SpeciesCountFloat() {
  return static_cast<float>(tags::SpeciesCount());
}

// The activation data of a tag, before any check (the guest's tag - 3; natively the tag's species index).
inline generator2ActivationData_s* SpeciesEntry(const generator2ActiveList_s* activeList, int32_t tag) {
  return activeList->activeData.get() + tags::SpeciesOf(tag);
}

// The species' activation data when it is an animal and usable, else null (inlined everywhere; the original's test of
// the entry against address 0 is the null test).
inline generator2ActivationData_s* Species(const generator2ActiveList_s* activeList, int32_t tag) {
  if (support::supportPinataTagClassify(tag) != kClassAnimal) {
    return nullptr;
  }
  generator2ActivationData_s* entry = SpeciesEntry(activeList, tag);
  if (entry->isUsable == 0) {
    return nullptr;
  }
  return entry;
}

using ml::RandomUnit;

// The player whose stats count, as the original inlines it: the tutorial player in the tutorial or just for fun when
// there is one, else the local player.
inline player::playerInst_s* StatsPlayer() {
  player::playerInst_s* tutorial = nullptr;
  if (player::playerInstGetTutorialFlag() != 0 || player::playerInstGetJustForFunFlag() != 0) {
    tutorial = player::playerInstGetTutorialPlayer();
  }
  return tutorial != nullptr ? tutorial : player::playerInstGetLocalPlayer();
}

// The seconds to the next slot as the generator and the visit work them out: the mean slot time goes from the empty
// garden's to the full one's with the share of a full garden's animals in the scene (no more than all), times a random
// factor of 1 give or take the time random factor, in minutes. unit is the random number in 0..1.
inline float NextSlotSeconds(int32_t animals, int32_t fullNumAnimals, int32_t emptyMeanSlotTime, int32_t fullMeanSlotTime, float factor, float unit) {
  namespace fpu = ml::fpu;
  const float ratio = static_cast<float>(animals) / static_cast<float>(fullNumAnimals);
  const float full = std::min(1.0f, ratio);
  const float fullTime = static_cast<float>(fullMeanSlotTime);
  const float emptyTime = static_cast<float>(emptyMeanSlotTime);
  const float spread = unit * factor * 2.0f - factor + 1.0f;
  const float mean = (1.0f - full) * emptyTime + fullTime * full;
  return mean * spread * constant::kMinute;
}

// The visitors of a scene the slot times count (scenePinataCount_meCountSceneObjects with the count filter and the
// six stack words the original stores: 0, 0, 10, 1, 0, 0).
inline int32_t CountVisitors(int32_t sceneId) {
  return scene::scenePinataCount_meCountSceneObjects(sceneId, 1, 0, &kCountFilter, 0u, 0u, 1u, 0u, 0u, 0u, 10u, 1u, 0u, 0u);
}

}  // namespace detip::native::generator2
