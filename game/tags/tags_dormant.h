#pragma once

// tags_dormant, native only: the garden's dormant objects (docs/native_tags.md 3.6). A loaded object whose own tag (a
// kNodeTagIdentity node in its save) names a key the registry lacks, because its mod is missing, is not made: its
// section's subtree is kept as it was read, and written back with every save after the scene's live objects, so a
// garden can be saved and loaded any number of times without the mod and lose nothing. While dormant an object is not
// made, drawn or ticked and counts nothing in the budget.
//
// When a later load finds every key again, the object is made from its kept subtree as part of that load, through the
// budget like any object being made: one that would put the garden over its budget stays dormant, waiting for space,
// and the next load tries again. A dormant object's pointers to other objects are kept by the objects they named, and
// its own structures, and the places in its models it saves as addresses, get new numbers in each save.
//
// Granularity: a section of the save (an avatar with everything its save holds, such as the accessories a pinata
// wears) goes dormant as a whole. A crate and the live avatars packed in it are sections that need each other: they go
// dormant and come back together, as one group. A bud needs the tree or bush it grows on, which gives it its place and
// tells it to grow: it goes dormant with its tree and comes back with it. A tree does without its buds.

#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "game/serialise/serialise_types.h"
#include "game/tags/tags_dormant_lists.h"

namespace detip::native::tags {

class LoadDictionary;

// A node of a kept subtree: its type, name hash and value (host order). A tag node keeps its key instead of the id its
// save gave it, so it is written back under the next save's dictionary.
struct KeptNode {
  uint16_t type = 0;
  uint16_t nameHash = 0;
  bool hasData = false;
  std::vector<uint8_t> data;
  std::string tagKey;
  std::vector<KeptNode> children;
};

enum class DormantReason : uint8_t {
  kMissingMod,  // a key of its own tags names no tag: waiting for the mod
  kNoSpace,     // every key is back, but it would put the garden over its budget: waiting for space
};

struct DormantObject {
  int32_t sceneId = 0;                     // the app scene it belongs to (docs/native_budget.md 2.7)
  std::vector<KeptNode> nodes;             // its section's push as read: the object's node and what follows it
  std::vector<std::string> identityKeys;   // the keys of its own tags (the first is the object's)
  std::vector<std::string> missingKeys;    // those the registry lacks now
  DormantReason reason = DormantReason::kMissingMod;
  std::vector<uint32_t> ownNumbers;        // the pointer numbers its structures and addresses had in its save
  std::map<uint32_t, const void*> outside; // pointer numbers of objects outside it, as the load that kept it resolved them
};

// What the Budgets tab and the journal show: one line a missing mod (its namespace) and one a set waiting for space.
struct DormantNotice {
  std::string nameSpace;
  DormantReason reason = DormantReason::kMissingMod;
  uint32_t objects = 0;
};

// A food source of the garden that dormant animals were after (LeftMeal).
struct LeftFood {
  void* food = nullptr;
  uint32_t uses = 0;
  bool claimed = false;
};

class DormantList {
 public:
  // A new garden or a load starts: the list emptied.
  void Clear();

  // A game load starts reading (sections: the node its sections hang under): the crates' groups found, and the buds' trees.
  void Survey(const serialise::serialiseTreeNode_s* sections, const LoadDictionary& dictionary);

  // Before anything is made of those sections: the objects that will not be made taken out of the lists of the others
  // (tags_dormant_lists.h), and what went while an object was dormant out of the lists of one that is back. A save with no
  // dormant objects, old or new, is left as it is.
  void LeaveLists(serialise::serialiseTreeNode_s* sections, const LoadDictionary& dictionary);
  uint32_t PlacesLeft() const { return placesLeft_; }  // how many places that were

  // A game load meets an entity section (push: the section's push node). True when the object is not to be made:
  // kept here (a key missing, or a restore that does not fit the budget). False when it is to be made, a restore among
  // them.
  bool KeepIfDormant(serialise::serialiseTreeNode_s* push, int32_t sceneId, const LoadDictionary& dictionary);

  // The load's reading is done: the pointer numbers of outside objects, of the strategies that lost someone and of the food
  // the dormant were after, resolved through its read stream.
  void ResolveOutside(const serialise::serialiseStreamRead_s* readStream);

  // Whether an animal's strategy named someone who stayed away (tags_dormant_lists.h), or is itself back from being dormant
  // and may be in the middle of something that is long over. Answered once after each load.
  bool LostSomeone(const void* strategy);

  // The food the dormant were after, given once after each load.
  std::vector<LeftFood> TakeLeftFood();

  // An object of the game is about to be freed: what a dormant object still names in it is gone.
  void ForgetMemory(const void* begin, size_t bytes);

  // A save writes the scene's dormant objects: for each, the caller writes the section and its push, then calls
  // WriteObject, then ends the push.
  std::vector<const DormantObject*> ObjectsOfScene(int32_t sceneId) const;
  void BeginSave();
  void WriteObject(serialise::serialiseStream_s* stream, const DormantObject& object);

  const std::vector<DormantObject>& Objects() const { return objects_; }

  // Whether anyone stayed away. A scene of two that was saved with one of them (a romance, a hunt, a fight) has an
  // empty place now, and its controller ends it as it does when an animal is taken out of the garden.
  bool Any() const { return !objects_.empty(); }
  std::vector<DormantNotice> Notices() const;

  // The int a re-written dormant section carries beside its object, so a load that makes it knows it is a restore.
  // Its value is the number that stands for what is gone among the numbers of that object, 1 in saves without one.
  static constexpr const char* kMarkName = "tagsDormant";

 private:
  // The sections that go together, and what their own tags say of all of them.
  struct Group {
    std::vector<std::string> missingKeys;
    std::vector<int32_t> ownIds;  // each member's own tag
    bool wasDormant = false;
    std::optional<size_t> tree;  // a bud's: the group of its tree, whose missing keys are the bud's too
    mutable std::optional<bool> fits;  // decided once, by the first member the load meets
  };

  // Whether a group whose keys are all back fits the budget, a bud only when its tree is there.
  bool Fits(const Group& group) const;

  std::vector<DormantObject> objects_;
  std::vector<Group> groups_;                                          // this load's
  std::map<const serialise::serialiseTreeNode_s*, size_t> groupOf_;    // a section's push node: its index in groups_
  uint32_t placesLeft_ = 0;
  std::vector<uint32_t> lostNumbers_;   // the strategies that lost someone, by their numbers in the save being read
  std::set<const void*> lostStrategies_;  // and where they are now
  std::vector<LeftMeal> leftMeals_;       // the food the dormant were after, by its number
  std::vector<LeftFood> leftFood_;        // and where it is now
  std::map<uint32_t, uint32_t> renumbered_;  // this save's new numbers for the dormant objects' own structures
  uint32_t goneNumber_ = 0;                  // and the one that names nothing
};

DormantList& GardenDormant();

}  // namespace detip::native::tags
