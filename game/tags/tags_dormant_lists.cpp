// tags_dormant_lists, native only: the places a garden's other objects have for its dormant ones, taken out of the read
// save. See tags_dormant_lists.h.

#include "game/tags/tags_dormant_lists.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <map>

#include "game/avatar/avatar_types.h"
#include "game/serialise/serialise.h"
#include "game/skeleton/skeleton.h"

namespace detip::native::tags {

namespace {

using serialise::serialiseTreeNode_s;
using Link = Ptr<serialiseTreeNode_s>;

// The names the list serialisers give their nodes (ds_serialise.cpp).
constexpr const char* kPlaceName = "ListItem";
constexpr const char* kListSizeName = "listSize";
constexpr const char* kNextName = "_nextPtr";
constexpr const char* kPreviousName = "_prevPtr";

// The lists whose places are more than the thing they name, which the game leaves in when it goes: who uses an entrance's
// target, and the journal's pages back.
constexpr std::array kKeptLists{"inUse", "history"};

// An animal's paths, the newest last. The first place is always there, and names nothing when the animal is on none.
constexpr const char* kPathListName = "pathList";
constexpr std::array kPathNodeNames{"_currentNodeIdx", "perchIdx"};
constexpr const char* kPathOccupiedName = "_isOccupied";

// The animals on a branch of a path, and what the branch keeps beside them.
constexpr const char* kOccupantsName = "occupiedList";
constexpr const char* kFreePlacesName = "freeCount";
constexpr const char* kTakesOccupantsName = "allowNewOccupants";
constexpr const char* kDirectionName = "currentDirection";

// The lists that are gone through one place at a time, with the number of the place that is next.
struct SteppedList {
  const char* list;
  const char* next;
};
constexpr std::array kSteppedLists{SteppedList{"itemList", "itemIndex"}, SteppedList{"targetList", "targetIndex"}, SteppedList{"avatarList", "listIndex"}};

// The lists whose places are linked to each other: a place's node type, and the count kept beside its list, if any.
struct LinkedPlace {
  uint16_t type;
  const char* count;
};
constexpr uint16_t kListNodeType = 1003;
constexpr std::array kLinkedPlaces{
    LinkedPlace{14309, nullptr},           // what an animal remembers of another
    LinkedPlace{39018, "activatedCount"},  // a trigger something stands in
    LinkedPlace{39019, "activatorCount"},  // what stands in a trigger
    LinkedPlace{40007, nullptr},           // Dastardos' flowers
    LinkedPlace{40009, nullptr},           // who drives him off
    LinkedPlace{40011, nullptr},           // the pests he rewards
    LinkedPlace{40012, nullptr},           // the sick
};

// The node of an animal's strategy (kDefIdStrategyPinataAnimal, the class's node type).
constexpr uint16_t kStrategyType = 10111;

// A food source, and who claimed it.
constexpr uint16_t kFoodSourceType = 39006;
constexpr const char* kClaimedByName = "claimedBy";

// The food sources an animal's strategy names, each with whether it is counted among the source's uses.
struct FoodUse {
  const char* food;
  const char* counted;
};
constexpr std::array kFoodUses{FoodUse{"foodSource", "hasOpenedFoodSourceRef"}, FoodUse{"intendedFoodSource", "hasOpenedIntendedFoodSourceRef"}};

uint16_t HashOf(const char* name) {
  return static_cast<uint16_t>(skeleton::meGetVariableNameHash(name));
}

bool IsNamed(const serialiseTreeNode_s& node, const char* name) {
  return node.variableNameHash == HashOf(name);
}

template <size_t kCount>
bool IsNamedOneOf(const serialiseTreeNode_s& node, const std::array<const char*, kCount>& names) {
  return std::any_of(names.begin(), names.end(), [&node](const char* name) { return IsNamed(node, name); });
}

uint32_t WordOf(const serialiseTreeNode_s& node) {
  uint32_t word = 0;
  if (node.data != nullptr) {
    std::memcpy(&word, node.data.get(), sizeof(word));
  }
  return word;
}

void SetWord(serialiseTreeNode_s* node, uint32_t word) {
  if (node != nullptr && node->data != nullptr) {
    std::memcpy(node->data.get(), &word, sizeof(word));
  }
}

serialiseTreeNode_s* ChildNamed(const serialiseTreeNode_s& parent, const char* name) {
  const uint16_t hash = HashOf(name);
  for (serialiseTreeNode_s* child = parent.firstChild; child != nullptr; child = child->nextSibling) {
    if (child->variableNameHash == hash) {
      return child;
    }
  }
  return nullptr;
}

// The first node of a type under a place.
const serialiseTreeNode_s* FindType(const serialiseTreeNode_s& parent, uint16_t type) {
  for (const serialiseTreeNode_s* child = parent.firstChild; child != nullptr; child = child->nextSibling) {
    if (child->type == type) {
      return child;
    }
    if (const serialiseTreeNode_s* const found = FindType(*child, type); found != nullptr) {
      return found;
    }
  }
  return nullptr;
}

// Whether a place names a dormant object, in itself and not in a list of its own.
bool NamesDormant(const serialiseTreeNode_s& place, const DormantSections& dormant) {
  for (const serialiseTreeNode_s* child = place.firstChild; child != nullptr; child = child->nextSibling) {
    const bool names = child->type == serialise::kNodePointerRef ? dormant.numbers.contains(WordOf(*child)) : !IsNamed(*child, kPlaceName) && NamesDormant(*child, dormant);
    if (names) {
      return true;
    }
  }
  return false;
}

class Remover {
 public:
  Remover(serialiseTreeNode_s* sections, const DormantSections& dormant) : sections_(sections), dormant_(dormant) {}

