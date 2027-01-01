#pragma once

// pinatabg, native (stage 2): the pinata background class (stage 1 game/pinatabg): a background (game/background)
// with a juice, the diggable surface's setup and the surface itself, its target group and its stats bundles.

#include <cstddef>
#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/background/background.h"
#include "game/diggablesurface/diggablesurface_types.h"
#include "game/entity/entity_load_unit_types.h"
#include "game/obj/obj_types.h"
#include "game/pinatajuice/pinatajuice_types.h"

namespace detip::native::hit {

struct HitResult_s;

}  // namespace detip::native::hit

namespace detip::native::scene {

struct sceneObjDrawParams_s;

}  // namespace detip::native::scene

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::pinatabg {

// pinatabgInst_s: the pinata background's own part, after the background's (guest +0x970 to +0x1060).
struct pinatabgInst_s {
  pinatajuice::pinatajuiceInst_s juice;                        // +0x970 the avatar's team data
  diggablesurface::diggableSurfaceParams_s surfaceParams;      // +0xCB8 copied from the parameters
  Ptr<diggablesurface::diggablesurfaceInst_s> surface;         // +0xE80 made at scene insertion or load
  Ptr<ds::dsHandleUnit_s> targetGroup;                         // +0xE84
  entity::entityLoadUnit_u loadUnit;                           // +0xE88 the stats' bundles
};

// The characters of an asset filter in the pinata background's parameters.
inline constexpr uint32_t kPinataBgFilterSize = 128;

// pinatabgParams_s: the pinata background's own parameters, after the background's (guest +0x1D0 to +0x7B8).
struct pinatabgParams_s {
  diggablesurface::diggableSurfaceParams_s surfaceParams;  // +0x1D0
  pinatajuice::pinatajuiceCreateParams_s juice;            // +0x398 its tag first
  // The asset filters (names with a closing "*", the beta PDB's names), which no native reader reads yet.
  char reqFilter[kPinataBgFilterSize];                     // +0x3B8
  char iconFilter[kPinataBgFilterSize];                    // +0x438
  char modelFilter[kPinataBgFilterSize];                   // +0x4B8
  char actionFilter[kPinataBgFilterSize];                  // +0x538
  char actorTimelineFilter[kPinataBgFilterSize];           // +0x5B8
  char fxEmitterFilter[kPinataBgFilterSize];               // +0x638
  char fxParticleFilter[kPinataBgFilterSize];              // +0x6B8
  char fxTextureFactory[kPinataBgFilterSize];              // +0x738
};

// The pinata background's function table (0x83EE0200 on the guest): the background's.
using pinatabgFunc_s = background::backgroundFunc_s;

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(pinatabgInst_s) == 4192 - 2416 && offsetof(pinatabgInst_s, surface) == 3712 - 2416 && offsetof(pinatabgInst_s, loadUnit) == 3720 - 2416);
static_assert(sizeof(pinatabgParams_s) == 1976 - 464 && offsetof(pinatabgParams_s, juice) == 920 - 464);
#endif

// The pinata background's part of an avatar and of its parameters.
pinatabgInst_s* PinataBgOf(avatar::avatarInst_s* avatar);
const pinatabgParams_s* PinataBgParamsOf(const obj::objParams_s* params);

// pinatabg_class.cpp
void pinatabg_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* pinatabgClassFuncGet();
void pinatabgClassFuncGetInstall();  // native only: objDefSetClassFuncGet(23, pinatabgClassFuncGet)
int32_t pinatabg_meDrawInst(avatar::avatarInst_s* avatar, const scene::sceneObjDrawParams_s* params);
uint32_t pinatabgClassHitTestMovingPoint(avatar::avatarInst_s* background, const ml::mlVec* from, ml::mlVec* to, uint32_t mask, uint32_t ignoreMask, hit::HitResult_s* result);
uint32_t pinatabgClassHitTestMovingSphere(avatar::avatarInst_s* background, const ml::mlVec* from, ml::mlVec* to, float radius, uint32_t mask, uint32_t ignoreMask, hit::HitResult_s* result);

// pinatabg_inst.cpp
int32_t _pinatabgInstConstruct(avatar::avatarInst_s* inst, const obj::objParams_s* params, int32_t fromStream);
void _pinatabgInstDestruct(avatar::avatarInst_s* inst);
void _pinatabgInstTick(avatar::avatarInst_s* inst);
uint32_t pinatabgHasAStarSafetyHits(avatar::avatarInst_s* background);
int32_t pinatabgInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* inst);

// pinatabg_message.cpp
uint32_t _pinatabgMessageHandler(avatar::avatarInst_s* inst, obj::objMsg_s* msg);

}  // namespace detip::native::pinatabg

namespace detip::native::avatar {

// The pinatabg's diggable ground (+3712 of the background avatar), as other modules declare the accessor (defined in
// pinatabg_class.cpp).
diggablesurface::diggablesurfaceInst_s* avatarInstGetDiggableSurface(const avatarInst_s* background);

}  // namespace detip::native::avatar
