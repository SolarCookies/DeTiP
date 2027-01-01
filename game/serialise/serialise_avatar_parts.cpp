// serialise_avatar_parts, native only: whether a save's avatars were saved whole. The program could not save an
// avatar's own part (its place, turn, model and all the rest) before 2026-12-16 21:49, so a garden saved until then
// names its objects and holds nothing about them (docs/native_load_garden.md). Such a garden cannot be put back. One that
// lacks the part of a few avatars can: those are left out of the load, and any pointer to one is read as none, as the game
// does with a pointer to what is not in the save. Not when one of them is in a list, as whoever walks a list (the heads on
// the totem pole, the garden's obstacles) expects an avatar in each place of it.

#include <cstring>
#include <set>
#include <vector>

#include "game/serialise/serialise.h"
#include "game/skeleton/skeleton.h"

namespace detip::native::serialise {

namespace {

// The node types of the classes (10000 and the class's number): the object every class comes from, the avatar, and the
// background, which is an avatar.
constexpr uint16_t kClassNodeFirst = 10001;
constexpr uint16_t kClassNodeEnd = 11000;
constexpr uint16_t kClassNodeAvatar = 10002;
constexpr uint16_t kClassNodeBackground = 10004;

// The node before an object's class node: what the factory makes the object from (obj_factory.cpp).
constexpr uint16_t kObjectSectionNode = 6005;

// The most avatars without their part that a garden is opened without.
constexpr uint32_t kMostLeftOut = 5;

// The numbers of the things saved, by which pointers name them.
using Numbers = std::set<uint32_t>;

bool IsClassNode(const serialiseTreeNode_s* node) {
  return node->type >= kClassNodeFirst && node->type < kClassNodeEnd;
}

// Whether an avatar's node holds nothing but the part of the class it comes from.
bool AvatarNodeIsEmpty(const serialiseTreeNode_s* avatar) {
  const serialiseTreeNode_s* const parentPart = avatar->firstChild;
  return parentPart == nullptr || (IsClassNode(parentPart) && parentPart->nextSibling == nullptr);
}

// Whether a background's node has an empty avatar's for its first part: a class's node begins with that of the class it
// comes from.
bool BackgroundNodeIsEmpty(const serialiseTreeNode_s* background) {
  const serialiseTreeNode_s* const avatar = background->firstChild;
  return avatar == nullptr || (avatar->type == kClassNodeAvatar && AvatarNodeIsEmpty(avatar));
}

// Whether an object's class node (the class's own, those it comes from nested in it) is an avatar's without its part. A
// background is not asked for: the scene cannot be without one.
bool ObjectIsEmptyAvatar(const serialiseTreeNode_s* object) {
  for (const serialiseTreeNode_s* part = object; part != nullptr && IsClassNode(part) && part->type != kClassNodeBackground; part = part->firstChild) {
    if (part->type == kClassNodeAvatar) {
      return AvatarNodeIsEmpty(part);
    }
  }
  return false;
}

// Every node of the tree visited, each before its children, which visit may unlink. False when the links of a damaged
// tree go round: more nodes met than it has.
template <typename Visit>
bool VisitNodes(const serialiseTree_s* tree, Visit visit) {
  uint32_t unseen = serialiseTreeGetNodeCount(tree);
  std::vector<serialiseTreeNode_s*> left{tree->rootNode};
  while (!left.empty() && unseen != 0) {
    --unseen;
    serialiseTreeNode_s* const node = left.back();
    left.pop_back();
    visit(node);
    for (serialiseTreeNode_s* const next : {node->nextSibling.get(), node->firstChild.get()}) {
      if (next != nullptr) {
        left.push_back(next);
      }
    }
  }
  return left.empty();
}

uint32_t WordOf(const serialiseTreeNode_s* node) {
  uint32_t word = 0;
  if (node->data != nullptr) {
    std::memcpy(&word, node->data.get(), sizeof(word));
  }
  return word;
}

bool IsNamed(const serialiseTreeNode_s* node, const char* name) {
  return node->variableNameHash == static_cast<uint16_t>(skeleton::meGetVariableNameHash(name));
}

// The numbers of an avatar without its part, one for each class it comes from.
void AddNumbers(const serialiseTreeNode_s* object, Numbers* numbers) {
  for (const serialiseTreeNode_s* part = object; part != nullptr && IsClassNode(part); part = part->firstChild) {
    if (const uint32_t number = WordOf(part); number != 0) {
      numbers->insert(number);
    }
  }
}

// The avatars without their part unlinked from a node's children, each with the section node before it. Returns their
// number.
uint32_t UnlinkEmptyAvatars(serialiseTreeNode_s* parent) {
  uint32_t unlinked = 0;
  Ptr<serialiseTreeNode_s>* objectLink = &parent->firstChild;  // the link to the current object's first node
  while (*objectLink != nullptr) {
    serialiseTreeNode_s* const first = *objectLink;
    const bool hasSection = first->type == kObjectSectionNode && first->nextSibling != nullptr;
    serialiseTreeNode_s* const object = hasSection ? first->nextSibling.get() : first;
    if (ObjectIsEmptyAvatar(object)) {
      *objectLink = object->nextSibling;
      ++unlinked;
    } else {
      objectLink = &first->nextSibling;
    }
  }
  return unlinked;
}

// Whether a node is a place in a list that holds a pointer to one of the numbers and nothing else (ds_serialise.cpp).
bool IsPlaceOf(const serialiseTreeNode_s* node, const Numbers& numbers) {
  const serialiseTreeNode_s* const pointer = node->firstChild;
  return pointer != nullptr && pointer->nextSibling == nullptr && pointer->type == kNodePointerRef && numbers.contains(WordOf(pointer)) && IsNamed(node, "ListItem");
}

}  // namespace

serialiseSaveFault serialiseSaveDataFindFault(const uint8_t* saveData, uint64_t size) {
  serialiseTree_s* const tree = meLoadSaveData(saveData, size);
  if (tree == nullptr) {
    return serialiseSaveFault::kUnreadable;
  }
  uint32_t empty = 0;
  Numbers emptyNumbers;
  // The scene's list of avatars goes through the background, so without it the list has no end.
  bool cannotDoWithout = false;
  const bool ends = VisitNodes(tree, [&](const serialiseTreeNode_s* node) {
    if (node->type == kClassNodeBackground) {
      cannotDoWithout |= BackgroundNodeIsEmpty(node);
    }
    if (ObjectIsEmptyAvatar(node)) {
      AddNumbers(node, &emptyNumbers);
    }
    empty += node->type == kClassNodeAvatar && AvatarNodeIsEmpty(node) ? 1u : 0u;
  });
  if (ends && empty != 0) {
    VisitNodes(tree, [&](const serialiseTreeNode_s* node) { cannotDoWithout |= IsPlaceOf(node, emptyNumbers); });
  }
  serialiseTreeDestroy(tree);
  if (!ends) {
    return serialiseSaveFault::kUnreadable;
  }
  return empty > kMostLeftOut || cannotDoWithout ? serialiseSaveFault::kNoAvatarParts : serialiseSaveFault::kNone;
}

uint32_t serialiseTreeLeaveOutEmptyAvatars(serialiseTree_s* tree) {
  // Most gardens have none, and a tree whose links go round is not to be changed.
  bool any = false;
  const bool ends = VisitNodes(tree, [&any](const serialiseTreeNode_s* node) { any |= node->type == kClassNodeAvatar && AvatarNodeIsEmpty(node); });
  if (!ends || !any) {
    return 0;
  }
  uint32_t leftOut = 0;
  VisitNodes(tree, [&leftOut](serialiseTreeNode_s* node) { leftOut += UnlinkEmptyAvatars(node); });
  return leftOut;
}

}  // namespace detip::native::serialise
