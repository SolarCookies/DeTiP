// serialise_tree, native: the tree a save is made of, its nodes, and looking values up in it.
//
// meGetVariableNameHash (sub_82282F60), which names every node, sits with these functions in the guest but has its
// native version in game/skeleton/skeleton_build.cpp.

#include <cstring>
#include <map>
#include <mutex>

#include "game/ds/ds_memorycontainer.h"
#include "game/serialise/serialise.h"
#include "game/serialise/serialise_savedata.h"
#include "game/skeleton/skeleton.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::serialise {

namespace {

constexpr const char* kExtraValueName = "extraValue";  // the only name a double is looked up by

uint16_t NameHash(const char* name) {
  return static_cast<uint16_t>(skeleton::meGetVariableNameHash(name));
}

bool Matches(const serialiseTreeNode_s* node, uint16_t type, uint16_t hash) {
  return node->type == type && node->variableNameHash == hash;
}

// The lookup every serialiseTreeNodeGet... does: node itself if it is a `type` node named by `hash`, else (unless
// disableSearch) the first such node among it and its next siblings. Null when there is none.
serialiseTreeNode_s* FindValueNode(serialiseTreeNode_s* node, uint16_t type, uint16_t hash, int32_t disableSearch) {
  if (node == nullptr) {
    return nullptr;
  }
  if (Matches(node, type, hash)) {
    return node;
  }
  if (disableSearch != 0) {
    return nullptr;
  }
  for (; node != nullptr; node = node->nextSibling) {
    if (Matches(node, type, hash)) {
      return node;
    }
  }
  return nullptr;
}

// A found node's value of type T copied into result, or zero.
template <typename T>
serialiseTreeNode_s* GetValue(serialiseTreeNode_s* node, uint16_t type, const char* name, T* result, int32_t disableSearch) {
  serialiseTreeNode_s* const found = FindValueNode(node, type, NameHash(name), disableSearch);
  if (found != nullptr) {
    std::memcpy(result, found->data.get(), sizeof(T));
  } else {
    *result = T{};
  }
  return found;
}

// The serialise functions of the structure node types (the guest's constant table at 0x82BE9D38, 991 entries sorted
// by type). Natively a module installs its own when it goes native.
struct SerialiseFunctionTable {
  std::mutex mutex;
  std::map<uint16_t, serialiseFunc> functions;
};

SerialiseFunctionTable& TheSerialiseFunctionTable() {
  static SerialiseFunctionTable* const table = new SerialiseFunctionTable;
  return *table;
}

}  // namespace

// serialiseTreeCreate(dataSize, nodeCapacity, pointerRefMax): an empty tree with room for nodeCapacity nodes and
// dataSize bytes of data, carved from one cleared shadow buffer in that order, as the guest's write tree is from the
// manager's buffer. The guest takes the memory sizes in bytes and the shadow buffer from its caller; natively the tree
// owns its buffer, and a node's size depends on the pointer width. Its guest words are a retail save's until a read
// replaces them.
serialiseTree_s* serialiseTreeCreate(uint32_t dataSize, uint32_t nodeCapacity, uint32_t pointerRefMax) {
  auto* tree = New<serialiseTree_s>();
  const uint32_t nodeBytes = nodeCapacity * static_cast<uint32_t>(sizeof(serialiseTreeNode_s));
  const uint32_t bufferBytes = nodeBytes + dataSize;
  auto* buffer = static_cast<uint8_t*>(AllocateCleared(bufferBytes));
  tree->shadowBuffer = buffer;
  tree->shadowBufferSize = bufferBytes;
  const uint32_t nodeUsed = ds::dsMemoryContainerConstructCustomMemoryX(&tree->nodeMemory, nodeBytes, buffer, static_cast<int32_t>(bufferBytes), 1);
  tree->nodeMemory.allocSize = savedata::kContainerGrowth;
  ds::dsMemoryContainerConstructCustomMemoryX(&tree->dataMemory, dataSize, buffer + nodeUsed, static_cast<int32_t>(bufferBytes - nodeUsed), 1);
  tree->dataMemory.allocSize = savedata::kContainerGrowth;
  tree->pointerRefLookUp.maxRef = pointerRefMax;
  tree->guest.nodeMemoryBase = savedata::kRetailNodeMemoryBase;
  tree->guest.tree = savedata::kDefaultTree;
  tree->guest.lookUpStackBase = savedata::kDefaultLookUpStackBase;
  tree->guest.lookUpStackMax = savedata::kDefaultLookUpStackMax;
  tree->guest.lookUpPageBase = savedata::kDefaultLookUpPageBase;
  return tree;
}
DETIP_NATIVE(sub_82282200, serialiseTreeCreate);

