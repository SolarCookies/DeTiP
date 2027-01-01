// The objparams records' member tables, pinatabg family (docs/native_install.md 10.4, Objparams): for each params
// struct below, every member an objparams asset's json gives or the asset holds, with where it is in the native struct
// and in the console's asset, for the objparams loader (objparams.cpp) and its check. Written by
// tools/detip/objparams_records/gen.py from the structs as they are; run it again when one changes.

#include <cstddef>
#include <utility>

#include "assets/loaders/objparams/objparams_members.h"
#include "game/pinatabg/pinatabg.h"

namespace detip::native::assets::objparams {

// clang-format off
namespace part_pinatabgParams_s {
using P = ::detip::native::pinatabg::pinatabgParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(surfaceParams.textureAid, kAid, 1, 0),
    DETIP_OBJPARAMS_MEMBER(surfaceParams.layerAid, kAid, 1, 8),
    DETIP_OBJPARAMS_MEMBER(surfaceParams.grassFurAid, kAid, 1, 16),
    DETIP_OBJPARAMS_MEMBER(surfaceParams.grassTextureAid, kAid, 1, 24),
    DETIP_OBJPARAMS_MEMBER(surfaceParams.normalMapAid, kAid, 1, 32),
    DETIP_OBJPARAMS_MEMBER(surfaceParams.waterBumpTexture1Aid, kAid, 1, 40),
    DETIP_OBJPARAMS_MEMBER(surfaceParams.waterBumpTexture2Aid, kAid, 1, 48),
    DETIP_OBJPARAMS_MEMBER(surfaceParams.heightMapAid, kAid, 1, 56),
    DETIP_OBJPARAMS_MEMBER(surfaceParams.occMapAid, kAid, 1, 64),
    DETIP_OBJPARAMS_MEMBER(surfaceParams.grassTipTextureAid, kAid, 1, 72),
    DETIP_OBJPARAMS_MEMBER(surfaceParams.longGrassTextureAid, kAid, 1, 80),
    DETIP_OBJPARAMS_MEMBER(surfaceParams.sandTextureAid, kAid, 1, 88),
    DETIP_OBJPARAMS_MEMBER(surfaceParams.sandNormalMapAid, kAid, 1, 96),
    DETIP_OBJPARAMS_MEMBER(surfaceParams.snowTextureAid, kAid, 1, 104),
    DETIP_OBJPARAMS_MEMBER(surfaceParams.snowNormalMapAid, kAid, 1, 112),
    DETIP_OBJPARAMS_MEMBER(surfaceParams.dryGrassModelFilter, kChar, 128, 120),
    DETIP_OBJPARAMS_MEMBER(surfaceParams.secondaryTargetFilters, kChar, 128, 248),
    DETIP_OBJPARAMS_MEMBER(surfaceParams.ice.iceEarthTexture, kAid, 1, 376),
    DETIP_OBJPARAMS_MEMBER(surfaceParams.ice.iceEarthHeightMapTexture, kAid, 1, 384),
    DETIP_OBJPARAMS_MEMBER(surfaceParams.ice.iceSnowAlphaTexture, kAid, 1, 392),
    DETIP_OBJPARAMS_MEMBER(surfaceParams.ice.unknown_18, kHex, 56, 400),
    DETIP_OBJPARAMS_MEMBER(juice.tag, kI32, 1, 456),
    DETIP_OBJPARAMS_MEMBER(juice.creationPlayedTime, kF32, 1, 460),
    DETIP_OBJPARAMS_MEMBER(juice.age, kF32, 1, 464),
    DETIP_OBJPARAMS_MEMBER(juice.owner, kI32, 1, 468),
    DETIP_OBJPARAMS_MEMBER(juice.creator, kRuntime, 4, 472),
    DETIP_OBJPARAMS_MEMBER(juice.pickedUpBy, kRuntime, 4, 476),
    DETIP_OBJPARAMS_MEMBER(juice.pickingUp, kRuntime, 4, 480),
    DETIP_OBJPARAMS_MEMBER(juice.gameScale, kF32, 1, 484),
    DETIP_OBJPARAMS_MEMBER(reqFilter, kChar, 128, 488),
    DETIP_OBJPARAMS_MEMBER(iconFilter, kChar, 128, 616),
    DETIP_OBJPARAMS_MEMBER(modelFilter, kChar, 128, 744),
    DETIP_OBJPARAMS_MEMBER(actionFilter, kChar, 128, 872),
    DETIP_OBJPARAMS_MEMBER(actorTimelineFilter, kChar, 128, 1000),
    DETIP_OBJPARAMS_MEMBER(fxEmitterFilter, kChar, 128, 1128),
    DETIP_OBJPARAMS_MEMBER(fxParticleFilter, kChar, 128, 1256),
    DETIP_OBJPARAMS_MEMBER(fxTextureFactory, kChar, 128, 1384),
};
}  // namespace part_pinatabgParams_s
extern const Part kPart_pinatabgParams_s{"pinatabgParams_s", sizeof(part_pinatabgParams_s::P), alignof(part_pinatabgParams_s::P), 1512, 4, part_pinatabgParams_s::kMembers};
// clang-format on

}  // namespace detip::native::assets::objparams
