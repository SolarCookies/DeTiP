// The objparams records' member tables, actor family (docs/native_install.md 10.4, Objparams): for each params
// struct below, every member an objparams asset's json gives or the asset holds, with where it is in the native struct
// and in the console's asset, for the objparams loader (objparams.cpp) and its check. Written by
// tools/detip/objparams_records/gen.py from the structs as they are; run it again when one changes.

#include <cstddef>
#include <utility>

#include "assets/loaders/objparams/objparams_members.h"
#include "game/actor/actor_body_types.h"
#include "game/actor/actor_mind_types.h"
#include "game/actor/actor_strategy_types.h"
#include "game/actor/actor_types.h"

namespace detip::native::assets::objparams {

// clang-format off
namespace part_actorBodyParams_s {
using P = ::detip::native::actor::actorBodyParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(params.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(params.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(params.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(params.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(params.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(params.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(params.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(params.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(params.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(params.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(params.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(params.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(params.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(params.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(params.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(params.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(params.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(params.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(params.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(params.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(stateTableAid, kChar, 128, 184),
    DETIP_OBJPARAMS_MEMBER(unknown_138, kZero, 128, 312),
    DETIP_OBJPARAMS_MEMBER(stateName, kChar, 64, 440),
    DETIP_OBJPARAMS_MEMBER(sizeVariation, kF32, 1, 504),
    DETIP_OBJPARAMS_MEMBER(height, kF32, 1, 508),
    DETIP_OBJPARAMS_MEMBER(radius, kF32, 1, 512),
    DETIP_OBJPARAMS_MEMBER(width, kF32, 1, 516),
    DETIP_OBJPARAMS_MEMBER(unknown_208, kZero, 4, 520),
    DETIP_OBJPARAMS_MEMBER(deflectPriority, kU8, 1, 524),
    DETIP_OBJPARAMS_MEMBER(surfaceTag, kChar, 67, 525),
    DETIP_OBJPARAMS_MEMBER(actor, kRuntime, 4, 592),
    DETIP_OBJPARAMS_MEMBER(surfaceAffectedBy, kU32, 1, 596),
    DETIP_OBJPARAMS_MEMBER(boundingVolumeMask, kU32, 1, 600),
    DETIP_OBJPARAMS_MEMBER(waterTests, kU32, 1, 604),
    DETIP_OBJPARAMS_MEMBER(testDist, kF32, 1, 608),
    DETIP_OBJPARAMS_MEMBER(hitDist, kF32, 1, 612),
    DETIP_OBJPARAMS_MEMBER(breathEmitterAid, kAid, 1, 616),
};
}  // namespace part_actorBodyParams_s
extern const Part kPart_actorBodyParams_s{"actorBodyParams_s", sizeof(part_actorBodyParams_s::P), alignof(part_actorBodyParams_s::P), 624, 4, part_actorBodyParams_s::kMembers};

namespace part_actorMindParams_s {
using P = ::detip::native::actor::actorMindParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(params.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(params.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(params.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(params.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(params.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(params.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(params.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(params.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(params.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(params.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(params.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(params.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(params.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(params.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(params.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(params.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(params.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(params.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(params.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(params.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(scriptTableAid, kChar, 128, 184),
    DETIP_OBJPARAMS_MEMBER(reactionTimeMin, kF32, 1, 312),
    DETIP_OBJPARAMS_MEMBER(reactionTimeMax, kF32, 1, 316),
    DETIP_OBJPARAMS_MEMBER(unknown_140, kHex, 12, 320),
    DETIP_OBJPARAMS_MEMBER(actor, kRuntime, 4, 332),
};
}  // namespace part_actorMindParams_s
extern const Part kPart_actorMindParams_s{"actorMindParams_s", sizeof(part_actorMindParams_s::P), alignof(part_actorMindParams_s::P), 336, 4, part_actorMindParams_s::kMembers};

namespace part_actorMoveParams_s {
using P = ::detip::native::actor::actorMoveParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(params.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(params.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(params.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(params.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(params.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(params.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(params.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(params.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(params.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(params.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(params.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(params.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(params.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(params.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(params.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(params.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(params.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(params.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(params.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(params.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(body, kRuntime, 4, 184),
    DETIP_OBJPARAMS_MEMBER(unknown_BC, kZero, 4, 188),
};
}  // namespace part_actorMoveParams_s
extern const Part kPart_actorMoveParams_s{"actorMoveParams_s", sizeof(part_actorMoveParams_s::P), alignof(part_actorMoveParams_s::P), 192, 4, part_actorMoveParams_s::kMembers};

namespace part_actorParams_s {
using P = ::detip::native::actor::actorParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(type, kU32, 1, 0),
    DETIP_OBJPARAMS_MEMBER(basis, kU32, 1, 4),
    DETIP_OBJPARAMS_MEMBER(flightModel, kU32, 1, 8),
    DETIP_OBJPARAMS_MEMBER(threat, kU32, 1, 12),
    DETIP_OBJPARAMS_MEMBER(strategyAid, kChar, 128, 16),
    DETIP_OBJPARAMS_MEMBER(strategyPtr, kRuntime, 4, 144),
    DETIP_OBJPARAMS_MEMBER(mindAid, kChar, 128, 148),
    DETIP_OBJPARAMS_MEMBER(mindPtr, kRuntime, 4, 276),
    DETIP_OBJPARAMS_MEMBER(bodyAid, kChar, 128, 280),
    DETIP_OBJPARAMS_MEMBER(bodyPtr, kRuntime, 4, 408),
    DETIP_OBJPARAMS_MEMBER(unknown_364, kZero, 132, 412),
};
}  // namespace part_actorParams_s
extern const Part kPart_actorParams_s{"actorParams_s", sizeof(part_actorParams_s::P), alignof(part_actorParams_s::P), 544, 4, part_actorParams_s::kMembers};

namespace part_actorStrategyParams_s {
using P = ::detip::native::actor::actorStrategyParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(params.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(params.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(params.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(params.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(params.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(params.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(params.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(params.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(params.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(params.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(params.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(params.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(params.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(params.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(params.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(params.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(params.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(params.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(params.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(params.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(actor, kRuntime, 4, 184),
    DETIP_OBJPARAMS_MEMBER(strategyName, kChar, 64, 188),
    DETIP_OBJPARAMS_MEMBER(postCelebrateStrategyId, kChar, 64, 252),
    DETIP_OBJPARAMS_MEMBER(postDroneActionId, kChar, 64, 316),
    DETIP_OBJPARAMS_MEMBER(noTargetStrategyId, kChar, 64, 380),
    DETIP_OBJPARAMS_MEMBER(noTargetInvisibleStrategyId, kChar, 64, 444),
    DETIP_OBJPARAMS_MEMBER(actionResumedStrategyId, kChar, 64, 508),
    DETIP_OBJPARAMS_MEMBER(unknown_23C, kZero, 4, 572),
};
}  // namespace part_actorStrategyParams_s
extern const Part kPart_actorStrategyParams_s{"actorStrategyParams_s", sizeof(part_actorStrategyParams_s::P), alignof(part_actorStrategyParams_s::P), 576, 4, part_actorStrategyParams_s::kMembers};
// clang-format on

}  // namespace detip::native::assets::objparams
