// tags_dormant, native only: the garden's dormant objects (docs/native_tags.md 3.6). See tags_dormant.h.

#include "game/tags/tags_dormant.h"

#include <algorithm>
#include <cstring>
#include <set>
#include <utility>

#include "game/budget/budget.h"
#include "game/serialise/serialise.h"
#include "game/skeleton/skeleton.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"
#include "game/tags/tags_dormant_lists.h"
#include "game/tags/tags_save.h"
#include "platform/platform_log.h"

namespace detip::native::tags {

namespace {

using serialise::serialiseTreeNode_s;

// Pointer numbers a save stores that name no object: none, -1, and the guest function addresses
// (serialise_functionaddress.cpp).
constexpr uint32_t kNoPointer = 0;
constexpr uint32_t kMinusOne = 0xFFFFFFFFu;
constexpr uint32_t kMarkOnly = 1;  // the mark of a save that had no number for what is gone
constexpr uint32_t kFirstFunctionAddress = 0x82000000u;

bool NamesObject(uint32_t number) {
  return number != kNoPointer && number != kMinusOne && number < kFirstFunctionAddress;
}

// A node whose number stands for the thing saved there: a structure, or an address inside an asset (a model's units and
// locators, which every avatar with that model saves with it).
bool GivesNumber(uint16_t type) {
  return serialise::IsStructureType(type) || type == serialise::kNodeAddress;
}

uint16_t MarkHash() {
  static const uint16_t hash = static_cast<uint16_t>(skeleton::meGetVariableNameHash(DormantList::kMarkName));
  return hash;
}

bool IsTagNode(uint16_t type) {
  return type == serialise::kNodeTag || type == serialise::kNodeTagIdentity;
}

// The species an egg hatches (entity_avatar_pinata_egg.cpp). An egg of the game's own tag names it as a tag it refers to,
// but one whose species is missing has nothing to hatch, and waits as if the species were its own tag.
constexpr const char* kHatchlingName = "babyTag";

bool IsHatchling(const serialiseTreeNode_s& node) {
  static const uint16_t name = static_cast<uint16_t>(skeleton::meGetVariableNameHash(kHatchlingName));
  return node.type == serialise::kNodeTag && node.variableNameHash == name && node.data != nullptr;
}

bool IsMark(const serialiseTreeNode_s& node) {
  return node.type == serialise::kNodeInt && node.variableNameHash == MarkHash();
}

uint32_t DataWord(const serialiseTreeNode_s& node) {
  uint32_t value = 0;
  std::memcpy(&value, node.data.get(), sizeof(value));
  return value;
}

template <typename Visit>
void ForEachNode(const serialiseTreeNode_s* top, const Visit& visit) {
  std::vector<const serialiseTreeNode_s*> stack{top};
  while (!stack.empty()) {
    const serialiseTreeNode_s* const node = stack.back();
    stack.pop_back();
    visit(*node);
    const size_t first = stack.size();
    for (const serialiseTreeNode_s* child = node->firstChild; child != nullptr; child = child->nextSibling) {
      stack.push_back(child);
    }
    std::reverse(stack.begin() + static_cast<std::ptrdiff_t>(first), stack.end());  // in the save's order
  }
}

// A section's own tags: the keys its identity nodes name, in the save's order (the first is the object's), the ids they
// have now (kNoTag for a missing one), and whether the section was written as a dormant one. An egg's species is among
// the missing keys too; Storkos' deliveries name one as well, and have no tag of their own to wait with.
struct OwnTags {
  std::vector<std::string> keys;
  std::vector<int32_t> ids;
  std::vector<std::string> missingKeys;
  bool wasDormant = false;
  uint32_t goneNumber = 0;  // of one that was dormant: what its pointers to things that are gone hold
};

OwnTags OwnTagsOf(const serialiseTreeNode_s& push, const LoadDictionary& dictionary) {
  OwnTags own;
  std::string missingHatchling;
  ForEachNode(&push, [&](const serialiseTreeNode_s& node) {
    if (IsMark(node)) {
      own.wasDormant = true;
      own.goneNumber = node.data != nullptr && DataWord(node) != kMarkOnly ? DataWord(node) : 0;
    }
    if (IsHatchling(node)) {
      const int32_t saved = static_cast<int32_t>(DataWord(node));
      bool missing = false;
      dictionary.Map(saved, &missing);
      missingHatchling = missing ? dictionary.KeyOf(saved) : missingHatchling;
    }
    if (node.type != serialise::kNodeTagIdentity || node.data == nullptr) {
      return;
    }
    const int32_t saved = static_cast<int32_t>(DataWord(node));
    const std::string key = dictionary.KeyOf(saved);
    if (key.empty()) {
      return;
    }
    bool missing = false;
    const int32_t id = dictionary.Map(saved, &missing);
    own.keys.push_back(key);
    own.ids.push_back(missing ? kNoTag : id);
    if (missing) {
      own.missingKeys.push_back(key);
    }
  });
  if (!own.keys.empty() && !missingHatchling.empty()) {
    own.missingKeys.push_back(missingHatchling);
  }
  return own;
}

// A crate's stored unit in a save (entity_avatar_pinata_crate_serialise.cpp): the node's type, and the pointer to the
// avatar packed in it, null when the unit holds only create params.
constexpr uint16_t kStorageUnitType = 0xB3BB;
constexpr const char* kUnitAvatarName = "target";

void AppendPackedAvatars(const serialiseTreeNode_s& unit, std::vector<uint32_t>* numbers) {
  static const uint16_t name = static_cast<uint16_t>(skeleton::meGetVariableNameHash(kUnitAvatarName));
  for (const serialiseTreeNode_s* child = unit.firstChild; child != nullptr; child = child->nextSibling) {
    if (child->type == serialise::kNodePointerRef && child->variableNameHash == name && child->data != nullptr && NamesObject(DataWord(*child))) {
      numbers->push_back(DataWord(*child));
    }
  }
}

// The tree or bush a bud grows on, as its section names it (entity_avatar_pinata_bud_inst.cpp). Null for one that has
// fallen, and for anything that is no bud.
constexpr const char* kBudTreeName = "attachedToAvatar";

bool NamesTree(const serialiseTreeNode_s& node) {
  static const uint16_t name = static_cast<uint16_t>(skeleton::meGetVariableNameHash(kBudTreeName));
  return node.type == serialise::kNodePointerRef && node.variableNameHash == name && node.data != nullptr && NamesObject(DataWord(node));
}

// The bytes of a node's value, by its type (serialise_savedata.h).
size_t ValueBytes(const serialiseTreeNode_s& node) {
  const uint8_t* data = node.data.get();
  switch (node.type) {
    case serialise::kNodeString:
      return std::strlen(reinterpret_cast<const char*>(data)) + 2;
    case serialise::kNodeBlock: {
      uint32_t size = 0;
      std::memcpy(&size, data, sizeof(size));
      return sizeof(size) + size;
    }
    case serialise::kNodeByte:
      return 1;
    case serialise::kNodeShort:
      return 2;
    case serialise::kNodeInt64:
    case serialise::kNodeDouble:
      return 8;
    default:
      return 4;
  }
}

int32_t ValueAlignment(uint16_t type) {
  if (type == serialise::kNodeByte) {
    return 0;
  }
  return type == serialise::kNodeShort ? 2 : 4;
}

uint32_t Word(const KeptNode& node) {
  uint32_t value = 0;
  std::memcpy(&value, node.data.data(), sizeof(value));
  return value;
}

void SetWord(KeptNode& node, uint32_t value) {
  std::memcpy(node.data.data(), &value, sizeof(value));
}

// What a capture finds in a section's nodes.
struct Capture {
  const LoadDictionary* dictionary = nullptr;
  std::set<uint32_t> own;
  std::set<uint32_t> refs;
};

KeptNode Keep(const serialiseTreeNode_s& node, Capture& capture) {
  KeptNode kept;
  kept.type = node.type;
  kept.nameHash = node.variableNameHash;
  if (node.data != nullptr) {
    kept.hasData = true;
    const uint8_t* data = node.data.get();
    kept.data.assign(data, data + ValueBytes(node));
  }
  if (IsTagNode(node.type) && kept.hasData) {
    kept.tagKey = capture.dictionary->KeyOf(static_cast<int32_t>(Word(kept)));
  } else if (GivesNumber(node.type) && kept.hasData && NamesObject(Word(kept))) {
    capture.own.insert(Word(kept));
  } else if (node.type == serialise::kNodePointerRef && kept.hasData && NamesObject(Word(kept))) {
    capture.refs.insert(Word(kept));
  }
  for (const serialiseTreeNode_s* child = node.firstChild; child != nullptr; child = child->nextSibling) {
    kept.children.push_back(Keep(*child, capture));
  }
  return kept;
}

// The kept nodes written under the stream's current structure, after its current node: tag nodes by the save's id of
// their key, structures and addresses and the pointers to them by this save's numbers, and pointers to what is gone by the
// number that names nothing. A load reads that as none, but one that restores the object can tell it from a place that was
// always empty.
serialiseTreeNode_s* WriteKept(serialise::serialiseTree_s* tree, serialiseTreeNode_s* parent, serialiseTreeNode_s* after, const KeptNode& kept, const DormantObject& object, const std::map<uint32_t, uint32_t>& renumbered, uint32_t gone, serialise::serialiseStream_s* stream) {
  serialiseTreeNode_s* const node = serialise::serialiseTreeCreateNodeFromHash(tree, parent, after, kept.nameHash, kept.type);
  if (kept.hasData) {
    KeptNode value = kept;
    value.children.clear();
    if (IsTagNode(kept.type) && !kept.tagKey.empty() && CurrentSave() != nullptr) {
      SetWord(value, static_cast<uint32_t>(CurrentSave()->IdOfKey(kept.tagKey)));
    } else if (GivesNumber(kept.type) && NamesObject(Word(kept))) {
      const auto found = renumbered.find(Word(kept));
      SetWord(value, found != renumbered.end() ? found->second : kNoPointer);
    } else if (kept.type == serialise::kNodePointerRef && NamesObject(Word(kept))) {
      const uint32_t number = Word(kept);
      uint32_t now = gone;
      if (const auto own = renumbered.find(number); own != renumbered.end()) {
        now = own->second;
      } else if (const auto outside = object.outside.find(number); outside != object.outside.end() && outside->second != nullptr) {
        now = serialise::serialiseStreamWriteGetPointerId(stream, outside->second);
      }
      SetWord(value, now);
    }
    uint8_t* const data = serialise::serialiseTreeAllocNodeData(tree, static_cast<uint32_t>(value.data.size()), ValueAlignment(kept.type));
    std::memcpy(data, value.data.data(), value.data.size());
    node->data = data;
  }
  serialiseTreeNode_s* last = nullptr;
  for (const KeptNode& child : kept.children) {
    last = WriteKept(tree, node, last, child, object, renumbered, gone, stream);
  }
  return node;
}

std::string NameSpaceOf(std::string_view key) {
  return std::string(key.substr(0, key.find(':')));
}

}  // namespace

void DormantList::Clear() {
  objects_.clear();
  groups_.clear();
  groupOf_.clear();
  renumbered_.clear();
  leftFood_.clear();
}

void DormantList::Survey(const serialiseTreeNode_s* sections, const LoadDictionary& dictionary) {
  groups_.clear();
  groupOf_.clear();
  if (sections == nullptr || (!dictionary.NamesModTags() && dictionary.MissingKeys().empty())) {
    return;
  }
  // The crates with the numbers of the avatars in their units and the buds with the numbers of their trees, then the
  // sections those avatars and trees are in.
  std::map<uint32_t, size_t> groupOfNumber;
  std::vector<std::pair<const serialiseTreeNode_s*, uint32_t>> buds;
  for (const serialiseTreeNode_s* section = sections->firstChild; section != nullptr; section = section->nextSibling) {
    std::vector<uint32_t> packed;
    ForEachNode(section, [&](const serialiseTreeNode_s& node) {
      if (node.type == kStorageUnitType) {
        AppendPackedAvatars(node, &packed);
      } else if (NamesTree(node)) {
        buds.emplace_back(section, DataWord(node));
      }
    });
    if (packed.empty()) {
      continue;
    }
    groupOf_.emplace(section, groups_.size());
    for (const uint32_t number : packed) {
      groupOfNumber.emplace(number, groups_.size());
    }
    groups_.emplace_back();
  }
  for (const auto& [section, treeNumber] : buds) {
    const auto [tree, isNew] = groupOfNumber.emplace(treeNumber, groups_.size());
    if (isNew) {
      groups_.emplace_back();
    }
    groupOf_.emplace(section, groups_.size());
    groups_.emplace_back().tree = tree->second;
  }
  if (groups_.empty()) {
    return;
  }
  for (const serialiseTreeNode_s* section = sections->firstChild; section != nullptr; section = section->nextSibling) {
    ForEachNode(section, [&](const serialiseTreeNode_s& node) {
      if (serialise::IsStructureType(node.type) && node.data != nullptr && groupOfNumber.contains(DataWord(node))) {
        groupOf_.emplace(section, groupOfNumber.at(DataWord(node)));
      }
    });
    const auto found = groupOf_.find(section);
    if (found == groupOf_.end()) {
      continue;
    }
    Group& group = groups_[found->second];
    const OwnTags own = OwnTagsOf(*section, dictionary);
    group.missingKeys.insert(group.missingKeys.end(), own.missingKeys.begin(), own.missingKeys.end());
    group.wasDormant = group.wasDormant || own.wasDormant;
    if (!own.ids.empty()) {
      group.ownIds.push_back(own.ids.front());
    }
  }
  for (Group& bud : groups_) {
    if (bud.tree.has_value()) {
      const Group& tree = groups_[*bud.tree];
      bud.missingKeys.insert(bud.missingKeys.end(), tree.missingKeys.begin(), tree.missingKeys.end());
      bud.wasDormant = bud.wasDormant || tree.wasDormant;
    }
  }
}

bool DormantList::Fits(const Group& group) const {
  if (!group.fits.has_value()) {
    const Group* const tree = group.tree.has_value() ? &groups_[*group.tree] : nullptr;
    const bool treeIsThere = tree == nullptr || !tree->wasDormant || Fits(*tree);
    group.fits = treeIsThere && std::all_of(group.ownIds.begin(), group.ownIds.end(), [](int32_t tag) { return budget::CheckTag(tag, support::supportPinataTagClassify(tag), budget::CheckFrom::kSpaceCheck) != 0; });
  }
  return *group.fits;
}

void DormantList::LeaveLists(serialiseTreeNode_s* sections, const LoadDictionary& dictionary) {
  placesLeft_ = 0;
  lostNumbers_.clear();
  lostStrategies_.clear();
  leftMeals_.clear();
  leftFood_.clear();
  if (sections == nullptr) {
    return;
  }
  DormantSections dormant;
  std::vector<uint32_t> back;
  for (const serialiseTreeNode_s* section = sections->firstChild; section != nullptr; section = section->nextSibling) {
    const OwnTags own = OwnTagsOf(*section, dictionary);
    const auto member = groupOf_.find(section);
    const std::vector<std::string>& missingKeys = member != groupOf_.end() ? groups_[member->second].missingKeys : own.missingKeys;
    if (own.keys.empty()) {
      continue;
    }
    if (missingKeys.empty()) {
      if (own.goneNumber != 0) {
        dormant.numbers.insert(own.goneNumber);
      }
      if (own.wasDormant && member == groupOf_.end()) {  // one that is packed in a crate does nothing, nor does a tree
        back.push_back(StrategyOf(*section));
      }
      continue;
    }
    dormant.pushes.insert(section);
    ForEachNode(section, [&dormant](const serialiseTreeNode_s& node) {
      if (serialise::IsStructureType(node.type) && node.data != nullptr && NamesObject(DataWord(node))) {
        dormant.numbers.insert(DataWord(node));
      }
    });
  }
  placesLeft_ = TakeOutOfLists(sections, dormant);
  lostNumbers_ = StrategiesThatLost(sections, dormant);
  lostNumbers_.insert(lostNumbers_.end(), back.begin(), back.end());
  leftMeals_ = LeaveMeals(sections, dormant);
  if (placesLeft_ != 0) {
    platform::LogInfo("tags: {} dormant objects are taken out of {} places in the garden's lists", dormant.pushes.size(), placesLeft_);
  }
}

bool DormantList::KeepIfDormant(serialiseTreeNode_s* push, int32_t sceneId, const LoadDictionary& dictionary) {
  if (push == nullptr) {
    return false;
  }
  // Most sections have every key, and only a dormant one is copied.
  const OwnTags own = OwnTagsOf(*push, dictionary);
  if (own.keys.empty()) {
    return false;  // no own tag the dictionary names: nothing to wait for
  }
  const auto member = groupOf_.find(push);
  const Group alone{.missingKeys = own.missingKeys, .ownIds = {own.ids.front()}, .wasDormant = own.wasDormant};
  const Group& group = member != groupOf_.end() ? groups_[member->second] : alone;
  if (group.missingKeys.empty() && !group.wasDormant) {
    return false;
  }

  const std::string& key = own.keys.front();
  DormantObject object;
  if (!group.missingKeys.empty()) {
    object.reason = DormantReason::kMissingMod;
    platform::LogInfo("tags: {} in scene {} is dormant: {} is missing", key, sceneId, group.missingKeys.front());
  } else {
    // Every key is back: restored through the budget like any object being made (3.6).
    if (Fits(group)) {
      platform::LogInfo("tags: {} in scene {} is restored", key, sceneId);
      return false;
    }
    object.reason = DormantReason::kNoSpace;
    platform::LogInfo("tags: {} in scene {} stays dormant: it would put the garden over its budget", key, sceneId);
  }

  Capture capture;
  capture.dictionary = &dictionary;
  for (const serialiseTreeNode_s* child = push->firstChild; child != nullptr; child = child->nextSibling) {
    if (!IsMark(*child)) {  // the mark is written again by the next save
      object.nodes.push_back(Keep(*child, capture));
    }
  }
  object.sceneId = sceneId;
  object.identityKeys = own.keys;
  object.missingKeys = group.missingKeys;
  object.ownNumbers.assign(capture.own.begin(), capture.own.end());
  for (const uint32_t number : capture.refs) {
    if (!capture.own.contains(number)) {
      object.outside.emplace(number, nullptr);
    }
  }
  objects_.push_back(std::move(object));
  return true;
}

void DormantList::ResolveOutside(const serialise::serialiseStreamRead_s* readStream) {
  if (readStream == nullptr || readStream->table == nullptr) {
    return;
  }
  const auto& entries = readStream->table->entries;
  for (DormantObject& object : objects_) {
    for (auto& [number, pointer] : object.outside) {
      if (pointer != nullptr) {
        continue;
      }
      const auto found = entries.find(number);
      pointer = found != entries.end() ? found->second.pointer : nullptr;
    }
  }
  for (const uint32_t number : lostNumbers_) {
    if (const auto found = entries.find(number); found != entries.end() && found->second.pointer != nullptr) {
      lostStrategies_.insert(found->second.pointer);
    }
  }
  lostNumbers_.clear();
  for (const LeftMeal& meal : leftMeals_) {
    if (const auto found = entries.find(meal.food); found != entries.end() && found->second.pointer != nullptr) {
      leftFood_.push_back({.food = found->second.pointer, .uses = meal.uses, .claimed = meal.claimed});
    }
  }
  leftMeals_.clear();
}

bool DormantList::LostSomeone(const void* strategy) {
  return lostStrategies_.erase(strategy) != 0;
}

std::vector<LeftFood> DormantList::TakeLeftFood() {
  return std::exchange(leftFood_, {});
}

void DormantList::ForgetMemory(const void* begin, size_t bytes) {
  const uintptr_t first = reinterpret_cast<uintptr_t>(begin);
  for (DormantObject& object : objects_) {
    for (auto& [number, pointer] : object.outside) {
      if (reinterpret_cast<uintptr_t>(pointer) - first < bytes) {
        pointer = nullptr;
      }
    }
  }
}

std::vector<const DormantObject*> DormantList::ObjectsOfScene(int32_t sceneId) const {
  std::vector<const DormantObject*> found;
  for (const DormantObject& object : objects_) {
    if (object.sceneId == sceneId) {
      found.push_back(&object);
    }
  }
  return found;
}

void DormantList::BeginSave() {
  renumbered_.clear();
  goneNumber_ = 0;
}

void DormantList::WriteObject(serialise::serialiseStream_s* stream, const DormantObject& object) {
  serialise::serialiseStreamWrite_s* const writeStream = serialise::AsWrite(stream);
  // The first one written numbers them all: a crate and the avatars packed in it name each other, a tree and its buds too.
  if (goneNumber_ == 0) {
    serialise::serialisePointerIds_s* const ids = writeStream->pointerIds;
    goneNumber_ = ids->next;
    ids->next += serialise::kPointerIdStep;
    for (const DormantObject& dormant : objects_) {
      for (const uint32_t number : dormant.ownNumbers) {
        if (renumbered_.emplace(number, ids->next).second) {
          ids->next += serialise::kPointerIdStep;
        }
      }
    }
  }
  serialiseTreeNode_s* last = stream->currentNode;
  for (const KeptNode& node : object.nodes) {
    last = WriteKept(writeStream->tree, stream->parent, last, node, object, renumbered_, goneNumber_, stream);
  }
  stream->currentNode = last;
  uint32_t mark = goneNumber_;
  serialise::RWInt(stream, &mark, kMarkName);
}

std::vector<DormantNotice> DormantList::Notices() const {
  std::map<std::pair<std::string, DormantReason>, uint32_t> counts;
  for (const DormantObject& object : objects_) {
    const std::string& key = object.reason == DormantReason::kMissingMod ? object.missingKeys.front() : object.identityKeys.front();
    ++counts[{NameSpaceOf(key), object.reason}];
  }
  std::vector<DormantNotice> notices;
  for (const auto& [which, count] : counts) {
    notices.push_back(DormantNotice{which.first, which.second, count});
  }
  return notices;
}

DormantList& GardenDormant() {
  static DormantList list;
  return list;
}

}  // namespace detip::native::tags