// serialiseTreeDestroy(tree): frees the tree and its memory. The containers forget the shadow buffer before they are
// destroyed (only units a full container added are theirs), as the guest's do with its shadow buffer.
void serialiseTreeDestroy(serialiseTree_s* tree) {
  if (tree == nullptr) {
    return;
  }
  tree->dataMemory.firstUnit.base = nullptr;
  ds::dsMemoryContainerDestruct(&tree->dataMemory);
  tree->nodeMemory.firstUnit.base = nullptr;
  ds::dsMemoryContainerDestruct(&tree->nodeMemory);
  Free(tree->shadowBuffer.get());
  Delete(tree);
}
DETIP_NATIVE(sub_822822F0, serialiseTreeDestroy);

// size bytes of node data from the tree's data memory, aligned as the guest aligns them (4 for words, 2 for shorts, 0
// for bytes). The data memory starts 16 byte aligned natively and 8 byte aligned on the guest, so offsets agree.
uint8_t* serialiseTreeAllocNodeData(serialiseTree_s* tree, uint32_t size, int32_t alignment) {
  return static_cast<uint8_t*>(ds::dsMemoryContainerAlloc(&tree->dataMemory, size, 0, alignment));
}

namespace {

serialiseTreeNode_s* NewNode(serialiseTree_s* tree, serialiseTreeNode_s* parent, serialiseTreeNode_s* lastChild, uint16_t variableNameHash, uint16_t dataType) {
  auto* node = static_cast<serialiseTreeNode_s*>(ds::dsMemoryContainerAlloc(&tree->nodeMemory, sizeof(serialiseTreeNode_s), 0, 4));
  node->variableNameHash = variableNameHash;
  node->firstChild = nullptr;
  node->nextSibling = nullptr;
  if (parent != nullptr && parent->firstChild == nullptr) {
    parent->firstChild = node;
  }
  if (lastChild != nullptr) {
    lastChild->nextSibling = node;
  }
  node->type = dataType;
  node->data = nullptr;
  return node;
}

}  // namespace

// serialiseTreeCreateNode(tree, parent, lastChild, name, dataType): a new node without data, the first child of parent
// if it has none yet, the next sibling of lastChild.
serialiseTreeNode_s* serialiseTreeCreateNode(serialiseTree_s* tree, serialiseTreeNode_s* parent, serialiseTreeNode_s* lastChild, const char* name, uint16_t dataType) {
  return NewNode(tree, parent, lastChild, NameHash(name), dataType);
}
DETIP_NATIVE(sub_822823E0, serialiseTreeCreateNode);

// serialiseTreeCreateNodeFromHash(tree, parent, lastChild, variableNameHash, dataType): serialiseTreeCreateNode for a
// name already hashed.
serialiseTreeNode_s* serialiseTreeCreateNodeFromHash(serialiseTree_s* tree, serialiseTreeNode_s* parent, serialiseTreeNode_s* lastChild, uint16_t variableNameHash, uint16_t dataType) {
  return NewNode(tree, parent, lastChild, variableNameHash, dataType);
}
DETIP_NATIVE(sub_82282468, serialiseTreeCreateNodeFromHash);

// The nodes made so far (they follow each other in the first unit while the tree fits a save), what they take in a
// save (16 bytes each), the data bytes used, and a node's place among them (native only: the guest measures its
// containers inline).
uint32_t serialiseTreeGetNodeCount(const serialiseTree_s* tree) {
  uint32_t count = 0;
  for (const ds::dsLinkedListNode_s* unit = &tree->nodeMemory.firstUnit.node; unit != nullptr; unit = unit->nextPtr) {
    const auto* memory = reinterpret_cast<const ds::dsMemoryContainerUnit_s*>(unit);
    count += static_cast<uint32_t>((memory->top.get() - memory->base.get()) / static_cast<std::ptrdiff_t>(sizeof(serialiseTreeNode_s)));
  }
  return count;
}

uint32_t serialiseTreeGetNodeBytes(const serialiseTree_s* tree) {
  return serialiseTreeGetNodeCount(tree) * savedata::kNodeBytes;
}

uint32_t serialiseTreeGetDataBytes(const serialiseTree_s* tree) {
  uint32_t bytes = 0;
  for (const ds::dsLinkedListNode_s* unit = &tree->dataMemory.firstUnit.node; unit != nullptr; unit = unit->nextPtr) {
    const auto* memory = reinterpret_cast<const ds::dsMemoryContainerUnit_s*>(unit);
    bytes += static_cast<uint32_t>(memory->top.get() - memory->base.get());
  }
  return bytes;
}

