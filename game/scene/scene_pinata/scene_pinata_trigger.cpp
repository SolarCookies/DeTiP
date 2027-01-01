// scene_pinata_trigger, native: the pinata garden's triggers (spheres around an avatar) and the trigger avatars that
// can set them off. Each trigger and each trigger avatar keeps a list of links to the other side it is touching, so
// either can be freed cleanly, and each tick tells both avatars when a touch begins or ends.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <functional>
#include <vector>

#include "game/debug/debug_algorithms.h"
#include "game/ds/ds_linkedlist.h"
#include "game/ds/ds_serialise.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_serialise.h"
#include "game/obj/obj.h"
#include "game/scene/scene_pinata_astar.h"
#include "game/scene/scene_pinata_astar_pending.h"
#include "game/serialise/serialise.h"
#include "core/native.h"
#include "core/profile.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::scene {

namespace {

using ds::dsLinkedListNode_s;

// The structure types the serialisers save: a list node, a vector and the two kinds of link.
constexpr uint32_t kNodeListNode = 1003;           // dsLinkedListNode_s
constexpr uint32_t kNodeVec = 1014;                // mlVec
constexpr uint32_t kNodeTriggeredTrigger = 39018;  // a trigger avatar's link to a trigger
constexpr uint32_t kNodeTriggeringAvatar = 39019;  // a trigger's link to a trigger avatar

// The owner of a list node: a trigger, trigger avatar or link starts with its node.
template <typename Owner>
Owner* OwnerOf(dsLinkedListNode_s* node) {
  return reinterpret_cast<Owner*>(node);
}

// The inlined unlink: node's neighbours joined around it (node itself is left as it was).
void JoinNeighbours(dsLinkedListNode_s* node) {
  dsLinkedListNode_s* const previous = node->prevPtr;
  if (previous != nullptr) {
    previous->nextPtr = node->nextPtr;
  }
  dsLinkedListNode_s* const next = node->nextPtr;
  if (next != nullptr) {
    next->prevPtr = node->prevPtr;
  }
}

// The link to `target` in the touching list at `head`, or null. The original starts the search at the sentinel itself
// when it has a previous node; the sentinel's target word is then its owner's touch count, which never matches.
scenePinataTriggerLink_s* FindLinkTo(dsLinkedListNode_s* head, const void* target) {
  for (dsLinkedListNode_s* node = head->nextPtr; node != nullptr; node = node->nextPtr) {
    scenePinataTriggerLink_s* const link = OwnerOf<scenePinataTriggerLink_s>(node);
    if (link->target.get() == target) {
      return link;
    }
  }
  return nullptr;
}

// The link to `target` in the touching list at `head` unlinked and freed. The original unlinks and clears whatever lies
// at guest address 0 when there is no such link; natively nothing happens.
void RemoveLinkTo(dsLinkedListNode_s* head, const void* target) {
  scenePinataTriggerLink_s* const link = FindLinkTo(head, target);
  if (link == nullptr) {
    return;
  }
  JoinNeighbours(&link->node);
  link->node.prevPtr = nullptr;
  link->node.nextPtr = nullptr;
  gl::glMemFree(link);
}

// A new link to `target` at the start of the touching list at `head`.
void AddLinkTo(dsLinkedListNode_s* head, void* target) {
  scenePinataTriggerLink_s* const link = static_cast<scenePinataTriggerLink_s*>(gl::glMemAlloc(sizeof(scenePinataTriggerLink_s)));
  link->target = target;
  ds::AppendForward(head, &link->node);
}

// Whether the avatar of a trigger or trigger avatar takes part: not a decoy and not taken out of its scene.
bool TakesPart(avatar::avatarInst_s* avatar) {
  return support::supportPinataObjIsDecoy(avatar) == 0 && avatar::avatarInstGetIsRemoved(avatar) == 0;
}

// Message 324 (a trigger avatar left a trigger) sent to `receiver`.
void SendTriggerLeft(avatar::avatarInst_s* receiver, scenePinataTrigger_s* trigger, avatar::avatarInst_s* triggerAvatar, avatar::avatarInst_s* activatorAvatar) {
  scenePinataMsgTrigger_s msg;
  obj::objMsgInit(&msg.msg, kMsgPinataSceneTriggerDeactivated);
  msg.triggerAvatar = triggerAvatar;
  msg.trigger = trigger;
  msg.activatorAvatar = activatorAvatar;
  obj::objInstSendMsg(reinterpret_cast<obj::objInst_s*>(receiver), &msg.msg);
}

// The touching list of a trigger or trigger avatar as a loop of link structures of `nodeType`, each through
// `serialiseLink`: a write stream walks the list from its first link, any other stream takes links while the stream's
// next node is one. A failed push skips the loop and its end.
void SerialiseTouchingList(serialise::serialiseStream_s* stream, dsLinkedListNode_s* touching, const char* name, uint32_t nodeType, int32_t (*serialiseLink)(serialise::serialiseStream_s*, scenePinataTriggerLink_s*));

}  // namespace

