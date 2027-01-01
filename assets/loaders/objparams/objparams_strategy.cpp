// The objparams records' member tables, strategy family (docs/native_install.md 10.4, Objparams): for each params
// struct below, every member an objparams asset's json gives or the asset holds, with where it is in the native struct
// and in the console's asset, for the objparams loader (objparams.cpp) and its check. Written by
// tools/detip/objparams_records/gen.py from the structs as they are; run it again when one changes.

#include <cstddef>
#include <utility>

#include "assets/loaders/objparams/objparams_members.h"
#include "game/entity/entity_strategy/entity_strategy_decl_animal.h"

namespace detip::native::assets::objparams {

// clang-format off
namespace part_entityStrategyPinataAnimalParams_s {
using P = ::detip::native::entity::entityStrategyPinataAnimalParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(_strategy.params.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(_strategy.params.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(_strategy.params.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(_strategy.params.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(_strategy.params.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(_strategy.params.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(_strategy.params.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(_strategy.params.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(_strategy.params.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(_strategy.params.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(_strategy.params.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(_strategy.params.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(_strategy.params.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(_strategy.params.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(_strategy.params.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(_strategy.params.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(_strategy.params.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(_strategy.params.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(_strategy.params.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(_strategy.params.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(_strategy.actor, kRuntime, 4, 184),
    DETIP_OBJPARAMS_MEMBER(_strategy.strategyName, kChar, 64, 188),
    DETIP_OBJPARAMS_MEMBER(_strategy.postCelebrateStrategyId, kChar, 64, 252),
    DETIP_OBJPARAMS_MEMBER(_strategy.postDroneActionId, kChar, 64, 316),
    DETIP_OBJPARAMS_MEMBER(_strategy.noTargetStrategyId, kChar, 64, 380),
    DETIP_OBJPARAMS_MEMBER(_strategy.noTargetInvisibleStrategyId, kChar, 64, 444),
    DETIP_OBJPARAMS_MEMBER(_strategy.actionResumedStrategyId, kChar, 64, 508),
    DETIP_OBJPARAMS_MEMBER(_strategy.unknown_23C, kZero, 4, 572),
    DETIP_OBJPARAMS_MEMBER(tableAids[0], kChar, 128, 576),
    DETIP_OBJPARAMS_MEMBER(tableAids[1], kChar, 128, 704),
    DETIP_OBJPARAMS_MEMBER(tableAids[2], kChar, 128, 832),
    DETIP_OBJPARAMS_MEMBER(tableAids[3], kChar, 128, 960),
    DETIP_OBJPARAMS_MEMBER(surfaceHappinessInterval, kF32, 1, 1088),
    DETIP_OBJPARAMS_MEMBER(unknown_444, kZero, 4, 1092),
};
}  // namespace part_entityStrategyPinataAnimalParams_s
extern const Part kPart_entityStrategyPinataAnimalParams_s{"entityStrategyPinataAnimalParams_s", sizeof(part_entityStrategyPinataAnimalParams_s::P), alignof(part_entityStrategyPinataAnimalParams_s::P), 1096, 4, part_entityStrategyPinataAnimalParams_s::kMembers};
// clang-format on

}  // namespace detip::native::assets::objparams
