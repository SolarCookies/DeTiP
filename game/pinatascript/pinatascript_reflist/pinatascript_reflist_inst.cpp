// pinatascript_reflist_inst, native: a script's reference list: a dsList2_s of entries (a name of up to 31
// characters, the item's size and a copy of the item), kept sorted by name.

#include "game/pinatascript/pinatascript_reflist/pinatascript_reflist_inst.h"

#include <cstdlib>
#include <cstring>

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/game/game_pending.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pinatascript/pinatascript_main.h"
#include "game/serialise/serialise.h"

namespace detip::native::pinatascript {

namespace {

constexpr int32_t kEntriesPerGrowth = 10;
constexpr uint32_t kNameSize = 32;

// The guest's sizes, which the save records.
constexpr uint32_t kGuestEntrySize = 40;
constexpr uint32_t kGuestReflistSize = 24;

constexpr uint32_t kNodeLabel = static_cast<uint32_t>(-23535);
constexpr uint32_t kNodeEntry = static_cast<uint32_t>(-23532);

pinatascriptReflistEntry_s* EntryAt(uint8_t* block) {
  return reinterpret_cast<pinatascriptReflistEntry_s*>(block);
}

// The names of two entries (or of a name and an entry) compared as glStringCompare does (strcmp's order).
int32_t CompareNames(const void* a, const void* b) {
  return std::strcmp(static_cast<const char*>(a), static_cast<const char*>(b));
}

// A member structure between a begin (registering its address) and an end, its own steps in between; a failed begin
// or end fails it, clearing it on a read (stage 1 actor_serialise.h, SerialiseMember).
template <typename Body>
void SerialiseMember(serialise::serialiseStream_s* stream, void* member, const char* name, uint32_t type, uint32_t size, Body body) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, member, name, type, 1u) != 0) {
    body();
    if (serialise::serialiseStreamRW_EndStructureX2(stream) != 0) {
      return;
    }
  }
  serialise::serialiseStreamRW_Failed(stream, member, size);
}

}  // namespace

// pinatascriptReflistInstInit(itemSize): a new reference list for items of itemSize bytes.
pinatascriptReflistInst_s* pinatascriptReflistInstInit(uint32_t itemSize) {
  auto* list = static_cast<pinatascriptReflistInst_s*>(gl::glMemAlloc(sizeof(pinatascriptReflistInst_s)));
  ds::dsList2ConstructX(&list->list, static_cast<int32_t>(sizeof(pinatascriptReflistEntry_s)), kEntriesPerGrowth, 0);
  list->itemSize = itemSize;
  return list;
}
DETIP_NATIVE(sub_8252A1E0, pinatascriptReflistInstInit);

// pinatascriptReflistInstClear(list): every entry's item freed and the entries removed, from the last on (the removal
// is dsList2RemoveBlock inlined).
void pinatascriptReflistInstClear(pinatascriptReflistInst_s* list) {
  ds::dsList2_s& entries = list->list;
  if (entries.top.get() == entries.base.get()) {
    return;
  }
  uint8_t* entry = entries.top.get() - entries.blockSize;
  while (entry != nullptr) {
    gl::glMemFree(EntryAt(entry)->item.get());
    const uint32_t blockSize = entries.blockSize;
    uint8_t* last = entries.top.get() - blockSize;
    if (entry < last) {
      std::memmove(entry, entry + blockSize, static_cast<size_t>(last - entry));
    }
    entries.listSize = static_cast<uint16_t>(entries.listSize - 1);
    entries.top = entries.top.get() - entries.blockSize;
    entry = static_cast<uint8_t*>(ds::dsList2GetLastBlockSafe(&entries));
  }
}
DETIP_NATIVE(sub_8252A238, pinatascriptReflistInstClear);

// pinatascriptReflistInstAddItem(list, name, item): an entry for the name with a copy of the item, then the list
// sorted by name again.
void pinatascriptReflistInstAddItem(pinatascriptReflistInst_s* list, const pinatascriptLabel_s* name, const void* item) {
  pinatascriptReflistEntry_s* entry = EntryAt(static_cast<uint8_t*>(ds::dsList2Insert(&list->list)));
  libcmt::strncpy_s(reinterpret_cast<char*>(entry->name.bytes), kNameSize, reinterpret_cast<const char*>(name->bytes), kNameSize - 1);
  void* copy = gl::glMemAlloc(list->itemSize);
  entry->item = copy;
  if (list->itemSize != 0 && copy != item) {
    std::memcpy(copy, item, list->itemSize);
  }
  entry->itemSize = list->itemSize;
  if (list->list.top.get() > list->list.base.get()) {
    std::qsort(list->list.base.get(), list->list.listSize, list->list.blockSize, meCompareCallback);
  }
}
DETIP_NATIVE(sub_8252A2D8, pinatascriptReflistInstAddItem);

