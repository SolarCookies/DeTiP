#pragma once

// serialise, native: the save system, by the source file each function mirrors, and the calls a native _Serialise
// makes. docs/detip_native.md (Saves) describes the design; serialise_savedata.h the bytes of a save.
//
// A _Serialise function reads or writes one structure through a stream: on a write stream every call adds a node, on
// a read stream it looks the node up (the current node first, then, unless the stream is serialising a loop, every
// child of the structure being read) and fills the field, zero when the save lacks it. Stub streams walk the
// structures without moving data. The pattern, as the guest's serialisers have it:
//
//   int32_t thing_Serialise(serialiseStream_s* stream, thing_s* thing) {
//     serialiseStreamSetStructureSizeIfUnset(stream, sizeof(thing_s));
//     RWInt(stream, &thing->count, "count");
//     RWFloat(stream, &thing->speed, "speed");
//     RWPointer(stream, &thing->target, "target");
//     RWFunction(stream, &thing->callback, "callback");
//     RWStructure(stream, &thing->part, "part", kPartNodeType, 0, part_Serialise);
//     return 1;
//   }
//
// Values are host order here; the save data codec turns them into the save's byte order. A block is the exception:
// its bytes are saved as given, so a block of numbers goes through RWBlockArray, which saves them big endian as the
// guest's memory held them.
//
// Everything of stage 1 game/serialise is native. What differs from the guest, and why:
// - The BIN and XML file formats (serialise_file*.cpp) are registered and, as in the retail build, never called. A
//   save is the tree's memory (serialise_savedata.h). Their readers keep the header they are given (the guest's keep
//   none and would read it from address 0), and their files are big endian as the guest wrote them.
// - The manager (serialise_manager.cpp) walks the native scenes, scene units and objects and drives the stream and the
//   save data codec here. The write tree lives in its own memory and a load's tree is built from the save data, so
//   both are freed where the guest let the memory holding them go; the bytes of a save are the guest's.
// - meRelocateNodes works on a save's own bytes: a native load builds its links instead of relocating them in place.

#include <cstdint>
#include <vector>

#include "game/serialise/serialise_types.h"
#include "core/native_ptr.h"

namespace detip::native::obj {
struct objInst_s;
struct objParams_s;
}  // namespace detip::native::obj

