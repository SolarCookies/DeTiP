// entity mind pinata animal gates, native (stage 1 game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/
// entity_mind_pinata_animal_gates.cpp): the animal mind's gates: the gate fences it opens, closes and keeps out of its
// paths.

#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_gates.h"

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_support.h"
#include "game/scene/scene_pinata_target.h"
#include "game/scene/scene_region.h"
#include "game/serialise/serialise.h"

namespace detip::native::entity {

namespace {

// entityMindPinataAnimalGateInst_s.state.
constexpr int32_t kGateStateClosed = 3;  // 4 for a gate standing open
constexpr int32_t kGateStateOpening = 5;  // waiting for the gate's open anim to end
constexpr int32_t kGateStateOpen = 6;
constexpr int32_t kGateStateBlocked = 7;  // blocked for a while (blockTimer)
constexpr int32_t kGateStateBlocked2 = 8;
constexpr int32_t kGateStateNotInPath = 9;

constexpr float kBlockTimerSeconds = 240.0f;  // 0x82161464

// The path nodes the tick tests: the pathing nodes through a gate and the node the path must not reach (locals of the
// original's frame), and how far along the path each test looks.
constexpr int32_t kOpenGatePathNodes = 8;
constexpr int32_t kNotInPathPathNodes = 6;

// The gate's entry in the mind's gate list (meFindGateState, inlined), null when it has none.
entityMindPinataAnimalGateInst_s* FindGate(entityMindPinataAnimalInst_s* mind, const avatar::avatarInst_s* gate) {
  const ds::dsList2_s& gates = mind->_gates.gateList;
  for (uint8_t* entry = gates.base; entry < gates.top.get(); entry += sizeof(entityMindPinataAnimalGateInst_s)) {
    entityMindPinataAnimalGateInst_s* const unit = reinterpret_cast<entityMindPinataAnimalGateInst_s*>(entry);
    if (unit->gate == gate) {
      return unit;
    }
  }
  return nullptr;
}

// supportPinataFenceIsGate and the gate's state, inlined: a gate standing open (its state 3 or 6).
bool IsOpenGate(const avatar::avatarInst_s* gate) {
  if (entityAvatarPinataFenceGetStatsIsGate(gate) == 0) {
    return false;
  }
  const int32_t state = entityAvatarPinataFenceGetState(gate);
  return state == 3 || state == 6;
}

// scenePinataFencePanelsGetNodesForPathingThroughGate then scenePathPassesThrough: whether the path goes through the
// gate's nodes, within maxNodes of its nodes. The gate is crossable unless its state is 1, 4 or 7.
bool PathPassesThroughGate(const scene::scenePathObject_s* path, const avatar::avatarInst_s* gate, int32_t maxNodes) {
  int32_t nodes[4];
  int32_t gateNode;
  const int32_t state = entityAvatarPinataFenceGetState(gate);
  const uint32_t crossable = (state == 1 || state == 7 || state == 4) ? 0u : 1u;
  const scene::scenePinataFencePanels_s* const panels = garden::gardenMainGetFencePanels(entityAvatarPinataFenceGetGarden(gate));
  const uint32_t isDouble = entityAvatarPinataFenceGetIsDouble(gate) != 0 ? 1u : 0u;
  scene::scenePinataFencePanelsGetNodesForPathingThroughGate(panels, nodes, &gateNode, entityAvatarPinataFenceGetPos(gate), entityAvatarPinataFenceGetDir(gate), isDouble, crossable);
  return scene::scenePathPassesThrough(path, nodes, gateNode, maxNodes) != 0;
}

// The gate pushed onto a list of avatar pointers (the body's), grown by its grow size when full.
void PushGate(ds::dsList2_s* list, avatar::avatarInst_s* gate) {
  if (list->top.get() == list->max.get()) {
    ds::meRealloc(list, list->allocSize);
  }
  uint8_t* const slot = list->top;
  list->listSize = static_cast<uint16_t>(list->listSize + 1);
  list->top = slot + list->blockSize;
  *reinterpret_cast<Ptr<avatar::avatarInst_s>*>(slot) = gate;
}

}  // namespace

// entityMindPinataAnimalGatesTick(mind): steps every gate the mind knows. An opening gate whose anim ended is open, and
// when the path goes through it, blocked for 240 seconds (or dropped when not in use); a blocked gate counts its timer
// down by the gate's step and is dropped at 0; a gate not in the path is set to close once the path goes through it.
// Every gate kept goes onto the body's anticipated contact list (its deflect's first list, the body's +2188).
void entityMindPinataAnimalGatesTick(entityMindPinataAnimalInst_s* mind) {
  ds::dsList2_s* const gates = &mind->_gates.gateList;
  avatar::avatarInst_s* const actor = AnimalActor(mind);
  uint8_t* top = mind->_gates.gateList.top;
  entityBodyPinataInst_s* const body = EntityPinataBodyOf(ActorPart(actor)->body.get());
  uint8_t* cursor = mind->_gates.gateList.base;
  while (cursor < top) {
    entityMindPinataAnimalGateInst_s* const entry = reinterpret_cast<entityMindPinataAnimalGateInst_s*>(cursor);
    bool drop = false;
    switch (entry->state) {
      case kGateStateOpening: {
        if (avatar::avatarAnimIsStreamAtEnd(entry->gate, 0) == 0) {
          break;
        }
        if (entry->inUse == 0) {
          drop = true;
          break;
        }
        const scene::scenePathObject_s* const path = actor->_pathObject.pathObject;
        entry->state = kGateStateOpen;
        if (!PathPassesThroughGate(path, entry->gate, kOpenGatePathNodes)) {
          break;
        }
        // meFindGateState, inlined: the entry of the gate, which is this one. The original would write its state at
        // guest address 0 when none was found, which cannot happen here.
        entityMindPinataAnimalGateInst_s* const found = FindGate(mind, entry->gate);
        if (found != nullptr) {
          found->blockTimer = kBlockTimerSeconds;
          found->state = kGateStateBlocked;
          found->blockKnown = 0;
        }
        break;
      }
      case kGateStateBlocked:
      case kGateStateBlocked2:
        if (!WordIsSet(entry->blockTimer)) {
          break;
        }
        drop = CountDown(entry->blockTimer, entry->gate->_timer.secs) == 0.0f;
        break;
      case kGateStateNotInPath: {
        const scene::scenePathObject_s* const path = actor->_pathObject.pathObject;
        if (path != nullptr && PathPassesThroughGate(path, entry->gate, kNotInPathPathNodes)) {
          entityMindPinataAnimal_meSetGateToOpenOrClose(mind, entry->gate, 0);
        }
        break;
      }
      default:
        break;
    }
    if (drop) {
      // The last gate moves into this one, which is stepped again.
      ds::dsList2RemoveBlockQuick(gates, entry);
      top -= sizeof(entityMindPinataAnimalGateInst_s);
      continue;
    }
    PushGate(&body->_deflect.anticipatedContacts, entry->gate);
    cursor += sizeof(entityMindPinataAnimalGateInst_s);
  }
}
DETIP_NATIVE(sub_823947C0, entityMindPinataAnimalGatesTick);

// entityMindPinataAnimalGatesAddGateAsNotInPath(mind, gate): the gate added to the mind's gates (state 9, in use)
// unless it is there already (meFindGateState, inlined).
void entityMindPinataAnimalGatesAddGateAsNotInPath(entityMindPinataAnimalInst_s* mind, avatar::avatarInst_s* gate) {
  if (FindGate(mind, gate) != nullptr) {
    return;
  }
  entityMindPinataAnimalGateInst_s* const entry = static_cast<entityMindPinataAnimalGateInst_s*>(ds::dsList2Insert(&mind->_gates.gateList));
  entry->gate = gate;
  entry->isSub = 0;
  entry->state = kGateStateNotInPath;
  entry->inUse = 1;
  entry->blockTimer = 0.0f;
  entry->blockKnown = 0;
}
DETIP_NATIVE(sub_82394738, entityMindPinataAnimalGatesAddGateAsNotInPath);

// entityMindPinataAnimal_meSetGateToOpenOrClose(mind, gate, open): the mind's state for the gate (made when it has none;
// a sub gate's entry is left alone): state 4 when the gate is a gate standing open, else 3, in use unless it is to
// open, no block timer; its sub gate gets a sub entry like it. The mind then notes a gate to close (+492) or one to
// open (+488). The sub gate's entry takes the gate's entry's values: the original reads them through the entry's old
// address after an insert that may have moved the list, which still held the same values.
void entityMindPinataAnimal_meSetGateToOpenOrClose(entityMindPinataAnimalInst_s* mind, avatar::avatarInst_s* gate, uint32_t open) {
  ds::dsList2_s* const gates = &mind->_gates.gateList;
  entityMindPinataAnimalGateInst_s* entry = FindGate(mind, gate);
  if (entry != nullptr) {
    if (entry->isSub != 0) {
      return;
    }
  } else {
    entry = static_cast<entityMindPinataAnimalGateInst_s*>(ds::dsList2Insert(gates));
  }
  entry->gate = gate;
  const uint32_t standing = IsOpenGate(gate) ? 1u : 0u;
  entry->isSub = 0;
  entry->blockKnown = 0;
  entry->blockTimer = 0.0f;
  entry->inUse = open == 0 ? 1u : 0u;
  entry->state = kGateStateClosed + static_cast<int32_t>(standing);
  avatar::avatarInst_s* const sub = entityAvatarPinataFenceGetSubGate(gate);
  if (sub != nullptr) {
    const int32_t state = entry->state;
    const uint32_t inUse = entry->inUse;
    const float blockTimer = entry->blockTimer;
    entityMindPinataAnimalGateInst_s* subEntry = FindGate(mind, sub);
    if (subEntry == nullptr) {
      subEntry = static_cast<entityMindPinataAnimalGateInst_s*>(ds::dsList2Insert(gates));
    }
    subEntry->gate = entityAvatarPinataFenceGetSubGate(gate);
    subEntry->state = state;
    subEntry->inUse = inUse;
    subEntry->isSub = 1;
    subEntry->blockTimer = blockTimer;
    subEntry->blockKnown = 0;
  }
  if (IsOpenGate(gate)) {
    mind->_gates.mustPushCloseScript = 1;
  } else {
    mind->_gates.mustPushOpenScript = 1;
  }
}
DETIP_NATIVE(sub_82394A60, entityMindPinataAnimal_meSetGateToOpenOrClose);

// entityMindPinataAnimalGateInst_Serialise(stream, gate): a gate of the animal mind (24 bytes on the guest): gate,
// state, inUse, isSub, blockTimer, blockKnown.
int32_t entityMindPinataAnimalGateInst_Serialise(serialise::serialiseStream_s* stream, entityMindPinataAnimalGateInst_s* gate) {
  using namespace serialise;
  SetSize(stream, sizeof(entityMindPinataAnimalGateInst_s));
  RWPointer(stream, &gate->gate, "gate");
  RWInt(stream, &gate->state, "state");
  RWBool(stream, &gate->inUse, "inUse");
  RWBool(stream, &gate->isSub, "isSub");
  RWFloat(stream, &gate->blockTimer, "blockTimer");
  RWBool(stream, &gate->blockKnown, "blockKnown");
  return 1;
}
DETIP_NATIVE(sub_82394C00, entityMindPinataAnimalGateInst_Serialise);

}  // namespace detip::native::entity