// scenePinataTriggerInit(triggers, avatar, radius): a new trigger (cleared) of radius around the avatar's position,
// enabled, at the start of the garden's triggers; the trigger.
scenePinataTrigger_s* scenePinataTriggerInit(scenePinataTriggerWorkspace_s* triggers, avatar::avatarInst_s* avatar, float radius) {
  scenePinataTrigger_s* const trigger = static_cast<scenePinataTrigger_s*>(gl::glMemAllocCleared(sizeof(scenePinataTrigger_s)));
  trigger->touching.prevPtr = nullptr;
  trigger->touching.nextPtr = nullptr;
  trigger->avatar = avatar;
  trigger->touchCount = 0;
  avatar::avatarPosGet(avatar, &trigger->position);
  trigger->radius = radius;
  trigger->activated = 0;
  trigger->enabled = 1;
  ds::AppendForward(&triggers->triggerList, &trigger->node);
  return trigger;
}
DETIP_NATIVE(sub_82549708, scenePinataTriggerInit);

// scenePinataTriggerFree(trigger): the trigger out of the garden's list, each touch it has undone, and freed.
void scenePinataTriggerFree(scenePinataTrigger_s* trigger) {
  JoinNeighbours(&trigger->node);
  dsLinkedListNode_s* link = trigger->touching.nextPtr;
  trigger->node.prevPtr = nullptr;
  trigger->node.nextPtr = nullptr;
  while (link != nullptr) {
    scenePinataTriggerLink_s* const current = OwnerOf<scenePinataTriggerLink_s>(link);
    link = link->nextPtr;
    meRemoveTriggeredTriggerFromLists(static_cast<scenePinataTriggerAvatar_s*>(current->target.get()), trigger);
  }
  gl::glMemFree(trigger);
}
DETIP_NATIVE(sub_825497C8, scenePinataTriggerFree);

// scenePinataTriggerRegisterAvatar(triggers, avatar, radius): a new trigger avatar (cleared) of radius, enabled, at the
// start of the garden's trigger avatars; the trigger avatar.
scenePinataTriggerAvatar_s* scenePinataTriggerRegisterAvatar(scenePinataTriggerWorkspace_s* triggers, avatar::avatarInst_s* avatar, float radius) {
  scenePinataTriggerAvatar_s* const activator = static_cast<scenePinataTriggerAvatar_s*>(gl::glMemAllocCleared(sizeof(scenePinataTriggerAvatar_s)));
  activator->touching.prevPtr = nullptr;
  activator->touching.nextPtr = nullptr;
  activator->radius = radius;
  activator->touchCount = 0;
  activator->avatar = avatar;
  activator->enabled = 1;
  ds::AppendForward(&triggers->avatarList, &activator->node);
  return activator;
}
DETIP_NATIVE(sub_82549860, scenePinataTriggerRegisterAvatar);

// scenePinataTriggerUnregisterAvatar(activator): the trigger avatar out of the garden's list, each touch it has undone,
// and freed.
void scenePinataTriggerUnregisterAvatar(scenePinataTriggerAvatar_s* activator) {
  JoinNeighbours(&activator->node);
  dsLinkedListNode_s* link = activator->touching.nextPtr;
  activator->node.prevPtr = nullptr;
  activator->node.nextPtr = nullptr;
  while (link != nullptr) {
    scenePinataTriggerLink_s* const current = OwnerOf<scenePinataTriggerLink_s>(link);
    link = link->nextPtr;
    meRemoveTriggeredTriggerFromLists(activator, static_cast<scenePinataTrigger_s*>(current->target.get()));
  }
  gl::glMemFree(activator);
}
DETIP_NATIVE(sub_82549908, scenePinataTriggerUnregisterAvatar);

