// serialise_stream, native: a stream over a serialise tree, its structure stack and its mode.

#include "game/ds/ds_list2.h"
#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::serialise {

namespace {

constexpr const char* kRootNodeName = "RootNode";
constexpr int32_t kStructureStackAllocSize = 256;

}  // namespace

// serialiseStreamConstruct(stream, tree): an undefined stream over tree, positioned inside its root node, with the
// root structure on the stack (its size 1 unless already set).
void serialiseStreamConstruct(serialiseStream_s* stream, const serialiseTree_s* tree) {
  stream->parent = nullptr;
  stream->currentNode = tree->rootNode;
  stream->streamType = kStreamUndefined;
  ds::dsList2ConstructX(&stream->structureStack, static_cast<int32_t>(sizeof(serialiseStreamStructureStackNode_s)), kStructureStackAllocSize, 0);
  serialiseStreamPushStructure(stream, nullptr, kRootNodeName);
  stream->parent = tree->rootNode;
  stream->currentNode = tree->rootNode->firstChild;
  serialiseStreamStructureStackNode_s* root = TopStructure(stream);
  if (root->structureSize == -1) {
    root->structureSize = 1;
  }
}
DETIP_NATIVE(sub_82281FF0, serialiseStreamConstruct);

// serialiseStreamDestruct(stream): pops the root structure, if the stack still holds one, and frees the stack.
void serialiseStreamDestruct(serialiseStream_s* stream) {
  ds::dsList2_s& stack = stream->structureStack;
  if (stack.top != stack.base) {
    const serialiseStreamStructureStackNode_s* entry = TopStructure(stream);
    stream->currentNode = stream->parent;
    stream->parent = entry->parent;
    stream->isSerialisingLoop = entry->isSerialisingLoop;
    stream->registerPointer = entry->registerPointer;
    stack.listSize = static_cast<uint16_t>(stack.listSize - 1);
    stack.top -= stack.blockSize;
  }
  ds::dsList2Destruct(&stack);
}
DETIP_NATIVE(sub_82282098, serialiseStreamDestruct);

// serialiseStreamPushStructure(stream, structurePtr, structureName): saves the stream's position on the structure
// stack and steps into the current node: it becomes the parent, its first child the current node.
void serialiseStreamPushStructure(serialiseStream_s* stream, void* structurePtr, const char* structureName) {
  auto* entry = static_cast<serialiseStreamStructureStackNode_s*>(ds::dsList2Insert(&stream->structureStack));
  entry->structurePtr = structurePtr;
  entry->structureName = structureName;
  entry->structureSize = -1;
  entry->parent = stream->parent;
  entry->isSerialisingLoop = stream->isSerialisingLoop;
  entry->registerPointer = stream->registerPointer;
  serialiseTreeNode_s* const current = stream->currentNode;
  stream->isSerialisingLoop = 0;
  stream->parent = current;
  stream->currentNode = current != nullptr ? current->firstChild.get() : nullptr;
}
DETIP_NATIVE(sub_82282100, serialiseStreamPushStructure);

// serialiseStreamSetStubMode(stream, on): a write or read stream becomes its stub type (it walks the structures but
// moves no data), or back. Other types are left alone.
void serialiseStreamSetStubMode(serialiseStream_s* stream, int32_t on) {
  const uint32_t type = stream->streamType;
  if (on != 0) {
    if (type == kStreamWrite) {
      stream->streamType = kStreamWriteStub;
    } else if (type == kStreamRead) {
      stream->streamType = kStreamReadStub;
    }
  } else {
    if (type == kStreamWriteStub) {
      stream->streamType = kStreamWrite;
    } else if (type == kStreamReadStub) {
      stream->streamType = kStreamRead;
    }
  }
}
DETIP_NATIVE(sub_82282180, serialiseStreamSetStubMode);

// serialiseStreamRW_IsReadStream(stream): 1 for a read stream, stub or not.
int32_t serialiseStreamRW_IsReadStream(const serialiseStream_s* stream) {
  const uint32_t type = stream->streamType;
  return (type == kStreamRead || type == kStreamReadStub) ? 1 : 0;
}
DETIP_NATIVE(sub_822821E0, serialiseStreamRW_IsReadStream);

// The fields the guest's callers read and write inline (native only).

uint32_t serialiseStreamGetIsSerialisingLoop(const serialiseStream_s* stream) {
  return stream->isSerialisingLoop;
}

void serialiseStreamSetIsSerialisingLoop(serialiseStream_s* stream, uint32_t isSerialisingLoop) {
  stream->isSerialisingLoop = isSerialisingLoop;
}

void serialiseStreamSetCurrentNode(serialiseStream_s* stream, serialiseTreeNode_s* node) {
  stream->currentNode = node;
}

// The size of the structure on top of the stack, which a _Serialise records unless it is set already (-1 is none).
// Natively it is the native structure's size: it only tells which structures lie inside which.
void serialiseStreamSetStructureSizeIfUnset(serialiseStream_s* stream, uint32_t size) {
  serialiseStreamStructureStackNode_s* top = TopStructure(stream);
  if (top->structureSize == -1) {
    top->structureSize = static_cast<int32_t>(size);
  }
}

// A node's data: its first word is a structure's pointer number. Null for none.
const uint32_t* serialiseTreeNodeGetData(const serialiseTreeNode_s* node) {
  return reinterpret_cast<const uint32_t*>(node->data.get());
}

uint32_t serialiseTreeNodeGetType(const serialiseTreeNode_s* node) {
  return node->type;
}

}  // namespace detip::native::serialise