uint32_t serialiseTreeGetNodeIndex(const serialiseTree_s* tree, const serialiseTreeNode_s* node) {
  const auto* first = reinterpret_cast<const serialiseTreeNode_s*>(tree->nodeMemory.firstUnit.base.get());
  return static_cast<uint32_t>(node - first);
}

// serialiseTreeNodeGetAddress(node, name, disableSearch): the address node called name, or null.
serialiseTreeNode_s* serialiseTreeNodeGetAddress(serialiseTreeNode_s* node, const char* name, int32_t disableSearch) {
  return FindValueNode(node, kNodeAddress, NameHash(name), disableSearch);
}
DETIP_NATIVE(sub_822824E0, serialiseTreeNodeGetAddress);

// serialiseTreeNodeGetInt(node, name, result, disableSearch): the int node called name, its value in result (0 when
// there is none).
serialiseTreeNode_s* serialiseTreeNodeGetInt(serialiseTreeNode_s* node, const char* name, uint32_t* result, int32_t disableSearch) {
  return GetValue(node, kNodeInt, name, result, disableSearch);
}
DETIP_NATIVE(sub_82282588, serialiseTreeNodeGetInt);

// serialiseTreeNodeGetTag(node, name, result, tagType, disableSearch): as serialiseTreeNodeGetInt for a pinata tag node
// of tagType (native only, docs/native_tags.md 3.5).
serialiseTreeNode_s* serialiseTreeNodeGetTag(serialiseTreeNode_s* node, const char* name, uint32_t* result, uint16_t tagType, int32_t disableSearch) {
  return GetValue(node, tagType, name, result, disableSearch);
}

// serialiseTreeNodeGetBool(node, name, result, disableSearch): as serialiseTreeNodeGetInt for a bool node.
serialiseTreeNode_s* serialiseTreeNodeGetBool(serialiseTreeNode_s* node, const char* name, uint32_t* result, int32_t disableSearch) {
  return GetValue(node, kNodeBool, name, result, disableSearch);
}
DETIP_NATIVE(sub_82282640, serialiseTreeNodeGetBool);

// serialiseTreeNodeGetInt64(node, name, result, disableSearch): as serialiseTreeNodeGetInt for a 64 bit int node.
serialiseTreeNode_s* serialiseTreeNodeGetInt64(serialiseTreeNode_s* node, const char* name, uint64_t* result, int32_t disableSearch) {
  return GetValue(node, kNodeInt64, name, result, disableSearch);
}
DETIP_NATIVE(sub_822826F8, serialiseTreeNodeGetInt64);

// serialiseTreeNodeGetShort(node, name, result, disableSearch): as serialiseTreeNodeGetInt for a short node.
serialiseTreeNode_s* serialiseTreeNodeGetShort(serialiseTreeNode_s* node, const char* name, uint16_t* result, int32_t disableSearch) {
  return GetValue(node, kNodeShort, name, result, disableSearch);
}
DETIP_NATIVE(sub_822827B0, serialiseTreeNodeGetShort);

// serialiseTreeNodeGetByte(node, name, result, disableSearch): as serialiseTreeNodeGetInt for a byte node.
serialiseTreeNode_s* serialiseTreeNodeGetByte(serialiseTreeNode_s* node, const char* name, uint8_t* result, int32_t disableSearch) {
  return GetValue(node, kNodeByte, name, result, disableSearch);
}
DETIP_NATIVE(sub_82282868, serialiseTreeNodeGetByte);

// serialiseTreeNodeGetFloat(node, name, result, disableSearch): as serialiseTreeNodeGetInt for a float node.
serialiseTreeNode_s* serialiseTreeNodeGetFloat(serialiseTreeNode_s* node, const char* name, float* result, int32_t disableSearch) {
  return GetValue(node, kNodeFloat, name, result, disableSearch);
}
DETIP_NATIVE(sub_82282920, serialiseTreeNodeGetFloat);

// serialiseTreeNodeGetDouble(node, name, result, disableSearch): as serialiseTreeNodeGetInt for a double node. The
// retail build only ever looks doubles up as "extraValue": the name is not read.
serialiseTreeNode_s* serialiseTreeNodeGetDouble(serialiseTreeNode_s* node, [[maybe_unused]] const char* name, double* result, int32_t disableSearch) {
  return GetValue(node, kNodeDouble, kExtraValueName, result, disableSearch);
}
DETIP_NATIVE(sub_822829D8, serialiseTreeNodeGetDouble);