// meAddTriggeredTriggerToLists(activator, trigger): the touch recorded on both sides: each count up by one, a link to
// the trigger on the trigger avatar's list and a link to the trigger avatar on the trigger's.
void meAddTriggeredTriggerToLists(scenePinataTriggerAvatar_s* activator, scenePinataTrigger_s* trigger) {
  ++activator->touchCount;
  ++trigger->touchCount;
  AddLinkTo(&activator->touching, trigger);
  AddLinkTo(&trigger->touching, activator);
}
DETIP_NATIVE(sub_825499A0, meAddTriggeredTriggerToLists);

// meRemoveTriggeredTriggerFromLists(activator, trigger): the touch undone on both sides: each count down by one and the
// link to the other unlinked and freed.
void meRemoveTriggeredTriggerFromLists(scenePinataTriggerAvatar_s* activator, scenePinataTrigger_s* trigger) {
  --activator->touchCount;
  --trigger->touchCount;
  RemoveLinkTo(&activator->touching, trigger);
  RemoveLinkTo(&trigger->touching, activator);
}
DETIP_NATIVE(sub_82549A88, meRemoveTriggeredTriggerFromLists);

// scenePinataTriggeredTrigger_Serialise(stream, link): a trigger avatar's link to a trigger it touches: its list node
// and the trigger. Returns 1.
int32_t scenePinataTriggeredTrigger_Serialise(serialise::serialiseStream_s* stream, scenePinataTriggerLink_s* link) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(scenePinataTriggerLink_s));
  RWStructure(stream, &link->node, "listNode", kNodeListNode, 1, ds::dsLinkedListNode_Serialise);
  RWPointer(stream, &link->target, "trigger");
  return 1;
}
DETIP_NATIVE(sub_8254A3A8, scenePinataTriggeredTrigger_Serialise);

// scenePinataTriggeringAvatar_Serialise(stream, link): a trigger's link to a trigger avatar touching it: its list node
// and the trigger avatar. Returns 1.
int32_t scenePinataTriggeringAvatar_Serialise(serialise::serialiseStream_s* stream, scenePinataTriggerLink_s* link) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(scenePinataTriggerLink_s));
  RWStructure(stream, &link->node, "listNode", kNodeListNode, 1, ds::dsLinkedListNode_Serialise);
  RWPointer(stream, &link->target, "activator");
  return 1;
}
DETIP_NATIVE(sub_8254A490, scenePinataTriggeringAvatar_Serialise);

