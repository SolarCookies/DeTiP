// entity_avatar_pinata_crate_serialise, native: the crate's serialisers (stage 1 entity_avatar_pinata_crate.cpp): a
// stored unit, the storage and the crate itself, on the native serialise stream with the guest's calls, names and
// order.
//
// The stored params block is saved as its bytes ("params", of the size it records). Its words are the stored objects'
// create params as the native unpackers leave them (host order), while a guest save holds them big endian; they get a
// conversion when the create params of the classes a crate stores have native layouts.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_support.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_tags.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/serialise/serialise.h"
#include "game/tags/tags.h"
#include "game/tags/tags_raw.h"
#include "game/tags/tags_save.h"

namespace detip::native::entity {

using namespace crate;
using namespace serialise;

namespace {

// The node types of the crate's structures (as the original passes them).
constexpr uint32_t kNodeStorageUnit = 0xFFFFB3BBu;  // -19525
constexpr uint32_t kNodeAccessory = 0xFFFFB3D5u;    // -19499
constexpr uint32_t kNodeStorage = 0xFFFFB3BAu;      // -19526
constexpr uint32_t kNodeSurprise = 19;

// Native only: the mod tags in a unit's params beside them by key (docs/native_tags.md 3.9), written back as the ids
// the keys have now. A mod's thing also names its own tag as an identity of the crate's section, so without its mod the
// crate waits dormant with all it holds.
void SerialiseParamsTags(serialiseStream_s* stream, entityAvatarPinataCrateStorageUnit_s* unit) {
  tags::RawTags found;
  if (stream->streamType == kStreamWrite) {
    found = CrateParamsTags(unit->params);
    for (const tags::RawTag& tag : found) {
      if (tag.role == tags::RawRole::kOwn) {
        int32_t id = tags::Find(tag.key);
        RWTagLeaveSuccess(stream, &id, "modTag", tags::TagRole::kIdentity);
      }
    }
  }
  tags::RWRawTags(stream, &found);
  if (stream->streamType == kStreamRead) {
    tags::RestoreWords(reinterpret_cast<uint8_t*>(unit->params.get()), unit->params->size, found);
  }
}

}  // namespace

// entityAvatarPinataCrateStorageUnit_Serialise(stream, unit): one stored avatar: target, paramsSize, the params block
// (its size as "&blockSize"; a read stream allocates it), validTarget, timer, mode and disintegrated. Always 1.
int32_t entityAvatarPinataCrateStorageUnit_Serialise(serialiseStream_s* stream, entityAvatarPinataCrateStorageUnit_s* unit) {
  uint32_t blockSize = 0;
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(entityAvatarPinataCrateStorageUnit_s)));
  RWPointer(stream, &unit->target, "target");
  RWInt(stream, &unit->paramsSize, "paramsSize");
  const bool reading = stream->streamType == kStreamRead;
  if (!reading) {
    const obj::objNetSyncCreateParams_s* params = unit->params;
    blockSize = params != nullptr ? params->size : 0u;
  }
  RWInt(stream, &blockSize, "&blockSize");
  const int32_t size = static_cast<int32_t>(blockSize);
  if (size > 0) {
    if (reading) {
      unit->params = static_cast<obj::objNetSyncCreateParams_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(size)));
    }
    serialiseStreamRW_BlockX(stream, unit->params.get(), "params", static_cast<uint32_t>(size));
    SerialiseParamsTags(stream, unit);
  }
  RWBool(stream, &unit->validTarget, "validTarget");
  RWFloat(stream, &unit->timer, "timer");
  RWIntLeaveSuccess(stream, &unit->mode, "mode");
  RWBool(stream, &unit->disintegrated, "disintegrated");
  return 1;
}
DETIP_NATIVE(sub_8232EEC0, entityAvatarPinataCrateStorageUnit_Serialise);

