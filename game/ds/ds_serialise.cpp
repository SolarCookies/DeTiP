// ds_serialise, native: the data structures' _Serialise functions (stage 1 keeps each beside its structure, in
// ds_list.cpp, ds_list2.cpp, ds_bitarray.cpp, ds_handle.cpp, ds_linkedlist.cpp, ds_linkedlist2.cpp, ds_linkedqueue.cpp,
// ds_tree.cpp and ds_stringarray.cpp). Natively they live apart from the containers: the serialise module is built on
// the containers, so the containers link without it.

#include "game/ds/ds_serialise.h"

#include <algorithm>
#include <cstring>

#include "game/audio/audio.h"
#include "game/ds/ds_bitarray.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/serialise/serialise.h"
#include "game/serialise/serialise_pending.h"
#include "core/native.h"

namespace detip::native::ds {

using namespace serialise;

namespace {

// The names the list serialisers give their fields.
constexpr const char* kNameExists = "exists";
constexpr const char* kNameAllocSize = "allocSize";
constexpr const char* kNameListSize = "listSize";
constexpr const char* kNameCapacity = "listAllocatedSize";
constexpr const char* kNameBlock = "ListItem";

// What dsListSerialiseInitX reads or writes for a list: a local, as on the guest.
struct dsListSerialiseHeader_s {
  int32_t exists;
  int32_t allocSize;
  int32_t listSize;
  int32_t capacity;  // whole blocks the allocation holds
};

// What dsList2SerialiseInitX reads or writes for a list (the dsList header without "exists"): a local, as on the guest.
struct dsList2SerialiseHeader_s {
  int32_t allocSize;
  int32_t listSize;
  int32_t capacity;
};

}  // namespace

// dsListSerialiseInitX(stream, listPtr, blockSize, name, noWarning): serialises the list's header and starts the loop
// over its blocks, in a push. Reading, the old list is freed and a new one of blockSize blocks allocated (none when the
// stream had none). Returns the first block to serialise, or null when there is none; dsListSerialiseLoopX gives the
// next.
// A read stub reads no header: the guest's is whatever its stack held, natively it starts cleared, so no blocks.
uint8_t* dsListSerialiseInitX(serialiseStream_s* stream, Ptr<dsList_s>* listPtr, int32_t blockSize, const char* name, [[maybe_unused]] int32_t noWarning) {
  dsListSerialiseHeader_s header{};
  const uint32_t type = stream->streamType;
  dsList_s* list = *listPtr;
  bool began = false;
  if (type == kStreamWrite || type == kStreamWriteStub) {
    if (list != nullptr) {
      header.exists = 1;
      header.allocSize = list->allocSize;
      header.listSize = static_cast<int32_t>(list->listSize);
      header.capacity = 0;
      const uint32_t size = list->blockSize;
      if (size != 0) {
        header.capacity = static_cast<int32_t>(list->max - list->base) / static_cast<int32_t>(size);
      }
    }
  }

  if (serialiseStreamRW_BeginStructureX(stream, &header, name, kNodeStructure, 0) != 0) {
    serialiseStreamSetStructureSizeIfUnset(stream, sizeof(header));
    began = true;
    RWBool(stream, &header.exists, kNameExists);
    RWInt(stream, &header.allocSize, kNameAllocSize);
    RWInt(stream, &header.listSize, kNameListSize);
    RWInt(stream, &header.capacity, kNameCapacity);
    serialiseStreamRW_EndStructureX2(stream);
  } else {
    if (stream->streamType == kStreamRead) {
      header = {};
    }
    stream->success = 0;
  }

  const bool reading = type == kStreamRead;
  if (reading) {
    header.capacity = std::max(header.capacity, header.listSize);
    if (*listPtr != nullptr) {
      gl::glMemFree(listPtr->get());
      *listPtr = nullptr;
    }
    if (!began) {
      *listPtr = nullptr;
      return nullptr;
    }
    if (header.exists != 0) {
      Ptr<dsList_s> created = dsListAllocX(blockSize, header.capacity);
      if (header.listSize > 0) {
        dsListInsertAndClearBulk(&created, static_cast<uint32_t>(header.listSize));
      }
      *listPtr = created;
      list = created;
      list->allocSize = static_cast<uint16_t>(header.allocSize);
    }
  }

  if (header.listSize > 0 && header.exists != 0) {
    uint8_t* const first = list->base;
    serialiseStreamRW_Push(stream);
    stream->isSerialisingLoop = 1;
    if (serialiseStreamRW_BeginStructureX(stream, first, kNameBlock, kNodeStructure, 0) != 0) {
      serialiseStreamSetStructureSizeIfUnset(stream, list->blockSize);
      return first;
    }
    serialiseStreamRW_EndStructureX2(stream);
  }
  return nullptr;
}
DETIP_NATIVE(sub_8220B868, dsListSerialiseInitX);

// dsListSerialiseLoopX(stream, list, lastItem): ends lastItem's structure and starts the next block's. Returns it, or
// null after the last block, when the loop and its push end.
uint8_t* dsListSerialiseLoopX(serialiseStream_s* stream, const dsList_s* list, uint8_t* lastItem) {
  serialiseStreamRW_EndStructureX2(stream);
  uint8_t* const next = lastItem + list->blockSize;
  if (next < list->top && serialiseStreamRW_BeginStructureX(stream, next, kNameBlock, kNodeStructure, 0) != 0) {
    serialiseStreamSetStructureSizeIfUnset(stream, list->blockSize);
    return next;
  }
  stream->isSerialisingLoop = 0;
  serialiseStreamRW_EndStructureX2(stream);
  return nullptr;
}
DETIP_NATIVE(sub_8220BC00, dsListSerialiseLoopX);

// dsList2SerialiseInitX(stream, list, blockSize, name): serialises the list's header and starts the loop over its
// blocks. A stub stream serialises the header as its plain type, then switches stub mode on. Reading, the list is
// rebuilt for blockSize blocks and filled with cleared ones to read into. Returns the first block, or null when there is
// none; dsList2SerialiseLoopX gives the next.
// Reading into a list that has to grow, the blocks are cleared from where the top was before it grew, as the original
// (it cannot happen: the list is built for at least listSize blocks).
uint8_t* dsList2SerialiseInitX(serialiseStream_s* stream, dsList2_s* list, int32_t blockSize, const char* name) {
  dsList2SerialiseHeader_s header{};
  const uint32_t type = stream->streamType;
  const int32_t stub = (type == kStreamReadStub || type == kStreamWriteStub) ? 1 : 0;
  bool began = false;
  if (type == kStreamWrite || type == kStreamWriteStub) {
    if (list == nullptr) {
      return nullptr;
    }
    header.capacity = 0;
    header.allocSize = list->allocSize;
    const uint32_t size = list->blockSize;
    if (size != 0) {
      header.capacity = static_cast<int32_t>(list->max - list->base) / static_cast<int32_t>(size);
    }
    header.listSize = list->listSize;
    if (type == kStreamWriteStub) {
      stream->streamType = kStreamWrite;
    }
  } else if (type == kStreamReadStub) {
    stream->streamType = kStreamRead;
  }

  if (serialiseStreamRW_BeginStructureX(stream, &header, name, kNodeStructure, 0) != 0) {
    serialiseStreamSetStructureSizeIfUnset(stream, sizeof(header));
    began = true;
    RWInt(stream, &header.allocSize, kNameAllocSize);
    RWInt(stream, &header.listSize, kNameListSize);
    RWInt(stream, &header.capacity, kNameCapacity);
    serialiseStreamRW_EndStructureX2(stream);
  } else {
    if (stream->streamType == kStreamRead) {
      header = {};
    }
    stream->success = 0;
  }
  serialiseStreamSetStubMode(stream, stub);

  const bool reading = type == kStreamRead;
  if (reading) {
    header.capacity = std::max(header.capacity, header.listSize);
    dsList2Destruct(list);
    if (!began) {
      dsList2ConstructX(list, blockSize, 0, 0);
      return nullptr;
    }
    if (header.allocSize > 0) {
      dsList2ConstructX(list, blockSize, header.capacity, 0);
      const int32_t count = header.listSize;
      if (count > 0) {
        uint8_t* const top = list->top;
        const uint32_t bytes = static_cast<uint32_t>(list->blockSize) * static_cast<uint32_t>(count);
        if (bytes > static_cast<uint32_t>(list->max - top)) {
          meRealloc(list, static_cast<uint32_t>(count));
        }
        std::memset(top, 0, bytes);
        list->top = top + bytes;
        list->listSize = static_cast<uint16_t>(list->listSize + count);
      }
      list->allocSize = static_cast<uint16_t>(header.allocSize);
    }
  }

  if (header.listSize <= 0) {
    return nullptr;
  }
  uint8_t* const first = list->base;
  if (serialiseStreamRW_BeginStructureX(stream, first, kNameBlock, kNodeStructure, 0) == 0) {
    return nullptr;
  }
  serialiseStreamSetStructureSizeIfUnset(stream, list->blockSize);
  stream->isSerialisingLoop = 1;
  return first;
}
DETIP_NATIVE(sub_8220C540, dsList2SerialiseInitX);

// dsList2SerialiseLoopX(stream, list, lastItem): ends lastItem's structure and starts the next block's. Returns it, or
// null after the last block. Only a failed start ends the loop flag.
uint8_t* dsList2SerialiseLoopX(serialiseStream_s* stream, const dsList2_s* list, uint8_t* lastItem) {
  serialiseStreamRW_EndStructureX2(stream);
  uint8_t* const next = lastItem + list->blockSize;
  if (next == list->top) {
    return nullptr;
  }
  if (serialiseStreamRW_BeginStructureX(stream, next, kNameBlock, kNodeStructure, 0) != 0) {
    serialiseStreamSetStructureSizeIfUnset(stream, list->blockSize);
    return next;
  }
  stream->isSerialisingLoop = 0;
  return nullptr;
}
DETIP_NATIVE(sub_8220C8F8, dsList2SerialiseLoopX);

// dsBitArraySerialise(stream, bitArrayPtr, name): the bit count, then the bytes. Reading, a missing array is allocated;
// one of another size is freed but not replaced, so the bytes are read into the freed array, as the original does. A
// count of 0 leaves *bitArrayPtr null, writing too. Returns whether the count was serialised.
int32_t dsBitArraySerialise(serialiseStream_s* stream, Ptr<dsBitArray_s>* bitArrayPtr, const char* name) {
  uint32_t numberOfBits = 0;
  const uint32_t type = stream->streamType;
  const bool writing = type == kStreamWrite || type == kStreamWriteStub;
  int32_t began = 0;
  if (writing) {
    const dsBitArray_s* const array = *bitArrayPtr;
    numberOfBits = array == nullptr ? 0u : array->numberOfBits;
  }

  uint32_t bits = 0;
  if (serialiseStreamRW_BeginStructureX(stream, &numberOfBits, name, kNodeStructure, 0) != 0) {
    serialiseStreamSetStructureSizeIfUnset(stream, sizeof(numberOfBits));
    began = 1;
    RWInt(stream, &numberOfBits, "numberOfBits");
    serialiseStreamRW_EndStructureX2(stream);
    bits = numberOfBits;
  } else {
    if (stream->streamType == kStreamRead) {
      bits = 0;
      numberOfBits = 0;
    } else {
      bits = numberOfBits;
    }
    stream->success = 0;
  }

  if (bits == 0) {
    *bitArrayPtr = nullptr;
    return 0;
  }
  const bool reading = type == kStreamRead || type == kStreamReadStub;
  if (reading) {
    if (began == 0) {
      *bitArrayPtr = nullptr;
      return 0;
    }
    if (stream->streamType == kStreamRead) {
      dsBitArray_s* const array = *bitArrayPtr;
      if (array != nullptr) {
        if (array->numberOfBits != bits) {
          gl::glMemFree(array);
        }
      } else {
        *bitArrayPtr = dsBitArrayAlloc(bits);
      }
    }
  }

  dsBitArray_s* const array = *bitArrayPtr;
  uint8_t* const base = array->base;
  if (serialiseStreamRW_BeginStructureX(stream, base, "bitArray", kNodeStructure, 0) != 0) {
    serialiseStreamSetStructureSizeIfUnset(stream, array->numberOfBytes);
    RWBlock(stream, array->base.get(), array->numberOfBytes, "base");
    serialiseStreamRW_EndStructureX2(stream);
  }
  return began;
}
DETIP_NATIVE(sub_8220A920, dsBitArraySerialise);

// The handles a load has read, made on first use.
dsHandleReadHandles_s& dsHandleReadHandles() {
  static dsHandleReadHandles_s readHandles{};
  return readHandles;
}

// dsHandleUnit_Serialise(stream, unit): the unit's object pointer and reference count. Returns 1.
int32_t dsHandleUnit_Serialise(serialiseStream_s* stream, dsHandleUnit_s* unit) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(dsHandleUnit_s));
  RWPointer(stream, &unit->object, "object");
  RWInt(stream, &unit->refCount, "refCount");
  return 1;
}
DETIP_NATIVE(sub_8220ACA8, dsHandleUnit_Serialise);