namespace detip::native::serialise {

// A node type's serialise function (stream, structure).
using serialiseFunc = int32_t (*)(serialiseStream_s* stream, void* structure);

// A typed _Serialise as the node type table holds it, for serialiseTreeNodeTypeSetSerialiseFunction:
//   serialiseTreeNodeTypeSetSerialiseFunction(kThingType, SerialiseFuncOf<thing_s, thing_Serialise>);
template <typename T, int32_t (*Serialise)(serialiseStream_s*, T*)>
int32_t SerialiseFuncOf(serialiseStream_s* stream, void* structure) {
  return Serialise(stream, static_cast<T*>(structure));
}

// serialise_stream.cpp
void serialiseStreamConstruct(serialiseStream_s* stream, const serialiseTree_s* tree);
void serialiseStreamDestruct(serialiseStream_s* stream);
void serialiseStreamPushStructure(serialiseStream_s* stream, void* structurePtr, const char* structureName);
void serialiseStreamSetStubMode(serialiseStream_s* stream, int32_t on);
int32_t serialiseStreamRW_IsReadStream(const serialiseStream_s* stream);
uint32_t serialiseStreamGetIsSerialisingLoop(const serialiseStream_s* stream);
void serialiseStreamSetIsSerialisingLoop(serialiseStream_s* stream, uint32_t isSerialisingLoop);
void serialiseStreamSetCurrentNode(serialiseStream_s* stream, serialiseTreeNode_s* node);
void serialiseStreamSetStructureSizeIfUnset(serialiseStream_s* stream, uint32_t size);
const uint32_t* serialiseTreeNodeGetData(const serialiseTreeNode_s* node);
uint32_t serialiseTreeNodeGetType(const serialiseTreeNode_s* node);

// serialise_tree.cpp
serialiseTree_s* serialiseTreeCreate(uint32_t dataSize, uint32_t nodeCapacity, uint32_t pointerRefMax);
void serialiseTreeDestroy(serialiseTree_s* tree);
uint8_t* serialiseTreeAllocNodeData(serialiseTree_s* tree, uint32_t size, int32_t alignment);
serialiseTreeNode_s* serialiseTreeCreateNode(serialiseTree_s* tree, serialiseTreeNode_s* parent, serialiseTreeNode_s* lastChild, const char* name, uint16_t dataType);
serialiseTreeNode_s* serialiseTreeCreateNodeFromHash(serialiseTree_s* tree, serialiseTreeNode_s* parent, serialiseTreeNode_s* lastChild, uint16_t variableNameHash, uint16_t dataType);
uint32_t serialiseTreeGetNodeCount(const serialiseTree_s* tree);
uint32_t serialiseTreeGetNodeBytes(const serialiseTree_s* tree);
uint32_t serialiseTreeGetDataBytes(const serialiseTree_s* tree);
uint32_t serialiseTreeGetNodeIndex(const serialiseTree_s* tree, const serialiseTreeNode_s* node);
serialiseTreeNode_s* serialiseTreeNodeGetAddress(serialiseTreeNode_s* node, const char* name, int32_t disableSearch);
serialiseTreeNode_s* serialiseTreeNodeGetInt(serialiseTreeNode_s* node, const char* name, uint32_t* result, int32_t disableSearch);
serialiseTreeNode_s* serialiseTreeNodeGetBool(serialiseTreeNode_s* node, const char* name, uint32_t* result, int32_t disableSearch);
serialiseTreeNode_s* serialiseTreeNodeGetTag(serialiseTreeNode_s* node, const char* name, uint32_t* result, uint16_t tagType, int32_t disableSearch);
serialiseTreeNode_s* serialiseTreeNodeGetInt64(serialiseTreeNode_s* node, const char* name, uint64_t* result, int32_t disableSearch);
serialiseTreeNode_s* serialiseTreeNodeGetShort(serialiseTreeNode_s* node, const char* name, uint16_t* result, int32_t disableSearch);
serialiseTreeNode_s* serialiseTreeNodeGetByte(serialiseTreeNode_s* node, const char* name, uint8_t* result, int32_t disableSearch);
serialiseTreeNode_s* serialiseTreeNodeGetFloat(serialiseTreeNode_s* node, const char* name, float* result, int32_t disableSearch);
serialiseTreeNode_s* serialiseTreeNodeGetDouble(serialiseTreeNode_s* node, const char* name, double* result, int32_t disableSearch);
serialiseTreeNode_s* serialiseTreeNodeGetBits(serialiseTreeNode_s* node, const char* name, uint32_t* result, int32_t disableSearch);
serialiseTreeNode_s* serialiseTreeNodeGetString(serialiseTreeNode_s* node, const char* name, char* result, uint32_t maxSize, int32_t disableSearch);
serialiseTreeNode_s* serialiseTreeNodeGetBlock(serialiseTreeNode_s* node, const char* name, void* block, uint32_t blockSize, int32_t disableSearch);
serialiseTreeNode_s* serialiseTreeNodeGetPointerRef(serialiseTreeNode_s* node, const char* name, uint32_t* pointerRef, int32_t disableSearch);
serialiseTreeNode_s* serialiseTreeNodeGetStructure(serialiseTreeNode_s* node, uint16_t structureType, const char* name);
serialiseFunc serialiseTreeNodeTypeGetSerialiseFunction(uint32_t type);
void serialiseTreeNodeTypeSetSerialiseFunction(uint16_t type, serialiseFunc func);

// serialise_stream/serialise_stream_read.cpp
serialiseTreeNode_s* serialiseStreamReadFindStructureNodeX(serialiseStream_s* stream, uint32_t type, const char* name, uint32_t noWarning);
int32_t serialiseStreamReadBeginStructureX2(serialiseStream_s* stream, serialiseTreeNode_s* structureNode, void* structurePtr, const char* structureName, uint32_t structureType);
void serialiseStreamReadEndStructureX(serialiseStream_s* stream, void* structure);
int32_t serialiseStreamReadIntX(serialiseStream_s* stream, uint32_t* result, const char* variableName);
int32_t serialiseStreamReadBoolX(serialiseStream_s* stream, uint32_t* result, const char* variableName);
int32_t serialiseStreamReadTagX(serialiseStream_s* stream, uint32_t* result, const char* variableName, uint16_t tagType);
int32_t serialiseStreamReadInt64X(serialiseStream_s* stream, uint64_t* result, const char* variableName);
int32_t serialiseStreamReadByteX(serialiseStream_s* stream, uint8_t* result, const char* variableName);
int32_t serialiseStreamReadShortX(serialiseStream_s* stream, uint16_t* result, const char* variableName);
int32_t serialiseStreamReadFloatX(serialiseStream_s* stream, float* result, const char* variableName);
int32_t serialiseStreamReadDoubleX(serialiseStream_s* stream, double* result, const char* variableName);
int32_t serialiseStreamReadStringX(serialiseStream_s* stream, char* result, uint32_t maxSize, const char* variableName);
int32_t serialiseStreamReadBlockX(serialiseStream_s* stream, void* result, uint32_t blockSize, const char* variableName);
int32_t serialiseStreamReadPointerX(serialiseStream_s* stream, void* slot, serialisePointerAssignFunc assign, const char* variableName);
uint16_t serialiseStreamReadGetNodeType(const serialiseStream_s* stream);

// serialise_stream/serialise_stream_read/serialise_stream_read_pointerref.cpp
serialiseStreamRead_s* serialiseStreamReadCreate(serialiseTree_s* tree);
void serialiseStreamReadDestroy(serialiseStreamRead_s* readStream);
void serialiseStreamReadPointerRefDestruct(serialiseStreamRead_s* readStream);
void serialiseStreamReadPointerRefRegisterAddressX(serialiseStream_s* stream, void* pointer, uint32_t pointerRef, uint32_t pointerNodeType);
void serialiseStreamReadPointerRefRegisterFunctionAddress(serialiseStream_s* stream, uint32_t functionAddress, uint32_t pointerRef);
serialiseStreamReadPointerRefTableEntry_s* serialiseStreamReadPointerRefLookUp(serialiseStreamRead_s* readStream, uint32_t pointerRef);

// serialise_stream/serialise_stream_write.cpp
uint32_t serialiseTreeWriteSaveData(const serialiseTree_s* tree, uint8_t* saveData);
serialiseTree_s* serialiseTreeReadSaveData(const uint8_t* memory, uint64_t bytes);
int32_t serialiseStreamWriteRetrieveSaveData(serialiseStream_s* stream, uint8_t* saveData);
uint32_t serialiseTreeGetSaveDataBytes(const serialiseTree_s* tree);           // native only: the save data's bytes
uint32_t serialiseStreamWriteGetSaveDataBytes(serialiseStream_s* stream);      // native only: of the stream's tree
serialiseTree_s* serialiseStreamWriteRestoreSaveData(const uint8_t* memory, uint64_t bytes);
serialiseStreamWrite_s* serialiseStreamWriteCreate(uint32_t roomScale = 1);
void serialiseStreamWriteDestroy(serialiseStreamWrite_s* writeStream);
uint32_t serialiseStreamWriteGetPointerId(serialiseStream_s* stream, const void* pointer);
int32_t serialiseStreamWriteBeginStructureX(serialiseStream_s* stream, void* structurePtr, const char* structureName, uint32_t structureType, uint32_t registerPointer);
int32_t serialiseStreamWriteIntX(serialiseStream_s* stream, uint32_t value, const char* variableName);
int32_t serialiseStreamWriteBoolX(serialiseStream_s* stream, uint32_t value, const char* variableName);
int32_t serialiseStreamWriteTagX(serialiseStream_s* stream, uint32_t value, const char* variableName, uint16_t tagType);
int32_t serialiseStreamWriteInt64X(serialiseStream_s* stream, uint64_t value, const char* variableName);
int32_t serialiseStreamWriteShortX(serialiseStream_s* stream, uint16_t value, const char* variableName);
int32_t serialiseStreamWriteByteX(serialiseStream_s* stream, uint8_t value, const char* variableName);
int32_t serialiseStreamWriteFloatX(serialiseStream_s* stream, float value, const char* variableName);
int32_t serialiseStreamWriteDoubleX(serialiseStream_s* stream, double value, const char* variableName);

// serialise_stream/serialise_stream_rw.cpp
int32_t serialiseStreamRW_BeginStructureX(serialiseStream_s* stream, void* structurePtr, const char* structureName, uint32_t structureType, uint32_t registerPointer);
int32_t serialiseStreamRW_EndStructureX2(serialiseStream_s* stream);
int32_t serialiseStreamRW_Failed(serialiseStream_s* stream, void* structurePtr, uint32_t structureSize);
int32_t serialiseStreamRW_AddressX(serialiseStream_s* stream, void* address, const char* variableName);
int32_t serialiseStreamRW_FunctionAddressX(serialiseStream_s* stream, uint32_t functionAddress, const char* variableName);
int32_t serialiseStreamRW_XuiHandleX(serialiseStream_s* stream, uint32_t* variable, const char* variableName);
int32_t serialiseStreamRW_StringX(serialiseStream_s* stream, char* string, const char* variableName, uint32_t maxSize);
int32_t serialiseStreamRW_BlockX(serialiseStream_s* stream, void* block, const char* variableName, uint32_t blockSize);
uint32_t serialiseStreamRW_BitsX(serialiseStream_s* stream, uint32_t variableData, uint32_t numBits, const char* variableName);
int32_t serialiseStreamRW_PointerX(serialiseStream_s* stream, void* slot, serialisePointerAssignFunc assign, uint32_t pointerRef, const char* variableName);
int32_t serialiseStreamRW_PointerRefValueX(serialiseStream_s* stream, uint32_t* pointerRef, const char* variableName);
int32_t serialiseStreamRW_AssetPointerX(serialiseStream_s* stream, void** pPointer, const char* variableName);
int32_t serialiseStreamRW_EnumAsIntX(serialiseStream_s* stream, void* pVariable, const char* variableName, int32_t enumSize, int32_t isEnumMask);
int32_t serialiseStreamRW_ObjectX(serialiseStream_s* stream, obj::objInst_s** objInstPtr, const char* name, const obj::objParams_s* objParameters);
int32_t serialiseStreamRW_Push(serialiseStream_s* stream);

// serialise_functionaddress.cpp
void serialiseFunctionAddress_Serialise(serialiseStream_s* stream);
void serialiseFunctionAddressInstall(uint32_t guestAddress, serialiseAnyFunction function);
uint32_t serialiseFunctionAddressGetGuest(serialiseAnyFunction function);
serialiseAnyFunction serialiseFunctionAddressGetHost(uint32_t guestAddress);

// serialise_stream/serialise_stream_write.cpp, on a save's own bytes
void meRelocateNodes(uint8_t* nodeMemory, uint32_t nodeMemoryBytes, uint32_t node, uint32_t oldNodeMemory, uint32_t newNodeMemory, uint32_t oldDataMemory, uint32_t newDataMemory);

// serialise_file.cpp
void serialiseFileRegisterFormat(const serialiseFileVirtualFuncs_s* funcs);
void serialiseFileNoClose(serialiseFile_s* file);
const serialiseFileVirtualFuncs_s* serialiseFileGetFormat(uint32_t fileType);

// serialise_file/serialise_file_header.cpp
const uint8_t* serialiseFileHeaderProcess(const uint8_t* header, const uint8_t* currentChar);

// serialise_file/serialise_file_bin.cpp
void meCloseAssetUnit(void* block, void* data);
serialiseFile_s* serialiseFileBINPrepareRead(const uint8_t* fileHeader, uint64_t fileSize);
int32_t serialiseFileBINWriteNodeStart(const serialiseTreeNode_s* node, serialiseFileWriteMemory_s* writeFile);
int32_t serialiseFileBINWriteRecursive(const serialiseTreeNode_s* node, serialiseFileWriteMemory_s* writeFile, uint32_t enumsSavedAsInts);
void serialiseFileBIN_meWriteBlock(serialiseFileWriteMemory_s* writeFile, const void* buffer, int32_t lengthToWrite);
serialiseTree_s* serialiseFileBINRead(serialiseFile_s* file);
int32_t serialiseFileBINWrite(serialiseStreamWrite_s* writeStream);

// serialise_file/serialise_file_xml.cpp
serialiseFile_s* serialiseFileXMLPrepareRead(const uint8_t* fileHeader, uint64_t fileSize);
serialiseTree_s* _serialiseFileXMLRead(serialiseFile_s* xmlFile);
int32_t serialiseFileXMLWriteNodeEnd(const serialiseTreeNode_s* node, int32_t* indentCount, serialiseFileWriteMemory_s* writeFile);
int32_t meSkipWhitespace(serialiseFile_s* xmlFile);
int32_t meGetAttribute(serialiseFile_s* xmlFile, char* attributeValueString);
int32_t serialiseFileXML_meWriteBlock(serialiseFileWriteMemory_s* writeFile, const void* buffer, int32_t length);
const char* meCreateIndentString(int32_t size);
int32_t meGetTag(serialiseFile_s* xmlFile, serialiseFileXMLTag_s* tag);
const char* meWriteString(const serialiseTreeNode_s* node);
int32_t serialiseFileXML_mePrintf(serialiseFileWriteMemory_s* writeFile, const char* format, ...);
int32_t meGetTagName(serialiseFile_s* xmlFile, char* name);
void meReadDataFromString(serialiseFile_s* xmlFile, serialiseTree_s* tree, serialiseTreeNode_s* node, const char* dataString, uint32_t dataSize);
int32_t serialiseFileXMLWriteNodeStart(const serialiseTreeNode_s* node, int32_t* indentCount, serialiseFileWriteMemory_s* writeFile);
int32_t serialiseFileXMLWrite(serialiseStreamWrite_s* writeStream);

// serialise_avatar_parts.cpp (native only)

// Why a garden's save cannot be opened: its bytes hold no tree, or its avatars were saved without their own part, their
// places among it, by the program as it was until 2026-12-16 (docs/native_load_garden.md).
enum class serialiseSaveFault { kNone, kUnreadable, kNoAvatarParts };

// The fault of a garden's save data (what follows its 48 byte save game header). Avatars without their part are one when
// they are more than a few, the background, or in a list.
serialiseSaveFault serialiseSaveDataFindFault(const uint8_t* saveData, uint64_t size);

// The avatars a garden's tree holds without their part taken out of it, each with what was in it, so that the load makes
// the rest: made without its part, an avatar has no matrix or model and no place in the scene's lists. Returns their
// number.
uint32_t serialiseTreeLeaveOutEmptyAvatars(serialiseTree_s* tree);

// serialise_manager.cpp

// appSceneSerialiseSection_s: what a save keeps of a scene unit (148 bytes on the guest).
struct appSceneSerialiseSection_s {
  Ptr<void> scene;  // the parent scene (app::appScene_s)
  char aid[128];    // assetId_s, the scene's label
  int32_t startMode;
  int32_t sceneId;
  int32_t tickIfNotActive;
  int32_t onInitMakeActive;
};

int32_t meLoadTree(const uint8_t* fileData, uint64_t fileSize, serialiseFileBIN_s* file);
serialiseTree_s* meLoadSaveData(const uint8_t* fileData, uint64_t fileSize);
int32_t serialiseSection_Serialise(serialiseStream_s* stream, int32_t* section);
int32_t appSceneSerialiseSection_Serialise(serialiseStream_s* stream, appSceneSerialiseSection_s* section);
void serialiseManagerConstruct();
void serialiseManagerReset();
int32_t serialiseManagerLoadFromData(const void* data, uint32_t size, uint32_t newGarden, uint32_t loadType);
void serialiseManagerClearSavedGardenInMemory();
void meSaveTraps(serialiseStream_s* stream);
void meSaveEnd();
void mePostSerialiseModules(serialiseStream_s* stream);
int32_t meClearObjectList();
void meFreeSaveMemory(Ptr<ds::dsMemoryContainer_s>* save);
serialiseStream_s* meLoadBegin(uint32_t serialiseType);
void meLoadMain();
void meLoadEnd();
int32_t meSaveBegin(uint32_t saveType);
void serialiseManagerTick();

// serialiseManagerSnapshotGame(out) (native only): the game saved at once the way a game save to memory saves it
// (meSaveBegin, the objects, meSaveEnd), its bytes handed back (the 48 byte save game header and the save data, what a
// garden's save file holds after its file header) and the manager left as it was, the saved garden let go: the replay's
// checkpoints (game/replay). False, with nothing done, while a save or load runs or a garden is kept in memory; false
// too when the save fails.
bool serialiseManagerSnapshotGame(std::vector<uint8_t>& out);

// The manager's workspace and the fields other modules read and write inline on the guest (native only, unmarked;
// each signature is the one its callers declare).
serialiseManagerWorkspace_s* serialiseManagerGetWorkspace();
int32_t serialiseManagerGetBusy();                       // +0x00, nonzero while a save or load runs
int32_t serialiseManagerGetStage();                      // +0x0C
uint32_t& serialiseManagerSerialiseType();               // +0x00
uint32_t& serialiseManagerFileType();                    // +0x04
uint32_t& serialiseManagerSave();                        // +0x08
uint32_t& serialiseManagerStage();                       // +0x0C
int32_t* serialiseManagerWord(uint32_t offset);          // the word at +0, +4, +8, +12 or +0x94; null for another offset
Ptr<void>& serialiseManagerReadTree();                   // +0x7C
Ptr<void>& serialiseManagerSaveData();                   // +0x88
uint32_t& serialiseManagerSaveDataSize();                // +0x8C
uint32_t& serialiseManagerNewGarden();                   // +0x90
uint32_t& serialiseManagerSaveToMemoryOnly();            // +0x94
uint32_t& serialiseManagerSaveMemoryInUse();             // +0x98, the garden saved in memory
const obj::objInst_s* serialiseManagerGetLoadedObject(); // +0xB0
Ptr<ds::dsMemoryContainer_s>& serialiseManagerSaveGame();  // +0xB4
Ptr<void>& serialiseManagerLoadData();                   // +0xC0
serialiseStream_s* serialiseManagerGetLoadStream();      // the write stream (+0x74) for a save, else the read stream (+0x78)
ds::dsList2_s* serialiseManagerGetLoadedObjects(uint32_t index);  // +0x10, 20 bytes a scene unit on the guest
ds::dsMemoryContainer_s* serialiseManagerGetSavedGardenInMemory();  // the container +0x98 holds, null without one
void* serialiseManagerGetSavedGardenData();              // +0xF8: the save data of the garden saved in memory
uint32_t serialiseSaveDataGetHeaderWord(const void* data, uint32_t offset);  // a big endian word of a save's header

// What a native _Serialise calls. Each reads or writes one field by the stream's type and leaves the result in the
// stream's success, as the guest's serialisers do inline; a stub stream does nothing. A field the save lacks reads as
// zero.

inline int32_t RWResult(serialiseStream_s* stream, int32_t result) {
  stream->success = static_cast<uint32_t>(result);
  return result;
}

inline int32_t RWInt(serialiseStream_s* stream, uint32_t* field, const char* name) {
  if (stream->streamType == kStreamRead) {
    return RWResult(stream, serialiseStreamReadIntX(stream, field, name));
  }
  if (stream->streamType == kStreamWrite) {
    return RWResult(stream, serialiseStreamWriteIntX(stream, *field, name));
  }
  return 0;
}

inline int32_t RWInt(serialiseStream_s* stream, int32_t* field, const char* name) {
  return RWInt(stream, reinterpret_cast<uint32_t*>(field), name);
}

inline int32_t RWBool(serialiseStream_s* stream, uint32_t* field, const char* name) {
  if (stream->streamType == kStreamRead) {
    return RWResult(stream, serialiseStreamReadBoolX(stream, field, name));
  }
  if (stream->streamType == kStreamWrite) {
    return RWResult(stream, serialiseStreamWriteBoolX(stream, *field, name));
  }
  return 0;
}

inline int32_t RWBool(serialiseStream_s* stream, int32_t* field, const char* name) {
  return RWBool(stream, reinterpret_cast<uint32_t*>(field), name);
}

inline int32_t RWInt64(serialiseStream_s* stream, uint64_t* field, const char* name) {
  if (stream->streamType == kStreamRead) {
    return RWResult(stream, serialiseStreamReadInt64X(stream, field, name));
  }
  if (stream->streamType == kStreamWrite) {
    return RWResult(stream, serialiseStreamWriteInt64X(stream, *field, name));
  }
  return 0;
}

inline int32_t RWShort(serialiseStream_s* stream, uint16_t* field, const char* name) {
  if (stream->streamType == kStreamRead) {
    return RWResult(stream, serialiseStreamReadShortX(stream, field, name));
  }
  if (stream->streamType == kStreamWrite) {
    return RWResult(stream, serialiseStreamWriteShortX(stream, *field, name));
  }
  return 0;
}

inline int32_t RWShort(serialiseStream_s* stream, int16_t* field, const char* name) {
  return RWShort(stream, reinterpret_cast<uint16_t*>(field), name);
}

inline int32_t RWByte(serialiseStream_s* stream, uint8_t* field, const char* name) {
  if (stream->streamType == kStreamRead) {
    return RWResult(stream, serialiseStreamReadByteX(stream, field, name));
  }
  if (stream->streamType == kStreamWrite) {
    return RWResult(stream, serialiseStreamWriteByteX(stream, *field, name));
  }
  return 0;
}

inline int32_t RWFloat(serialiseStream_s* stream, float* field, const char* name) {
  if (stream->streamType == kStreamRead) {
    return RWResult(stream, serialiseStreamReadFloatX(stream, field, name));
  }
  if (stream->streamType == kStreamWrite) {
    return RWResult(stream, serialiseStreamWriteFloatX(stream, *field, name));
  }
  return 0;
}

// A double: the retail build saves and looks one up only as "extraValue", whatever the name.
inline int32_t RWDouble(serialiseStream_s* stream, double* field, const char* name) {
  if (stream->streamType == kStreamRead) {
    return RWResult(stream, serialiseStreamReadDoubleX(stream, field, name));
  }
  if (stream->streamType == kStreamWrite) {
    return RWResult(stream, serialiseStreamWriteDoubleX(stream, *field, name));
  }
  return 0;
}

// The same reads and writes for the serialisers that do not keep the call's result: the stream's success is left as
// it was.
template <typename T>
int32_t RWLeaveSuccess(serialiseStream_s* stream, T* field, const char* name, int32_t (*rw)(serialiseStream_s*, T*, const char*)) {
  const uint32_t success = stream->success;
  const int32_t result = rw(stream, field, name);
  stream->success = success;
  return result;
}

inline int32_t RWIntLeaveSuccess(serialiseStream_s* stream, uint32_t* field, const char* name) {
  return RWLeaveSuccess<uint32_t>(stream, field, name, RWInt);
}

inline int32_t RWIntLeaveSuccess(serialiseStream_s* stream, int32_t* field, const char* name) {
  return RWIntLeaveSuccess(stream, reinterpret_cast<uint32_t*>(field), name);
}

inline int32_t RWBoolLeaveSuccess(serialiseStream_s* stream, uint32_t* field, const char* name) {
  return RWLeaveSuccess<uint32_t>(stream, field, name, RWBool);
}

inline int32_t RWBoolLeaveSuccess(serialiseStream_s* stream, int32_t* field, const char* name) {
  return RWBoolLeaveSuccess(stream, reinterpret_cast<uint32_t*>(field), name);
}

inline int32_t RWShortLeaveSuccess(serialiseStream_s* stream, uint16_t* field, const char* name) {
  return RWLeaveSuccess<uint16_t>(stream, field, name, RWShort);
}

inline int32_t RWByteLeaveSuccess(serialiseStream_s* stream, uint8_t* field, const char* name) {
  return RWLeaveSuccess<uint8_t>(stream, field, name, RWByte);
}

inline int32_t RWFloatLeaveSuccess(serialiseStream_s* stream, float* field, const char* name) {
  return RWLeaveSuccess<float>(stream, field, name, RWFloat);
}

// A string of at most maxSize characters, kept terminated.
inline int32_t RWString(serialiseStream_s* stream, char* string, uint32_t maxSize, const char* name) {
  return serialiseStreamRW_StringX(stream, string, name, maxSize);
}

// blockSize bytes saved as they are.
inline int32_t RWBlock(serialiseStream_s* stream, void* block, uint32_t blockSize, const char* name) {
  return serialiseStreamRW_BlockX(stream, block, name, blockSize);
}

// count numbers of 2, 4 or 8 bytes saved as a block in the guest's byte order (big endian), as a guest block of them
// held them. The array is turned around in place for the write and back after it.
template <typename T>
int32_t RWBlockArray(serialiseStream_s* stream, T* values, uint32_t count, const char* name) {
  static_assert(sizeof(T) == 2 || sizeof(T) == 4 || sizeof(T) == 8, "RWBlockArray takes numbers of 2, 4 or 8 bytes");
  auto turn = [values, count] {
    uint8_t* bytes = reinterpret_cast<uint8_t*>(values);
    for (uint32_t i = 0; i < count; ++i, bytes += sizeof(T)) {
      for (uint32_t low = 0, high = sizeof(T) - 1; low < high; ++low, --high) {
        const uint8_t byte = bytes[low];
        bytes[low] = bytes[high];
        bytes[high] = byte;
      }
    }
  };
  const bool writing = stream->streamType == kStreamWrite;
  if (writing) {
    turn();
  }
  const int32_t result = serialiseStreamRW_BlockX(stream, values, name, count * static_cast<uint32_t>(sizeof(T)));
  if (writing || (stream->streamType == kStreamRead && result != 0)) {
    turn();
  }
  return result;
}

// The patch writers of a pointer read before its target was known.
template <typename T>
void AssignPtr(void* slot, void* pointer, uint32_t) {
  *static_cast<Ptr<T>*>(slot) = static_cast<T*>(pointer);
}

template <typename T>
void AssignRawPointer(void* slot, void* pointer, uint32_t) {
  *static_cast<T**>(slot) = static_cast<T*>(pointer);
}

template <typename P>
void AssignFn(void* slot, void*, uint32_t functionAddress) {
  *static_cast<Fn<P>*>(slot) = reinterpret_cast<P>(serialiseFunctionAddressGetHost(functionAddress));
}

// A pointer to a saved object, saved as the object's pointer number. Reading, it points at the object once the object
// is read (null when the save never registers it).
template <typename T>
int32_t RWPointer(serialiseStream_s* stream, Ptr<T>* pointer, const char* name) {
  const uint32_t ref = stream->streamType == kStreamWrite ? serialiseStreamWriteGetPointerId(stream, pointer->get()) : 0u;
  return serialiseStreamRW_PointerX(stream, pointer, &AssignPtr<T>, ref, name);
}

template <typename T>
int32_t RWPointer(serialiseStream_s* stream, T** pointer, const char* name) {
  const uint32_t ref = stream->streamType == kStreamWrite ? serialiseStreamWriteGetPointerId(stream, *pointer) : 0u;
  return serialiseStreamRW_PointerX(stream, pointer, &AssignRawPointer<T>, ref, name);
}

// A pointer to one of the functions a save may point to (serialise_functionaddress.cpp), saved as the guest function's
// address. The function has to be installed with serialiseFunctionAddressInstall.
template <typename P>
int32_t RWFunction(serialiseStream_s* stream, Fn<P>* function, const char* name) {
  const uint32_t ref = stream->streamType == kStreamWrite ? serialiseFunctionAddressGetGuest(reinterpret_cast<serialiseAnyFunction>(function->get())) : 0u;
  return serialiseStreamRW_PointerX(stream, function, &AssignFn<P>, ref, name);
}

// An asset pointer: the asset's aid and its own data, and its address for the pointers to it.
template <typename T>
int32_t RWAssetPointer(serialiseStream_s* stream, Ptr<T>* pointer, const char* name) {
  void* asset = pointer->get();
  const int32_t result = serialiseStreamRW_AssetPointerX(stream, &asset, name);
  *pointer = static_cast<T*>(asset);
  return result;
}

// An object instance, saved through its class's serialisers.
inline int32_t RWObject(serialiseStream_s* stream, Ptr<obj::objInst_s>* inst, const char* name, const obj::objParams_s* params) {
  obj::objInst_s* object = inst->get();
  const int32_t result = serialiseStreamRW_ObjectX(stream, &object, name, params);
  *inst = object;
  return result;
}

// A structure in place: a begin, its _Serialise and an end. With registerPointer the save records the structure's
// number, so pointers to it can be read back. On failure a read clears it (`size` bytes) and the stream fails. The
// _Serialise takes the structure's own type.
template <typename T>
bool RWStructure(serialiseStream_s* stream, T* structure, const char* name, uint32_t structureType, uint32_t registerPointer, int32_t (*serialise)(serialiseStream_s*, T*)) {
  if (serialiseStreamRW_BeginStructureX(stream, structure, name, structureType, registerPointer) != 0) {
    serialise(stream, structure);
    if (serialiseStreamRW_EndStructureX2(stream) != 0) {
      return true;
    }
  }
  serialiseStreamRW_Failed(stream, structure, static_cast<uint32_t>(sizeof(T)));
  return false;
}

}  // namespace detip::native::serialise
