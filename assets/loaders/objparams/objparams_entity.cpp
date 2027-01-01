// The objparams records' member tables, entity family (docs/native_install.md 10.4, Objparams): for each params
// struct below, every member an objparams asset's json gives or the asset holds, with where it is in the native struct
// and in the console's asset, for the objparams loader (objparams.cpp) and its check. Written by
// tools/detip/objparams_records/gen.py from the structs as they are; run it again when one changes.

#include <cstddef>
#include <utility>

#include "assets/loaders/objparams/objparams_members.h"
#include "game/entity/entity_body_types.h"
#include "game/entity/entity_mind_types.h"
#include "game/entity/entity_pincam_types.h"
#include "game/entity/entity_types.h"

namespace detip::native::assets::objparams {

// clang-format off
namespace part_entityBodyPinataParams_s {
using P = ::detip::native::entity::entityBodyPinataParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.stateTableAid, kChar, 128, 184),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.unknown_138, kZero, 128, 312),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.stateName, kChar, 64, 440),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.sizeVariation, kF32, 1, 504),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.height, kF32, 1, 508),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.radius, kF32, 1, 512),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.width, kF32, 1, 516),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.unknown_208, kZero, 4, 520),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.deflectPriority, kU8, 1, 524),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.surfaceTag, kChar, 67, 525),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.actor, kRuntime, 4, 592),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.surfaceAffectedBy, kU32, 1, 596),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.boundingVolumeMask, kU32, 1, 600),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.waterTests, kU32, 1, 604),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.testDist, kF32, 1, 608),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.hitDist, kF32, 1, 612),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.breathEmitterAid, kAid, 1, 616),
    DETIP_OBJPARAMS_MEMBER(pinataBody.sphereRadius, kF32, 1, 624),
    DETIP_OBJPARAMS_MEMBER(pinataBody.stepHeight, kF32, 1, 628),
    DETIP_OBJPARAMS_MEMBER(effectAid[0], kChar, 128, 632),
    DETIP_OBJPARAMS_MEMBER(effectAid[1], kChar, 128, 760),
    DETIP_OBJPARAMS_MEMBER(effectAid[2], kChar, 128, 888),
};
}  // namespace part_entityBodyPinataParams_s
extern const Part kPart_entityBodyPinataParams_s{"entityBodyPinataParams_s", sizeof(part_entityBodyPinataParams_s::P), alignof(part_entityBodyPinataParams_s::P), 1016, 4, part_entityBodyPinataParams_s::kMembers};

namespace part_entityBodyPincamParams_s {
using P = ::detip::native::entity::entityBodyPincamParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.params.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.stateTableAid, kChar, 128, 184),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.unknown_138, kZero, 128, 312),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.stateName, kChar, 64, 440),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.sizeVariation, kF32, 1, 504),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.height, kF32, 1, 508),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.radius, kF32, 1, 512),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.width, kF32, 1, 516),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.unknown_208, kZero, 4, 520),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.deflectPriority, kU8, 1, 524),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.surfaceTag, kChar, 67, 525),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.actor, kRuntime, 4, 592),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.surfaceAffectedBy, kU32, 1, 596),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.boundingVolumeMask, kU32, 1, 600),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.waterTests, kU32, 1, 604),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.testDist, kF32, 1, 608),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.hitDist, kF32, 1, 612),
    DETIP_OBJPARAMS_MEMBER(pinataBody.actorBody.breathEmitterAid, kAid, 1, 616),
    DETIP_OBJPARAMS_MEMBER(pinataBody.sphereRadius, kF32, 1, 624),
    DETIP_OBJPARAMS_MEMBER(pinataBody.stepHeight, kF32, 1, 628),
    DETIP_OBJPARAMS_MEMBER(unknown_278, kHex, 16, 632),
};
}  // namespace part_entityBodyPincamParams_s
extern const Part kPart_entityBodyPincamParams_s{"entityBodyPincamParams_s", sizeof(part_entityBodyPincamParams_s::P), alignof(part_entityBodyPincamParams_s::P), 648, 4, part_entityBodyPincamParams_s::kMembers};

namespace part_entityMindPinataAnimalParams_s {
using P = ::detip::native::entity::entityMindPinataAnimalParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(mind.params.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(mind.params.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(mind.params.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(mind.params.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(mind.params.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(mind.params.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(mind.params.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(mind.params.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(mind.params.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(mind.params.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(mind.params.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(mind.params.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(mind.params.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(mind.params.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(mind.params.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(mind.params.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(mind.params.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(mind.params.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(mind.params.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(mind.params.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(mind.scriptTableAid, kChar, 128, 184),
    DETIP_OBJPARAMS_MEMBER(mind.reactionTimeMin, kF32, 1, 312),
    DETIP_OBJPARAMS_MEMBER(mind.reactionTimeMax, kF32, 1, 316),
    DETIP_OBJPARAMS_MEMBER(mind.unknown_140, kHex, 12, 320),
    DETIP_OBJPARAMS_MEMBER(mind.actor, kRuntime, 4, 332),
    DETIP_OBJPARAMS_MEMBER(alertDistanceMin, kF32, 1, 336),
    DETIP_OBJPARAMS_MEMBER(alertDistanceMax, kF32, 1, 340),
    DETIP_OBJPARAMS_MEMBER(sfxDatabaseAid, kChar, 128, 344),
    DETIP_OBJPARAMS_MEMBER(aStarNodesPerCellSide, kF32, 1, 472),
    DETIP_OBJPARAMS_MEMBER(propagationCutoffValue, kF32, 1, 476),
    DETIP_OBJPARAMS_MEMBER(falloffFood, kF32, 1, 480),
    DETIP_OBJPARAMS_MEMBER(falloffFriendFoe, kF32, 1, 484),
};
}  // namespace part_entityMindPinataAnimalParams_s
extern const Part kPart_entityMindPinataAnimalParams_s{"entityMindPinataAnimalParams_s", sizeof(part_entityMindPinataAnimalParams_s::P), alignof(part_entityMindPinataAnimalParams_s::P), 488, 4, part_entityMindPinataAnimalParams_s::kMembers};

namespace part_entityMovePinataParams_s {
using P = ::detip::native::entity::entityMovePinataParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(move.params.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(move.params.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(move.params.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(move.params.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(move.params.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(move.params.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(move.params.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(move.params.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(move.params.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(move.params.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(move.params.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(move.params.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(move.params.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(move.params.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(move.params.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(move.params.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(move.params.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(move.params.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(move.params.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(move.params.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(move.body, kRuntime, 4, 184),
    DETIP_OBJPARAMS_MEMBER(move.unknown_BC, kZero, 4, 188),
    DETIP_OBJPARAMS_MEMBER(enableGravity, kU32, 1, 192),
    DETIP_OBJPARAMS_MEMBER(unknown_C4, kZero, 4, 196),
};
}  // namespace part_entityMovePinataParams_s
extern const Part kPart_entityMovePinataParams_s{"entityMovePinataParams_s", sizeof(part_entityMovePinataParams_s::P), alignof(part_entityMovePinataParams_s::P), 200, 4, part_entityMovePinataParams_s::kMembers};
// clang-format on

}  // namespace detip::native::assets::objparams
