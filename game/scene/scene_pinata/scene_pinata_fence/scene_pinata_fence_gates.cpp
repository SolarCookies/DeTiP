// scene_pinata_fence_gates, native: the garden's fence gates, kept as a linked list of units (a list node and the
// gate avatar) behind a sentinel node in the gates workspace, and their save data.

#include "game/scene/scene_pinata_target.h"

#include "game/ds/ds_serialise.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

constexpr uint32_t kNodeTypeLinkedListNode = 1003;  // dsLinkedListNode_s
constexpr uint32_t kNodeTypeGateUnit = 39009;       // scenePinataFenceGatesUnit_s

constexpr const char* kNameGateList = "gateListSentinel";

// A list node member between a begin (its address registered) and an end, through dsLinkedListNode_Serialise.
void SerialiseListNode(serialise::serialiseStream_s* stream, ds::dsLinkedListNode_s* node, const char* name) {
  serialise::RWStructure(stream, node, name, kNodeTypeLinkedListNode, 1, ds::dsLinkedListNode_Serialise);
}

// One gate unit read: the stream's next unit node found, a cleared unit allocated and begun. Returns the unit, or
// null when the stream has no more (no allocation then).
scenePinataFenceGatesUnit_s* ReadUnit(serialise::serialiseStream_s* stream) {
  serialise::serialiseTreeNode_s* const node = serialise::serialiseStreamReadFindStructureNodeX(stream, kNodeTypeGateUnit, kNameGateList, 1);
  if (node == nullptr) {
    return nullptr;
  }
  scenePinataFenceGatesUnit_s* const unit = static_cast<scenePinataFenceGatesUnit_s*>(gl::glMemAllocCleared(sizeof(scenePinataFenceGatesUnit_s)));
  serialise::serialiseStreamReadBeginStructureX2(stream, node, unit, kNameGateList, kNodeTypeGateUnit);
  return unit;
}

// One gate unit written between its begin (registered) and its end.
void WriteUnit(serialise::serialiseStream_s* stream, scenePinataFenceGatesUnit_s* unit) {
  serialise::serialiseStreamWriteBeginStructureX(stream, unit, kNameGateList, kNodeTypeGateUnit, 1);
  scenePinataFenceGatesUnit_Serialise(stream, unit);
  serialise::serialiseStreamRW_EndStructureX2(stream);
}

}  // namespace

// scenePinataFenceGatesAdd(gates, avatar): a new unit for the gate avatar, linked in after the first node reached from
// the sentinel by its previous links. Returns the unit.
scenePinataFenceGatesUnit_s* scenePinataFenceGatesAdd(scenePinataFenceGatesWorkspace_s* gates, avatar::avatarInst_s* avatar) {
  scenePinataFenceGatesUnit_s* const unit = static_cast<scenePinataFenceGatesUnit_s*>(gl::glMemAlloc(sizeof(scenePinataFenceGatesUnit_s)));
  unit->avatar = avatar;
  ds::dsLinkedListNode_s* first = &gates->gateListSentinel;
  while (first->prevPtr != nullptr) {
    first = first->prevPtr;
  }
  ds::dsLinkedListNode_s* const next = first->nextPtr;
  first->nextPtr = &unit->node;
  unit->node.prevPtr = first;
  unit->node.nextPtr = next;
  if (next != nullptr) {
    next->prevPtr = &unit->node;
  }
  return unit;
}
DETIP_NATIVE(sub_8253DEE0, scenePinataFenceGatesAdd);

// scenePinataFenceGatesUnit_Serialise(stream, unit): the unit's list node and its avatar pointer. Returns 1.
int32_t scenePinataFenceGatesUnit_Serialise(serialise::serialiseStream_s* stream, scenePinataFenceGatesUnit_s* unit) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(scenePinataFenceGatesUnit_s));
  SerialiseListNode(stream, &unit->node, "node");
  serialise::RWPointer(stream, &unit->avatar, "avatar");
  return 1;
}
DETIP_NATIVE(sub_8253DF60, scenePinataFenceGatesUnit_Serialise);

// scenePinataFenceGatesWorkspace_Serialise(stream, gates): the garden's size and half width, the sentinel, then the
// gate units as a loop of structures in a push: a writing stream walks the list from the sentinel, a reading one takes
// units while the stream's next node is one. Returns 1.
int32_t scenePinataFenceGatesWorkspace_Serialise(serialise::serialiseStream_s* stream, scenePinataFenceGatesWorkspace_s* gates) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(scenePinataFenceGatesWorkspace_s));
  RWInt(stream, &gates->sizeOfGarden, "sizeOfGarden");
  RWFloat(stream, &gates->gardenHalfWidth, "gardenHalfWidth");
  SerialiseListNode(stream, &gates->gateListSentinel, "gateListSentinel_sentinel");
  const uint32_t type = stream->streamType;
  if (type == kStreamWrite || type == kStreamWriteStub) {
    ds::dsLinkedListNode_s* node = gates->gateListSentinel.nextPtr;
    if (serialiseStreamRW_Push(stream) == 0) {
      return 1;
    }
    stream->isSerialisingLoop = 1;
    for (; node != nullptr; node = node->nextPtr) {
      // Retail quirk: the loop asks for a read stream on every unit; on one it reads a unit it never links in.
      if (serialiseStreamRW_IsReadStream(stream) != 0) {
        scenePinataFenceGatesUnit_s* const read = ReadUnit(stream);
        if (read == nullptr) {
          continue;
        }
        scenePinataFenceGatesUnit_Serialise(stream, read);
        serialiseStreamRW_EndStructureX2(stream);
      } else {
        WriteUnit(stream, reinterpret_cast<scenePinataFenceGatesUnit_s*>(node));
      }
    }
  } else {
    scenePinataFenceGatesUnit_s* unit = nullptr;
    if (serialiseStreamRW_Push(stream) == 0) {
      return 1;
    }
    stream->isSerialisingLoop = 1;
    while (serialiseStreamReadGetNodeType(stream) == kNodeTypeGateUnit) {
      // Retail quirk: the units read are not linked into the list here (the registered node pointers restore the
      // links), and a stream that is not a read one writes the last unit read, if any.
      if (serialiseStreamRW_IsReadStream(stream) != 0) {
        scenePinataFenceGatesUnit_s* const read = ReadUnit(stream);
        if (read != nullptr) {
          unit = read;
          scenePinataFenceGatesUnit_Serialise(stream, unit);
          serialiseStreamRW_EndStructureX2(stream);
        }
      } else if (unit != nullptr) {
        WriteUnit(stream, unit);
      }
    }
  }
  stream->isSerialisingLoop = 0;
  serialiseStreamRW_EndStructureX2(stream);
  return 1;
}
DETIP_NATIVE(sub_8253E048, scenePinataFenceGatesWorkspace_Serialise);

}  // namespace detip::native::scene