  uint32_t Run() {
    ForEachLiveSection([this](serialiseTreeNode_s* section) { VisitLists(section); });
    if (!unlinked_.empty()) {
      ForEachLiveSection([this](serialiseTreeNode_s* section) { JoinLinks(section); });
    }
    return removed_;
  }

 private:
  // A linked place that was taken out: the numbers of those it was between.
  struct Neighbours {
    uint32_t previous = 0;
    uint32_t next = 0;
  };

  template <typename Visit>
  void ForEachLiveSection(const Visit& visit) const {
    for (serialiseTreeNode_s* section = sections_->firstChild; section != nullptr; section = section->nextSibling) {
      if (!dormant_.pushes.contains(section)) {
        visit(section);
      }
    }
  }

  // Every list under a node: the header of one is followed by its places, or by a push that holds them.
  void VisitLists(serialiseTreeNode_s* parent) {
    for (serialiseTreeNode_s* child = parent->firstChild; child != nullptr; child = child->nextSibling) {
      if (child->type == serialise::kNodeStructurePush) {
        TakeOutLinked(parent, child);
      } else if (child->type == serialise::kNodeStructure && ChildNamed(*child, kListSizeName) != nullptr) {
        TakeOutPlaces(parent, child);
      }
      VisitLists(child);
    }
  }

