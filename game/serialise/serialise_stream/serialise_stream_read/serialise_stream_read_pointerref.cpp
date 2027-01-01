// serialise_stream_read_pointerref, native: the read stream's pointer table, which turns the pointer numbers of a save
// back into pointers.
//
// A write gives every registered structure and address it serialises a number; a read meets those numbers twice, once
// where the structure or address itself is read (it registers the number's target) and wherever a pointer to it is
// read. A pointer read before its target waits in the number's patch up list. The numbers a save holds are opaque
// keys: guest addresses in a save the guest wrote, serialisePointerIds_s numbers in a native one, guest function
// addresses for the functions a save points to.

#include "game/serialise/serialise.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::serialise {

namespace {

// Every pointer waiting in an entry gets its target, and the list is let go.
void PatchUp(serialiseStreamReadPointerRefTableEntry_s* entry) {
  for (const serialisePointerPatch_s& patch : entry->pointerPatchUpList) {
    patch.assign(patch.slot, entry->pointer, entry->functionAddress);
  }
  entry->pointerPatchUpList.clear();
  entry->pointerPatchUpList.shrink_to_fit();
}

}  // namespace

// The table entry of the save's pointer number pointerRef: a new number takes the next free index, and the read
// stream's pointerRefMax follows it (the guest's binary tree in the file static at 0x83A54E08, inlined at each use).
serialiseStreamReadPointerRefTableEntry_s* serialiseStreamReadPointerRefLookUp(serialiseStreamRead_s* readStream, uint32_t pointerRef) {
  auto& entries = readStream->table->entries;
  auto [found, added] = entries.try_emplace(pointerRef);
  if (added) {
    found->second.index = static_cast<uint32_t>(entries.size());
  }
  readStream->pointerRefMax = static_cast<uint32_t>(entries.size()) + 1;
  return &found->second;
}

// The read stream a load reads a tree through (meLoadBegin, inlined there): its pointer table empty, its count of
// numbers the tree's, positioned in the root.
serialiseStreamRead_s* serialiseStreamReadCreate(serialiseTree_s* tree) {
  auto* readStream = New<serialiseStreamRead_s>();
  readStream->pointerRefMax = tree->pointerRefLookUp.maxRef;
  readStream->table = new serialiseStreamReadPointerRefTable_s;
  serialiseStreamConstruct(&readStream->stream, tree);
  readStream->stream.streamType = kStreamRead;
  return readStream;
}

// The read stream let go when a load ends (meLoadMain): its pointer table, its stack and itself.
void serialiseStreamReadDestroy(serialiseStreamRead_s* readStream) {
  if (readStream == nullptr) {
    return;
  }
  serialiseStreamReadPointerRefDestruct(readStream);
  serialiseStreamDestruct(&readStream->stream);
  Delete(readStream);
}

// serialiseStreamReadPointerRefDestruct(readStream): frees the pointer table; pointers still waiting for their target
// become null.
void serialiseStreamReadPointerRefDestruct(serialiseStreamRead_s* readStream) {
  serialiseStreamReadPointerRefTable_s* table = readStream->table;
  if (table == nullptr) {
    return;
  }
  for (auto& [pointerRef, entry] : table->entries) {
    for (const serialisePointerPatch_s& patch : entry.pointerPatchUpList) {
      patch.assign(patch.slot, nullptr, 0);
    }
  }
  delete table;
  readStream->table = nullptr;
}
DETIP_NATIVE(sub_822802A0, serialiseStreamReadPointerRefDestruct);

// serialiseStreamReadPointerRefRegisterAddressX(stream, pointer, pointerRef, pointerNodeType): the save's number
// pointerRef stands for pointer. The first registration wins; pointers that were waiting for it are patched (with null
// when pointer is null, which leaves the number open, as on the guest).
void serialiseStreamReadPointerRefRegisterAddressX(serialiseStream_s* stream, void* pointer, uint32_t pointerRef, [[maybe_unused]] uint32_t pointerNodeType) {
  serialiseStreamReadPointerRefTableEntry_s* entry = serialiseStreamReadPointerRefLookUp(AsRead(stream), pointerRef);
  if (entry->pointer != nullptr || entry->functionAddress != 0) {
    return;
  }
  entry->pointer = pointer;
  PatchUp(entry);
}
DETIP_NATIVE(sub_82280390, serialiseStreamReadPointerRefRegisterAddressX);

// The number pointerRef stands for a guest function (native only: the guest registers the function's address like any
// other, serialiseFunctionAddress_Serialise).
void serialiseStreamReadPointerRefRegisterFunctionAddress(serialiseStream_s* stream, uint32_t functionAddress, uint32_t pointerRef) {
  serialiseStreamReadPointerRefTableEntry_s* entry = serialiseStreamReadPointerRefLookUp(AsRead(stream), pointerRef);
  if (entry->pointer != nullptr || entry->functionAddress != 0) {
    return;
  }
  entry->functionAddress = functionAddress;
  PatchUp(entry);
}

}  // namespace detip::native::serialise
