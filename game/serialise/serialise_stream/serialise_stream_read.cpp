// serialise_stream_read, native: reading values and structures back from a read stream's tree.
//
// Every value read looks at the stream's current node first, then (unless the stream is serialising a loop) at all the
// children of the structure being read, so a save that lacks a value or holds them in another order still loads. What
// is not found reads as zero. Stub streams read nothing.

#include <cstring>

#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::serialise {

namespace {

bool IsStub(const serialiseStream_s* stream) {
  const uint32_t type = stream->streamType;
  return type == kStreamReadStub || type == kStreamWriteStub;
}

// The read every serialiseStreamRead...X of a plain value does, through the tree getter `get` (node, name, result,
// disableSearch). The current node moves past a value found there.
template <typename T>
int32_t ReadValue(serialiseStream_s* stream, T* result, const char* name, serialiseTreeNode_s* (*get)(serialiseTreeNode_s*, const char*, T*, int32_t)) {
  if (IsStub(stream)) {
    return 0;
  }
  serialiseTreeNode_s* const parent = stream->parent;
  if (parent == nullptr) {
    *result = T{};
    return 0;
  }
  serialiseTreeNode_s* node = get(stream->currentNode, name, result, 0);
  if (node != nullptr) {
    stream->currentNode = node->nextSibling;
  }
  if (stream->isSerialisingLoop == 0 && node == nullptr) {
    node = get(parent->firstChild, name, result, 0);
    if (node == nullptr) {
      *result = T{};
    }
  }
  return node != nullptr ? 1 : 0;
}

}  // namespace

// serialiseStreamReadFindStructureNodeX(stream, structureType, structureName, noWarning): the structure node to read
// next: of structureType and called structureName, from the current node on, else (unless serialising a loop) among
// the children of the structure being read. Null for a write stream or without one.
serialiseTreeNode_s* serialiseStreamReadFindStructureNodeX(serialiseStream_s* stream, uint32_t type, const char* name, [[maybe_unused]] uint32_t noWarning) {
  const uint32_t streamType = stream->streamType;
  if (streamType == kStreamWrite || streamType == kStreamWriteStub) {
    return nullptr;
  }
  serialiseTreeNode_s* const parent = stream->parent;
  if (parent == nullptr) {
    return nullptr;
  }
  const uint16_t structureType = static_cast<uint16_t>(type);
  serialiseTreeNode_s* node = serialiseTreeNodeGetStructure(stream->currentNode, structureType, name);
  if (stream->isSerialisingLoop == 0 && node == nullptr) {
    node = serialiseTreeNodeGetStructure(parent->firstChild, structureType, name);
  }
  return node;
}
DETIP_NATIVE(sub_82280448, serialiseStreamReadFindStructureNodeX);

// serialiseStreamReadBeginStructureX2(stream, structureNode, structurePtr, structureName, structureType): steps into
// structureNode (found by type and name when null) to read the structure at structurePtr, and registers structurePtr
// for the pointer number the save gave it. 0 when there is no such node, or no structurePtr outside a push.
int32_t serialiseStreamReadBeginStructureX2(serialiseStream_s* stream, serialiseTreeNode_s* structureNode, void* structurePtr, const char* structureName, uint32_t structureType) {
  if (structurePtr == nullptr && static_cast<uint16_t>(structureType) != kNodeStructurePush) {
    return 0;
  }
  serialiseTreeNode_s* node = structureNode;
  if (node == nullptr) {
    node = serialiseStreamReadFindStructureNodeX(stream, structureType, structureName, stream->isSerialisingLoop);
    if (node == nullptr) {
      return 0;
    }
  }
  stream->currentNode = node;
  serialiseStreamPushStructure(stream, structurePtr, structureName);
  const uint32_t* pointerRef = serialiseTreeNodeGetData(node);
  if (pointerRef != nullptr && *pointerRef != 0) {
    serialiseStreamReadPointerRefRegisterAddressX(stream, structurePtr, *pointerRef, node->type);
  }
  return 1;
}
DETIP_NATIVE(sub_822804C8, serialiseStreamReadBeginStructureX2);