namespace {

// Whether the pair touches, as the tick works it out (the activator's avatar at pos).
bool Touches(const scenePinataTrigger_s* trigger, const scenePinataTriggerAvatar_s* activator, const ml::mlVec& pos) {
  const float reach = activator->radius + trigger->radius;
  const float distance = Distance(pos, trigger->position);
  return !(distance > reach);
}

// One pair of the tick, both taking part: linked with message 323 to both avatars when it starts touching, unlinked
// with message 324 to both when it stops. Returns whether it changed anything (a message went out, whose handlers may
// change anything of the game).
bool TickPair(scenePinataTrigger_s* trigger, scenePinataTriggerAvatar_s* activator) {
  ml::mlVec pos;
  avatar::avatarPosGet(activator->avatar, &pos);
  if (Touches(trigger, activator, pos)) {
    trigger->activated = 1;
    if (FindLinkTo(&activator->touching, trigger) == nullptr) {
      meAddTriggeredTriggerToLists(activator, trigger);
      avatar::avatarInst_s* const triggerAvatar = trigger->avatar;
      support::supportPinataMsg_Send_SceneTriggerActivated(triggerAvatar, trigger, triggerAvatar, activator->avatar);
      avatar::avatarInst_s* const activatorAvatar = activator->avatar;
      support::supportPinataMsg_Send_SceneTriggerActivated(activatorAvatar, trigger, trigger->avatar, activatorAvatar);
      return true;
    }
  } else if (FindLinkTo(&activator->touching, trigger) != nullptr) {
    meRemoveTriggeredTriggerFromLists(activator, trigger);
    avatar::avatarInst_s* const triggerAvatar = trigger->avatar;
    avatar::avatarInst_s* const activatorAvatar = activator->avatar;
    SendTriggerLeft(triggerAvatar, trigger, triggerAvatar, activatorAvatar);
    avatar::avatarInst_s* const activatorAvatarAfter = activator->avatar;
    avatar::avatarInst_s* const triggerAvatarAfter = trigger->avatar;
    SendTriggerLeft(activatorAvatarAfter, trigger, triggerAvatarAfter, activatorAvatarAfter);
    return true;
  }
  return false;
}

// The original's pairs of one trigger, from the trigger avatar at activatorNode to the end of the list.
void TickPairsFrom(scenePinataTrigger_s* trigger, dsLinkedListNode_s* activatorNode) {
  while (activatorNode != nullptr) {
    scenePinataTriggerAvatar_s* const activator = OwnerOf<scenePinataTriggerAvatar_s>(activatorNode);
    dsLinkedListNode_s* const nextActivator = activatorNode->nextPtr;
    if (activator->enabled != 0 && TakesPart(activator->avatar)) {
      TickPair(trigger, activator);
    }
    activatorNode = nextActivator;
  }
}

// The original's tick, from the trigger at triggerNode to the end of the list: every pair, in list order.
void TickTriggersFrom(scenePinataTriggerWorkspace_s* triggers, dsLinkedListNode_s* triggerNode) {
  while (triggerNode != nullptr) {
    scenePinataTrigger_s* const trigger = OwnerOf<scenePinataTrigger_s>(triggerNode);
    dsLinkedListNode_s* const nextTrigger = triggerNode->nextPtr;
    trigger->activated = 0;
    if (trigger->enabled != 0 && TakesPart(trigger->avatar)) {
      TickPairsFrom(trigger, triggers->avatarList.nextPtr);
    }
    triggerNode = nextTrigger;
  }
}

// Native only: the triggers' broad phase (docs/native_threading.md 10.2 and 16.2). Until a pair changes something, the
// tick only reads: positions, radii and links stay as they are, and a pair that does not touch and is not linked does
// nothing at all. So the trigger avatars are taken once, as the tick starts, sorted along x, and each trigger tests only
// those within its reach on x and z (with a margin for the rounding of the exact test) and those linked to it, in list
// order, which is the order of every pair that can do anything. At the first pair that changes something, a message's
// handler may move, add, free or switch anything, so the rest of the tick is the original's, from the pair after it.
class TriggerBroadPhase {
 public:
  // The trigger avatars as the tick finds them. (One phase a thread, its buffers kept from tick to tick.)
  void Build(scenePinataTriggerWorkspace_s* triggers) {
    activators_.clear();
    byX_.clear();
    always_.clear();
    linked_.clear();
    largestRadius_ = 0.0f;
    for (dsLinkedListNode_s* node = triggers->avatarList.nextPtr; node != nullptr; node = node->nextPtr) {
      scenePinataTriggerAvatar_s* const activator = OwnerOf<scenePinataTriggerAvatar_s>(node);
      const uint32_t index = static_cast<uint32_t>(activators_.size());
      activators_.push_back(activator);
      for (dsLinkedListNode_s* link = activator->touching.nextPtr; link != nullptr; link = link->nextPtr) {
        linked_.push_back({OwnerOf<scenePinataTriggerLink_s>(link)->target.get(), index});
      }
      if (activator->enabled == 0 || !TakesPart(activator->avatar)) {
        continue;  // no pair of it does anything this tick
      }
      ml::mlVec pos;
      avatar::avatarPosGet(activator->avatar, &pos);
      if (!std::isfinite(pos.x) || !std::isfinite(pos.y) || !std::isfinite(pos.z) || !std::isfinite(activator->radius)) {
        always_.push_back(index);  // the exact test of a position or radius of no number may say anything
        continue;
      }
      largestRadius_ = std::max(largestRadius_, activator->radius);
      byX_.push_back({pos.x, pos.z, index});
    }
    std::sort(byX_.begin(), byX_.end(), [](const Placed& a, const Placed& b) { return a.x < b.x; });
    // By trigger, only to be looked up; the order pairs are visited in is the list's, never this one's.
    std::sort(linked_.begin(), linked_.end(), [](const Link& a, const Link& b) { return std::less<const void*>()(a.trigger, b.trigger); });
  }

