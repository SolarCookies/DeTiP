#pragma once

// tags_dormant_lists, native only: the places a garden's other objects have for its dormant ones (docs/native_tags.md
// 3.6). When something leaves a garden, the game takes it out of every list that names it, so whoever walks a list expects
// something in each place of it. An object that is not made because its mod is missing never leaves: its places are
// taken out of the read save instead, before anything is made of it, with the counts that go with them.
//
// A single pointer to such an object is read as none, as the game reads any pointer to what is not in the save.

#include <cstdint>
#include <set>
#include <vector>

#include "game/serialise/serialise_types.h"

namespace detip::native::tags {

// The sections that will be dormant (their push nodes) and the numbers their structures are pointed to by.
struct DormantSections {
  std::set<const serialise::serialiseTreeNode_s*> pushes;
  std::set<uint32_t> numbers;
};

// Every place in a list that names a dormant object taken out of the sections that are read. Returns how many.
uint32_t TakeOutOfLists(serialise::serialiseTreeNode_s* sections, const DormantSections& dormant);

// The numbers of the animals' strategies that name a dormant object in a single pointer: each may be in the middle of
// something with it, and has to find something else to do (entityStrategyPinataAnimalLostSomeone).
std::vector<uint32_t> StrategiesThatLost(const serialise::serialiseTreeNode_s* sections, const DormantSections& dormant);

// The number of the animal's strategy a section holds, 0 for none.
uint32_t StrategyOf(const serialise::serialiseTreeNode_s& section);

// A food source, by its number, that dormant animals were after: how many of its uses are theirs, and whether one had claimed it.
struct LeftMeal {
  uint32_t food = 0;
  uint32_t uses = 0;
  bool claimed = false;
};

// The meals of the dormant animals, which forget them: the food is there without them, and may be gone when they are back.
std::vector<LeftMeal> LeaveMeals(serialise::serialiseTreeNode_s* sections, const DormantSections& dormant);

}  // namespace detip::native::tags