// entityAvatarPinataCrateInst_Serialise(stream, inst): a crate: mode, preferredMode, properties, destroyWhenComplete,
// destroyContentsWhenComplete, cash, readOnlyCashLevel, accessory, storage, sceneId, tag, numWildcards, fromId, from
// (16 characters) and the message buffer (256), both as a loop, and its surprise with its type (a substructure whose
// end is not checked). (The original inlines the message's short writes and the surprise type's int write; they make
// the same nodes as the stream's writers.) Always 1.
int32_t entityAvatarPinataCrateInst_Serialise(serialiseStream_s* stream, avatarInst_s* inst) {
  entityAvatarPinataCrateInst_s* part = CrateOf(inst);
  serialiseStreamSetStructureSizeIfUnset(stream, avatar_support::EntityInstanceSize<entityAvatarPinataCrateInst_s>());
  RWIntLeaveSuccess(stream, &part->mode, "mode");
  RWIntLeaveSuccess(stream, &part->preferredMode, "preferredMode");
  RWInt(stream, &part->properties, "properties");
  RWBool(stream, &part->destroyWhenComplete, "destroyWhenComplete");
  RWBool(stream, &part->destroyContentsWhenComplete, "destroyContentsWhenComplete");
  RWInt(stream, &part->cash, "cash");
  RWInt(stream, &part->readOnlyCashLevel, "readOnlyCashLevel");
  RWStructure(stream, &part->accessory, "accessory", kNodeAccessory, 1u, pinataactor::pinataactorAccessoryTypeInTransit_Serialise);
  RWStructure(stream, &part->storage, "storage", kNodeStorage, 1u, entityAvatarPinataCrateStorage_Serialise);
  RWIntLeaveSuccess(stream, &part->sceneId, "sceneId");
  RWTagLeaveSuccess(stream, &part->tag, "tag");
  RWInt(stream, &part->numWildcards, "numWildcards");
  RWInt64(stream, &part->fromId, "fromId");
  stream->isSerialisingLoop = 1;
  for (uint32_t i = 0; i < kCrateFromLength; ++i) {
    RWShort(stream, reinterpret_cast<uint16_t*>(&part->from[i]), "from");
  }
  stream->isSerialisingLoop = 1;
  for (uint32_t i = 0; i < kCrateMessageLength; ++i) {
    RWShort(stream, reinterpret_cast<uint16_t*>(&part->message[i]), "buffer");
  }
  stream->isSerialisingLoop = 0;
  entityAvatarPinataCrateSurprise_s* surprise = &part->surprise;
  if (serialiseStreamRW_BeginStructureX(stream, surprise, "surprise", kNodeSurprise, 0u) != 0) {
    serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(entityAvatarPinataCrateSurprise_s)));
    RWInt(stream, &surprise->surpriseType, "surpriseType");
    serialiseStreamRW_EndStructureX2(stream);
  } else {
    serialiseStreamRW_Failed(stream, surprise, static_cast<uint32_t>(sizeof(entityAvatarPinataCrateSurprise_s)));
  }
  return 1;
}
DETIP_NATIVE(sub_8232F3A0, entityAvatarPinataCrateInst_Serialise);

// entityAvatarPinataCrateStorage_Serialise(stream, storage): a crate's storage: storedTag, storedTagClass, numOfObj,
// maxObj and its units (a read stream allocates maxObj of them, none for 0), serialised as a loop. Always 1.
int32_t entityAvatarPinataCrateStorage_Serialise(serialiseStream_s* stream, entityAvatarPinataCrateStorage_s* storage) {
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(entityAvatarPinataCrateStorage_s)));
  RWTagLeaveSuccess(stream, &storage->storedTag, "storedTag");
  RWIntLeaveSuccess(stream, &storage->storedTagClass, "storedTagClass");
  RWInt(stream, &storage->numOfObj, "numOfObj");
  RWInt(stream, &storage->maxObj, "maxObj");
  if (stream->streamType == kStreamRead) {
    const uint32_t count = storage->maxObj;
    storage->units = count == 0 ? nullptr : static_cast<entityAvatarPinataCrateStorageUnit_s*>(gl::glMemAllocCleared(count * static_cast<uint32_t>(sizeof(entityAvatarPinataCrateStorageUnit_s))));
  }
  if (storage->units.get() == nullptr) {
    return 1;
  }
  stream->isSerialisingLoop = 1;
  for (int32_t i = 0; i < static_cast<int32_t>(storage->maxObj); ++i) {
    RWStructure(stream, &storage->units[i], "storageUnit", kNodeStorageUnit, 1u, entityAvatarPinataCrateStorageUnit_Serialise);
  }
  stream->isSerialisingLoop = 0;
  return 1;
}
DETIP_NATIVE(sub_8232F150, entityAvatarPinataCrateStorage_Serialise);

}  // namespace detip::native::entity
