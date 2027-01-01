#pragma once

// serialise, native: the save system's structures on host data (stage 1 game/serialise/serialise_types.h).
//
// A save is a tree of serialiseTreeNode_s: every value a module serialises becomes one node (its type, the hash of its
// variable name and its data), every structure a node whose children are its members. A write stream grows the tree,
// a read stream looks values up in a tree read back from a save. The save itself is the tree's memory as the guest
// lays it out (serialise_savedata.h): natively the tree holds the same nodes and values in host order, and the save
// data codec (serialise_stream_write.cpp) converts between the two, so the bytes a save holds are defined in one place.
//
// The structs keep the guest's names and field order. Where the guest stores an address the native tree keeps a Ptr;
// the structure stack keeps plain host pointers, since a structure being serialised may be a local (the list headers
// of dsListSerialiseInitX are) and need not live in the arena.

#include <cstdint>
#include <unordered_map>
#include <vector>

#include "game/ds/ds_types.h"
#include "core/native_ptr.h"

namespace detip::native::obj {
struct objInst_s;
}  // namespace detip::native::obj

namespace detip::native::zlib {
struct z_stream;
}  // namespace detip::native::zlib

namespace detip::native::serialise {

// serialiseStreamType_e
enum : uint32_t {
  kStreamUndefined = 0,
  kStreamWrite = 1,
  kStreamRead = 2,
  kStreamWriteStub = 3,
  kStreamReadStub = 4,
};

// serialiseTreeNodeType_e: the basic node types. A module's own structure types are above 1000.
enum : uint16_t {
  kNodeNull = 0,
  kNodeFloat = 1,
  kNodeInt = 2,
  kNodeU32 = 3,
  kNodeBool = 4,
  kNodeString = 5,
  kNodeEnum = 6,
  kNodePointer = 7,
  kNodePointerRef = 8,
  kNodeAssetPointer = 9,
  kNodeDouble = 10,
  kNodeInt64 = 11,
  kNodeByte = 12,
  kNodeShort = 13,
  kNodeEnumMask = 14,
  kNodeBlock = 15,
  kNodeBits = 16,
  kNodeAddress = 17,
  kNodeStructure = 18,
  kNodeSubStructure = 19,
  kNodeStructurePush = 20,
  kNodeRoot = 21,
  kNodeMaxBasic = 22,
  // Native only (docs/native_tags.md 3.5): a pinata tag, saved as its id and named by key in the save's tag dictionary
  // (game/tags/tags_save.h). The identity kind is the tag an object cannot be made without (an avatar's own); a missing
  // one makes the object dormant. 4 bytes, as an int.
  kNodeTag = 22,
  kNodeTagIdentity = 23,
};

// A structure node: the basic structure types, or a module's own (above 1000, below 0xFFFF, the BIN format's end
// marker). Its data, when it has any, is the pointer number of the structure.
inline bool IsStructureType(uint32_t type) {
  return (type > 1000 && type < 0xFFFF) || (type >= kNodeStructure && type < kNodeMaxBasic);
}

// serialiseTreeNode_s (serialiseTreeCreateNode, 822823E0). The data is the value in host order, in the tree's data
// memory; null for a structure that is not registered.
struct serialiseTreeNode_s {
  Ptr<serialiseTreeNode_s> firstChild;
  Ptr<serialiseTreeNode_s> nextSibling;
  uint16_t type;              // serialiseTreeNodeType_e or a structure type
  uint16_t variableNameHash;  // meGetVariableNameHash of the name
  Ptr<uint8_t> data;
};

// The guest addresses a save carries that host data has no counterpart for. Every link and data pointer of a saved node
// is a guest address in the node or data memory, and the copy of serialiseTree_s a save holds has the guest heap
// addresses of the run that wrote it. A native tree keeps them as numbers: a write uses them to lay the save out, a
// read takes them from the save, so reading a save and writing it again gives the same bytes.
struct serialiseSaveGuestWords_s {
  uint32_t nodeMemoryBase;   // the node memory, the data memory following it: 0x82C54E08 in every retail save
  uint32_t tree;             // the serialiseTree_s (a heap block)
  uint32_t lookUpStackBase;  // its pointer lookup's node stack (a heap block of 256 words, or a spare list reused)
  uint32_t lookUpStackMax;   // the end of that block
  uint32_t lookUpPageBase;   // its pointer lookup's node memory (a heap block of 16384 nodes)
};

// serialiseTreePointerRefLookUp_s. The guest's write tree builds a lookup tree it never uses (a write saves addresses
// as they are); only the next free number is kept, which the save's header carries.
struct serialiseTreePointerRefLookUp_s {
  uint32_t maxRef;
};

// serialiseTree_s (serialiseTreeCreate, 82282200). Node and data memory are containers over one cleared shadow buffer,
// as on the guest, so nodes follow each other in the order they were made and values keep their guest alignment. The
// name memory is never used by a save (its size is 0) and is left out.
struct serialiseTree_s {
  Ptr<serialiseTreeNode_s> rootNode;
  ds::dsMemoryContainer_s nodeMemory;
  ds::dsMemoryContainer_s dataMemory;
  serialiseTreePointerRefLookUp_s pointerRefLookUp;
  Ptr<uint8_t> shadowBuffer;  // the memory both containers live in, owned by the tree
  uint32_t shadowBufferSize;
  serialiseSaveGuestWords_s guest;
};

// serialiseStreamStructureStackNode_s: what serialiseStreamPushStructure (82282100) saves of the stream.
struct serialiseStreamStructureStackNode_s {
  void* structurePtr;
  const char* structureName;
  int32_t structureSize;  // -1 until the structure's _Serialise sets it
  Ptr<serialiseTreeNode_s> parent;
  uint32_t isSerialisingLoop;
  uint32_t registerPointer;
};

// serialiseStream_s (serialiseStreamConstruct, 82281FF0).
struct serialiseStream_s {
  uint32_t streamType;                   // kStream...
  Ptr<serialiseTreeNode_s> parent;       // the structure node being read or written
  Ptr<serialiseTreeNode_s> currentNode;  // the last node written, or the next node to read
  uint32_t isSerialisingLoop;            // reads do not search past the current node
  uint32_t registerPointer;
  uint32_t success;                      // the result of the last RW call
  ds::dsList2_s structureStack;          // serialiseStreamStructureStackNode_s
};

// A host function, as the function address table keeps it.
using serialiseAnyFunction = void (*)();

// Writes a pointer read before its target was known, once it is: the slot is a Ptr<T>, a T* or an Fn<P>, and the
// target an object or (for an Fn) a guest function address.
using serialisePointerAssignFunc = void (*)(void* slot, void* pointer, uint32_t functionAddress);

// A pointer waiting for its target.
struct serialisePointerPatch_s {
  void* slot;
  serialisePointerAssignFunc assign;
};

// serialiseStreamReadPointerRefTableEntry_s: what a pointer number of the save stands for, and the pointers read before
// it was known. Natively a pointer number stands for a host object or, for the functions a save may point to, a guest
// function address.
struct serialiseStreamReadPointerRefTableEntry_s {
  void* pointer;
  uint32_t functionAddress;
  uint32_t index;  // the order the number was first met in, as the guest's table index
  std::vector<serialisePointerPatch_s> pointerPatchUpList;
};

// The read stream's pointer table. The guest keeps a binary tree from numbers to table indices in a file static and a
// table of 57344 entries; natively the stream owns a map, without a limit.
struct serialiseStreamReadPointerRefTable_s {
  std::unordered_map<uint32_t, serialiseStreamReadPointerRefTableEntry_s> entries;
};

// serialiseStreamRead_s (serialiseStreamReadPointerX, 82280E30).
struct serialiseStreamRead_s {
  serialiseStream_s stream;
  serialiseStreamReadPointerRefTable_s* table;
  uint32_t pointerRefMax;  // the next free table index
};

// The pointer numbers a native write gives the objects it saves. The guest saves an object's address as its number; a
// native object has no guest address, so it gets the next free number the first time it is saved, the same number for
// the same address. Numbers are 4 apart from 0x10000000, where the guest heap lies, clear of the guest function
// addresses (0x82000000 on) and of -1, which a save also stores.
struct serialisePointerIds_s {
  std::unordered_map<const void*, uint32_t> ids;
  uint32_t next;
};

inline constexpr uint32_t kFirstPointerId = 0x10000000;
inline constexpr uint32_t kPointerIdStep = 4;

// serialiseFileWriteMemory_s: where a file format's writer puts a save (the write stream's +0x30 on the guest). Bytes
// collect in a 512 KB buffer, which is deflated into the save's memory container whenever it fills. Nothing in the
// retail build sets it up: the BIN and XML writers are registered and never called.
struct serialiseFileWriteMemory_s {
  Ptr<ds::dsMemoryContainer_s> saveGame;  // the container the deflated save grows in
  Ptr<zlib::z_stream> zipper;             // serialiseZip_s, which starts with its z_stream
  Ptr<uint8_t> zipFromBufferBasePtr;      // the buffer
  Ptr<uint8_t> zipFromBufferCurPtr;       // the next free byte in it
  Ptr<uint8_t> zipToBufferTop;            // one past the size word that ends the save
};

inline constexpr uint32_t kZipBufferSize = 0x80000;

// serialiseStreamWrite_s (serialiseStreamWriteCreate, 82281B70). The shadow buffer lock the guest keeps here belongs to
// the manager's save container; natively the save data is copied out by serialiseStreamWriteRetrieveSaveData.
struct serialiseStreamWrite_s {
  serialiseStream_s stream;
  Ptr<serialiseTree_s> tree;
  serialisePointerIds_s* pointerIds;
  serialiseFileWriteMemory_s writeFile;  // what the file formats' writers write through
};

// serialiseFile_s: a file format's reader (serialiseFileBIN_s and serialiseFileXML_s on the guest, 40 bytes): the
// file's header, its data and size, and where reading stands. The header and the data are a save's bytes, big endian.
struct serialiseFile_s {
  const uint8_t* header;
  const uint8_t* fileData;
  uint64_t fileSize;
  const uint8_t* currentChar;
};

using serialiseFileBIN_s = serialiseFile_s;
using serialiseFileXML_s = serialiseFile_s;

// serialiseFileVirtualFuncs_s: what a file format does, registered under its file type (serialiseFileRegisterFormat).
using serialiseFilePrepareReadFunc = serialiseFile_s* (*)(const uint8_t* fileHeader, uint64_t fileSize);  // a reader, or null for another format's header
using serialiseFileReadFunc = serialiseTree_s* (*)(serialiseFile_s* file);                                // the tree read
using serialiseFileWriteFunc = int32_t (*)(serialiseStreamWrite_s* writeStream);                          // the stream's tree written
using serialiseFileCloseFunc = void (*)(serialiseFile_s* file);

struct serialiseFileVirtualFuncs_s {
  Fn<serialiseFilePrepareReadFunc> prepareReadFn;
  Fn<serialiseFileReadFunc> readFn;
  Fn<serialiseFileWriteFunc> writeFn;
  Fn<serialiseFileCloseFunc> closeFn;
  uint32_t fileType;  // savedata::kFileTypeXML or kFileTypeBIN
};

// serialiseFileXMLTag_s: a tag the XML reader read (meGetTag): its name, its attributes, whether it closes.
inline constexpr int32_t kXmlTagAttributeMax = 8;
inline constexpr uint32_t kXmlTagNameSize = 256;

// serialiseFileXMLTagAttribute_s (128 bytes): a 16 byte name, then the value. A longer name runs on into the value.
struct serialiseFileXMLTagAttribute_s {
  char nameString[16];
  char valueString[112];
};

struct serialiseFileXMLTag_s {
  char name[kXmlTagNameSize];                                    // +0x000
  uint32_t attributeCount;                                       // +0x100
  uint32_t isEnd;                                                // +0x104
  serialiseFileXMLTagAttribute_s attributes[kXmlTagAttributeMax];  // +0x108
  char overflow[kXmlTagNameSize];  // the guest's frame after the tag, which a long last attribute name runs into
};

// A read stream is a serialiseStreamRead_s and a write stream a serialiseStreamWrite_s; both start with the
// serialiseStream_s.
inline serialiseStreamRead_s* AsRead(serialiseStream_s* stream) {
  return reinterpret_cast<serialiseStreamRead_s*>(stream);
}
inline serialiseStreamWrite_s* AsWrite(serialiseStream_s* stream) {
  return reinterpret_cast<serialiseStreamWrite_s*>(stream);
}

// The save and load manager's stages (serialiseManagerStage_e): none, the start (meSaveBegin, meLoadBegin), the objects
// (the tick's own loop, meLoadMain), the end (meSaveEnd, meLoadEnd) and done.
inline constexpr uint32_t kSerialiseStageNone = 0;
inline constexpr uint32_t kSerialiseStageStart = 1;
inline constexpr uint32_t kSerialiseStageSerialise = 2;
inline constexpr uint32_t kSerialiseStagePostSerialise = 3;
inline constexpr uint32_t kSerialiseStageDone = 4;

// The serialise types a save or load runs with (serialiseManagerSerialiseType_e): 1 a game, 2 the scene's objects, 3
// those written or read as stubs.
inline constexpr uint32_t kSerialiseTypeGame = 1;
inline constexpr uint32_t kSerialiseTypeObjects = 2;
inline constexpr uint32_t kSerialiseTypeObjectsAsStubs = 3;

// The loaded objects of each scene unit, and the save container (the guest's block at 0x82C54CC0).
inline constexpr int kSerialiseObjectLists = 5;
inline constexpr uint32_t kSerialiseSaveContainerBytes = 0xE00148;

// serialiseManagerWorkspace_s: the save and load manager, a file static at 0x82C54BF8 on the guest (the beta's layout
// plus a fifth object list; serialiseManagerReset and serialiseManagerConstruct). Same field order as the guest, with
// the saved garden's memory in the block from +0xC8. The fields other modules write through their accessors keep the
// types those accessors give them.
struct serialiseManagerWorkspace_s {
  uint32_t serialiseType;                     // +0x00 kSerialiseType*, nonzero while a save or load runs
  uint32_t fileType;                          // +0x04
  uint32_t save;                              // +0x08 a save rather than a load
  uint32_t stage;                             // +0x0C kSerialiseStage*
  ds::dsList2_s objectList[kSerialiseObjectLists];  // +0x10 Ptr<obj::objInst_s> blocks: the objects loaded, by scene unit
  Ptr<serialiseStreamWrite_s> writeStream;    // +0x74
  Ptr<serialiseStreamRead_s> readStream;      // +0x78
  Ptr<void> readTree;                         // +0x7C serialiseTree_s (untyped, as the loading border writes it)
  uint32_t writeLogs;                         // +0x80
  uint32_t saveEnumsAsStrings;                // +0x84
  Ptr<void> saveData;                         // +0x88 the save data a load reads, until meLoadBegin takes it
  uint32_t saveDataSize;                      // +0x8C
  uint32_t newGarden;                         // +0x90 a load that starts a new garden instead
  uint32_t saveToMemoryOnly;                  // +0x94
  uint32_t savedGardenInMemory;               // +0x98 a garden is kept saved in memory (the guest keeps its container here)
  ds::dsList2_s summaryList;                  // +0x9C
  obj::objInst_s* loadedObject;               // +0xB0 the object objFactoryLoadFromStream just read, filed under its scene
  Ptr<ds::dsMemoryContainer_s> saveGame;      // +0xB4 the container the save is written to
  Ptr<uint8_t> saveHeader;                    // +0xB8 its first block: the save game header, then the save data
  Ptr<uint8_t> saveBuffer;                    // +0xBC its 14 MB the guest's write tree is built in
  Ptr<void> loadData;                         // +0xC0 the save data a load reads, freed when it ends
  uint32_t savedGardenMemoryInUse;            // +0xC4 a save is being written into savedGardenMemory
  uint8_t savedGardenMemory[kSerialiseSaveContainerBytes];  // +0xC8
  Ptr<ds::dsMemoryContainer_s> savedGardenContainer;  // native only: the container savedGardenInMemory stands for
};

// The block on top of the structure stack. Callers know the stack is not empty.
inline serialiseStreamStructureStackNode_s* TopStructure(serialiseStream_s* stream) {
  return reinterpret_cast<serialiseStreamStructureStackNode_s*>(stream->structureStack.top - stream->structureStack.blockSize);
}

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(serialiseTreeNode_s) == 0x10);
#endif

}  // namespace detip::native::serialise
