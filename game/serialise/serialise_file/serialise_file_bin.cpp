// serialise_file_bin, native: the binary save format. A tree is written as a flat run of nodes in depth first order,
// each a header (type, name hash) and its data, a structure closed by an end marker; the run is deflated as it is
// written. The retail build registers the format and never uses it (a save is the tree's memory, serialise_savedata.h).
//
// A file's values are big endian, as the guest wrote them: the tree's host order values are turned around on the way
// out and back on the way in, by the save data codec's rules (savedata::ReorderValue).

#include <cstring>
#include <vector>

#include "game/asset/asset.h"
#include "game/ds/ds_memorycontainer.h"
#include "game/script/script_list_rest.h"
#include "game/serialise/serialise.h"
#include "game/serialise/serialise_file/serialise_file_write.h"
#include "game/serialise/serialise_savedata.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::serialise {

namespace {

using namespace savedata;

// The bytes of data each basic node type carries in a file, by type (the guest's table at 0x82BEBC30); -1 for the
// types that carry their own length (string, block) and the null type.
constexpr uint32_t kNoSize = 0xFFFFFFFF;
constexpr uint32_t kNodeDataSizes[kNodeStructure] = {kNoSize, 4, 4, 4, 4, kNoSize, 4, 4, 4, 4, 8, 8, 1, 2, 4, kNoSize, 4, 4};

// The marker that closes a structure in a file, in place of a node type.
constexpr uint32_t kEndOfStructure = 0xFFFF;

// serialiseFileBINNodeHeader_s: the header before each node's data, 8 bytes: the type word and the name hash. The
// guest builds it on its stack and sets only 6 bytes, so a file it wrote carries 2 bytes of whatever the stack held;
// natively they are 0.
constexpr uint32_t kNodeHeaderBytes = 8;
constexpr uint32_t kNodeHeaderNameHash = 4;

constexpr const char* kRootName = "GhouliesXML";

// The size the type table gives a type word. Retail quirk: a fixed size node is read with the size of its whole type
// word, not of the low half its type test used; natively a word past the table takes its low half's size.
uint32_t NodeDataSize(uint32_t typeWord) {
  return typeWord < kNodeStructure ? kNodeDataSizes[typeWord] : kNodeDataSizes[typeWord & 0xFFFF];
}

void WriteNodeHeader(serialiseFileWriteMemory_s* writeFile, uint32_t type, uint16_t nameHash) {
  uint8_t header[kNodeHeaderBytes] = {};
  StoreBig32(header, type);
  Store16(header + kNodeHeaderNameHash, nameHash);
  serialiseFileBIN_meWriteBlock(writeFile, header, kNodeHeaderBytes);
}

// The length of the string at `text`, its terminator counted.
uint32_t StringBytes(const uint8_t* text) {
  return static_cast<uint32_t>(std::strlen(reinterpret_cast<const char*>(text))) + 1;
}

}  // namespace

// meCloseAssetUnit(block, data): a dsListIterateAll callback (sceneMainKillExitScene, over the scene's script list)
// that closes the asset unit holding the entry's script (+4 of the block).
void meCloseAssetUnit(void* block, [[maybe_unused]] void* data) {
  const auto* entry = static_cast<const script::scriptListEntry_s*>(block);
  asset::assetManCloseUnitX(asset::meFindUnitByData(entry->script.get()));
}
DETIP_NATIVE(sub_8227B840, meCloseAssetUnit);

// _serialiseFileBINPrepareRead(fileHeader, fileSize): a BIN file reader positioned after the header, or null when the
// header is not a BIN header. The guest's reader keeps no pointer to the header, so its read takes the header from
// address 0; the native one keeps the header and the file, as meLoadTree's does, so the read works.
serialiseFile_s* serialiseFileBINPrepareRead(const uint8_t* fileHeader, uint64_t fileSize) {
  if (LoadBig32(fileHeader + kHeaderIdTag) != kIdTag || LoadBig32(fileHeader + kHeaderFileType) != kFileTypeBIN) {
    return nullptr;
  }
  auto* file = New<serialiseFile_s>();
  file->header = fileHeader;
  file->fileData = fileHeader;
  file->fileSize = fileSize;
  file->currentChar = fileHeader + LoadBig32(fileHeader + kHeaderSizeOf);
  return file;
}
DETIP_NATIVE(sub_8227B868, serialiseFileBINPrepareRead);