// pinatascriptReflistInstRemoveItemFromTail(list, out): the last entry's item copied to out (unless out is it), freed
// and its entry removed; 0 when the list is empty.
int32_t pinatascriptReflistInstRemoveItemFromTail(pinatascriptReflistInst_s* list, void* out) {
  ds::dsList2_s& entries = list->list;
  if (entries.top.get() == entries.base.get()) {
    return 0;
  }
  uint8_t* last = entries.top.get() - entries.blockSize;
  if (last == nullptr) {
    return 0;
  }
  void* item = EntryAt(last)->item.get();
  if (list->itemSize != 0 && out != item) {
    std::memcpy(out, item, list->itemSize);
  }
  gl::glMemFree(item);
  ds::dsList2RemoveBlock(&entries, last);
  return 1;
}
DETIP_NATIVE(sub_8252A380, pinatascriptReflistInstRemoveItemFromTail);

// pinatascriptReflistInstRemoveEntryByItem(list, item): the first entry whose item equals the given one freed and
// removed; whether there was one. (The original steps by the guest's 40 byte entry; natively by the list's block.)
int32_t pinatascriptReflistInstRemoveEntryByItem(pinatascriptReflistInst_s* list, const void* item) {
  ds::dsList2_s& entries = list->list;
  uint8_t* top = entries.top.get();
  for (uint8_t* entry = entries.base.get(); entry < top; entry += sizeof(pinatascriptReflistEntry_s)) {
    if (gl::glMemCompare8X(item, EntryAt(entry)->item.get(), list->itemSize) == 0) {
      gl::glMemFree(EntryAt(entry)->item.get());
      ds::dsList2RemoveBlock(&entries, entry);
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_8252A430, pinatascriptReflistInstRemoveEntryByItem);

// pinatascriptReflistInstGetItem(list, label): the item of the entry of the name (a binary search), null for none.
void* pinatascriptReflistInstGetItem(pinatascriptReflistInst_s* list, const pinatascriptLabel_s* label) {
  ds::dsList2_s& entries = list->list;
  uint8_t* top = entries.top.get();
  uint8_t* base = entries.base.get();
  if (!(top > base)) {
    return nullptr;
  }
  void* found = ds::dsList2BinarySearch(&entries, base, top - entries.blockSize, meSearchCallback, const_cast<pinatascriptLabel_s*>(label));
  if (found == nullptr) {
    return nullptr;
  }
  return EntryAt(static_cast<uint8_t*>(found))->item.get();
}
DETIP_NATIVE(sub_8252A4A8, pinatascriptReflistInstGetItem);

// meCompareCallback(a, b): the qsort order of two entries by name: -1, 0 or 1.
int32_t meCompareCallback(const void* a, const void* b) {
  const int32_t order = CompareNames(a, b);
  if (order < 0) {
    return -1;
  }
  return order > 0 ? 1 : 0;
}
DETIP_NATIVE(sub_8252A510, meCompareCallback);

// meSearchCallback(entry, name): the binary search's direction: 1 when the entry's name comes after the one sought,
// 2 before it, 0 equal.
int32_t meSearchCallback(void* a, void* b) {
  const int32_t order = CompareNames(a, b);
  if (order > 0) {
    return 1;
  }
  return order < 0 ? 2 : 0;
}
DETIP_NATIVE(sub_8252A558, meSearchCallback);

// reflistEntry_Serialise(stream, entry): the entry's name as a label structure, its item size, and its item as a
// block (made for it on a read).
int32_t reflistEntry_Serialise(serialise::serialiseStream_s* stream, pinatascriptReflistEntry_s* entry) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, kGuestEntrySize);
  SerialiseMember(stream, &entry->name, "refLabel", kNodeLabel, kNameSize, [&] { pinatascriptLabel_Serialise(stream, &entry->name); });
  serialise::RWInt(stream, &entry->itemSize, "itemSize");
  if (stream->streamType == serialise::kStreamRead) {
    entry->item = gl::glMemAlloc(entry->itemSize);
  }
  serialise::serialiseStreamRW_BlockX(stream, entry->item.get(), "item", entry->itemSize);
  return 1;
}
DETIP_NATIVE(sub_8252A6E8, reflistEntry_Serialise);

// pinatascriptReflistInst_Serialise(stream, list): the entries, each a structure, then the item size.
int32_t pinatascriptReflistInst_Serialise(serialise::serialiseStream_s* stream, pinatascriptReflistInst_s* list) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, kGuestReflistSize);
  for (uint8_t* entry = ds::dsList2SerialiseInitX(stream, &list->list, static_cast<int32_t>(sizeof(pinatascriptReflistEntry_s)), "list"); entry != nullptr; entry = ds::dsList2SerialiseLoopX(stream, &list->list, entry)) {
    SerialiseMember(stream, entry, "list", kNodeEntry, static_cast<uint32_t>(sizeof(pinatascriptReflistEntry_s)), [&] { reflistEntry_Serialise(stream, EntryAt(entry)); });
  }
  serialise::RWInt(stream, &list->itemSize, "itemSize");
  return 1;
}
DETIP_NATIVE(sub_8252A5A0, pinatascriptReflistInst_Serialise);

}  // namespace detip::native::pinatascript
