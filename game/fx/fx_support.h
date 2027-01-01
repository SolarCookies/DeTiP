#pragma once

// fx, native: what the native effects and particle code share: the constants they load, the global random number as
// they inline it, the asset and GPU resource release, the conversions the original makes, and the garden's diggable
// ground.

#include <cstdint>

#include "game/asset/asset.h"
#include "game/fx/fx.h"
#include "game/fx/fx_pending.h"
#include "game/fx/fx_types.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj_types.h"
#include "ml/ml_fpu.h"
#include "core/native_alloc.h"

namespace detip::native::fx {

namespace fpu = ml::fpu;

using asset::assetManCloseData;

// An asset the effect holds closed, when it holds one.
inline void CloseAsset(const void* data) {
  if (data != nullptr) {
    assetManCloseData(data);
  }
}

// A GPU resource the effect holds released, when it holds one.
template <typename Resource>
void ReleaseResource(Resource* resource) {
  if (resource != nullptr) {
    gpu::D3DResource_Release(resource);
  }
}

// The asset unit holding data kept once more: the reference count in the upper 15 bits of its flags.
inline void KeepAsset(const void* data) {
  uint16_t* flags = asset::assetManUnitGetFlags(asset::meFindUnitByData(data));
  const uint16_t old = *flags;
  *flags = static_cast<uint16_t>((((old & 0xFFFEu) + 2u) & 0xFFFEu) | (old & 1u));
}

using ml::NextRandomSeed;
using ml::RandomUnit;

// An integer as a float the way the original turns it: through a double.
inline float IntToFloat(int64_t value) {
  return static_cast<float>(static_cast<double>(value));
}

// A float's low byte toward zero (fctidz), as the original stores an alpha byte.
inline uint8_t LowByteTowardZero(float value) {
  return static_cast<uint8_t>(fpu::ConvertToInt64TowardZero(static_cast<double>(value)));
}

// The object class of a background holding the garden's ground (objDefId pinatabg).
inline constexpr int32_t kDefIdPinataBg = 23;

// The garden's diggable ground: the scene's garden, its scene's first background, a pinatabg holding the surface.
// Null when there is none. Natively a scene without a garden has none; the original reads guest address 0 onwards.
inline diggablesurface::diggablesurfaceInst_s* GardenSurface(const app::appScene_s* scene) {
  const garden::gardenMain_s* garden = app::appSceneGetGarden(scene);
  if (garden == nullptr) {
    return nullptr;
  }
  avatar::avatarInst_s* background = app::appSceneGetFirstBackground(garden::gardenMainGetScene(garden));
  if (background == nullptr || avatar::avatarInstGetDefId(background) != kDefIdPinataBg) {
    return nullptr;
  }
  return avatar::avatarInstGetDiggableSurface(background);
}

}  // namespace detip::native::fx
