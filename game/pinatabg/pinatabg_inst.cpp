// pinatabg_inst, native: a pinata background object (a garden's diggable ground and similar scenery avatars): its
// construct, destruct, tick and serialiser, and whether its hits keep the A star off it.

#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/diggablesurface/diggablesurface_rest.h"
#include "game/garden/garden_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pinatabg/pinatabg.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_pinata_target.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_avatar.h"

namespace detip::native::pinatabg {

namespace {

constexpr uint32_t kDrawFlagPinataBg = 0x1;      // set on the avatar's draw flags by the construct
constexpr uint32_t kHitAStarSafety = 0x8000;     // a tri hit unit surface that keeps the A star off it
constexpr uint32_t kStatsNameSize = 288;

// Node types of the serialised members.
constexpr uint32_t kTypeJuice = static_cast<uint32_t>(-28532);
constexpr uint32_t kTypeSurfaceParams = static_cast<uint32_t>(-19527);
constexpr uint32_t kTypeSurface = static_cast<uint32_t>(-19530);

}  // namespace

// _pinatabgInstConstruct(inst, params, fromStream): the stats bundles of the params' tag loaded, the juice
// constructed, the diggable surface's setup kept and the avatar's draw flag 0x1 set. Always 1.
int32_t _pinatabgInstConstruct(avatar::avatarInst_s* inst, const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  pinatabgInst_s* part = PinataBgOf(inst);
  const pinatabgParams_s* own = PinataBgParamsOf(params);
  char statsName[kStatsNameSize];
  uint8_t statsAid[obj::kAidSize];
  stats::statsCommonGetStatsAidFromTag(own->juice.tag, statsName);
  asset::statsCommonGetStatsAidFromTag(statsName, statsAid);
  asset::assetDbPackageManagerInitLoadUnit(&part->loadUnit.unit);
  asset::assetDbPackageManagerLoadBundlesX(statsAid, &part->loadUnit.unit, 1, 0);
  inst->_teamData = &part->juice;
  pinatajuice::pinatajuiceInstConstruct(&part->juice, params->scene, &own->juice, inst, 0);
  part->surfaceParams = own->surfaceParams;
  inst->_draw.flags |= kDrawFlagPinataBg;
  return 1;
}
DETIP_NATIVE(sub_825167F8, _pinatabgInstConstruct);

// _pinatabgInstDestruct(inst): its drink sources removed, its diggable surface destroyed and freed, and its bundles
// freed.
void _pinatabgInstDestruct(avatar::avatarInst_s* inst) {
  pinatabgInst_s* part = PinataBgOf(inst);
  support::supportPinataAvatarDrinkRemoveDrinkSources(inst);
  if (part->surface != nullptr) {
    diggablesurface::diggablesurfaceInstDestructor(part->surface);
    gl::glMemFree(part->surface);
    part->surface = nullptr;
  }
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&part->loadUnit.unit);
}
DETIP_NATIVE(sub_825168B0, _pinatabgInstDestruct);

// _pinatabgInstTick(inst): its diggable surface updated, then its animation and model ticked.
void _pinatabgInstTick(avatar::avatarInst_s* inst) {
  diggablesurface::diggablesurfaceInst_s* surface = PinataBgOf(inst)->surface;
  if (surface != nullptr) {
    diggablesurface::diggableSurfaceUpdate(surface);
  }
  avatar::avatarAnimUpdateAnimation(inst);
  avatar::avatarAnimBuildAnimation(inst);
  avatar::avatarModelTick(inst);
}
DETIP_NATIVE(sub_82516908, _pinatabgInstTick);

// pinatabgHasAStarSafetyHits(background): the A star safety bit (0x8000) when any of the background's tri hit units
// has it.
uint32_t pinatabgHasAStarSafetyHits(avatar::avatarInst_s* background) {
  const db::dbTriHit_s* hits = avatar::avatarHitGetTriHits(background);
  if (hits == nullptr) {
    return 0;
  }
  const uint8_t* unit = reinterpret_cast<const uint8_t*>(hits) + sizeof(db::dbTriHit_s);
  uint32_t flags = 0;
  for (int32_t count = hits->numUnits; count > 0; --count) {
    const auto* head = reinterpret_cast<const db::dbTriHitUnit_s*>(unit);
    flags |= head->surfaceMask;
    unit += head->size;
  }
  return flags & kHitAStarSafety;
}
DETIP_NATIVE(sub_82516958, pinatabgHasAStarSafetyHits);

// pinatabgInst_Serialise(stream, inst): the juice, the diggable surface's setup and, read back, a new diggable surface
// made from it when the garden has one, its state (and its fin buffers built when read), and the target group. Always
// 1.
int32_t pinatabgInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* inst) {
  pinatabgInst_s* part = PinataBgOf(inst);
  app::appScene_s* scene = inst->scene;
  obj::objSizeInfo_s sizes{};
  pinatabg_meGetSize(&sizes);
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizes.instance);
  garden::gardenMain_s* garden = scene->game->garden;
  serialise::RWStructure(stream, &part->juice, "juice", kTypeJuice, 1, pinatajuice::pinatajuiceInst_Serialise);
  serialise::RWStructure(stream, &part->surfaceParams, "diggablesurfaceParams", kTypeSurfaceParams, 1, diggablesurface::diggableSurfaceParamsSerialise);
  const bool reading = stream->streamType == serialise::kStreamRead;
  if (reading && garden != nullptr && garden->haveDiggableSurface != 0) {
    const float step = static_cast<float>(garden->gardenMaxWidth);
    if (step > 0.0f) {
      part->surface = static_cast<diggablesurface::diggablesurfaceInst_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(diggablesurface::diggablesurfaceInst_s))));
      diggablesurface::diggableSurfaceInstInit(part->surface, &part->surfaceParams, garden);
    }
  }
  bool built = true;
  if (serialise::serialiseStreamRW_BeginStructureX(stream, part->surface.get(), "diggableSurface", kTypeSurface, 1) != 0) {
    diggablesurface::diggableSurfaceStateSerialise(stream, part->surface);
    serialise::serialiseStreamRW_EndStructureX2(stream);
  } else if (reading) {
    part->surface = nullptr;
  } else {
    built = false;
  }
  // Retail quirk: a read that found no surface builds the fins of a null surface; natively that is skipped.
  if (built && reading && part->surface != nullptr) {
    diggablesurface::diggableSurfaceBuildFinBuffers(part->surface);
    part->surface->fieldsDirty = 1;
  }
  scene::scenePinataTargetGroupSerialiseX(stream, &part->targetGroup, scene, "targetGroup");
  return 1;
}
DETIP_NATIVE(sub_825169C8, pinatabgInst_Serialise);

}  // namespace detip::native::pinatabg