  // The trigger avatars of the trigger's pairs that can do anything, in list order.
  const std::vector<uint32_t>& Candidates(const scenePinataTrigger_s* trigger) {
    candidates_ = always_;
    const auto linkedFirst = std::lower_bound(linked_.begin(), linked_.end(), static_cast<const void*>(trigger), [](const Link& link, const void* key) { return std::less<const void*>()(link.trigger, key); });
    for (auto link = linkedFirst; link != linked_.end() && link->trigger == trigger; ++link) {
      candidates_.push_back(link->index);
    }
    const ml::mlVec& centre = trigger->position;
    if (!std::isfinite(centre.x) || !std::isfinite(centre.z) || !std::isfinite(trigger->radius)) {
      for (const Placed& placed : byX_) {
        candidates_.push_back(placed.index);
      }
    } else {
      const float reach = std::max(0.0f, trigger->radius + largestRadius_) * kReachScale + kReachMargin;
      const auto first = std::lower_bound(byX_.begin(), byX_.end(), centre.x - reach, [](const Placed& placed, float x) { return placed.x < x; });
      for (auto placed = first; placed != byX_.end() && !(placed->x > centre.x + reach); ++placed) {
        if (!(std::abs(placed->z - centre.z) > reach)) {
          candidates_.push_back(placed->index);
        }
      }
    }
    std::sort(candidates_.begin(), candidates_.end());
    candidates_.erase(std::unique(candidates_.begin(), candidates_.end()), candidates_.end());
    return candidates_;
  }

  scenePinataTriggerAvatar_s* Activator(uint32_t index) const { return activators_[index]; }
  size_t Count() const { return activators_.size(); }

 private:
  // The reach a trigger avatar is looked for in, grown well past the rounding of the exact test's float arithmetic.
  static constexpr float kReachScale = 1.001f;
  static constexpr float kReachMargin = 0.01f;

  struct Placed {
    float x;
    float z;
    uint32_t index;  // in the list
  };

  struct Link {
    const void* trigger;
    uint32_t index;  // the trigger avatar linked to it, in the list
  };

  std::vector<scenePinataTriggerAvatar_s*> activators_;  // the list, in order
  std::vector<Placed> byX_;                              // those taking part, sorted along x
  std::vector<uint32_t> always_;                         // those taking part whose test can say anything
  std::vector<Link> linked_;                             // every link of a trigger avatar to a trigger
  std::vector<uint32_t> candidates_;
  float largestRadius_ = 0.0f;
};

// The check mode's test of one trigger's candidates: every trigger avatar left out either takes no part or neither
// touches the trigger nor is linked to it, so the original's pair with it would do nothing.
void CheckLeftOut(const scenePinataTrigger_s* trigger, const TriggerBroadPhase& phase, const std::vector<uint32_t>& candidates) {
  size_t next = 0;
  for (uint32_t index = 0; index < phase.Count(); ++index) {
    if (next < candidates.size() && candidates[next] == index) {
      ++next;
      continue;
    }
    scenePinataTriggerAvatar_s* const activator = phase.Activator(index);
    if (activator->enabled == 0 || !TakesPart(activator->avatar)) {
      continue;
    }
    ml::mlVec pos;
    avatar::avatarPosGet(activator->avatar, &pos);
    const bool idle = !Touches(trigger, activator, pos) && FindLinkTo(&activator->touching, trigger) == nullptr;
    debug::debugAlgorithmChecked(debug::AlgorithmCheck::kTriggerPairs, idle, [&] { return std::format("trigger avatar {} of {} left out of a trigger's pairs it touches or is linked to", index, phase.Count()); });
  }
}

// The pairs (triggers times trigger avatars) from which the broad phase pays: below, the double loop's few distance
// tests cost less than sorting the trigger avatars.
constexpr size_t kBroadPhaseFromPairs = 512;

size_t ListLength(const dsLinkedListNode_s* head) {
  size_t length = 0;
  for (const dsLinkedListNode_s* node = head->nextPtr; node != nullptr; node = node->nextPtr) {
    ++length;
  }
  return length;
}

}  // namespace

