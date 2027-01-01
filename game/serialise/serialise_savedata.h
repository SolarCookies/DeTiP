#pragma once

// serialise_savedata, native: the bytes of a save, the one place that defines them.
//
// A retail save is not written by the BIN or XML file writers (the format table serialiseManagerConstruct fills is
// never read). meSaveEnd keeps the write tree's own memory: the save container in the manager's static block holds a
// 48 byte save game header (supportPinataSaveGameSetupHeader), then the save data below, then the 14 MB shadow buffer
// the tree was built in, node memory first and data memory after it. The content file is that container (behind the
// saving scene's own 512 byte prefix); a load gets the save data from its file header on (meLoadTree), and
// serialiseStreamWriteRestoreSaveData relocates the nodes to wherever it landed.
//
// The save data, big endian, offsets from its start:
//
//   +0x000  serialiseFileHeader_s (40 bytes): sizeOf 40, idTag 1234, fileType 1 (BIN), fileVersion 1,
//           globalDebugLevel 0, saveFlags 0, dataMemorySize (data bytes used), nodeMemorySize (16 per node),
//           nameMemorySize 0, pointerRefMax 1. A string follows it for each of saveFlags bits 2 and 4 (never written).
//   +0x028  serialiseSaveDataMemory_s (216 bytes): nodeMemoryBase, nodeMemorySize 0x900000 (the node memory's room,
//           which the data memory follows), dataMemoryBase, dataMemoryUsed, the tree's address, nodeMemoryOffset 0xF0
//           (the node memory's offset from this structure), 8 zero bytes, then a copy of the guest's serialiseTree_s
//           (184 bytes: the root, the three memory containers, the unused pointer lookup, the shadow buffer).
//   +0x100  24 zero bytes, the rest of the 328 byte block the container gives the two headers.
//   +0x118  node memory, 0x900000 bytes: 16 bytes a node in the order the nodes were made (first child, next sibling,
//           type, name hash, data; links and data as guest addresses, 0 for none), the rest zero.
//   +0x900118  data memory, 0x500000 bytes: every node's value at the guest's alignment, the rest zero.
//
// The save data is kSaveDataBytes long; the container (and the file) goes on past it with memory that is not part of a
// save. Values in the data memory, by node type:
//
//   float, int, bool, bits, address, pointer ref   4 bytes, aligned to 4
//   int64, double                                  8 bytes, aligned to 4
//   short                                          2 bytes, aligned to 2
//   byte                                           1 byte
//   string                                         the characters, the byte after them in the source and a 0, aligned
//                                                  to 4 (the original copies length + 2 bytes and clears the last)
//   block                                          its size (4 bytes) and its bytes as given, aligned to 4
//   a registered structure                         its pointer number, 4 bytes, aligned to 4 (an unregistered one and
//                                                  a push have no data)
//
// A pointer number is what the writer saved for an object: the guest saves its address, a native write a number from
// serialisePointerIds_s. A function a save points to is saved as its guest address (serialise_functionaddress.cpp).

#include <bit>
#include <cstdint>

#include "core/big_endian.h"