// serialiseFileBINWriteNodeStart(node, writeFile): writes node's header and data. A basic value carries its type's
// size, a block its size and bytes, a string its characters and terminator, a structure its 4 byte data (0 when it
// has none: the guest writes the empty data field itself). Returns 0, writing nothing, for other types.
int32_t serialiseFileBINWriteNodeStart(const serialiseTreeNode_s* node, serialiseFileWriteMemory_s* writeFile) {
  const uint32_t type = node->type;
  const uint8_t* data = node->data;
  uint8_t value[8] = {};
  const uint8_t* bytes = value;
  uint32_t size = 0;
  if (type != kNodeNull && type < kNodeStructure && type != kNodeString && type != kNodeBlock) {
    size = kNodeDataSizes[type];
    if (data != nullptr) {
      std::memcpy(value, data, size);
      ReorderValue(type, value);
    }
    WriteNodeHeader(writeFile, type, node->variableNameHash);
    serialiseFileBIN_meWriteBlock(writeFile, bytes, static_cast<int32_t>(size));
    return 1;
  }
  if (type == kNodeBlock) {
    uint32_t blockSize = 0;
    std::memcpy(&blockSize, data, sizeof(blockSize));
    StoreBig32(value, blockSize);
    WriteNodeHeader(writeFile, type, node->variableNameHash);
    serialiseFileBIN_meWriteBlock(writeFile, value, 4);
    serialiseFileBIN_meWriteBlock(writeFile, data + 4, static_cast<int32_t>(blockSize));
    return 1;
  }
  if (type == kNodeString || type == kNodeEnum || type == kNodeEnumMask) {
    bytes = data;
    size = StringBytes(data);
  } else if (IsStructureType(type)) {
    size = 4;
    if (data != nullptr) {
      uint32_t pointerRef = 0;
      std::memcpy(&pointerRef, data, sizeof(pointerRef));
      StoreBig32(value, pointerRef);
    }
  } else {
    return 0;
  }
  WriteNodeHeader(writeFile, type, node->variableNameHash);
  serialiseFileBIN_meWriteBlock(writeFile, bytes, static_cast<int32_t>(size));
  return 1;
}
DETIP_NATIVE(sub_8227BCC0, serialiseFileBINWriteNodeStart);

// serialiseFileBINWriteRecursive(node, writeFile, enumsSavedAsInts): writes node and its next siblings, each followed
// by its children and, for a structure, the end marker with the structure's name hash. enumsSavedAsInts is passed
// down and not read. Returns 1.
int32_t serialiseFileBINWriteRecursive(const serialiseTreeNode_s* node, serialiseFileWriteMemory_s* writeFile, uint32_t enumsSavedAsInts) {
  for (; node != nullptr; node = node->nextSibling) {
    serialiseFileBINWriteNodeStart(node, writeFile);
    serialiseFileBINWriteRecursive(node->firstChild, writeFile, enumsSavedAsInts);
    if (IsStructureType(node->type)) {
      WriteNodeHeader(writeFile, kEndOfStructure, node->variableNameHash);
    }
  }
  return 1;
}
DETIP_NATIVE(sub_8227BE00, serialiseFileBINWriteRecursive);

// meWriteBlock(writeFile, buffer, lengthToWrite) (serialiseFileBIN_meWriteBlock): appends to the write buffer. A block
// that does not fit fills the buffer, the buffer is deflated, and the rest of the block goes to the start of the
// buffer, however long it is (the guest writes past the buffer when the rest is longer).
void serialiseFileBIN_meWriteBlock(serialiseFileWriteMemory_s* writeFile, const void* buffer, int32_t lengthToWrite) {
  const auto* source = static_cast<const uint8_t*>(buffer);
  const uint32_t length = static_cast<uint32_t>(lengthToWrite);
  uint8_t* const current = writeFile->zipFromBufferCurPtr;
  const int32_t room = static_cast<int32_t>(writeFile->zipFromBufferBasePtr.get() - current + kZipBufferSize);
  if (!(room < lengthToWrite)) {
    if (length != 0 && current != source) {
      std::memcpy(current, source, length);
    }
    writeFile->zipFromBufferCurPtr = current + length;
    return;
  }
  const uint32_t fits = static_cast<uint32_t>(room);
  if (fits != 0 && current != source) {
    std::memcpy(current, source, fits);
  }
  file_write::DeflateZipBuffer(writeFile);
  uint8_t* const base = writeFile->zipFromBufferBasePtr;
  const uint32_t rest = length - fits;
  if (rest != 0 && base != source + fits) {
    std::memcpy(base, source + fits, rest);
  }
  writeFile->zipFromBufferCurPtr = base - fits + length;
}
DETIP_NATIVE(sub_8227C138, serialiseFileBIN_meWriteBlock);