// dsHandleRefSerialise(stream, handlePtr): the handle's pointer; reading, handlePtr is also remembered (in a list made
// on first use) to be resolved later.
void dsHandleRefSerialise(serialiseStream_s* stream, Ptr<dsHandleUnit_s>* handlePtr) {
  RWPointer(stream, handlePtr, "handlePtr");
  if (stream->streamType != kStreamRead) {
    return;
  }
  dsHandleReadHandles_s& read = dsHandleReadHandles();
  if (read.initialised == 0) {
    dsList2ConstructX(&read.handles, static_cast<int32_t>(sizeof(handlePtr)), 100, 0);
    read.initialised = 1;
  }
  void* const slot = dsList2Insert(&read.handles);
  std::memcpy(slot, &handlePtr, sizeof(handlePtr));
}
DETIP_NATIVE(sub_8220AD68, dsHandleRefSerialise);

// dsLinkedListNode_Serialise(stream, node): the node's two pointers. Returns 1.
int32_t dsLinkedListNode_Serialise(serialiseStream_s* stream, dsLinkedListNode_s* node) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(dsLinkedListNode_s));
  RWPointer(stream, &node->prevPtr, "_prevPtr");
  RWPointer(stream, &node->nextPtr, "_nextPtr");
  return 1;
}
DETIP_NATIVE(sub_8220AEC8, dsLinkedListNode_Serialise);

