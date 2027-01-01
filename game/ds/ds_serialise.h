#pragma once

// ds_serialise, native: the data structures' _Serialise functions. They live apart from the containers (ds_list.h and
// the rest), since the serialise module is built on the containers.
//
// The list serialisers walk a list's blocks for a module's _Serialise. A dsList is saved as its header (an
// unregistered local structure), then a push holding one "ListItem" structure per block; a dsList2 as its header, then
// its blocks without a push:
//
//   for (uint8_t* block = dsListSerialiseInitX(stream, &owner->list, sizeof(item_s), "items", 0); block != nullptr; block = dsListSerialiseLoopX(stream, owner->list, block)) {
//     item_Serialise(stream, reinterpret_cast<item_s*>(block));
//   }

#include <cstdint>

#include "game/ds/ds_list2.h"
#include "game/ds/ds_types.h"

namespace detip::native::serialise {
struct serialiseStream_s;
}  // namespace detip::native::serialise

namespace detip::native::ds {

// The handles a load has read (the guest's at 0x83D28DC8): where each handle field is, so the end of the load can give
// every handle its reference. The list's blocks are the fields' host addresses (Ptr<dsHandleUnit_s>*), made on first
// use; meLoadBegin and meLoadEnd let it go.
struct dsHandleReadHandles_s {
  int32_t initialised;
  dsList2_s handles;
};

dsHandleReadHandles_s& dsHandleReadHandles();

uint8_t* dsListSerialiseInitX(serialise::serialiseStream_s* stream, Ptr<dsList_s>* listPtr, int32_t blockSize, const char* name, int32_t noWarning);
uint8_t* dsListSerialiseLoopX(serialise::serialiseStream_s* stream, const dsList_s* list, uint8_t* lastItem);
uint8_t* dsList2SerialiseInitX(serialise::serialiseStream_s* stream, dsList2_s* list, int32_t blockSize, const char* name);
uint8_t* dsList2SerialiseLoopX(serialise::serialiseStream_s* stream, const dsList2_s* list, uint8_t* lastItem);
int32_t dsBitArraySerialise(serialise::serialiseStream_s* stream, Ptr<dsBitArray_s>* bitArrayPtr, const char* name);
int32_t dsHandleUnit_Serialise(serialise::serialiseStream_s* stream, dsHandleUnit_s* unit);
void dsHandleRefSerialise(serialise::serialiseStream_s* stream, Ptr<dsHandleUnit_s>* handlePtr);
int32_t dsLinkedListNode_Serialise(serialise::serialiseStream_s* stream, dsLinkedListNode_s* node);
int32_t dsLinkedList2Sentinel_Serialise(serialise::serialiseStream_s* stream, dsLinkedList2Sentinel_s* sentinel);
int32_t dsLinkedQueueSentinel_Serialise(serialise::serialiseStream_s* stream, dsLinkedQueueSentinel_s* sentinel);
int32_t dsLinkedQueueNode_Serialise(serialise::serialiseStream_s* stream, dsLinkedQueueNode_s* node);
int32_t dsTreeNode_Serialise(serialise::serialiseStream_s* stream, dsTreeNode_s* node);
int32_t dsStringArrayUnit_Serialise(serialise::serialiseStream_s* stream, dsStringArrayUnit_s* unit);

}  // namespace detip::native::ds