namespace detip::native::serialise::savedata {

static_assert(std::endian::native == std::endian::little, "the save data codec turns little endian host values around");

// The guest's save container (meSaveBegin): the manager's static block at 0x82C54CC0, 0xE00148 bytes.
inline constexpr uint32_t kSaveGameHeaderBytes = 48;          // supportPinataSaveGameSetupHeader's, before the save data
inline constexpr uint32_t kSaveHeaderBlockBytes = 328;        // the block both headers share
inline constexpr uint32_t kSaveContainerBytes = 0xE00148;

// The save data's parts.
inline constexpr uint32_t kFileHeaderBytes = 0x28;            // serialiseFileHeader_s
inline constexpr uint32_t kMemoryBytes = 0xD8;                // serialiseSaveDataMemory_s
inline constexpr uint32_t kTreeBytes = 0xB8;                  // the guest's serialiseTree_s
inline constexpr uint32_t kNodeBytes = 0x10;                  // the guest's serialiseTreeNode_s
inline constexpr uint32_t kNodeMemoryOffset = 0xF0;           // node memory from serialiseSaveDataMemory_s
inline constexpr uint32_t kNodeMemoryStart = kFileHeaderBytes + kNodeMemoryOffset;  // 0x118
inline constexpr uint32_t kNodeMemorySize = 0x900000;
inline constexpr uint32_t kDataMemorySize = 0x500000;
inline constexpr uint32_t kShadowBufferSize = kNodeMemorySize + kDataMemorySize;
inline constexpr uint32_t kSaveDataBytes = kNodeMemoryStart + kShadowBufferSize;    // 0xE00118
static_assert(kSaveGameHeaderBytes + kSaveDataBytes == kSaveContainerBytes);
static_assert(kSaveGameHeaderBytes + kNodeMemoryStart == kSaveHeaderBlockBytes);

// serialiseFileHeader_s, by offset.
inline constexpr uint32_t kHeaderSizeOf = 0x00;
inline constexpr uint32_t kHeaderIdTag = 0x04;
inline constexpr uint32_t kHeaderFileType = 0x08;
inline constexpr uint32_t kHeaderFileVersion = 0x0C;
inline constexpr uint32_t kHeaderGlobalDebugLevel = 0x10;
inline constexpr uint32_t kHeaderSaveFlags = 0x14;
inline constexpr uint32_t kHeaderDataMemorySize = 0x18;
inline constexpr uint32_t kHeaderNodeMemorySize = 0x1C;
inline constexpr uint32_t kHeaderNameMemorySize = 0x20;
inline constexpr uint32_t kHeaderPointerRefMax = 0x24;

inline constexpr uint32_t kIdTag = 1234;
inline constexpr uint32_t kFileTypeXML = 0;  // serialiseFileType_e
inline constexpr uint32_t kFileTypeBIN = 1;
inline constexpr uint32_t kFileVersion = 1;
inline constexpr uint32_t kSaveFlagFirstString = 0x2;   // a string follows the header
inline constexpr uint32_t kSaveFlagSecondString = 0x4;  // another one

// serialiseSaveDataMemory_s, by offset.
inline constexpr uint32_t kMemoryNodeMemoryBase = 0x00;
inline constexpr uint32_t kMemoryNodeMemorySize = 0x04;
inline constexpr uint32_t kMemoryDataMemoryBase = 0x08;
inline constexpr uint32_t kMemoryDataMemoryUsed = 0x0C;
inline constexpr uint32_t kMemoryTree = 0x10;
inline constexpr uint32_t kMemoryNodeMemoryOffset = 0x14;
inline constexpr uint32_t kMemoryTreeCopy = 0x20;

// The guest's serialiseTree_s, by offset: its memory containers (dsMemoryContainer_s: the first unit's prev, next,
// sizeAllocated, base and top, then lastUnit, allocSize and alwaysClear), the pointer lookup and the shadow buffer.
inline constexpr uint32_t kTreeRootNode = 0x00;
inline constexpr uint32_t kTreeNodeMemory = 0x04;
inline constexpr uint32_t kTreeDataMemory = 0x24;
inline constexpr uint32_t kTreeNameMemory = 0x44;
inline constexpr uint32_t kTreeLookUp = 0x64;                // dsBinaryTree_s: root, node stack (dsList2_s), page list
inline constexpr uint32_t kTreeLookUpStack = kTreeLookUp + 0x04;
inline constexpr uint32_t kTreeLookUpPages = kTreeLookUp + 0x18;
inline constexpr uint32_t kTreeLookUpPageMemory = kTreeLookUpPages + 0x08;
inline constexpr uint32_t kTreeMaxRef = 0xAC;
inline constexpr uint32_t kTreeShadowBuffer = 0xB0;
inline constexpr uint32_t kTreeShadowBufferSize = 0xB4;

inline constexpr uint32_t kContainerSizeAllocated = 0x08;    // dsMemoryContainer_s
inline constexpr uint32_t kContainerBase = 0x0C;
inline constexpr uint32_t kContainerTop = 0x10;
inline constexpr uint32_t kContainerLastUnit = 0x14;
inline constexpr uint32_t kContainerAllocSize = 0x18;
inline constexpr uint32_t kContainerAlwaysClear = 0x1C;

// What serialiseTreeCreate and dsBinaryTreeConstruct leave in those: every container grows by 256 KB, the tree's own
// always clear (they are carved from the shadow buffer); the lookup's node stack is empty and grows by 30 (its room is
// 256 words unless dsList2ConstructX reused a spare list of another size), its page list holds 16384 nodes of 16 bytes
// and does not clear.
inline constexpr uint32_t kContainerGrowth = 0x40000;
inline constexpr uint32_t kLookUpStackBlockSize = 4;
inline constexpr uint32_t kLookUpStackAllocSize = 30;
inline constexpr uint32_t kLookUpPageBlockSize = 16;
inline constexpr uint32_t kLookUpPageBytes = 0x40000;

// serialiseTreeNode_s, by offset.
inline constexpr uint32_t kNodeFirstChild = 0x00;
inline constexpr uint32_t kNodeNextSibling = 0x04;
inline constexpr uint32_t kNodeType = 0x08;
inline constexpr uint32_t kNodeNameHash = 0x0A;
inline constexpr uint32_t kNodeData = 0x0C;

// Where every retail save has its node memory: the manager's save container at 0x82C54CC0 plus the header block.
inline constexpr uint32_t kRetailNodeMemoryBase = 0x82C54E08;

// The heap words a native write puts in the tree copy when it has none of its own: those of a retail save
// (pinsav1, 2026-12-04). A load never reads them; any values load.
inline constexpr uint32_t kDefaultTree = 0x132264B0;
inline constexpr uint32_t kDefaultLookUpStackBase = 0x11DC0600;
inline constexpr uint32_t kDefaultLookUpStackMax = 0x11DC0A00;
inline constexpr uint32_t kDefaultLookUpPageBase = 0x141DE110;

// Big endian loads and stores, the save's byte order.
inline uint16_t Load16(const uint8_t* at) {
  return static_cast<uint16_t>((at[0] << 8) | at[1]);
}

inline void Store16(uint8_t* at, uint16_t value) {
  at[0] = static_cast<uint8_t>(value >> 8);
  at[1] = static_cast<uint8_t>(value);
}

// The bytes of a value of `size` bytes reversed in place: a host order value to the save's order and back.
inline void Reverse(uint8_t* at, uint32_t size) {
  for (uint32_t low = 0, high = size - 1; low < high; ++low, --high) {
    const uint8_t byte = at[low];
    at[low] = at[high];
    at[high] = byte;
  }
}

// The bytes of the value a node of `type` holds at `data` that have a byte order: the whole value for numbers and
// pointer numbers, the size word of a block, none for bytes and strings. Types no retail writer makes (u32, enum,
// pointer, asset pointer, enum mask) are kept as their bytes.
inline uint32_t OrderedBytes(uint32_t type) {
  switch (type) {
    case 1:   // float
    case 2:   // int
    case 4:   // bool
    case 8:   // pointer ref
    case 15:  // block: its size word
    case 16:  // bits
    case 17:  // address
    case 22:  // a pinata tag (native only)
    case 23:  // a pinata tag an object is made by (native only)
      return 4;
    case 10:  // double
    case 11:  // int64
      return 8;
    case 13:  // short
      return 2;
    default:
      return (type > 1000 && type < 0xFFFF) || (type >= 18 && type < 22) ? 4u : 0u;
  }
}

// A node's value turned between host order and the save's (the same operation both ways).
inline void ReorderValue(uint32_t type, uint8_t* data) {
  const uint32_t bytes = OrderedBytes(type);
  if (data != nullptr && bytes > 1) {
    Reverse(data, bytes);
  }
}

}  // namespace detip::native::serialise::savedata
