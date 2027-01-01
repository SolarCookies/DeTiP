// serialise_stream_write, native: the write stream, which grows a tree from what modules serialise, and the save data
// codec: a tree to the bytes of a save and back (serialise_savedata.h has the layout).

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <format>
#include <mutex>
#include <set>
#include <string>

#include "game/ds/ds_memorycontainer.h"
#include "game/serialise/serialise.h"
#include "game/serialise/serialise_savedata.h"
#include "core/native.h"
#include "core/native_alloc.h"
#include "platform/platform_log.h"

namespace detip::native::serialise {

namespace {

using namespace savedata;

constexpr const char* kEmptyName = "";
constexpr const char* kRootName = "GhouliesXML";

// The write tree's room at scale 1: what the guest's 14 MB shadow buffer holds. A save that outgrows it is written
// again with twice the room (meSaveBegin), so natively the room grows with the garden.
constexpr uint32_t kWriteNodeCapacity = kNodeMemorySize / kNodeBytes;
constexpr uint32_t kWriteDataMemorySize = kDataMemorySize;
constexpr uint32_t kWritePointerRefMax = 1;

// The rooms a save gives the node and the data memory: the guest's when the tree fits them (the retail layout), else
// just what the tree uses (native only, docs/native_budget.md 4.1).
uint32_t SaveNodeRoom(uint32_t nodeCount) {
  const uint32_t used = nodeCount * kNodeBytes;
  return std::max(kNodeMemorySize, used);
}

uint32_t SaveDataRoom(uint32_t dataUsed) {
  const uint32_t aligned = (dataUsed + 3u) & ~3u;
  return std::max(kDataMemorySize, aligned);
}

// The first node of the tree's node memory and the first byte of its data memory.
const serialiseTreeNode_s* FirstNode(const serialiseTree_s* tree) {
  return reinterpret_cast<const serialiseTreeNode_s*>(tree->nodeMemory.firstUnit.base.get());
}

const uint8_t* FirstData(const serialiseTree_s* tree) {
  return tree->dataMemory.firstUnit.base.get();
}

// A memory container's units past the first: a tree that needed them does not fit a save.
bool HasExtraUnits(const ds::dsMemoryContainer_s& container) {
  return container.firstUnit.node.nextPtr != nullptr;
}

// A dsMemoryContainer_s of the guest's tree copy: one unit of `size` bytes at base, used up to top, its lastUnit its
// own first unit, growing by 256 KB.
void StoreContainer(uint8_t* container, uint32_t ownAddress, uint32_t size, uint32_t base, uint32_t top, uint32_t alwaysClear) {
  StoreBig32(container + kContainerSizeAllocated, size);
  StoreBig32(container + kContainerBase, base);
  StoreBig32(container + kContainerTop, top);
  StoreBig32(container + kContainerLastUnit, ownAddress);
  StoreBig32(container + kContainerAllocSize, kContainerGrowth);
  StoreBig32(container + kContainerAlwaysClear, alwaysClear);
}

}  // namespace

// The bytes of a tree's save data (serialiseTreeWriteSaveData): kSaveDataBytes for a tree that fits the guest's
// rooms, more for one that outgrew them (native only).
uint32_t serialiseTreeGetSaveDataBytes(const serialiseTree_s* tree) {
  return kNodeMemoryStart + SaveNodeRoom(serialiseTreeGetNodeCount(tree)) + SaveDataRoom(serialiseTreeGetDataBytes(tree));
}

// The save data of a tree written to saveData (serialiseTreeGetSaveDataBytes): the file header, the memory description
// with the copy of the guest's tree, the node memory and the data memory, every value in the save's byte order and the
// unused room zero. A tree within the guest's rooms gives the retail layout; a bigger one rooms of its own size, which
// the description names, so a load finds them. Returns the bytes written, or 0 when the tree spilled out of its first
// memory units (the manager writes a save again with more room before that). Native only: on the guest the tree
// already sits in the save container, and serialiseStreamWriteRetrieveSaveData only fills the two headers.
uint32_t serialiseTreeWriteSaveData(const serialiseTree_s* tree, uint8_t* saveData) {
  const uint32_t nodeCount = serialiseTreeGetNodeCount(tree);
  const uint32_t dataUsed = serialiseTreeGetDataBytes(tree);
  if (HasExtraUnits(tree->nodeMemory) || HasExtraUnits(tree->dataMemory)) {
    return 0;
  }
  const uint32_t nodeRoom = SaveNodeRoom(nodeCount);
  const uint32_t dataRoom = SaveDataRoom(dataUsed);
  const uint32_t saveBytes = kNodeMemoryStart + nodeRoom + dataRoom;
  std::memset(saveData, 0, saveBytes);
  const serialiseSaveGuestWords_s& guest = tree->guest;
  const uint32_t nodeBase = guest.nodeMemoryBase;
  const uint32_t dataBase = nodeBase + nodeRoom;
  const uint32_t nodeUsed = nodeCount * kNodeBytes;
  const serialiseTreeNode_s* nodes = FirstNode(tree);
  const uint8_t* data = FirstData(tree);
  auto nodeAddress = [&](const serialiseTreeNode_s* node) -> uint32_t {
    return node != nullptr ? nodeBase + static_cast<uint32_t>(node - nodes) * kNodeBytes : 0u;
  };
  auto dataAddress = [&](const uint8_t* value) -> uint32_t {
    return value != nullptr ? dataBase + static_cast<uint32_t>(value - data) : 0u;
  };

  uint8_t* header = saveData;
  StoreBig32(header + kHeaderSizeOf, kFileHeaderBytes);
  StoreBig32(header + kHeaderIdTag, kIdTag);
  StoreBig32(header + kHeaderFileType, kFileTypeBIN);
  StoreBig32(header + kHeaderFileVersion, kFileVersion);
  StoreBig32(header + kHeaderDataMemorySize, dataUsed);
  StoreBig32(header + kHeaderNodeMemorySize, nodeUsed);
  StoreBig32(header + kHeaderPointerRefMax, tree->pointerRefLookUp.maxRef);

  uint8_t* memory = saveData + kFileHeaderBytes;
  StoreBig32(memory + kMemoryNodeMemoryBase, nodeBase);
  StoreBig32(memory + kMemoryNodeMemorySize, nodeRoom);
  StoreBig32(memory + kMemoryDataMemoryBase, dataBase);
  StoreBig32(memory + kMemoryDataMemoryUsed, dataUsed);
  StoreBig32(memory + kMemoryTree, guest.tree);
  StoreBig32(memory + kMemoryNodeMemoryOffset, kNodeMemoryOffset);

  uint8_t* copy = memory + kMemoryTreeCopy;
  StoreBig32(copy + kTreeRootNode, nodeAddress(tree->rootNode));
  StoreContainer(copy + kTreeNodeMemory, guest.tree + kTreeNodeMemory, nodeRoom, nodeBase, nodeBase + nodeUsed, 1);
  StoreContainer(copy + kTreeDataMemory, guest.tree + kTreeDataMemory, dataRoom, dataBase, dataBase + dataUsed, 1);
  StoreContainer(copy + kTreeNameMemory, guest.tree + kTreeNameMemory, 0, 0, 0, 1);
  uint8_t* stack = copy + kTreeLookUpStack;  // dsList2_s: base, top, max, blockSize, allocSize, listSize
  StoreBig32(stack + 0x0, guest.lookUpStackBase);
  StoreBig32(stack + 0x4, guest.lookUpStackBase);
  StoreBig32(stack + 0x8, guest.lookUpStackMax);
  Store16(stack + 0xC, kLookUpStackBlockSize);
  Store16(stack + 0xE, kLookUpStackAllocSize);
  StoreBig32(copy + kTreeLookUpPages, kLookUpPageBlockSize);
  StoreContainer(copy + kTreeLookUpPageMemory, guest.tree + kTreeLookUpPageMemory, kLookUpPageBytes, guest.lookUpPageBase, guest.lookUpPageBase, 0);
  StoreBig32(copy + kTreeMaxRef, tree->pointerRefLookUp.maxRef);
  StoreBig32(copy + kTreeShadowBuffer, nodeBase);
  StoreBig32(copy + kTreeShadowBufferSize, nodeRoom + dataRoom);

  uint8_t* nodeMemory = saveData + kNodeMemoryStart;
  uint8_t* dataMemory = nodeMemory + nodeRoom;
  std::memcpy(dataMemory, data, dataUsed);
  for (uint32_t i = 0; i < nodeCount; ++i) {
    const serialiseTreeNode_s& node = nodes[i];
    uint8_t* record = nodeMemory + i * kNodeBytes;
    StoreBig32(record + kNodeFirstChild, nodeAddress(node.firstChild));
    StoreBig32(record + kNodeNextSibling, nodeAddress(node.nextSibling));
    Store16(record + kNodeType, node.type);
    Store16(record + kNodeNameHash, node.variableNameHash);
    StoreBig32(record + kNodeData, dataAddress(node.data));
    if (node.data != nullptr) {
      ReorderValue(node.type, dataMemory + (node.data.get() - data));
    }
  }
  return saveBytes;
}

// The tree a save's data holds, from its memory description at `memory` with `bytes` of the save after it: the nodes
// and values in host order, linked as the save links them, and the guest words the save carries. Null when the save
// is not one (links or values outside its memory). The guest relocates the tree where it lies instead
// (serialiseStreamWriteRestoreSaveData, meRelocateNodes).
serialiseTree_s* serialiseTreeReadSaveData(const uint8_t* memory, uint64_t bytes) {
  if (bytes < kMemoryBytes) {
    return nullptr;
  }
  const uint8_t* copy = memory + kMemoryTreeCopy;
  const uint32_t nodeBase = LoadBig32(memory + kMemoryNodeMemoryBase);
  const uint32_t nodeRoom = LoadBig32(memory + kMemoryNodeMemorySize);
  const uint32_t dataBase = LoadBig32(memory + kMemoryDataMemoryBase);
  const uint32_t dataUsed = LoadBig32(memory + kMemoryDataMemoryUsed);
  const int64_t nodeOffset = static_cast<int32_t>(LoadBig32(memory + kMemoryNodeMemoryOffset));
  const uint32_t nodeTop = LoadBig32(copy + kTreeNodeMemory + kContainerTop);
  if (nodeTop < nodeBase || (nodeTop - nodeBase) % kNodeBytes != 0 || nodeTop - nodeBase > nodeRoom) {
    return nullptr;
  }
  const uint32_t nodeCount = (nodeTop - nodeBase) / kNodeBytes;
  if (nodeOffset < 0 || static_cast<uint64_t>(nodeOffset) + nodeRoom + dataUsed > bytes || nodeCount == 0) {
    return nullptr;
  }

  serialiseTree_s* tree = serialiseTreeCreate(dataUsed, nodeCount, LoadBig32(copy + kTreeMaxRef));
  tree->guest.nodeMemoryBase = nodeBase;
  tree->guest.tree = LoadBig32(memory + kMemoryTree);
  tree->guest.lookUpStackBase = LoadBig32(copy + kTreeLookUpStack);
  tree->guest.lookUpStackMax = LoadBig32(copy + kTreeLookUpStack + 0x8);
  tree->guest.lookUpPageBase = LoadBig32(copy + kTreeLookUpPageMemory + kContainerBase);

  auto* nodes = static_cast<serialiseTreeNode_s*>(ds::dsMemoryContainerAlloc(&tree->nodeMemory, nodeCount * static_cast<uint32_t>(sizeof(serialiseTreeNode_s)), 0, 4));
  uint8_t* data = serialiseTreeAllocNodeData(tree, dataUsed, 0);
  const uint8_t* nodeMemory = memory + nodeOffset;
  const uint8_t* dataMemory = nodeMemory + nodeRoom;
  std::memcpy(data, dataMemory, dataUsed);
  bool valid = true;
  auto nodeAt = [&](uint32_t address) -> serialiseTreeNode_s* {
    if (address == 0) {
      return nullptr;
    }
    const uint32_t offset = address - nodeBase;
    if (address < nodeBase || offset % kNodeBytes != 0 || offset / kNodeBytes >= nodeCount) {
      valid = false;
      return nullptr;
    }
    return &nodes[offset / kNodeBytes];
  };
  for (uint32_t i = 0; i < nodeCount && valid; ++i) {
    const uint8_t* record = nodeMemory + i * kNodeBytes;
    serialiseTreeNode_s& node = nodes[i];
    node.firstChild = nodeAt(LoadBig32(record + kNodeFirstChild));
    node.nextSibling = nodeAt(LoadBig32(record + kNodeNextSibling));
    node.type = Load16(record + kNodeType);
    node.variableNameHash = Load16(record + kNodeNameHash);
    const uint32_t value = LoadBig32(record + kNodeData);
    node.data = nullptr;
    if (value != 0) {
      const uint32_t offset = value - dataBase;
      if (value < dataBase || offset > dataUsed || offset + OrderedBytes(node.type) > dataUsed) {
        valid = false;
        break;
      }
      node.data = data + offset;
      ReorderValue(node.type, data + offset);
    }
  }
  tree->rootNode = nodeAt(LoadBig32(copy + kTreeRootNode));
  if (!valid || tree->rootNode == nullptr) {
    serialiseTreeDestroy(tree);
    return nullptr;
  }
  return tree;
}

// serialiseStreamWriteRetrieveSaveData(stream, saveData): the write stream's tree as save data
// (serialiseStreamWriteGetSaveDataBytes at saveData, what follows the 48 byte save game header in the save container).
// 1, or 0 when the tree does not fit.
int32_t serialiseStreamWriteRetrieveSaveData(serialiseStream_s* stream, uint8_t* saveData) {
  return serialiseTreeWriteSaveData(AsWrite(stream)->tree, saveData) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_8227C360, serialiseStreamWriteRetrieveSaveData);

uint32_t serialiseStreamWriteGetSaveDataBytes(serialiseStream_s* stream) {
  return serialiseTreeGetSaveDataBytes(AsWrite(stream)->tree);
}

// serialiseStreamWriteRestoreSaveData(memory, bytes): the tree of the save data whose memory description is at
// memory, ready to read (see serialiseTreeReadSaveData). The guest relocates the save's nodes where they lie
// (meRelocateNodes); natively the read builds the links, so a load does not need the walk.
serialiseTree_s* serialiseStreamWriteRestoreSaveData(const uint8_t* memory, uint64_t bytes) {
  return serialiseTreeReadSaveData(memory, bytes);
}
DETIP_NATIVE(sub_8227C498, serialiseStreamWriteRestoreSaveData);

namespace {

// A link of a save's node record moved from the block at oldBase to the one at newBase; null stays null.
uint32_t Relocate(uint32_t address, uint32_t oldBase, uint32_t newBase) {
  return address != 0 ? address - oldBase + newBase : 0u;
}

}  // namespace

// meRelocateNodes(nodeMemory, nodeMemoryBytes, node, oldNodeMemory, newNodeMemory, oldDataMemory, newDataMemory): moves
// node, its next siblings and all their children from the old node and data memory to the new, in a save's own bytes:
// their child and sibling links by the node memory's move, their data by the data memory's. nodeMemory holds the
// node records (big endian, 16 bytes each) that now lie at guest address newNodeMemory; node is a new address. The
// guest walks its tree in place with the same arithmetic; natively the walk works on save bytes, as a tool that moves
// a save's memory to another base would. A node outside the memory ends the walk (the guest reads node 0 too).
void meRelocateNodes(uint8_t* nodeMemory, uint32_t nodeMemoryBytes, uint32_t node, uint32_t oldNodeMemory, uint32_t newNodeMemory, uint32_t oldDataMemory, uint32_t newDataMemory) {
  for (;;) {
    const uint32_t offset = node - newNodeMemory;
    if (node == 0 || node < newNodeMemory || nodeMemoryBytes < kNodeBytes || offset > nodeMemoryBytes - kNodeBytes) {
      return;
    }
    uint8_t* const record = nodeMemory + offset;
    const uint32_t child = Relocate(LoadBig32(record + kNodeFirstChild), oldNodeMemory, newNodeMemory);
    const uint32_t sibling = LoadBig32(record + kNodeNextSibling);
    const uint32_t data = LoadBig32(record + kNodeData);
    StoreBig32(record + kNodeFirstChild, child);
    StoreBig32(record + kNodeNextSibling, Relocate(sibling, oldNodeMemory, newNodeMemory));
    StoreBig32(record + kNodeData, Relocate(data, oldDataMemory, newDataMemory));
    if (child != 0) {
      meRelocateNodes(nodeMemory, nodeMemoryBytes, child, oldNodeMemory, newNodeMemory, oldDataMemory, newDataMemory);
    }
    node = LoadBig32(record + kNodeNextSibling);
    if (node == 0) {
      return;
    }
  }
}
DETIP_NATIVE(sub_8227C588, meRelocateNodes);

// serialiseStreamWriteCreate(roomScale): a write stream over a new tree with the room of the guest's 14 MB shadow
// buffer times roomScale (1 on the guest; natively more for a save that outgrew it). The tree starts with its root node
// ("GhouliesXML") and its pointer numbers at 1.
serialiseStreamWrite_s* serialiseStreamWriteCreate(uint32_t roomScale) {
  auto* writeStream = New<serialiseStreamWrite_s>();
  serialiseTree_s* tree = serialiseTreeCreate(kWriteDataMemorySize * roomScale, kWriteNodeCapacity * roomScale, kWritePointerRefMax);
  writeStream->tree = tree;
  writeStream->pointerIds = new serialisePointerIds_s{{}, kFirstPointerId};
  tree->rootNode = serialiseTreeCreateNode(tree, nullptr, nullptr, kRootName, kNodeRoot);
  serialiseStreamConstruct(&writeStream->stream, tree);
  writeStream->stream.streamType = kStreamWrite;
  return writeStream;
}
DETIP_NATIVE(sub_82281B70, serialiseStreamWriteCreate);

// The write stream let go once its save data is retrieved (meSaveEnd, inlined there): its stack, its tree, its pointer
// numbers and itself.
void serialiseStreamWriteDestroy(serialiseStreamWrite_s* writeStream) {
  if (writeStream == nullptr) {
    return;
  }
  serialiseStreamDestruct(&writeStream->stream);
  serialiseTreeDestroy(writeStream->tree);
  delete writeStream->pointerIds;
  Delete(writeStream);
}

// The number a write saves for pointer: 0 for null, else the number it got the first time (native only: the guest
// saves the address itself).
uint32_t serialiseStreamWriteGetPointerId(serialiseStream_s* stream, const void* pointer) {
  if (pointer == nullptr) {
    return 0;
  }
  serialisePointerIds_s* ids = AsWrite(stream)->pointerIds;
  auto [found, added] = ids->ids.try_emplace(pointer, ids->next);
  if (added) {
    ids->next += kPointerIdStep;
  }
  return found->second;
}

// serialiseStreamWriteBeginStructureX(stream, structurePtr, structureName, structureType, registerPointer): writes a
// structure node (named "" without a name) and steps into it. With registerPointer the node keeps the structure's
// number, so pointers to it can be saved as that number; a structure inside the one being written, when neither
// registers, does not register. 0 without a structure, outside a push.
int32_t serialiseStreamWriteBeginStructureX(serialiseStream_s* stream, void* structurePtr, const char* structureName, uint32_t structureType, uint32_t registerPointer) {
  const char* name = structureName != nullptr ? structureName : kEmptyName;
  if (structurePtr == nullptr && static_cast<uint16_t>(structureType) != kNodeStructurePush) {
    return 0;
  }
  serialiseTree_s* tree = AsWrite(stream)->tree;
  serialiseTreeNode_s* node = serialiseTreeCreateNode(tree, stream->parent, stream->currentNode, name, static_cast<uint16_t>(structureType));
  stream->currentNode = node;
  if (stream->registerPointer == 0) {
    const ds::dsList2_s& stack = stream->structureStack;
    if (stack.top != stack.base) {
      const serialiseStreamStructureStackNode_s* outer = TopStructure(stream);
      if (outer->registerPointer == 0) {
        const auto outerPtr = reinterpret_cast<uintptr_t>(outer->structurePtr);
        const auto inner = reinterpret_cast<uintptr_t>(structurePtr);
        const int32_t outerSize = outer->structureSize;
        if (outerPtr != 0 && inner >= outerPtr && outerSize > 0 && inner < outerPtr + static_cast<uint32_t>(outerSize)) {
          registerPointer = 0;
        }
      }
    }
  }
  stream->registerPointer = registerPointer;
  serialiseStreamPushStructure(stream, structurePtr, name);
  if (registerPointer != 0) {
    uint8_t* data = serialiseTreeAllocNodeData(tree, 4, 4);
    node->data = data;
    const uint32_t pointerRef = serialiseStreamWriteGetPointerId(stream, structurePtr);
    std::memcpy(data, &pointerRef, sizeof(pointerRef));
  }
  return 1;
}
DETIP_NATIVE(sub_82281C40, serialiseStreamWriteBeginStructureX);

namespace {

// The two debug aids for unset memory in saves (docs/native_uninitialised.md), both off unless asked for:
//
//   With a fresh fill on (--memory-fill), a value of two bytes or more written from bytes that are all still the fill
//   was never set by the game since its block was allocated. Logged once for each structure path and name, as
//   "serialise: unset".
//   With DETIP_SAVE_TRACE=<file> in the environment, every value written is appended to the file as a line: its offset
//   in the tree's data memory, its structure path and name, and its bytes in hex. Two runs' traces diffed by path name
//   the values that differ between them, which an offset in the save alone does not.

// The value's structure path and name, as "Outer.Inner.name" ("?" for a structure without a name).
std::string ValuePath(const serialiseStream_s* stream, const char* name) {
  std::string path;
  const ds::dsList2_s& stack = stream->structureStack;
  for (const uint8_t* at = stack.base; at != nullptr && at < static_cast<const uint8_t*>(stack.top); at += sizeof(serialiseStreamStructureStackNode_s)) {
    const char* structure = reinterpret_cast<const serialiseStreamStructureStackNode_s*>(at)->structureName;
    path += structure != nullptr && structure[0] != 0 ? structure : "?";
    path += '.';
  }
  path += name != nullptr ? name : "?";
  return path;
}

void WarnIfUnset(const serialiseStream_s* stream, const char* name, const void* value, size_t size) {
  const int fill = memory_fill::Fresh();
  if (fill == memory_fill::kNone || fill == 0 || size < 2) {
    return;
  }
  const auto* bytes = static_cast<const uint8_t*>(value);
  for (size_t i = 0; i < size; ++i) {
    if (bytes[i] != fill) {
      return;
    }
  }
  const std::string path = ValuePath(stream, name);
  static std::mutex mutex;
  static std::set<std::string> logged;
  const std::lock_guard lock(mutex);
  if (logged.insert(path).second) {
    platform::LogWarn("serialise: unset {} ({} bytes of the fill) saved", path, size);
  }
}

// The trace file DETIP_SAVE_TRACE names, opened on first use; null when it is not set.
std::FILE* SaveTrace() {
  static std::FILE* const file = [] {
    const char* const path = std::getenv("DETIP_SAVE_TRACE");
    return path != nullptr && path[0] != 0 ? std::fopen(path, "w") : nullptr;
  }();
  return file;
}

void TraceValue(const serialiseStream_s* stream, const serialiseTree_s* tree, const char* name, const uint8_t* data, size_t size) {
  std::FILE* const file = SaveTrace();
  if (file == nullptr) {
    return;
  }
  const uint8_t* const base = tree->dataMemory.firstUnit.base;
  std::string line = std::format("{:#x} {} ", static_cast<size_t>(data - base), ValuePath(stream, name));
  for (size_t i = 0; i < size; ++i) {
    line += std::format("{:02x}", data[i]);
  }
  line += '\n';
  static std::mutex mutex;
  const std::lock_guard lock(mutex);
  std::fputs(line.c_str(), file);
}

// The write every serialiseStreamWrite...X does: a node of dataType called name after the current node, which it
// becomes, with the value's bytes (host order) aligned to `alignment`.
template <typename T>
void WriteValueNode(serialiseStream_s* stream, const char* name, uint16_t dataType, T value, int32_t alignment) {
  WarnIfUnset(stream, name, &value, sizeof(T));
  serialiseTree_s* tree = AsWrite(stream)->tree;
  serialiseTreeNode_s* node = serialiseTreeCreateNode(tree, stream->parent, stream->currentNode, name, dataType);
  stream->currentNode = node;
  uint8_t* data = serialiseTreeAllocNodeData(tree, sizeof(T), alignment);
  node->data = data;
  std::memcpy(data, &value, sizeof(T));
  TraceValue(stream, tree, name, data, sizeof(T));
}

}  // namespace

// serialiseStreamWriteIntX(stream, value, variableName): writes an int. Returns 1.
int32_t serialiseStreamWriteIntX(serialiseStream_s* stream, uint32_t value, const char* variableName) {
  WriteValueNode(stream, variableName, kNodeInt, value, 4);
  return 1;
}
DETIP_NATIVE(sub_82281D60, serialiseStreamWriteIntX);

// serialiseStreamWriteTagX(stream, value, variableName, tagType): writes a pinata tag as a node of tagType (kNodeTag
// or kNodeTagIdentity). Native only (docs/native_tags.md 3.5). Returns 1.
int32_t serialiseStreamWriteTagX(serialiseStream_s* stream, uint32_t value, const char* variableName, uint16_t tagType) {
  WriteValueNode(stream, variableName, tagType, value, 4);
  return 1;
}

// serialiseStreamWriteBoolX(stream, value, variableName): writes a bool. Returns 1.
int32_t serialiseStreamWriteBoolX(serialiseStream_s* stream, uint32_t value, const char* variableName) {
  WriteValueNode(stream, variableName, kNodeBool, value, 4);
  return 1;
}
DETIP_NATIVE(sub_82281DC8, serialiseStreamWriteBoolX);

// serialiseStreamWriteInt64X(stream, value, variableName): writes a 64 bit int (aligned to 4). Returns 1.
int32_t serialiseStreamWriteInt64X(serialiseStream_s* stream, uint64_t value, const char* variableName) {
  WriteValueNode(stream, variableName, kNodeInt64, value, 4);
  return 1;
}
DETIP_NATIVE(sub_82281E30, serialiseStreamWriteInt64X);

// serialiseStreamWriteShortX(stream, value, variableName): writes a short. Returns 1.
int32_t serialiseStreamWriteShortX(serialiseStream_s* stream, uint16_t value, const char* variableName) {
  WriteValueNode(stream, variableName, kNodeShort, value, 2);
  return 1;
}
DETIP_NATIVE(sub_82281E98, serialiseStreamWriteShortX);

// serialiseStreamWriteByteX(stream, value, variableName): writes a byte (unaligned). Returns 1.
int32_t serialiseStreamWriteByteX(serialiseStream_s* stream, uint8_t value, const char* variableName) {
  WriteValueNode(stream, variableName, kNodeByte, value, 0);
  return 1;
}
DETIP_NATIVE(sub_82281F00, serialiseStreamWriteByteX);

// serialiseStreamWriteFloatX(stream, value, variableName): writes a float. Returns 1.
int32_t serialiseStreamWriteFloatX(serialiseStream_s* stream, float value, const char* variableName) {
  WriteValueNode(stream, variableName, kNodeFloat, value, 4);
  return 1;
}
DETIP_NATIVE(sub_82281F68, serialiseStreamWriteFloatX);

// The double write the guest inlines where it saves one (entityBodyPinataAnimalLifecycle_Serialise): a node of 8 bytes
// aligned to 4. A read finds a double only by the name "extraValue", which the one the retail build saves has. Native
// only. Returns 1.
int32_t serialiseStreamWriteDoubleX(serialiseStream_s* stream, double value, const char* variableName) {
  WriteValueNode(stream, variableName, kNodeDouble, value, 4);
  return 1;
}

}  // namespace detip::native::serialise
