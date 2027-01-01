// avatar_hit, native: the surfaces an avatar can be hit on: its model's triangle hit units and volumes.

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pending.h"
#include "game/avatar/avatar_support.h"
#include "game/db/db.h"
#include "game/db/db_types.h"
#include "game/serialise/serialise.h"

namespace detip::native::avatar {

namespace {

// A triangle hit unit's id, and the types below which a unit is one.
constexpr uint32_t kTriHitId = 4661;
constexpr uint32_t kTriHitTypes = 3;

// The model's hit units, just past their count and position array.
const db::dbTriHitUnit_s* FirstHitUnit(const db::dbTriHit_s* hits) {
  return reinterpret_cast<const db::dbTriHitUnit_s*>(reinterpret_cast<const uint8_t*>(hits) + sizeof(db::dbTriHit_s));
}

const db::dbTriHitUnit_s* NextHitUnit(const db::dbTriHitUnit_s* unit) {
  return reinterpret_cast<const db::dbTriHitUnit_s*>(reinterpret_cast<const uint8_t*>(unit) + unit->size);
}

// The surfaces of the model's volume records: up to the count, or to a record of size 0.
uint32_t VolumeSurfaces(const db::dbModelVolumeList_s* volumes) {
  const int32_t count = static_cast<int32_t>(volumes->count);
  const avatarVolumeUnit_s* volume = reinterpret_cast<const avatarVolumeUnit_s*>(db::dbModelVolumeListGetFirst(volumes));
  uint32_t surfaces = 0;
  for (int32_t seen = 0; seen < count && volume != nullptr; ++seen) {
    const uint32_t step = volume->size;
    surfaces |= volume->surfaceMask;
    volume = step != 0 ? reinterpret_cast<const avatarVolumeUnit_s*>(reinterpret_cast<const uint8_t*>(volume) + step) : nullptr;
  }
  return surfaces;
}

}  // namespace

// avatarHitGetTriHits(inst): the model's hit units when one of them is a triangle hit unit, else null.
const db::dbTriHit_s* avatarHitGetTriHits(avatarInst_s* inst) {
  const db::dbModel_s* model = inst->_model.model;
  if (model == nullptr) {
    return nullptr;
  }
  const db::dbTriHit_s* hits = db::dbModelGetTriHits(model);
  if (hits == nullptr) {
    return nullptr;
  }
  const int32_t count = static_cast<int32_t>(hits->numUnits);
  const db::dbTriHitUnit_s* unit = FirstHitUnit(hits);
  for (int32_t i = 0; i < count; ++i) {
    if (unit->id == kTriHitId && unit->type < kTriHitTypes) {
      return hits;
    }
    unit = NextHitUnit(unit);
  }
  return nullptr;
}
DETIP_NATIVE(sub_821E4EA0, avatarHitGetTriHits);

// avatarHit_meInitialiseHits(inst): the hit mask gains every surface of the hit units (when one is a triangle hit unit)
// and of the volumes.
void avatarHit_meInitialiseHits(avatarInst_s* inst) {
  const db::dbTriHit_s* hits = avatarHitGetTriHits(inst);
  const db::dbModel_s* model = inst->_model.model;
  const db::dbModelVolumeList_s* volumes = model != nullptr ? db::dbModelGetVolumeList(model) : nullptr;
  if (hits != nullptr) {
    int32_t count = static_cast<int32_t>(hits->numUnits);
    const db::dbTriHitUnit_s* unit = FirstHitUnit(hits);
    uint32_t surfaces = 0;
    for (; count > 0; --count) {
      surfaces |= unit->surfaceMask;
      unit = NextHitUnit(unit);
    }
    inst->_hit.hitMask |= surfaces;
  }
  if (volumes != nullptr) {
    inst->_hit.hitMask |= VolumeSurfaces(volumes);
  }
}
DETIP_NATIVE(sub_821E4F08, avatarHit_meInitialiseHits);

// avatarHit_Serialise(stream, hit): avatarHit_s: the two masks, their results not kept. Always 1.
int32_t avatarHit_Serialise(serialiseStream_s* stream, avatarHit_s* hit) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(avatarHit_s)));
  serialise::RWIntLeaveSuccess(stream, &hit->hitMask, "hitMask");
  serialise::RWIntLeaveSuccess(stream, &hit->backupHitMask, "backupHitMask");
  return 1;
}
DETIP_NATIVE(sub_821E4FE8, avatarHit_Serialise);

}  // namespace detip::native::avatar
