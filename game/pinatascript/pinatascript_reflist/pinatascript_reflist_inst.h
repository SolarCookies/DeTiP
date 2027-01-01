#pragma once

// pinatascript_reflist_inst, native: a script's reference list: entries of a name and a copy of an item, kept sorted
// by name (stage 1 game/pinatascript/pinatascript_reflist/pinatascript_reflist_inst.cpp).

#include <cstdint>

#include "game/pinatascript/pinatascript_types.h"

namespace detip::native::serialise {
struct serialiseStream_s;
}  // namespace detip::native::serialise

namespace detip::native::pinatascript {

pinatascriptReflistInst_s* pinatascriptReflistInstInit(uint32_t itemSize);
void pinatascriptReflistInstClear(pinatascriptReflistInst_s* list);
void pinatascriptReflistInstAddItem(pinatascriptReflistInst_s* list, const pinatascriptLabel_s* name, const void* item);
int32_t pinatascriptReflistInstRemoveItemFromTail(pinatascriptReflistInst_s* list, void* out);
int32_t pinatascriptReflistInstRemoveEntryByItem(pinatascriptReflistInst_s* list, const void* item);
void* pinatascriptReflistInstGetItem(pinatascriptReflistInst_s* list, const pinatascriptLabel_s* label);
int32_t meCompareCallback(const void* a, const void* b);
int32_t meSearchCallback(void* a, void* b);
int32_t reflistEntry_Serialise(serialise::serialiseStream_s* stream, pinatascriptReflistEntry_s* entry);
int32_t pinatascriptReflistInst_Serialise(serialise::serialiseStream_s* stream, pinatascriptReflistInst_s* list);

}  // namespace detip::native::pinatascript