// serialiseTreeNodeGetBits(node, name, result, disableSearch): as serialiseTreeNodeGetInt for a bits node.
serialiseTreeNode_s* serialiseTreeNodeGetBits(serialiseTreeNode_s* node, const char* name, uint32_t* result, int32_t disableSearch) {
  return GetValue(node, kNodeBits, name, result, disableSearch);
}
DETIP_NATIVE(sub_82282A88, serialiseTreeNodeGetBits);

// serialiseTreeNodeGetString(node, name, result, maxSize, disableSearch): the string node called name, copied into
// result (at most maxSize - 1 characters, always terminated, the rest of result untouched as strncpy_s leaves it). An
// empty result when there is none. With maxSize 0 the guest writes the byte before result; natively nothing is copied.
serialiseTreeNode_s* serialiseTreeNodeGetString(serialiseTreeNode_s* node, const char* name, char* result, uint32_t maxSize, int32_t disableSearch) {
  serialiseTreeNode_s* const found = FindValueNode(node, kNodeString, NameHash(name), disableSearch);
  if (found == nullptr) {
    result[0] = 0;
    return nullptr;
  }
  if (maxSize == 0) {
    return found;
  }
  const char* source = reinterpret_cast<const char*>(found->data.get());
  uint32_t length = 0;
  while (length < maxSize - 1 && source[length] != 0) {
    result[length] = source[length];
    ++length;
  }
  result[length] = 0;
  result[maxSize - 1] = 0;
  return found;
}
DETIP_NATIVE(sub_82282B40, serialiseTreeNodeGetString);

// serialiseTreeNodeGetBlock(node, name, block, blockSize, disableSearch): the block node called name, copied into
// block. A node of another size counts as none (and stops the search); with none, block is cleared.
serialiseTreeNode_s* serialiseTreeNodeGetBlock(serialiseTreeNode_s* node, const char* name, void* block, uint32_t blockSize, int32_t disableSearch) {
  serialiseTreeNode_s* const found = FindValueNode(node, kNodeBlock, NameHash(name), disableSearch);
  uint32_t size = 0;
  if (found != nullptr) {
    std::memcpy(&size, found->data.get(), sizeof(size));
  }
  if (found == nullptr || size != blockSize) {
    std::memset(block, 0, blockSize);
    return nullptr;
  }
  const uint8_t* source = found->data.get() + sizeof(uint32_t);  // the size comes first
  if (blockSize != 0 && block != source) {
    std::memcpy(block, source, blockSize);
  }
  return found;
}
DETIP_NATIVE(sub_82282C00, serialiseTreeNodeGetBlock);

// serialiseTreeNodeGetPointerRef(node, name, pointerRef, disableSearch): as serialiseTreeNodeGetInt for a pointer ref
// node: the number the save gave the pointer.
serialiseTreeNode_s* serialiseTreeNodeGetPointerRef(serialiseTreeNode_s* node, const char* name, uint32_t* pointerRef, int32_t disableSearch) {
  return GetValue(node, kNodePointerRef, name, pointerRef, disableSearch);
}
DETIP_NATIVE(sub_82282D50, serialiseTreeNodeGetPointerRef);

// serialiseTreeNodeGetStructure(node, structureType, name): the first structure node of structureType among node and
// its next siblings, called name unless name is null.
serialiseTreeNode_s* serialiseTreeNodeGetStructure(serialiseTreeNode_s* node, uint16_t structureType, const char* name) {
  const uint16_t hash = NameHash(name);
  for (; node != nullptr; node = node->nextSibling) {
    const uint16_t type = node->type;
    if (type >= kNodeStructure && type == structureType && (name == nullptr || node->variableNameHash == hash)) {
      return node;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_82282E08, serialiseTreeNodeGetStructure);

// serialiseTreeNodeTypeGetSerialiseFunction(type): the _Serialise of a structure node type, or null. The guest binary
// searches its constant table; natively the table holds what modules installed.
serialiseFunc serialiseTreeNodeTypeGetSerialiseFunction(uint32_t type) {
  SerialiseFunctionTable& table = TheSerialiseFunctionTable();
  std::lock_guard lock(table.mutex);
  const auto found = table.functions.find(static_cast<uint16_t>(type));
  return found != table.functions.end() ? found->second : nullptr;
}
DETIP_NATIVE(sub_82282ED0, serialiseTreeNodeTypeGetSerialiseFunction);

// A structure type's _Serialise installed (native only), for a module that goes native.
void serialiseTreeNodeTypeSetSerialiseFunction(uint16_t type, serialiseFunc func) {
  SerialiseFunctionTable& table = TheSerialiseFunctionTable();
  std::lock_guard lock(table.mutex);
  table.functions[type] = func;
}

}  // namespace detip::native::serialise