// scenePinataTriggerTick(triggers): every enabled trigger tested against every enabled trigger avatar (both avatars
// taking part): a newly touching pair is linked and both avatars hear message 323 (entered); a pair that stopped
// touching is unlinked and both hear message 324 (left). A trigger's activated flag says whether anything touches it
// this tick.
//
// Natively the pairs go through a broad phase until the first one that changes something (TriggerBroadPhase); from
// there on, with fewer than kBroadPhaseFromPairs pairs, and in the original forms (debug_algorithms.h), every pair is
// tested as the original tests it. The check mode takes the broad phase whatever the count.
void scenePinataTriggerTick(scenePinataTriggerWorkspace_s* triggers) {
  DETIP_ZONE("scenePinataTriggerTick");
  const bool check = debug::debugAlgorithmsCheck();
  if (debug::debugAlgorithmsOriginal() || (!check && ListLength(&triggers->triggerList) * ListLength(&triggers->avatarList) < kBroadPhaseFromPairs)) {
    TickTriggersFrom(triggers, triggers->triggerList.nextPtr);
    return;
  }
  thread_local TriggerBroadPhase phase;
  phase.Build(triggers);
  for (dsLinkedListNode_s* triggerNode = triggers->triggerList.nextPtr; triggerNode != nullptr;) {
    scenePinataTrigger_s* const trigger = OwnerOf<scenePinataTrigger_s>(triggerNode);
    dsLinkedListNode_s* const nextTrigger = triggerNode->nextPtr;
    trigger->activated = 0;
    if (trigger->enabled == 0 || !TakesPart(trigger->avatar)) {
      triggerNode = nextTrigger;
      continue;
    }
    const std::vector<uint32_t>& candidates = phase.Candidates(trigger);
    if (check) {
      CheckLeftOut(trigger, phase, candidates);
    }
    for (const uint32_t index : candidates) {
      scenePinataTriggerAvatar_s* const activator = phase.Activator(index);
      dsLinkedListNode_s* const nextActivator = activator->node.nextPtr;
      if (activator->enabled == 0 || !TakesPart(activator->avatar)) {
        continue;
      }
      if (TickPair(trigger, activator)) {
        TickPairsFrom(trigger, nextActivator);
        TickTriggersFrom(triggers, nextTrigger);
        return;
      }
    }
    triggerNode = nextTrigger;
  }
}
DETIP_NATIVE(sub_825494E0, scenePinataTriggerTick);

