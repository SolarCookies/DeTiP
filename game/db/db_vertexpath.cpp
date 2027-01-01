// db_vertexpath, native: vertex paths, the node graphs of a model that characters walk along.

#include "game/db/db.h"

#include "core/native.h"
#include "game/serialise/serialise.h"

namespace detip::native::db {

namespace {

using serialise::serialiseStream_s;

constexpr const char* kNameType = "type";                                          // 0x8210CDC4
constexpr const char* kNamePathType = "pathType";                                  // 0x821183A8
constexpr const char* kNameTier = "tier";                                          // 0x821183B4
constexpr const char* kNamePathId = "pathId";                                      // 0x821183BC
constexpr const char* kNameEventId = "eventId";                                    // 0x821183C4
constexpr const char* kNameX = "x";                                                // 0x821183CC
constexpr const char* kNameY = "y";                                                // 0x821183D0
constexpr const char* kNameZ = "z";                                                // 0x821183D4
constexpr const char* kNameDistanceToDest = "distanceToDest";                      // 0x821183D8
constexpr const char* kNameConnectedNodePtrListSize = "connectedNodePtrListSize";  // 0x821183E8
constexpr const char* kNameTierTransitionNodePtr = "tierTransitionNodePtr";        // 0x82118404

// An enum field as an int: read or written, the stream success left as it was.
void SerialiseEnum(serialiseStream_s* stream, uint32_t* field, const char* name) {
  if (stream->streamType == serialise::kStreamRead) {
    serialise::serialiseStreamReadIntX(stream, field, name);
  } else if (stream->streamType == serialise::kStreamWrite) {
    serialise::serialiseStreamWriteIntX(stream, *field, name);
  }
}

void SerialiseVec(serialiseStream_s* stream, mlVec* vec) {
  serialise::RWFloat(stream, &vec->x, kNameX);
  serialise::RWFloat(stream, &vec->y, kNameY);
  serialise::RWFloat(stream, &vec->z, kNameZ);
}

}  // namespace

// dbVertexPathNode_Serialise(stream, node): the types (as ints, without touching the stream success), the ids, the
// position and normal, the distances as a loop and the links. Returns 1.
int32_t dbVertexPathNode_Serialise(serialiseStream_s* stream, dbVertexPathNode_s* node) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(dbVertexPathNode_s));
  SerialiseEnum(stream, &node->type, kNameType);
  SerialiseEnum(stream, &node->pathType, kNamePathType);
  serialise::RWShort(stream, &node->tier, kNameTier);
  serialise::RWShort(stream, &node->pathId, kNamePathId);
  serialise::RWShort(stream, &node->eventId, kNameEventId);
  SerialiseVec(stream, &node->pos);
  SerialiseVec(stream, &node->normal);
  serialise::serialiseStreamSetIsSerialisingLoop(stream, 1);
  for (uint16_t& distance : node->distanceToDest) {
    serialise::RWShort(stream, &distance, kNameDistanceToDest);
  }
  serialise::serialiseStreamSetIsSerialisingLoop(stream, 0);
  serialise::RWInt(stream, &node->connectedNodePtrListSize, kNameConnectedNodePtrListSize);
  serialise::RWPointer(stream, &node->tierTransitionNodePtr, kNameTierTransitionNodePtr);
  return 1;
}
DETIP_NATIVE(sub_821FF258, dbVertexPathNode_Serialise);

}  // namespace detip::native::db