  void TakeOutPlaces(serialiseTreeNode_s* owner, serialiseTreeNode_s* header) {
    if (header->nextSibling == nullptr || IsNamedOneOf(*header, kKeptLists)) {
      return;
    }
    const bool pushed = header->nextSibling->type == serialise::kNodeStructurePush;
    Link* link = pushed ? &header->nextSibling->firstChild : &header->nextSibling;
    const SteppedList* const stepped = SteppedListOf(*header);
    serialiseTreeNode_s* const next = stepped != nullptr ? ChildNamed(*owner, stepped->next) : nullptr;
    const uint32_t nextPlace = next != nullptr ? WordOf(*next) : 0;
    uint32_t taken = 0;
    uint32_t takenBeforeNext = 0;
    uint32_t left = 0;
    for (uint32_t place = 0; *link != nullptr && IsNamed(**link, kPlaceName); ++place) {
      serialiseTreeNode_s* const node = *link;
      if (!NamesDormant(*node, dormant_) || (IsNamed(*header, kPathListName) && LeavePath(node, place))) {
        ++left;
        link = &node->nextSibling;
        continue;
      }
      *link = node->nextSibling;
      ++taken;
      takenBeforeNext += place < nextPlace ? 1u : 0u;
    }
    if (taken == 0) {
      return;
    }
    removed_ += taken;
    SetWord(ChildNamed(*header, kListSizeName), left);
    if (pushed && left == 0) {
      header->nextSibling = header->nextSibling->nextSibling;  // an empty list has no push
    }
    if (next != nullptr) {
      SetWord(next, std::min(nextPlace - takenBeforeNext, left != 0 ? left - 1 : 0));
    }
    if (IsNamed(*header, kOccupantsName)) {
      FreeBranch(*owner, taken, left == 0);
    }
  }

  // The first of an animal's paths stays and leads nowhere, as it does for one that is on none. Whether it is the first.
  static bool LeavePath(serialiseTreeNode_s* path, uint32_t place) {
    if (place != 0) {
      return false;
    }
    for (const char* const name : kPathNodeNames) {
      SetWord(ChildNamed(*path, name), static_cast<uint32_t>(-1));
    }
    SetWord(ChildNamed(*path, kPathOccupiedName), 0);
    return true;
  }

  // The places of a path's branch that are free again. An empty branch is open both ways
  // (avatarVertexPathBranchUpdateDirection).
  static void FreeBranch(const serialiseTreeNode_s& branch, uint32_t freed, bool empty) {
    if (serialiseTreeNode_s* const places = ChildNamed(branch, kFreePlacesName); places != nullptr) {
      SetWord(places, WordOf(*places) + freed);
    }
    if (empty) {
      SetWord(ChildNamed(branch, kTakesOccupantsName), 1);
      SetWord(ChildNamed(branch, kDirectionName), static_cast<uint32_t>(avatar::kVertexPathDirectionAny));
    }
  }

  void TakeOutLinked(serialiseTreeNode_s* owner, serialiseTreeNode_s* push) {
    Link* link = &push->firstChild;
    while (*link != nullptr) {
      serialiseTreeNode_s* const node = *link;
      const auto kind = std::find_if(kLinkedPlaces.begin(), kLinkedPlaces.end(), [node](const LinkedPlace& place) { return place.type == node->type; });
      const serialiseTreeNode_s* const listNode = kind != kLinkedPlaces.end() && NamesDormant(*node, dormant_) ? FindType(*node, kListNodeType) : nullptr;
      if (listNode == nullptr) {
        link = &node->nextSibling;
        continue;
      }
      unlinked_[WordOf(*listNode)] = Neighbours{PointerNamed(*listNode, kPreviousName), PointerNamed(*listNode, kNextName)};
      *link = node->nextSibling;
      ++removed_;
      if (serialiseTreeNode_s* const count = kind->count != nullptr ? ChildNamed(*owner, kind->count) : nullptr; count != nullptr) {
        SetWord(count, WordOf(*count) - 1);
      }
    }
  }

  static uint32_t PointerNamed(const serialiseTreeNode_s& listNode, const char* name) {
    const serialiseTreeNode_s* const pointer = ChildNamed(listNode, name);
    return pointer != nullptr ? WordOf(*pointer) : 0;
  }

  // The neighbours of what was taken out of a linked list linked to each other.
  void JoinLinks(serialiseTreeNode_s* parent) const {
    for (serialiseTreeNode_s* child = parent->firstChild; child != nullptr; child = child->nextSibling) {
      JoinLinks(child);
      if (child->type != serialise::kNodePointerRef) {
        continue;
      }
      const bool forward = IsNamed(*child, kNextName);
      if (!forward && !IsNamed(*child, kPreviousName)) {
        continue;
      }
      uint32_t number = WordOf(*child);
      for (auto found = unlinked_.find(number); found != unlinked_.end(); found = unlinked_.find(number)) {
        number = forward ? found->second.next : found->second.previous;
      }
      SetWord(child, number);
    }
  }

