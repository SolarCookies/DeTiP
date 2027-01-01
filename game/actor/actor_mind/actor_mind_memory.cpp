// actor_mind_memory, native: what a mind remembers (of pinatas among others): its save.

#include "game/actor/actor_mind.h"
#include "game/ds/ds_serialise.h"
#include "game/ml/ml_serialise.h"
#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::actor {

namespace {

constexpr uint32_t kNodeListNode = 1003;  // dsLinkedListNode_s
constexpr uint32_t kNodeVec = 1014;       // mlVec
constexpr uint32_t kNodeMemory = 14308;   // actorMindMemory_s

}  // namespace

// actorMindMemory_Serialise(stream, memory): a mind's memory (32 bytes on the guest): link, id, reacted, time,
// lifeTime, reactionTime, totalTime, timeSinceRefresh.
int32_t actorMindMemory_Serialise(serialise::serialiseStream_s* stream, actorMindMemory_s* memory) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(actorMindMemory_s)));
  RWStructure(stream, &memory->link, "link", kNodeListNode, 1, ds::dsLinkedListNode_Serialise);
  RWShortLeaveSuccess(stream, &memory->id, "id");
  RWByte(stream, &memory->reacted, "reacted");
  RWFloat(stream, &memory->time, "time");
  RWFloat(stream, &memory->lifeTime, "lifeTime");
  RWFloat(stream, &memory->reactionTime, "reactionTime");
  RWFloat(stream, &memory->totalTime, "totalTime");
  RWFloat(stream, &memory->timeSinceRefresh, "timeSinceRefresh");
  return 1;
}
DETIP_NATIVE(sub_821BBEE0, actorMindMemory_Serialise);

// actorMindMemory_PinataMemory_Serialise(stream, memory): a memory of a pinata (60 bytes on the guest): _memory,
// pinataMemoryId, type, position, extra, avatar.
int32_t actorMindMemory_PinataMemory_Serialise(serialise::serialiseStream_s* stream, actorMindPinataMemory_s* memory) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(actorMindPinataMemory_s)));
  RWStructure(stream, &memory->_memory, "_memory", kNodeMemory, 1, actorMindMemory_Serialise);
  RWInt(stream, &memory->pinataMemoryId, "pinataMemoryId");
  RWByte(stream, &memory->type, "type");
  RWStructure(stream, &memory->position, "position", kNodeVec, 1, ml::mlVec_Serialise);
  RWInt(stream, &memory->extra, "extra");
  RWPointer(stream, &memory->avatar, "avatar");
  return 1;
}
DETIP_NATIVE(sub_821BC1B0, actorMindMemory_PinataMemory_Serialise);

}  // namespace detip::native::actor
