#pragma once

// entity_avatar_pinata_egg_support, native: what the egg's files share: its juice and stats, the session tests, the
// food source switched on and off, the explode parts an egg leaves, and the live message steps (the house block's, in
// entity::houseblock). The helpers live in entity::egg so they cannot collide with the other entity folders' helpers.

#include <cstdint>

#include "core/native_alloc.h"
#include "game/avatar/avatar.h"
#include "game/db/db_types.h"
#include "game/entity/entity_avatar/entity_avatar_fx/entity_avatar_fx_explodeparts.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_egg/entity_avatar_pinata_egg.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_egg/entity_avatar_pinata_egg_pending.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_houseblock/entity_avatar_pinata_houseblock_support.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "game/scene/scene_types.h"
#include "game/scenegraph/scenegraph_types.h"

namespace detip::native::entity::egg {

using avatar::avatarInst_s;
using houseblock::IsClient;
using houseblock::IsHosting;
using houseblock::Juice;
using houseblock::kGameIdBits;
using houseblock::SendMsg;

using Egg = entityAvatarPinataEggInst_s;
using Stats = stats::statsAvatarEgg_s;

// The app scene state of the garden.
inline constexpr int32_t kAppSceneGarden = 1;

// The mode set without telling the others, or telling them (on the host).
inline void SetMode(avatarInst_s* egg, int32_t mode, uint32_t send) {
  entityAvatarPinataEggSetMode(egg, static_cast<uint32_t>(mode), send);
}

// A food source taken out of the scene's partition and switched off (its enabled flag cleared), or put back in and
// switched on.
inline void DisableFoodSource(scene::scenePinataFoodSource_s* source) {
  source->flags &= ~scene::kFoodSourceEnabled;
  scene::scenePartitionInst_s* entry = &source->partition;
  scene::_scenePartitionCubeRemoveOccupancy(&source->manager->scene->partition, entry, &entry->occupiedMin, &entry->occupiedMax);
}

inline void EnableFoodSource(scene::scenePinataFoodSource_s* source) {
  source->flags |= scene::kFoodSourceEnabled;
  scene::_scenePartitionCubeUpdateOccupancy(&source->manager->scene->partition, &source->partition);
}

// Whether a food source is switched on (its enabled bit).
inline uint32_t FoodSourceEnabled(const scene::scenePinataFoodSource_s* source) {
  return (source->flags >> 21) & 1u;
}

// The explode parts the egg leaves, when its model has parts to explode into (its scene graph's extended joints, +92
// of the scene graph its data holds at +48): thrown out at 0.7 with spread 1, gravity 0.2 and spin 0.3, at the egg's
// model scale.
inline void MakeExplodeParts(avatarInst_s* egg) {
  const db::dbModel_s* model = egg->_model.model;
  if (model == nullptr) {
    return;
  }
  const scenegraph::dbScenegraph_s* graph = model->runtime->scenegraph;
  if (graph == nullptr || graph->numExtendedJoints == 0) {
    return;
  }
  void* room = AllocateCleared(entityAvatarFxExplodePartsParamsSize());
  auto* params = static_cast<entityAvatarFxExplodePartsParams_s*>(room);
  entityAvatarFxExplodePartsParamsInit(params, egg);
  ExplodePartsSetBurst(params, egg->_model.scale.z);
  obj::objFactoryNewInstX(static_cast<obj::objParams_s*>(room));
  Free(room);
}

// The net sync steps the create messages repeat. The pinata packs' bool pack (+80) and the pack the version 2 create
// sends the baby tag through (+272).
inline constexpr uint32_t kPackBool = 80;
inline constexpr uint32_t kPackBabyTag = 272;

inline uint32_t PackBits(const platform::online::netPackInst_s* pack) {
  return platform::online::netPackInstGetSizeInBits(pack);
}

// A pack's first `count` entries written from, or read into, `fields` at *offset, the offset moved past the pack.
template <typename Field, uint32_t count>
inline void PackFields(const platform::online::netPackInst_s* pack, uint8_t* buffer, Field* const (&fields)[count], uint32_t* offset) {
  for (uint32_t index = 0; index < count; ++index) {
    platform::online::netPackInstCompressTo(pack, buffer, fields[index], index, *offset);
  }
  *offset += PackBits(pack);
}

template <typename Field, uint32_t count>
inline void UnpackFields(const platform::online::netPackInst_s* pack, const uint8_t* buffer, Field* const (&fields)[count], uint32_t* offset) {
  for (uint32_t index = 0; index < count; ++index) {
    platform::online::netPackInstCompressFrom(pack, buffer, fields[index], index, *offset);
  }
  *offset += PackBits(pack);
}

// A flag sent through the bool pack at *offset, the offset moved past its first entry; read back, the offset moved past
// the bits read.
inline void PackFlag(uint8_t* buffer, uint32_t* local, uint32_t value, uint32_t* offset) {
  platform::online::netPackInst_s* pack = platform::online::netPackPinataGetPack(kPackBool);
  *local = value;
  platform::online::netPackInstCompressTo(pack, buffer, local, 0u, *offset);
  *offset += platform::online::netPackInstGetFirstEntryBits(pack);
}

inline void UnpackFlag(const uint8_t* buffer, uint32_t* result, uint32_t* offset) {
  *offset += net::netPackPinataCompressBoolFrom(buffer, result, *offset);
}

// An avatar's game id (21 bits) written at *offset, the offset moved past it; read back. A missing avatar sends an empty
// id (the original reads the guest's address 20).
inline void PackAvatarId(uint8_t* buffer, avatarInst_s* avatar, uint32_t* offset) {
  static const obj::gameIdComplete_s kNoId{};
  net::netPackCommonAvatarTo(buffer, avatar != nullptr ? &avatar->objectInstance._id.complete : &kNoId, *offset, 1u);
  *offset += kGameIdBits;
}

inline void UnpackAvatarId(const uint8_t* buffer, obj::gameIdComplete_s* id, uint32_t* offset) {
  net::netPackCommonAvatarFrom(buffer, id, *offset, 1u);
  *offset += kGameIdBits;
}

// The inlined copy of a game id: its three halves.
inline void CopyGameId(obj::gameIdComplete_s* dst, const obj::gameIdComplete_s* src) {
  *dst = *src;
}

// The food source a created egg had: made in the scene, and switched off unless it was on.
inline void RestoreFoodSource(avatarInst_s* egg, app::appScene_s* scene, uint32_t on) {
  entityAvatarPinataEggCreateFoodSource(egg, scene);
  if (on == 0) {
    DisableFoodSource(EggOf(egg)->foodSource);
  }
}

}  // namespace detip::native::entity::egg