  static const SteppedList* SteppedListOf(const serialiseTreeNode_s& header) {
    const auto found = std::find_if(kSteppedLists.begin(), kSteppedLists.end(), [&header](const SteppedList& stepped) { return IsNamed(header, stepped.list); });
    return found != kSteppedLists.end() ? &*found : nullptr;
  }

  serialiseTreeNode_s* sections_;
  const DormantSections& dormant_;
  std::map<uint32_t, Neighbours> unlinked_;
  uint32_t removed_ = 0;
};

}  // namespace

namespace {

template <typename Visit>
void ForEachUnder(serialiseTreeNode_s& parent, const Visit& visit) {
  for (serialiseTreeNode_s* child = parent.firstChild; child != nullptr; child = child->nextSibling) {
    visit(*child);
    ForEachUnder(*child, visit);
  }
}

}  // namespace

uint32_t TakeOutOfLists(serialise::serialiseTreeNode_s* sections, const DormantSections& dormant) {
  return sections != nullptr && !dormant.numbers.empty() ? Remover(sections, dormant).Run() : 0;
}

std::vector<uint32_t> StrategiesThatLost(const serialise::serialiseTreeNode_s* sections, const DormantSections& dormant) {
  std::vector<uint32_t> found;
  if (sections == nullptr || dormant.numbers.empty()) {
    return found;
  }
  for (const serialiseTreeNode_s* section = sections->firstChild; section != nullptr; section = section->nextSibling) {
    const serialiseTreeNode_s* const strategy = dormant.pushes.contains(section) ? nullptr : FindType(*section, kStrategyType);
    if (strategy != nullptr && NamesDormant(*strategy, dormant)) {
      found.push_back(WordOf(*strategy));
    }
  }
  return found;
}

uint32_t StrategyOf(const serialise::serialiseTreeNode_s& section) {
  const serialiseTreeNode_s* const strategy = FindType(section, kStrategyType);
  return strategy != nullptr ? WordOf(*strategy) : 0;
}

std::vector<LeftMeal> LeaveMeals(serialise::serialiseTreeNode_s* sections, const DormantSections& dormant) {
  std::map<uint32_t, LeftMeal> meals;
  if (sections == nullptr || dormant.pushes.empty()) {
    return {};
  }
  const auto leave = [&meals](serialiseTreeNode_s& node) {
    for (const FoodUse& use : kFoodUses) {
      serialiseTreeNode_s* const food = ChildNamed(node, use.food);
      serialiseTreeNode_s* const counted = ChildNamed(node, use.counted);
      if (food == nullptr || counted == nullptr) {
        continue;
      }
      if (WordOf(*food) != 0 && WordOf(*counted) != 0) {
        ++meals[WordOf(*food)].uses;
      }
      SetWord(food, 0);
      SetWord(counted, 0);
    }
  };
  const auto noteClaim = [&meals, &dormant](serialiseTreeNode_s& node) {
    const serialiseTreeNode_s* const claimedBy = node.type == kFoodSourceType ? ChildNamed(node, kClaimedByName) : nullptr;
    if (claimedBy != nullptr && dormant.numbers.contains(WordOf(*claimedBy))) {
      meals[WordOf(node)].claimed = true;
    }
  };
  for (serialiseTreeNode_s* section = sections->firstChild; section != nullptr; section = section->nextSibling) {
    if (dormant.pushes.contains(section)) {
      ForEachUnder(*section, leave);
    } else {
      ForEachUnder(*section, noteClaim);
    }
  }
  std::vector<LeftMeal> left;
  for (auto& [number, meal] : meals) {
    meal.food = number;
    left.push_back(meal);
  }
  return left;
}

}  // namespace detip::native::tags