// serialiseStreamReadEndStructureX(stream, structure): steps out of the structure being read; the current node becomes
// the one after it. The structure is not read.
void serialiseStreamReadEndStructureX(serialiseStream_s* stream, [[maybe_unused]] void* structure) {
  const serialiseStreamStructureStackNode_s* entry = TopStructure(stream);
  stream->currentNode = stream->parent;
  stream->parent = entry->parent;
  stream->isSerialisingLoop = entry->isSerialisingLoop;
  stream->registerPointer = entry->registerPointer;
  ds::dsList2_s& stack = stream->structureStack;
  stack.top -= stack.blockSize;
  stack.listSize = static_cast<uint16_t>(stack.listSize - 1);
  serialiseTreeNode_s* const current = stream->currentNode;
  if (current != nullptr) {
    stream->currentNode = current->nextSibling;
  }
}
DETIP_NATIVE(sub_82280570, serialiseStreamReadEndStructureX);

// serialiseStreamReadIntX(stream, result, variableName): 1 when the int was found.
int32_t serialiseStreamReadIntX(serialiseStream_s* stream, uint32_t* result, const char* variableName) {
  return ReadValue(stream, result, variableName, &serialiseTreeNodeGetInt);
}
DETIP_NATIVE(sub_822805E0, serialiseStreamReadIntX);

// serialiseStreamReadTagX(stream, result, variableName, tagType): a pinata tag of tagType (kNodeTag or
// kNodeTagIdentity), else one of the other kind (a field whose role depends on its value, as an egg's baby tag), else
// an int of that name, as saves made before the tag nodes hold it. 1 when one was found.
// Native only (docs/native_tags.md 3.5).
int32_t serialiseStreamReadTagX(serialiseStream_s* stream, uint32_t* result, const char* variableName, uint16_t tagType) {
  auto getTag = [](serialiseTreeNode_s* node, const char* name, uint32_t* value, int32_t disableSearch) {
    return serialiseTreeNodeGetTag(node, name, value, kNodeTag, disableSearch);
  };
  auto getIdentity = [](serialiseTreeNode_s* node, const char* name, uint32_t* value, int32_t disableSearch) {
    return serialiseTreeNodeGetTag(node, name, value, kNodeTagIdentity, disableSearch);
  };
  const bool identity = tagType == kNodeTagIdentity;
  if (ReadValue(stream, result, variableName, identity ? +getIdentity : +getTag) != 0 || ReadValue(stream, result, variableName, identity ? +getTag : +getIdentity) != 0) {
    return 1;
  }
  return ReadValue(stream, result, variableName, &serialiseTreeNodeGetInt);
}

// serialiseStreamReadBoolX(stream, result, variableName): 1 when the bool was found.
int32_t serialiseStreamReadBoolX(serialiseStream_s* stream, uint32_t* result, const char* variableName) {
  return ReadValue(stream, result, variableName, &serialiseTreeNodeGetBool);
}
DETIP_NATIVE(sub_822806B0, serialiseStreamReadBoolX);

// serialiseStreamReadInt64X(stream, result, variableName): 1 when the 64 bit int was found.
int32_t serialiseStreamReadInt64X(serialiseStream_s* stream, uint64_t* result, const char* variableName) {
  return ReadValue(stream, result, variableName, &serialiseTreeNodeGetInt64);
}
DETIP_NATIVE(sub_82280780, serialiseStreamReadInt64X);

// serialiseStreamReadByteX(stream, result, variableName): 1 when the byte was found.
int32_t serialiseStreamReadByteX(serialiseStream_s* stream, uint8_t* result, const char* variableName) {
  return ReadValue(stream, result, variableName, &serialiseTreeNodeGetByte);
}
DETIP_NATIVE(sub_82280850, serialiseStreamReadByteX);

// serialiseStreamReadShortX(stream, result, variableName): 1 when the short was found.
int32_t serialiseStreamReadShortX(serialiseStream_s* stream, uint16_t* result, const char* variableName) {
  return ReadValue(stream, result, variableName, &serialiseTreeNodeGetShort);
}
DETIP_NATIVE(sub_82280920, serialiseStreamReadShortX);

// serialiseStreamReadFloatX(stream, result, variableName): 1 when the float was found.
int32_t serialiseStreamReadFloatX(serialiseStream_s* stream, float* result, const char* variableName) {
  return ReadValue(stream, result, variableName, &serialiseTreeNodeGetFloat);
}
DETIP_NATIVE(sub_822809F0, serialiseStreamReadFloatX);

// serialiseStreamReadDoubleX(stream, result, variableName): 1 when the double was found. The retail build looks
// doubles up as "extraValue" whatever the name.
int32_t serialiseStreamReadDoubleX(serialiseStream_s* stream, double* result, const char* variableName) {
  return ReadValue(stream, result, variableName, &serialiseTreeNodeGetDouble);
}
DETIP_NATIVE(sub_82280AD0, serialiseStreamReadDoubleX);

