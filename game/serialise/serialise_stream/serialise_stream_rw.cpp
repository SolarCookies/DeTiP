// serialise_stream_rw, native: the calls a module's _Serialise makes, one for reading and writing alike: on a read
// stream they read, on a write stream they write, and each leaves its result in the stream's success.

#include <cstring>

#include "game/asset/asset.h"
#include "game/audio/audio.h"
#include "game/serialise/serialise.h"
#include "game/serialise/serialise_pending.h"
#include "core/native.h"

namespace detip::native::serialise {

namespace {

constexpr const char* kEmptyName = "";
constexpr const char* kAssetPointerAddressName = "assetPointerAddress";
constexpr uint16_t kAssetIdStructure = 1002;  // serialiseTreeNodeType_assetId
constexpr uint32_t kAssetIdBytes = 8;         // assetId_s

// XUI handles a save keeps: none, and a live one (the handle itself is not kept).
constexpr uint32_t kXuiHandleNone = 0xFFFFFFFF;
constexpr uint32_t kXuiHandleLive = 0xEEEEEEEE;

bool IsRead(const serialiseStream_s* stream) {
  const uint32_t type = stream->streamType;
  return type == kStreamRead || type == kStreamReadStub;
}

serialiseTree_s* TreeOf(serialiseStream_s* stream) {
  return AsWrite(stream)->tree;
}

// A write stream's new value node: of dataType and called name, after the current node, which it becomes.
serialiseTreeNode_s* WriteNode(serialiseStream_s* stream, const char* name, uint16_t dataType) {
  serialiseTreeNode_s* node = serialiseTreeCreateNode(TreeOf(stream), stream->parent, stream->currentNode, name, dataType);
  stream->currentNode = node;
  return node;
}

// Room for a node's data in the tree's data memory, aligned to 4, stored as the node's data.
uint8_t* AllocNodeData(serialiseStream_s* stream, serialiseTreeNode_s* node, uint32_t size) {
  uint8_t* data = serialiseTreeAllocNodeData(TreeOf(stream), size, 4);
  node->data = data;
  return data;
}

// Writes a 4 byte value node.
void WriteWord(serialiseStream_s* stream, const char* name, uint16_t dataType, uint32_t value) {
  serialiseTreeNode_s* node = WriteNode(stream, name, dataType);
  std::memcpy(AllocNodeData(stream, node, 4), &value, sizeof(value));
}

// A structure found by a read stepped into, as serialiseStreamReadBeginStructureX2 does after its search.
void StepIntoFound(serialiseStream_s* stream, serialiseTreeNode_s* node, void* structurePtr, const char* structureName) {
  stream->currentNode = node;
  serialiseStreamPushStructure(stream, structurePtr, structureName);
  const uint32_t* pointerRef = serialiseTreeNodeGetData(node);
  if (pointerRef != nullptr && *pointerRef != 0) {
    serialiseStreamReadPointerRefRegisterAddressX(stream, structurePtr, *pointerRef, node->type);
  }
}

// serialiseStreamRW_ObjectX's and serialiseStreamRW_AssetPointerX's structure: an assetId_Serialise between a begin
// and an end. On failure a read clears the aid and the stream fails. True on success.
bool SerialiseAssetId(serialiseStream_s* stream, uint8_t* aid, const char* name) {
  if (serialiseStreamRW_BeginStructureX(stream, aid, name, kAssetIdStructure, 0) != 0) {
    audio::assetId_Serialise(stream, aid);
    if (serialiseStreamRW_EndStructureX2(stream) != 0) {
      return true;
    }
  }
  if (stream->streamType == kStreamRead) {
    std::memset(aid, 0, kAssetIdBytes);
  }
  stream->success = 0;
  return false;
}

bool IsEmptyAid(const uint8_t* aid) {
  for (uint32_t i = 0; i < kAssetIdBytes; ++i) {
    if (aid[i] != 0) {
      return false;
    }
  }
  return true;
}

}  // namespace

// serialiseStreamRW_BeginStructureX(stream, structurePtr, structureName, structureType, registerPointer): begins
// reading or writing the structure at structurePtr. A read steps into its node (as serialiseStreamReadBeginStructureX2
// does); a write is serialiseStreamWriteBeginStructureX. The result is also the stream's success.
int32_t serialiseStreamRW_BeginStructureX(serialiseStream_s* stream, void* structurePtr, const char* structureName, uint32_t structureType, uint32_t registerPointer) {
  if (!IsRead(stream)) {
    const int32_t result = serialiseStreamWriteBeginStructureX(stream, structurePtr, structureName, structureType, registerPointer);
    stream->success = static_cast<uint32_t>(result);
    return result;
  }
  serialiseTreeNode_s* node = nullptr;
  if (structurePtr != nullptr || static_cast<uint16_t>(structureType) == kNodeStructurePush) {
    node = serialiseStreamReadFindStructureNodeX(stream, structureType, structureName, stream->isSerialisingLoop);
  }
  if (node == nullptr) {
    stream->success = 0;
    return 0;
  }
  StepIntoFound(stream, node, structurePtr, structureName);
  stream->success = 1;
  return 1;
}
DETIP_NATIVE(sub_82280FC8, serialiseStreamRW_BeginStructureX);

// serialiseStreamRW_EndStructureX2(stream): ends the structure being read or written. A read moves on to the node
// after it; a write only pops the structure stack. Returns 1.
int32_t serialiseStreamRW_EndStructureX2(serialiseStream_s* stream) {
  if (IsRead(stream)) {
    serialiseStreamReadEndStructureX(stream, nullptr);
    return 1;
  }
  const serialiseStreamStructureStackNode_s* entry = TopStructure(stream);
  stream->currentNode = stream->parent;
  stream->parent = entry->parent;
  stream->isSerialisingLoop = entry->isSerialisingLoop;
  stream->registerPointer = entry->registerPointer;
  ds::dsList2_s& stack = stream->structureStack;
  stack.listSize = static_cast<uint16_t>(stack.listSize - 1);
  stack.top -= stack.blockSize;
  return 1;
}
DETIP_NATIVE(sub_82281098, serialiseStreamRW_EndStructureX2);

// serialiseStreamRW_Failed(stream, structurePtr, structureSize): a structure failed to serialise. A read clears it;
// the stream fails. Returns 1.
int32_t serialiseStreamRW_Failed(serialiseStream_s* stream, void* structurePtr, uint32_t structureSize) {
  if (stream->streamType == kStreamRead && structurePtr != nullptr) {
    std::memset(structurePtr, 0, structureSize);
  }
  stream->success = 0;
  return 1;
}
DETIP_NATIVE(sub_82281140, serialiseStreamRW_Failed);

namespace {

// serialiseStreamRW_AddressX's body: a write stores the number; a read finds the address node and hands the number the
// save stored to `registerTarget`. 0 when a read finds no such node.
template <typename Register>
int32_t AddressNode(serialiseStream_s* stream, uint32_t pointerRef, const char* variableName, Register registerTarget) {
  const uint32_t type = stream->streamType;
  if (type == kStreamRead) {
    serialiseTreeNode_s* const parent = stream->parent;
    if (parent == nullptr) {
      stream->success = 0;
      return 0;
    }
    serialiseTreeNode_s* node = serialiseTreeNodeGetAddress(stream->currentNode, variableName, 0);
    if (node != nullptr) {
      stream->currentNode = node->nextSibling;
    }
    if (stream->isSerialisingLoop == 0 && node == nullptr) {
      node = serialiseTreeNodeGetAddress(parent->firstChild, variableName, 0);
    }
    if (node == nullptr) {
      stream->success = 0;
      return 0;
    }
    const uint32_t* saved = serialiseTreeNodeGetData(node);
    if (saved != nullptr && *saved != 0) {
      registerTarget(*saved);
    }
  } else if (type == kStreamWrite) {
    WriteWord(stream, variableName, kNodeAddress, pointerRef);
  }
  stream->success = 1;
  return 1;
}

}  // namespace

// serialiseStreamRW_AddressX(stream, address, variableName): an address other values may point to. A write stores its
// number; a read registers address for the number the save stored. 0 when a read finds no such node.
int32_t serialiseStreamRW_AddressX(serialiseStream_s* stream, void* address, const char* variableName) {
  const uint32_t pointerRef = stream->streamType == kStreamWrite ? serialiseStreamWriteGetPointerId(stream, address) : 0u;
  return AddressNode(stream, pointerRef, variableName, [stream, address](uint32_t saved) { serialiseStreamReadPointerRefRegisterAddressX(stream, address, saved, kNodeAddress); });
}
DETIP_NATIVE(sub_822811D0, serialiseStreamRW_AddressX);

// serialiseStreamRW_AddressX for a guest function's address (native only): a write stores the address itself, a read
// registers the function for the number the save stored.
int32_t serialiseStreamRW_FunctionAddressX(serialiseStream_s* stream, uint32_t functionAddress, const char* variableName) {
  return AddressNode(stream, functionAddress, variableName, [stream, functionAddress](uint32_t saved) { serialiseStreamReadPointerRefRegisterFunctionAddress(stream, functionAddress, saved); });
}

// serialiseStreamRW_XuiHandleX(stream, variable, variableName): an XUI element handle, kept only as none (-1) or live
// (0xEEEEEEEE, when the XUI system still knows the handle; a handle it does not know is saved as none).
int32_t serialiseStreamRW_XuiHandleX(serialiseStream_s* stream, uint32_t* variable, const char* variableName) {
  const uint32_t type = stream->streamType;
  if (type == kStreamRead) {
    const int32_t result = serialiseStreamReadIntX(stream, variable, variableName);
    stream->success = static_cast<uint32_t>(result);
    return result;
  }
  if (type != kStreamWrite) {
    stream->success = 1;
    return 1;
  }
  uint32_t handle = *variable;
  if (handle != kXuiHandleNone && handle != kXuiHandleLive) {
    handle = ui::uiXuiSystemGetInstance(ui::uiSystemInstGetXuiSystem(), handle) != nullptr ? kXuiHandleLive : kXuiHandleNone;
  }
  const int32_t result = serialiseStreamWriteIntX(stream, handle, variableName);
  stream->success = static_cast<uint32_t>(result);
  return result;
}
DETIP_NATIVE(sub_822812F0, serialiseStreamRW_XuiHandleX);

// serialiseStreamRW_StringX(stream, string, variableName, maxSize): a string of at most maxSize characters. A write
// stores its characters and the byte after them as the source has it (the guest copies length + 2 bytes), then a 0
// over the last.
int32_t serialiseStreamRW_StringX(serialiseStream_s* stream, char* string, const char* variableName, uint32_t maxSize) {
  const uint32_t type = stream->streamType;
  if (type == kStreamRead) {
    const int32_t result = serialiseStreamReadStringX(stream, string, maxSize, variableName);
    stream->success = static_cast<uint32_t>(result);
    return result;
  }
  if (type == kStreamWrite) {
    serialiseTreeNode_s* node = WriteNode(stream, variableName, kNodeString);
    const uint32_t length = static_cast<uint32_t>(strnlen(string, maxSize));
    uint8_t* copy = AllocNodeData(stream, node, length + 2);
    std::memcpy(copy, string, length + 1);
    copy[length + 1] = 0;
  }
  stream->success = 1;
  return 1;
}
DETIP_NATIVE(sub_82281390, serialiseStreamRW_StringX);

// serialiseStreamRW_BlockX(stream, block, variableName, blockSize): blockSize raw bytes. A write stores the size and
// then the bytes.
int32_t serialiseStreamRW_BlockX(serialiseStream_s* stream, void* block, const char* variableName, uint32_t blockSize) {
  const uint32_t type = stream->streamType;
  if (type == kStreamRead) {
    const int32_t result = serialiseStreamReadBlockX(stream, block, blockSize, variableName);
    stream->success = static_cast<uint32_t>(result);
    return result;
  }
  if (type == kStreamWrite) {
    serialiseTreeNode_s* node = WriteNode(stream, variableName, kNodeBlock);
    uint8_t* data = AllocNodeData(stream, node, blockSize + 4);
    std::memcpy(data, &blockSize, sizeof(blockSize));
    if (blockSize != 0 && data + 4 != block) {
      std::memcpy(data + 4, block, blockSize);
    }
  }
  stream->success = 1;
  return 1;
}
DETIP_NATIVE(sub_82281440, serialiseStreamRW_BlockX);

// serialiseStreamRW_BitsX(stream, variableData, numBits, variableName): a bit field. Returns the value read (0 when it
// is not found, variableData without a structure to read from) or, for anything else, variableData. Does not touch
// the stream's success; numBits is not read.
uint32_t serialiseStreamRW_BitsX(serialiseStream_s* stream, uint32_t variableData, [[maybe_unused]] uint32_t numBits, const char* variableName) {
  const uint32_t type = stream->streamType;
  if (type == kStreamRead) {
    serialiseTreeNode_s* const parent = stream->parent;
    uint32_t value = 0;
    if (parent == nullptr) {
      return variableData;
    }
    serialiseTreeNode_s* node = serialiseTreeNodeGetBits(stream->currentNode, variableName, &value, 0);
    if (node != nullptr) {
      stream->currentNode = node->nextSibling;
    }
    if (stream->isSerialisingLoop == 0 && node == nullptr) {
      node = serialiseTreeNodeGetBits(parent->firstChild, variableName, &value, 0);
      if (node == nullptr) {
        return 0;
      }
    }
    return value;
  }
  if (type == kStreamWrite) {
    WriteWord(stream, variableName, kNodeBits, variableData);
  }
  return variableData;
}
DETIP_NATIVE(sub_82281520, serialiseStreamRW_BitsX);

// serialiseStreamRW_PointerX(stream, slot, assign, pointerRef, variableName): a pointer. A write stores pointerRef, the
// number of what the slot points to (RWPointer and RWFunction work it out); a read is serialiseStreamReadPointerX.
int32_t serialiseStreamRW_PointerX(serialiseStream_s* stream, void* slot, serialisePointerAssignFunc assign, uint32_t pointerRef, const char* variableName) {
  const uint32_t type = stream->streamType;
  if (type == kStreamRead) {
    const int32_t result = serialiseStreamReadPointerX(stream, slot, assign, variableName);
    stream->success = static_cast<uint32_t>(result);
    return result;
  }
  if (type == kStreamWrite) {
    WriteWord(stream, variableName, kNodePointerRef, pointerRef);
  }
  stream->success = 1;
  return 1;
}
DETIP_NATIVE(sub_82281618, serialiseStreamRW_PointerX);

// A pointer kept as the number itself (native only), for a field that holds a value no pointer table resolves, such
// as the -1 a save registers as "InvalidPointerFFFFFFFF". A read gives the number as saved (0 when it is missing).
int32_t serialiseStreamRW_PointerRefValueX(serialiseStream_s* stream, uint32_t* pointerRef, const char* variableName) {
  const uint32_t type = stream->streamType;
  if (type == kStreamRead) {
    serialiseTreeNode_s* const parent = stream->parent;
    if (parent == nullptr) {
      *pointerRef = 0;
      stream->success = 0;
      return 0;
    }
    serialiseTreeNode_s* node = serialiseTreeNodeGetPointerRef(stream->currentNode, variableName, pointerRef, 0);
    if (node != nullptr) {
      stream->currentNode = node->nextSibling;
    }
    if (stream->isSerialisingLoop == 0 && node == nullptr) {
      node = serialiseTreeNodeGetPointerRef(parent->firstChild, variableName, pointerRef, 0);
    }
    stream->success = node != nullptr ? 1u : 0u;
    return node != nullptr ? 1 : 0;
  }
  if (type == kStreamWrite) {
    WriteWord(stream, variableName, kNodePointerRef, *pointerRef);
  }
  stream->success = 1;
  return 1;
}

// serialiseStreamRW_AssetPointerX(stream, pPointer, variableName): an asset pointer, saved as the asset's aid (an
// assetId structure) followed by the asset's own data and the pointer's address. A read opens the asset the aid names.
// A write of a null asset succeeds even when the aid fails.
//
// The guest's aid is a local a read never sets, so a stub read works on whatever its stack held there; natively it
// starts cleared, and a stub read opens nothing.
int32_t serialiseStreamRW_AssetPointerX(serialiseStream_s* stream, void** pPointer, const char* variableName) {
  uint8_t aid[kAssetIdBytes] = {};
  int32_t ok = 1;
  switch (stream->streamType) {
    case kStreamRead:
    case kStreamReadStub:
      if (!SerialiseAssetId(stream, aid, variableName)) {
        ok = 0;
      }
      if (!IsEmptyAid(aid)) {
        void* asset = asset::assetManOpen_821D1CD0(aid);
        *pPointer = asset;
        asset::assetManAsset_Serialise(stream, asset, aid);
      } else if (stream->streamType == kStreamRead) {
        *pPointer = nullptr;
      }
      break;
    case kStreamWrite:
    case kStreamWriteStub: {
      void* asset = *pPointer;
      if (asset == nullptr) {
        SerialiseAssetId(stream, aid, variableName);
        break;
      }
      asset::assetManGetAidFromAsset(asset, aid);
      if (!SerialiseAssetId(stream, aid, variableName)) {
        ok = 0;
      }
      asset::assetManAsset_Serialise(stream, asset, aid);
      break;
    }
    default:
      break;
  }
  serialiseStreamRW_AddressX(stream, *pPointer, kAssetPointerAddressName);
  stream->success = static_cast<uint32_t>(ok);
  return ok;
}
DETIP_NATIVE(sub_822816A8, serialiseStreamRW_AssetPointerX);

// serialiseStreamRW_EnumAsIntX(stream, pVariable, variableName, enumSize, isEnumMask): an enum of 1, 2 or 4 bytes, as a
// byte, short or int. Other sizes do nothing. Returns 1 and does not touch the stream's success.
int32_t serialiseStreamRW_EnumAsIntX(serialiseStream_s* stream, void* pVariable, const char* variableName, int32_t enumSize, [[maybe_unused]] int32_t isEnumMask) {
  const uint32_t type = stream->streamType;
  if (enumSize == 1) {
    auto* value = static_cast<uint8_t*>(pVariable);
    if (type == kStreamRead) {
      serialiseStreamReadByteX(stream, value, variableName);
    } else if (type == kStreamWrite) {
      serialiseStreamWriteByteX(stream, *value, variableName);
    }
  } else if (enumSize == 2) {
    auto* value = static_cast<uint16_t*>(pVariable);
    if (type == kStreamRead) {
      serialiseStreamReadShortX(stream, value, variableName);
    } else if (type == kStreamWrite) {
      serialiseStreamWriteShortX(stream, *value, variableName);
    }
  } else if (enumSize == 4) {
    auto* value = static_cast<uint32_t*>(pVariable);
    if (type == kStreamRead) {
      serialiseStreamReadIntX(stream, value, variableName);
    } else if (type == kStreamWrite) {
      serialiseStreamWriteIntX(stream, *value, variableName);
    }
  }
  return 1;
}
DETIP_NATIVE(sub_822818C8, serialiseStreamRW_EnumAsIntX);

// serialiseStreamRW_ObjectX(stream, objInstPtr, name, objParameters): an object instance. A read deletes the instance
// it replaces and loads a new one from the stream; a write (or a write stub) saves it. Returns 1.
int32_t serialiseStreamRW_ObjectX(serialiseStream_s* stream, obj::objInst_s** objInstPtr, const char* name, const obj::objParams_s* objParameters) {
  if (IsRead(stream)) {
    obj::objInst_s* const inst = *objInstPtr;
    if (inst != nullptr) {
      obj::objFactoryDeleteInst(inst);
      *objInstPtr = nullptr;
    }
    obj::objFactoryLoadFromStream(stream, objInstPtr, nullptr, name, objParameters);
  } else {
    obj::objFactorySerialiseWrite(stream, *objInstPtr, name);
  }
  stream->success = 1;
  return 1;
}
DETIP_NATIVE(sub_822819C8, serialiseStreamRW_ObjectX);

// serialiseStreamRW_Push(stream): steps into a push structure, an unnamed level of the tree (StructurePush, type 20) a
// module opens for a group of values. The push is serialised as a loop: a read finds it at the current node only. Its
// size is 0 unless already set.
int32_t serialiseStreamRW_Push(serialiseStream_s* stream) {
  const uint32_t wasSerialisingLoop = stream->isSerialisingLoop;
  stream->isSerialisingLoop = 1;
  int32_t result = 1;
  if (IsRead(stream)) {
    serialiseTreeNode_s* node = serialiseStreamReadFindStructureNodeX(stream, kNodeStructurePush, nullptr, 1);
    if (node == nullptr) {
      result = 0;
    } else {
      StepIntoFound(stream, node, nullptr, nullptr);
    }
  } else {
    WriteNode(stream, kEmptyName, kNodeStructurePush);
    stream->registerPointer = 0;
    serialiseStreamPushStructure(stream, nullptr, kEmptyName);
  }
  stream->success = static_cast<uint32_t>(result);
  serialiseStreamStructureStackNode_s* top = TopStructure(stream);
  if (top->structureSize == -1) {
    top->structureSize = 0;
  }
  stream->isSerialisingLoop = wasSerialisingLoop;
  return result;
}
DETIP_NATIVE(sub_82281A60, serialiseStreamRW_Push);

}  // namespace detip::native::serialise