// _serialiseFileBINRead(file): the tree read back from a BIN file: the header's strings skipped, a tree made with the
// header's memory sizes, then the flat run of nodes rebuilt under the root (type 21), each structure pushed on a stack
// until its end marker. The tree, or null when the file does not start with a root or holds a type it does not know.
// The guest leaks the tree then; natively it is freed.
serialiseTree_s* serialiseFileBINRead(serialiseFile_s* file) {
  const uint8_t* const header = file->header;
  file->currentChar = serialiseFileHeaderProcess(header, file->currentChar);
  // The guest's tree also takes whether enums were saved as ints (save flag bit 0 clear); the native tree has no use
  // for it.
  serialiseTree_s* tree = serialiseTreeCreate(LoadBig32(header + kHeaderDataMemorySize), LoadBig32(header + kHeaderNodeMemorySize) / kNodeBytes, LoadBig32(header + kHeaderPointerRefMax));
  std::vector<serialiseTreeNode_s*> stack;  // the guest's dsList_s of node pointers (512 at a time)

  const uint8_t* const first = file->currentChar;
  file->currentChar = first + kNodeHeaderBytes;
  if (LoadBig32(first) != kNodeRoot) {
    serialiseTreeDestroy(tree);
    return nullptr;
  }
  serialiseTreeNode_s* root = serialiseTreeCreateNode(tree, nullptr, nullptr, kRootName, kNodeRoot);
  tree->rootNode = root;
  stack.push_back(root);

  serialiseTreeNode_s* parent = root;
  serialiseTreeNode_s* previous = nullptr;
  for (;;) {
    const uint8_t* const nodeHeader = file->currentChar;
    file->currentChar = nodeHeader + kNodeHeaderBytes;
    const uint32_t typeWord = LoadBig32(nodeHeader);
    const uint32_t type = typeWord & 0xFFFF;
    const uint16_t nameHash = Load16(nodeHeader + kNodeHeaderNameHash);
    if (type != kNodeNull && type < kNodeStructure && type != kNodeString && type != kNodeBlock) {
      // A fixed size value: its data copied into the tree's data memory (bytes unaligned, everything else 4 aligned).
      const uint32_t size = NodeDataSize(typeWord);
      serialiseTreeNode_s* node = serialiseTreeCreateNodeFromHash(tree, parent, previous, nameHash, static_cast<uint16_t>(typeWord));
      const int32_t alignment = typeWord == kNodeByte ? 0 : 4;
      uint8_t* data = serialiseTreeAllocNodeData(tree, size, alignment);
      if (size != 0) {
        std::memcpy(data, file->currentChar, size);
      }
      ReorderValue(type, data);
      node->data = data;
      file->currentChar += size;
      previous = node;
      continue;
    }
    if (typeWord == kNodeBlock || typeWord == kNodeString) {
      // A value that carries its own length: a block's size word and bytes, or a string and its terminator.
      const uint8_t* const source = file->currentChar;
      const uint32_t size = typeWord == kNodeBlock ? LoadBig32(source) + 4 : StringBytes(source);
      serialiseTreeNode_s* node = serialiseTreeCreateNodeFromHash(tree, parent, previous, nameHash, static_cast<uint16_t>(typeWord));
      auto* data = static_cast<uint8_t*>(ds::serialiseTreeNodeWriteString(&tree->dataMemory, size, 4, source));
      if (typeWord == kNodeBlock) {
        ReorderValue(kNodeBlock, data);
      }
      node->data = data;
      file->currentChar = source + size;
      previous = node;
      continue;
    }
    if (typeWord == kEndOfStructure) {
      // The structure ends: it is popped off the stack, and the reading goes on in its parent after it, or ends with
      // the root.
      previous = parent;
      stack.pop_back();
      if (stack.empty()) {
        return tree;
      }
      parent = stack.back();
      continue;
    }
    if (!IsStructureType(type)) {
      serialiseTreeDestroy(tree);
      return nullptr;
    }
    // A structure: its 4 byte data copied, and it becomes the parent of what follows.
    serialiseTreeNode_s* node = serialiseTreeCreateNodeFromHash(tree, parent, previous, nameHash, static_cast<uint16_t>(type));
    uint8_t* data = serialiseTreeAllocNodeData(tree, 4, 4);
    std::memcpy(data, file->currentChar, 4);
    ReorderValue(type, data);
    node->data = data;
    stack.push_back(node);
    parent = node;
    previous = nullptr;
    file->currentChar += 4;
  }
}
DETIP_NATIVE(sub_8227B8D8, serialiseFileBINRead);

// _serialiseFileBINWrite(writeStream): the save written through the stream's write file: the header with the tree's
// memory sizes, the root's node header, the tree, the end marker, then the deflate finished and the uncompressed size
// stored after it. Returns 1.
int32_t serialiseFileBINWrite(serialiseStreamWrite_s* writeStream) {
  const serialiseTree_s* tree = writeStream->tree;
  serialiseFileWriteMemory_s* writeFile = &writeStream->writeFile;
  const serialiseTreeNode_s* firstChild = tree->rootNode->firstChild;
  uint8_t header[kFileHeaderBytes] = {};
  file_write::FillHeader(header, tree, kFileTypeBIN);
  serialiseFileBIN_meWriteBlock(writeFile, header, kFileHeaderBytes);
  WriteNodeHeader(writeFile, kNodeRoot, 0);
  serialiseFileBINWriteRecursive(firstChild, writeFile, ~LoadBig32(header + kHeaderSaveFlags) & 1u);
  WriteNodeHeader(writeFile, kEndOfStructure, 0);
  return file_write::FinishSave(writeFile);
}
DETIP_NATIVE(sub_8227BEA0, serialiseFileBINWrite);

}  // namespace detip::native::serialise