namespace {

// A link a read stream makes from the stream's next node of `nodeType` (cleared) and begins reading; null when the
// stream has no such node.
scenePinataTriggerLink_s* ReadLink(serialise::serialiseStream_s* stream, const char* name, uint32_t nodeType) {
  serialise::serialiseTreeNode_s* const node = serialise::serialiseStreamReadFindStructureNodeX(stream, nodeType, name, 1);
  if (node == nullptr) {
    return nullptr;
  }
  scenePinataTriggerLink_s* const link = static_cast<scenePinataTriggerLink_s*>(gl::glMemAllocCleared(sizeof(scenePinataTriggerLink_s)));
  serialise::serialiseStreamReadBeginStructureX2(stream, node, link, name, nodeType);
  return link;
}

void SerialiseTouchingList(serialise::serialiseStream_s* stream, dsLinkedListNode_s* touching, const char* name, uint32_t nodeType, int32_t (*serialiseLink)(serialise::serialiseStream_s*, scenePinataTriggerLink_s*)) {
  using namespace serialise;
  const uint32_t type = stream->streamType;
  if (type == kStreamWrite || type == kStreamWriteStub) {
    dsLinkedListNode_s* node = touching->nextPtr;
    if (serialiseStreamRW_Push(stream) == 0) {
      return;
    }
    stream->isSerialisingLoop = 1;
    for (; node != nullptr; node = node->nextPtr) {
      // Retail quirk: the loop asks for a read stream on every link; on one it reads a link it never links in.
      if (serialiseStreamRW_IsReadStream(stream) != 0) {
        scenePinataTriggerLink_s* const read = ReadLink(stream, name, nodeType);
        if (read == nullptr) {
          continue;
        }
        serialiseLink(stream, read);
        serialiseStreamRW_EndStructureX2(stream);
      } else {
        scenePinataTriggerLink_s* const link = OwnerOf<scenePinataTriggerLink_s>(node);
        serialiseStreamWriteBeginStructureX(stream, link, name, nodeType, 1);
        serialiseLink(stream, link);
        serialiseStreamRW_EndStructureX2(stream);
      }
    }
  } else {
    scenePinataTriggerLink_s* link = nullptr;
    if (serialiseStreamRW_Push(stream) == 0) {
      return;
    }
    stream->isSerialisingLoop = 1;
    while (serialiseStreamReadGetNodeType(stream) == nodeType) {
      // Retail quirk: the links read are not linked into the list here (the registered list nodes restore the links),
      // and a stream that is not a read one writes the last link read, if any.
      if (serialiseStreamRW_IsReadStream(stream) != 0) {
        scenePinataTriggerLink_s* const read = ReadLink(stream, name, nodeType);
        if (read == nullptr) {
          continue;
        }
        link = read;
      } else if (link != nullptr) {
        serialiseStreamWriteBeginStructureX(stream, link, name, nodeType, 1);
      } else {
        continue;
      }
      serialiseLink(stream, link);
      serialiseStreamRW_EndStructureX2(stream);
    }
  }
  stream->isSerialisingLoop = 0;
  serialiseStreamRW_EndStructureX2(stream);
}

}  // namespace

// scenePinataTrigger_Serialise(stream, trigger): the trigger's touching list (its sentinel node, then the links to the
// trigger avatars touching it), the touch count, centre, radius, and its enabled and activated flags. Returns 1.
int32_t scenePinataTrigger_Serialise(serialise::serialiseStream_s* stream, scenePinataTrigger_s* trigger) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(scenePinataTrigger_s));
  RWStructure(stream, &trigger->touching, "activatorList_sentinel", kNodeListNode, 1, ds::dsLinkedListNode_Serialise);
  SerialiseTouchingList(stream, &trigger->touching, "activatorList", kNodeTriggeringAvatar, scenePinataTriggeringAvatar_Serialise);
  RWInt(stream, &trigger->touchCount, "activatorCount");
  RWStructure(stream, &trigger->position, "position", kNodeVec, 1, ml::mlVec_Serialise);
  RWFloat(stream, &trigger->radius, "radius");
  RWBool(stream, &trigger->enabled, "enabled");
  RWBool(stream, &trigger->activated, "activated");
  return 1;
}
DETIP_NATIVE(sub_82549B98, scenePinataTrigger_Serialise);

// scenePinataTriggerAvatar_Serialise(stream, activator): the trigger avatar's touching list (its sentinel node, then
// the links to the triggers it touches), the touch count, its avatar, radius and enabled flag. Returns 1.
int32_t scenePinataTriggerAvatar_Serialise(serialise::serialiseStream_s* stream, scenePinataTriggerAvatar_s* activator) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(scenePinataTriggerAvatar_s));
  RWStructure(stream, &activator->touching, "activatedList_sentinel", kNodeListNode, 1, ds::dsLinkedListNode_Serialise);
  SerialiseTouchingList(stream, &activator->touching, "activatedList", kNodeTriggeredTrigger, scenePinataTriggeredTrigger_Serialise);
  RWInt(stream, &activator->touchCount, "activatedCount");
  RWPointer(stream, &activator->avatar, "owner");
  RWFloat(stream, &activator->radius, "radius");
  RWBool(stream, &activator->enabled, "enabled");
  return 1;
}
DETIP_NATIVE(sub_82549FF0, scenePinataTriggerAvatar_Serialise);

}  // namespace detip::native::scene
