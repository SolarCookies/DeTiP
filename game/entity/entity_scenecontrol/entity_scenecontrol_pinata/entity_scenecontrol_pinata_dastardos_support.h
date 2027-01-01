#pragma once

// entity scenecontrol pinata, native: what the Dastardos, helpers and Seedos controllers share beyond
// entity_scenecontrol_pinata_common.h: the thread's random seed step, the float a seed makes, the payloads of the
// messages they read, the juice and pinata actor parts an avatar holds, and the linked lists of nodes their
// serialisers inline.

#include <bit>
#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/ds/ds_serialise.h"
#include "game/ds/ds_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj_types.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/serialise/serialise.h"

namespace detip::native::entity::scenecontrol {

using ml::NextRandomSeed;

// The float in [0, 1) a seed's low 23 bits make (as the mantissa of a float in [1, 2), less one).
inline float RandomUnitOf(uint32_t seed, float one) {
  return std::bit_cast<float>((seed & 0x7FFFFFu) | 0x3F800000u) - one;
}

// A message whose payload starts with an avatar (+4).
struct entityScenePinataMsgAvatar_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;
};

using pinatajuice::JuiceOf;

// A pinata actor's own part: its juice is the part's first member, so the juice pointer finds it (guest +0xAA0).
inline pinataactor::pinataactorInst_s* PinataActorPartOf(const avatar::avatarInst_s* actor) {
  return reinterpret_cast<pinataactor::pinataactorInst_s*>(JuiceOf(actor));
}

// The garden a pinata actor's juice belongs to (guest avatar +2728, the juice's +8).
inline garden::gardenMain_s* JuiceGarden(const avatar::avatarInst_s* actor) {
  return JuiceOf(actor)->garden;
}

// A list node of the controllers' own linked lists: its link first ({previous, next}).
template <typename Node>
inline Node* NodeOf(ds::dsLinkedListNode_s* link) {
  return reinterpret_cast<Node*>(link);
}

// One of the controllers' linked lists of `Node` as their serialisers inline it: its sentinel node (a member structure
// of node 1003), then its nodes as a loop of structures of `nodeType` under `name`. A write stream walks the list
// (asking for a read stream at every node, as the macro does: on one it reads a node it never links in); a read stream
// takes nodes while the stream's next one is of the type, each read into a cleared block (the registered pointers
// restore the links). Retail quirk: a node a read stream cannot find leaves it looking at the same node.
template <typename Node>
void SerialiseNodeList(serialise::serialiseStream_s* stream, ds::dsLinkedListNode_s* sentinel, const char* sentinelName, const char* name, uint32_t nodeType, int32_t (*serialiseNode)(serialise::serialiseStream_s*, Node*)) {
  using namespace serialise;
  constexpr uint32_t kNodeLinkedListNode = 1003;
  RWStructure(stream, sentinel, sentinelName, kNodeLinkedListNode, 1, ds::dsLinkedListNode_Serialise);
  const auto readNode = [&]() -> Node* {
    serialiseTreeNode_s* const found = serialiseStreamReadFindStructureNodeX(stream, nodeType, name, 1);
    if (found == nullptr) {
      return nullptr;
    }
    Node* const block = static_cast<Node*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(Node))));
    serialiseStreamReadBeginStructureX2(stream, found, block, name, nodeType);
    return block;
  };
  const auto serialiseOne = [&](Node* node) {
    serialiseNode(stream, node);
    serialiseStreamRW_EndStructureX2(stream);
  };
  const uint32_t type = stream->streamType;
  if (type == kStreamWrite || type == kStreamWriteStub) {
    ds::dsLinkedListNode_s* link = sentinel->nextPtr;
    if (serialiseStreamRW_Push(stream) == 0) {
      return;
    }
    stream->isSerialisingLoop = 1;
    for (; link != nullptr; link = link->nextPtr) {
      if (serialiseStreamRW_IsReadStream(stream) != 0) {
        Node* const read = readNode();
        if (read != nullptr) {
          serialiseOne(read);
        }
      } else {
        serialiseStreamWriteBeginStructureX(stream, link, name, nodeType, 1);
        serialiseOne(NodeOf<Node>(link));
      }
    }
  } else {
    Node* node = nullptr;
    if (serialiseStreamRW_Push(stream) == 0) {
      return;
    }
    stream->isSerialisingLoop = 1;
    while ((serialiseStreamReadGetNodeType(stream) & 0xFFFFu) == nodeType) {
      if (serialiseStreamRW_IsReadStream(stream) != 0) {
        Node* const read = readNode();
        if (read != nullptr) {
          node = read;
          serialiseOne(node);
        }
      } else if (node != nullptr) {
        serialiseStreamWriteBeginStructureX(stream, node, name, nodeType, 1);
        serialiseOne(node);
      }
    }
  }
  stream->isSerialisingLoop = 0;
  serialiseStreamRW_EndStructureX2(stream);
}

}  // namespace detip::native::entity::scenecontrol
