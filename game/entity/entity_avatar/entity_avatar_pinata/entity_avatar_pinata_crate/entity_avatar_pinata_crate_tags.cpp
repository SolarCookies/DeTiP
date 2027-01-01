// entity_avatar_pinata_crate_tags, native only: the mod tags in the create params a crate's units hold. See
// entity_avatar_pinata_crate_tags.h.

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_tags.h"

#include <cstddef>
#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_biftree/entity_avatar_pinata_biftree_create.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_create.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_egg/entity_avatar_pinata_egg.h"
#include "game/net/net_sync/net_sync_bif_parts.h"
#include "game/pinataactor/pinataactor_accessory_types.h"
#include "game/pinataavatar/pinataavatar_netsync.h"
#include "game/requirements/requirements_types.h"

namespace detip::native::entity {

namespace {

// The classes whose params hold tags of their own (obj_def.cpp's table).
constexpr uint32_t kDefIdPinataActor = 19;
constexpr uint32_t kDefIdEgg = 29;
constexpr uint32_t kDefIdTree = 37;
constexpr uint32_t kDefIdPlant = 38;

using tags::NoteWord;
using tags::RawRole;

void NoteActor(tags::RawTags* found, const uint8_t* bytes) {
  using Params = pinataactor::pinataactorDOV2CreateParams_s;
  const auto* params = reinterpret_cast<const Params*>(bytes);
  NoteWord(found, bytes, offsetof(Params, spawnTag), RawRole::kOwn);
  NoteWord(found, bytes, offsetof(Params, tag), RawRole::kOwn);
  for (uint32_t i = 0; i < pinataactor::kCreateAccessorySlots; ++i) {
    NoteWord(found, bytes, static_cast<uint32_t>(offsetof(Params, accessoryTags) + i * sizeof(int32_t)), RawRole::kAccessory);
  }
  NoteWord(found, bytes, offsetof(Params, transmutedFrom), RawRole::kReference);
  for (uint32_t i = 0; i < params->memoryCount && (i + 1) * sizeof(requirements::requirementsMemory_s) <= sizeof(params->memories); ++i) {
    NoteWord(found, bytes, static_cast<uint32_t>(offsetof(Params, memories) + i * sizeof(requirements::requirementsMemory_s) + offsetof(requirements::requirementsMemory_s, tag)), RawRole::kReference);
  }
}

void NoteAvatar(tags::RawTags* found, const uint8_t* bytes) {
  using Params = pinataavatar::pinataavatarDOV2NetSyncCreateParams_s;
  NoteWord(found, bytes, offsetof(Params, tag), RawRole::kOwn);
  NoteWord(found, bytes, static_cast<uint32_t>(offsetof(Params, juice) + offsetof(pinatajuice::pinatajuiceDOV2NetSyncCreateData_s, tagBeforeTransmute)), RawRole::kReference);
}

}  // namespace

tags::RawTags CrateParamsTags(const obj::objNetSyncCreateParams_s* params) {
  tags::RawTags found;
  if (!tags::AnyModTags() || params == nullptr || params->versionNumber != obj::kNetSyncVersion2) {
    return found;
  }
  const uint8_t* const bytes = reinterpret_cast<const uint8_t*>(params);
  if (params->defId == kDefIdPinataActor) {
    NoteActor(&found, bytes);
    return found;
  }
  if (params->size < sizeof(pinataavatar::pinataavatarDOV2NetSyncCreateParams_s)) {
    return found;
  }
  NoteAvatar(&found, bytes);
  if (params->defId == kDefIdEgg) {
    NoteWord(&found, bytes, entityAvatarPinataEggDOV2BabyTagOffset(), RawRole::kOwn);
  } else if (params->defId == kDefIdPlant) {
    net::netSyncDOV2BifNoteTags(bytes, offsetof(plant::plantDOV2CreateParams_s, bif), &found);
  } else if (params->defId == kDefIdTree) {
    net::netSyncDOV2BifNoteTags(bytes, offsetof(entityAvatarPinataBifTreeDOV2CreateParams_s, bif), &found);
  }
  return found;
}

}  // namespace detip::native::entity