// serialiseStreamReadStringX(stream, result, maxSize, variableName): 1 when the string was found; else result is
// empty.
int32_t serialiseStreamReadStringX(serialiseStream_s* stream, char* result, uint32_t maxSize, const char* variableName) {
  if (IsStub(stream)) {
    return 0;
  }
  serialiseTreeNode_s* const parent = stream->parent;
  if (parent == nullptr) {
    result[0] = 0;
    return 0;
  }
  serialiseTreeNode_s* node = serialiseTreeNodeGetString(stream->currentNode, variableName, result, maxSize, 0);
  if (node != nullptr) {
    stream->currentNode = node->nextSibling;
  }
  if (stream->isSerialisingLoop == 0 && node == nullptr) {
    node = serialiseTreeNodeGetString(parent->firstChild, variableName, result, maxSize, 0);
    if (node == nullptr) {
      result[0] = 0;
    }
  }
  return node != nullptr ? 1 : 0;
}
DETIP_NATIVE(sub_82280BB0, serialiseStreamReadStringX);

// serialiseStreamReadBlockX(stream, result, blockSize, variableName): 1 when a block of blockSize bytes was found;
// else result is cleared. Nothing happens without a result.
int32_t serialiseStreamReadBlockX(serialiseStream_s* stream, void* result, uint32_t blockSize, const char* variableName) {
  if (result == nullptr || IsStub(stream)) {
    return 0;
  }
  serialiseTreeNode_s* const parent = stream->parent;
  if (parent == nullptr) {
    std::memset(result, 0, blockSize);
    return 0;
  }
  serialiseTreeNode_s* node = serialiseTreeNodeGetBlock(stream->currentNode, variableName, result, blockSize, 0);
  if (node != nullptr) {
    stream->currentNode = node->nextSibling;
  }
  if (stream->isSerialisingLoop == 0 && node == nullptr) {
    node = serialiseTreeNodeGetBlock(parent->firstChild, variableName, result, blockSize, 0);
    if (node == nullptr) {
      std::memset(result, 0, blockSize);
    }
  }
  return node != nullptr ? 1 : 0;
}
DETIP_NATIVE(sub_82280C88, serialiseStreamReadBlockX);

// serialiseStreamReadPointerX(stream, slot, assign, variableName): reads the pointer number the save stored and points
// the slot at what that number stands for. A target not read yet leaves the slot null (0xBADBADBA on the guest, which
// a Ptr cannot hold) and puts it on the number's patch up list, to get the target later. 1 when the number was found.
// Serialising a loop, a number not found leaves the slot as it was. `assign` writes the slot, whatever its type.
int32_t serialiseStreamReadPointerX(serialiseStream_s* stream, void* slot, serialisePointerAssignFunc assign, const char* variableName) {
  if (IsStub(stream)) {
    return 0;
  }
  serialiseTreeNode_s* const parent = stream->parent;
  if (parent == nullptr) {
    assign(slot, nullptr, 0);
    return 0;
  }
  uint32_t pointerRef = 0;
  serialiseTreeNode_s* node = serialiseTreeNodeGetPointerRef(stream->currentNode, variableName, &pointerRef, 0);
  if (node != nullptr) {
    stream->currentNode = node->nextSibling;
  }
  if (stream->isSerialisingLoop != 0) {
    if (node == nullptr) {
      return 0;
    }
  } else if (node == nullptr) {
    node = serialiseTreeNodeGetPointerRef(parent->firstChild, variableName, &pointerRef, 0);
    if (node == nullptr) {
      assign(slot, nullptr, 0);
      return 0;
    }
  }
  if (pointerRef == 0) {
    assign(slot, nullptr, 0);
    return 1;
  }
  serialiseStreamReadPointerRefTableEntry_s* entry = serialiseStreamReadPointerRefLookUp(AsRead(stream), pointerRef);
  if (entry->pointer == nullptr && entry->functionAddress == 0) {
    entry->pointerPatchUpList.push_back(serialisePointerPatch_s{slot, assign});
  }
  assign(slot, entry->pointer, entry->functionAddress);
  return 1;
}
DETIP_NATIVE(sub_82280E30, serialiseStreamReadPointerX);

// serialiseStreamReadGetNodeType(stream): the type of the current node, 0 without one.
uint16_t serialiseStreamReadGetNodeType(const serialiseStream_s* stream) {
  const serialiseTreeNode_s* node = stream->currentNode;
  return node != nullptr ? node->type : uint16_t{0};
}
DETIP_NATIVE(sub_82280FA8, serialiseStreamReadGetNodeType);

}  // namespace detip::native::serialise