// dsLinkedList2Sentinel_Serialise(stream, sentinel): the sentinel's two pointers. Returns 1.
int32_t dsLinkedList2Sentinel_Serialise(serialiseStream_s* stream, dsLinkedList2Sentinel_s* sentinel) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(dsLinkedList2Sentinel_s));
  RWPointer(stream, &sentinel->first, "_first");
  RWPointer(stream, &sentinel->last, "_last");
  return 1;
}
DETIP_NATIVE(sub_8220AF58, dsLinkedList2Sentinel_Serialise);

// dsLinkedQueueSentinel_Serialise(stream, sentinel): the sentinel's two pointers. Returns 1.
int32_t dsLinkedQueueSentinel_Serialise(serialiseStream_s* stream, dsLinkedQueueSentinel_s* sentinel) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(dsLinkedQueueSentinel_s));
  RWPointer(stream, &sentinel->first, "first");
  RWPointer(stream, &sentinel->last, "last");
  return 1;
}
DETIP_NATIVE(sub_8220AFE8, dsLinkedQueueSentinel_Serialise);

// dsLinkedQueueNode_Serialise(stream, node): the node's pointer. Returns 1.
int32_t dsLinkedQueueNode_Serialise(serialiseStream_s* stream, dsLinkedQueueNode_s* node) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(dsLinkedQueueNode_s));
  RWPointer(stream, &node->next, "next");
  return 1;
}
DETIP_NATIVE(sub_8220B078, dsLinkedQueueNode_Serialise);

// dsTreeNode_Serialise(stream, node): the node's four pointers. Returns 1.
int32_t dsTreeNode_Serialise(serialiseStream_s* stream, dsTreeNode_s* node) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(dsTreeNode_s));
  RWPointer(stream, &node->parentPtr, "_parentPtr");
  RWPointer(stream, &node->childPtr, "_childPtr");
  RWPointer(stream, &node->nextSiblingPtr, "_nextSiblingPtr");
  RWPointer(stream, &node->prevSiblingPtr, "_prevSiblingPtr");
  return 1;
}
DETIP_NATIVE(sub_8220D220, dsTreeNode_Serialise);

// dsStringArrayUnit_Serialise(stream, unit): the unit's string pointer, reference count, size and asset id. Returns 1.
int32_t dsStringArrayUnit_Serialise(serialiseStream_s* stream, dsStringArrayUnit_s* unit) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(dsStringArrayUnit_s));
  RWPointer(stream, &unit->string, "string");
  RWShort(stream, &unit->refCount, "refCount");
  RWShort(stream, &unit->size, "size");
  audio::assetId_Serialise(stream, unit->assetId);
  return 1;
}
DETIP_NATIVE(sub_8220D048, dsStringArrayUnit_Serialise);

}  // namespace detip::native::ds
