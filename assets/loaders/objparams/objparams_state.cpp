// The objparams records' member tables, state family (docs/native_install.md 10.4, Objparams): for each params
// struct below, every member an objparams asset's json gives or the asset holds, with where it is in the native struct
// and in the console's asset, for the objparams loader (objparams.cpp) and its check. Written by
// tools/detip/objparams_records/gen.py from the structs as they are; run it again when one changes.

#include <cstddef>
#include <utility>

#include "assets/loaders/objparams/objparams_members.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_concentrate_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_explode_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_fight_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_fly_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_flyinto_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_givedrugs_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_groom_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_help_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_hidden_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_humanrocket_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_impact_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_paralysed_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_path_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_perch_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_performtrick_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_sick_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_sleep_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_squash_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_stand_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_strafe_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_testanim_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_tiptoe_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_turn_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_walk_types.h"

namespace detip::native::assets::objparams {

// clang-format off
namespace part_entityStatePinataAnim2StandParams_s {
using P = ::detip::native::entity::entityStatePinataAnim2StandParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(state.params.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(state.params.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(state.params.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(state.params.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(state.params.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(state.netSyncCharacteristics, kU32, 1, 184),
    DETIP_OBJPARAMS_MEMBER(state.netSyncUnknown_BC, kU32, 1, 188),
    DETIP_OBJPARAMS_MEMBER(state.body, kRuntime, 4, 192),
    DETIP_OBJPARAMS_MEMBER(state.unknown_C4, kZero, 4, 196),
    DETIP_OBJPARAMS_MEMBER(animLabel, kChar, 32, 200),
    DETIP_OBJPARAMS_MEMBER(loopTime, kF32, 1, 232),
    DETIP_OBJPARAMS_MEMBER(useLoopTime, kU32, 1, 236),
    DETIP_OBJPARAMS_MEMBER(noDeflection, kU32, 1, 240),
    DETIP_OBJPARAMS_MEMBER(canMove, kU32, 1, 244),
    DETIP_OBJPARAMS_MEMBER(canBeSquashed, kU32, 1, 248),
    DETIP_OBJPARAMS_MEMBER(waitForButton, kI32, 1, 252),
    DETIP_OBJPARAMS_MEMBER(waitForEnd, kU32, 1, 256),
    DETIP_OBJPARAMS_MEMBER(transitionDb.data, kChar, 64, 260),
    DETIP_OBJPARAMS_MEMBER(standTransition.buttonState, kU32, 1, 324),
    DETIP_OBJPARAMS_MEMBER(standQuickTransition.buttonState, kU32, 1, 328),
    DETIP_OBJPARAMS_MEMBER(squashTransition.buttonState, kU32, 1, 332),
};
}  // namespace part_entityStatePinataAnim2StandParams_s
extern const Part kPart_entityStatePinataAnim2StandParams_s{"entityStatePinataAnim2StandParams_s", sizeof(part_entityStatePinataAnim2StandParams_s::P), alignof(part_entityStatePinataAnim2StandParams_s::P), 336, 4, part_entityStatePinataAnim2StandParams_s::kMembers};

namespace part_entityStatePinataConcentrateParams_s {
using P = ::detip::native::entity::entityStatePinataConcentrateParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(state.params.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(state.params.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(state.params.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(state.params.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(state.params.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(state.netSyncCharacteristics, kU32, 1, 184),
    DETIP_OBJPARAMS_MEMBER(state.netSyncUnknown_BC, kU32, 1, 188),
    DETIP_OBJPARAMS_MEMBER(state.body, kRuntime, 4, 192),
    DETIP_OBJPARAMS_MEMBER(state.unknown_C4, kZero, 4, 196),
    DETIP_OBJPARAMS_MEMBER(animLabel, kChar, 32, 200),
    DETIP_OBJPARAMS_MEMBER(loopTime, kF32, 1, 232),
    DETIP_OBJPARAMS_MEMBER(useLoopTime, kU32, 1, 236),
    DETIP_OBJPARAMS_MEMBER(waitForButton, kI32, 1, 240),
    DETIP_OBJPARAMS_MEMBER(waitForEnd, kU32, 1, 244),
    DETIP_OBJPARAMS_MEMBER(transitionDb.data, kChar, 64, 248),
    DETIP_OBJPARAMS_MEMBER(standTransition.buttonState, kU32, 1, 312),
    DETIP_OBJPARAMS_MEMBER(unknown_13C, kHex, 4, 316),
};
}  // namespace part_entityStatePinataConcentrateParams_s
extern const Part kPart_entityStatePinataConcentrateParams_s{"entityStatePinataConcentrateParams_s", sizeof(part_entityStatePinataConcentrateParams_s::P), alignof(part_entityStatePinataConcentrateParams_s::P), 320, 4, part_entityStatePinataConcentrateParams_s::kMembers};

namespace part_entityStatePinataExplodeParams_s {
using P = ::detip::native::entity::entityStatePinataExplodeParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(state.params.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(state.params.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(state.params.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(state.params.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(state.params.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(state.netSyncCharacteristics, kU32, 1, 184),
    DETIP_OBJPARAMS_MEMBER(state.netSyncUnknown_BC, kU32, 1, 188),
    DETIP_OBJPARAMS_MEMBER(state.body, kRuntime, 4, 192),
    DETIP_OBJPARAMS_MEMBER(state.unknown_C4, kZero, 4, 196),
    DETIP_OBJPARAMS_MEMBER(unknown_C8, kHex, 8, 200),
    DETIP_OBJPARAMS_MEMBER(reformShaftTexture, kChar, 128, 208),
    DETIP_OBJPARAMS_MEMBER(reformParticleTexture, kChar, 128, 336),
};
}  // namespace part_entityStatePinataExplodeParams_s
extern const Part kPart_entityStatePinataExplodeParams_s{"entityStatePinataExplodeParams_s", sizeof(part_entityStatePinataExplodeParams_s::P), alignof(part_entityStatePinataExplodeParams_s::P), 464, 4, part_entityStatePinataExplodeParams_s::kMembers};

namespace part_entityStatePinataFightParams_s {
using P = ::detip::native::entity::entityStatePinataFightParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(state.params.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(state.params.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(state.params.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(state.params.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(state.params.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(state.netSyncCharacteristics, kU32, 1, 184),
    DETIP_OBJPARAMS_MEMBER(state.netSyncUnknown_BC, kU32, 1, 188),
    DETIP_OBJPARAMS_MEMBER(state.body, kRuntime, 4, 192),
    DETIP_OBJPARAMS_MEMBER(state.unknown_C4, kZero, 4, 196),
    DETIP_OBJPARAMS_MEMBER(standTransition.buttonState, kU32, 1, 200),
    DETIP_OBJPARAMS_MEMBER(electricTexture, kChar, 128, 204),
    DETIP_OBJPARAMS_MEMBER(unknown_14C, kZero, 4, 332),
};
}  // namespace part_entityStatePinataFightParams_s
extern const Part kPart_entityStatePinataFightParams_s{"entityStatePinataFightParams_s", sizeof(part_entityStatePinataFightParams_s::P), alignof(part_entityStatePinataFightParams_s::P), 336, 4, part_entityStatePinataFightParams_s::kMembers};

namespace part_entityStatePinataFlyIntoParams_s {
using P = ::detip::native::entity::entityStatePinataFlyIntoParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(state.params.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(state.params.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(state.params.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(state.params.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(state.params.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(state.netSyncCharacteristics, kU32, 1, 184),
    DETIP_OBJPARAMS_MEMBER(state.netSyncUnknown_BC, kU32, 1, 188),
    DETIP_OBJPARAMS_MEMBER(state.body, kRuntime, 4, 192),
    DETIP_OBJPARAMS_MEMBER(state.unknown_C4, kZero, 4, 196),
    DETIP_OBJPARAMS_MEMBER(animLabel, kChar, 32, 200),
    DETIP_OBJPARAMS_MEMBER(standTransition.buttonState, kU32, 1, 232),
    DETIP_OBJPARAMS_MEMBER(unknown_EC, kZero, 4, 236),
};
}  // namespace part_entityStatePinataFlyIntoParams_s
extern const Part kPart_entityStatePinataFlyIntoParams_s{"entityStatePinataFlyIntoParams_s", sizeof(part_entityStatePinataFlyIntoParams_s::P), alignof(part_entityStatePinataFlyIntoParams_s::P), 240, 4, part_entityStatePinataFlyIntoParams_s::kMembers};

namespace part_entityStatePinataFlyParams_s {
using P = ::detip::native::entity::entityStatePinataFlyParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(state.params.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(state.params.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(state.params.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(state.params.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(state.params.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(state.netSyncCharacteristics, kU32, 1, 184),
    DETIP_OBJPARAMS_MEMBER(state.netSyncUnknown_BC, kU32, 1, 188),
    DETIP_OBJPARAMS_MEMBER(state.body, kRuntime, 4, 192),
    DETIP_OBJPARAMS_MEMBER(state.unknown_C4, kZero, 4, 196),
    DETIP_OBJPARAMS_MEMBER(animLabels[0], kChar, 32, 200),
    DETIP_OBJPARAMS_MEMBER(animLabels[1], kChar, 32, 232),
    DETIP_OBJPARAMS_MEMBER(animLabels[2], kChar, 32, 264),
    DETIP_OBJPARAMS_MEMBER(standTransition.buttonState, kU32, 1, 296),
    DETIP_OBJPARAMS_MEMBER(standQuickTransition.buttonState, kU32, 1, 300),
};
}  // namespace part_entityStatePinataFlyParams_s
extern const Part kPart_entityStatePinataFlyParams_s{"entityStatePinataFlyParams_s", sizeof(part_entityStatePinataFlyParams_s::P), alignof(part_entityStatePinataFlyParams_s::P), 304, 4, part_entityStatePinataFlyParams_s::kMembers};

namespace part_entityStatePinataGiveDrugsParams_s {
using P = ::detip::native::entity::entityStatePinataGiveDrugsParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(state.params.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(state.params.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(state.params.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(state.params.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(state.params.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(state.netSyncCharacteristics, kU32, 1, 184),
    DETIP_OBJPARAMS_MEMBER(state.netSyncUnknown_BC, kU32, 1, 188),
    DETIP_OBJPARAMS_MEMBER(state.body, kRuntime, 4, 192),
    DETIP_OBJPARAMS_MEMBER(state.unknown_C4, kZero, 4, 196),
    DETIP_OBJPARAMS_MEMBER(standTransition.buttonState, kU32, 1, 200),
    DETIP_OBJPARAMS_MEMBER(standQuickTransition.buttonState, kU32, 1, 204),
};
}  // namespace part_entityStatePinataGiveDrugsParams_s
extern const Part kPart_entityStatePinataGiveDrugsParams_s{"entityStatePinataGiveDrugsParams_s", sizeof(part_entityStatePinataGiveDrugsParams_s::P), alignof(part_entityStatePinataGiveDrugsParams_s::P), 208, 4, part_entityStatePinataGiveDrugsParams_s::kMembers};

namespace part_entityStatePinataGroomParams_s {
using P = ::detip::native::entity::entityStatePinataGroomParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.netSyncCharacteristics, kU32, 1, 184),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.netSyncUnknown_BC, kU32, 1, 188),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.body, kRuntime, 4, 192),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.unknown_C4, kZero, 4, 196),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.animLabel, kChar, 32, 200),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.loopTime, kF32, 1, 232),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.useLoopTime, kU32, 1, 236),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.noDeflection, kU32, 1, 240),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.canMove, kU32, 1, 244),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.canBeSquashed, kU32, 1, 248),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.waitForButton, kI32, 1, 252),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.waitForEnd, kU32, 1, 256),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.transitionDb.data, kChar, 64, 260),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.standTransition.buttonState, kU32, 1, 324),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.standQuickTransition.buttonState, kU32, 1, 328),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.squashTransition.buttonState, kU32, 1, 332),
    DETIP_OBJPARAMS_MEMBER(altAnimLabel, kChar, 32, 336),
};
}  // namespace part_entityStatePinataGroomParams_s
extern const Part kPart_entityStatePinataGroomParams_s{"entityStatePinataGroomParams_s", sizeof(part_entityStatePinataGroomParams_s::P), alignof(part_entityStatePinataGroomParams_s::P), 368, 4, part_entityStatePinataGroomParams_s::kMembers};

namespace part_entityStatePinataHelpParams_s {
using P = ::detip::native::entity::entityStatePinataHelpParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(state.params.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(state.params.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(state.params.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(state.params.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(state.params.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(state.netSyncCharacteristics, kU32, 1, 184),
    DETIP_OBJPARAMS_MEMBER(state.netSyncUnknown_BC, kU32, 1, 188),
    DETIP_OBJPARAMS_MEMBER(state.body, kRuntime, 4, 192),
    DETIP_OBJPARAMS_MEMBER(state.unknown_C4, kZero, 4, 196),
    DETIP_OBJPARAMS_MEMBER(standTransition.buttonState, kU32, 1, 200),
    DETIP_OBJPARAMS_MEMBER(standQuickTransition.buttonState, kU32, 1, 204),
    DETIP_OBJPARAMS_MEMBER(intoAnimLabel, kChar, 64, 208),
    DETIP_OBJPARAMS_MEMBER(middleAnimations.repeat, kF32, 1, 272),
    DETIP_OBJPARAMS_MEMBER(middleAnimations.middleAnim1Label, kChar, 64, 276),
    DETIP_OBJPARAMS_MEMBER(middleAnimations.middleAnim2Label, kChar, 64, 340),
    DETIP_OBJPARAMS_MEMBER(middleAnimations.middleAnim3Label, kChar, 64, 404),
    DETIP_OBJPARAMS_MEMBER(outofAnimLabel, kChar, 64, 468),
    DETIP_OBJPARAMS_MEMBER(unknown_214, kZero, 4, 532),
};
}  // namespace part_entityStatePinataHelpParams_s
extern const Part kPart_entityStatePinataHelpParams_s{"entityStatePinataHelpParams_s", sizeof(part_entityStatePinataHelpParams_s::P), alignof(part_entityStatePinataHelpParams_s::P), 536, 4, part_entityStatePinataHelpParams_s::kMembers};

namespace part_entityStatePinataHiddenParams_s {
using P = ::detip::native::entity::entityStatePinataHiddenParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(state.params.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(state.params.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(state.params.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(state.params.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(state.params.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(state.netSyncCharacteristics, kU32, 1, 184),
    DETIP_OBJPARAMS_MEMBER(state.netSyncUnknown_BC, kU32, 1, 188),
    DETIP_OBJPARAMS_MEMBER(state.body, kRuntime, 4, 192),
    DETIP_OBJPARAMS_MEMBER(state.unknown_C4, kZero, 4, 196),
    DETIP_OBJPARAMS_MEMBER(hideTransition, kU32, 1, 200),
    DETIP_OBJPARAMS_MEMBER(unknown_CC, kChar, 32, 204),
    DETIP_OBJPARAMS_MEMBER(buttons.stand.buttonState, kU32, 1, 236),
    DETIP_OBJPARAMS_MEMBER(buttons.stand.stickTolerance, kF32, 1, 240),
    DETIP_OBJPARAMS_MEMBER(buttons.stand.speedTolerance, kF32, 1, 244),
    DETIP_OBJPARAMS_MEMBER(buttons.seek.buttonState, kU32, 1, 248),
    DETIP_OBJPARAMS_MEMBER(buttons.seek.stickTolerance, kF32, 1, 252),
    DETIP_OBJPARAMS_MEMBER(unknown_100, kHex, 8, 256),
};
}  // namespace part_entityStatePinataHiddenParams_s
extern const Part kPart_entityStatePinataHiddenParams_s{"entityStatePinataHiddenParams_s", sizeof(part_entityStatePinataHiddenParams_s::P), alignof(part_entityStatePinataHiddenParams_s::P), 264, 4, part_entityStatePinataHiddenParams_s::kMembers};

namespace part_entityStatePinataHumanRocketParams_s {
using P = ::detip::native::entity::entityStatePinataHumanRocketParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(state.params.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(state.params.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(state.params.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(state.params.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(state.params.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(state.netSyncCharacteristics, kU32, 1, 184),
    DETIP_OBJPARAMS_MEMBER(state.netSyncUnknown_BC, kU32, 1, 188),
    DETIP_OBJPARAMS_MEMBER(state.body, kRuntime, 4, 192),
    DETIP_OBJPARAMS_MEMBER(state.unknown_C4, kZero, 4, 196),
    DETIP_OBJPARAMS_MEMBER(unknown_C8, kChar, 32, 200),
};
}  // namespace part_entityStatePinataHumanRocketParams_s
extern const Part kPart_entityStatePinataHumanRocketParams_s{"entityStatePinataHumanRocketParams_s", sizeof(part_entityStatePinataHumanRocketParams_s::P), alignof(part_entityStatePinataHumanRocketParams_s::P), 232, 4, part_entityStatePinataHumanRocketParams_s::kMembers};

namespace part_entityStatePinataImpactParams_s {
using P = ::detip::native::entity::entityStatePinataImpactParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(state.params.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(state.params.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(state.params.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(state.params.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(state.params.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(state.netSyncCharacteristics, kU32, 1, 184),
    DETIP_OBJPARAMS_MEMBER(state.netSyncUnknown_BC, kU32, 1, 188),
    DETIP_OBJPARAMS_MEMBER(state.body, kRuntime, 4, 192),
    DETIP_OBJPARAMS_MEMBER(state.unknown_C4, kZero, 4, 196),
    DETIP_OBJPARAMS_MEMBER(own.standTransition.buttonState, kU32, 1, 200),
    DETIP_OBJPARAMS_MEMBER(own.standTransition.stickTolerance, kF32, 1, 204),
    DETIP_OBJPARAMS_MEMBER(own.standTransition.speedTolerance, kF32, 1, 208),
    DETIP_OBJPARAMS_MEMBER(own.scaleYControlPoints, kF32, 3, 212),
    DETIP_OBJPARAMS_MEMBER(own.dustFXAid, kChar, 128, 224),
    DETIP_OBJPARAMS_MEMBER(own.numEmitters, kI32, 1, 352),
    DETIP_OBJPARAMS_MEMBER(durationMin, kF32, 1, 356),
    DETIP_OBJPARAMS_MEMBER(durationMax, kF32, 1, 360),
    DETIP_OBJPARAMS_MEMBER(unknown_16C, kZero, 4, 364),
};
}  // namespace part_entityStatePinataImpactParams_s
extern const Part kPart_entityStatePinataImpactParams_s{"entityStatePinataImpactParams_s", sizeof(part_entityStatePinataImpactParams_s::P), alignof(part_entityStatePinataImpactParams_s::P), 368, 4, part_entityStatePinataImpactParams_s::kMembers};

namespace part_entityStatePinataParalysedParams_s {
using P = ::detip::native::entity::entityStatePinataParalysedParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(state.params.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(state.params.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(state.params.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(state.params.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(state.params.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(state.netSyncCharacteristics, kU32, 1, 184),
    DETIP_OBJPARAMS_MEMBER(state.netSyncUnknown_BC, kU32, 1, 188),
    DETIP_OBJPARAMS_MEMBER(state.body, kRuntime, 4, 192),
    DETIP_OBJPARAMS_MEMBER(state.unknown_C4, kZero, 4, 196),
    DETIP_OBJPARAMS_MEMBER(ownParams.duration, kI32, 1, 200),
    DETIP_OBJPARAMS_MEMBER(ownParams.swimTransition.location, kI32, 1, 204),
};
}  // namespace part_entityStatePinataParalysedParams_s
extern const Part kPart_entityStatePinataParalysedParams_s{"entityStatePinataParalysedParams_s", sizeof(part_entityStatePinataParalysedParams_s::P), alignof(part_entityStatePinataParalysedParams_s::P), 208, 4, part_entityStatePinataParalysedParams_s::kMembers};

namespace part_entityStatePinataPathParams_s {
using P = ::detip::native::entity::entityStatePinataPathParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(state.params.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(state.params.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(state.params.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(state.params.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(state.params.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(state.netSyncCharacteristics, kU32, 1, 184),
    DETIP_OBJPARAMS_MEMBER(state.netSyncUnknown_BC, kU32, 1, 188),
    DETIP_OBJPARAMS_MEMBER(state.body, kRuntime, 4, 192),
    DETIP_OBJPARAMS_MEMBER(state.unknown_C4, kZero, 4, 196),
    DETIP_OBJPARAMS_MEMBER(walkAnim, kChar, 32, 200),
    DETIP_OBJPARAMS_MEMBER(tiptoeAnim, kChar, 32, 232),
    DETIP_OBJPARAMS_MEMBER(runAnim, kChar, 32, 264),
    DETIP_OBJPARAMS_MEMBER(standAnim, kChar, 32, 296),
    DETIP_OBJPARAMS_MEMBER(turnLeftAnim, kChar, 32, 328),
    DETIP_OBJPARAMS_MEMBER(turnRightAnim, kChar, 32, 360),
    DETIP_OBJPARAMS_MEMBER(standTransition.buttonState, kU32, 1, 392),
    DETIP_OBJPARAMS_MEMBER(standQuickTransition.buttonState, kU32, 1, 396),
    DETIP_OBJPARAMS_MEMBER(movementType, kU32, 1, 400),
    DETIP_OBJPARAMS_MEMBER(unknown_194, kZero, 4, 404),
};
}  // namespace part_entityStatePinataPathParams_s
extern const Part kPart_entityStatePinataPathParams_s{"entityStatePinataPathParams_s", sizeof(part_entityStatePinataPathParams_s::P), alignof(part_entityStatePinataPathParams_s::P), 408, 4, part_entityStatePinataPathParams_s::kMembers};

namespace part_entityStatePinataPerchParams_s {
using P = ::detip::native::entity::entityStatePinataPerchParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(state.params.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(state.params.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(state.params.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(state.params.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(state.params.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(state.netSyncCharacteristics, kU32, 1, 184),
    DETIP_OBJPARAMS_MEMBER(state.netSyncUnknown_BC, kU32, 1, 188),
    DETIP_OBJPARAMS_MEMBER(state.body, kRuntime, 4, 192),
    DETIP_OBJPARAMS_MEMBER(state.unknown_C4, kZero, 4, 196),
    DETIP_OBJPARAMS_MEMBER(unknown_C8, kHex, 8, 200),
};
}  // namespace part_entityStatePinataPerchParams_s
extern const Part kPart_entityStatePinataPerchParams_s{"entityStatePinataPerchParams_s", sizeof(part_entityStatePinataPerchParams_s::P), alignof(part_entityStatePinataPerchParams_s::P), 208, 4, part_entityStatePinataPerchParams_s::kMembers};

namespace part_entityStatePinataPerformTrickParams_s {
using P = ::detip::native::entity::entityStatePinataPerformTrickParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(state.params.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(state.params.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(state.params.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(state.params.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(state.params.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(state.netSyncCharacteristics, kU32, 1, 184),
    DETIP_OBJPARAMS_MEMBER(state.netSyncUnknown_BC, kU32, 1, 188),
    DETIP_OBJPARAMS_MEMBER(state.body, kRuntime, 4, 192),
    DETIP_OBJPARAMS_MEMBER(state.unknown_C4, kZero, 4, 196),
    DETIP_OBJPARAMS_MEMBER(unknown_C8, kChar, 32, 200),
};
}  // namespace part_entityStatePinataPerformTrickParams_s
extern const Part kPart_entityStatePinataPerformTrickParams_s{"entityStatePinataPerformTrickParams_s", sizeof(part_entityStatePinataPerformTrickParams_s::P), alignof(part_entityStatePinataPerformTrickParams_s::P), 232, 4, part_entityStatePinataPerformTrickParams_s::kMembers};

namespace part_entityStatePinataSickParams_s {
using P = ::detip::native::entity::entityStatePinataSickParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.netSyncCharacteristics, kU32, 1, 184),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.netSyncUnknown_BC, kU32, 1, 188),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.body, kRuntime, 4, 192),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.unknown_C4, kZero, 4, 196),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.animLabel, kChar, 32, 200),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.loopTime, kF32, 1, 232),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.useLoopTime, kU32, 1, 236),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.noDeflection, kU32, 1, 240),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.canMove, kU32, 1, 244),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.canBeSquashed, kU32, 1, 248),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.waitForButton, kI32, 1, 252),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.waitForEnd, kU32, 1, 256),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.transitionDb.data, kChar, 64, 260),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.standTransition.buttonState, kU32, 1, 324),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.standQuickTransition.buttonState, kU32, 1, 328),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.squashTransition.buttonState, kU32, 1, 332),
    DETIP_OBJPARAMS_MEMBER(twitchMinDelay, kF32, 1, 336),
    DETIP_OBJPARAMS_MEMBER(twitchMaxDelay, kF32, 1, 340),
    DETIP_OBJPARAMS_MEMBER(deathFx, kChar, 128, 344),
};
}  // namespace part_entityStatePinataSickParams_s
extern const Part kPart_entityStatePinataSickParams_s{"entityStatePinataSickParams_s", sizeof(part_entityStatePinataSickParams_s::P), alignof(part_entityStatePinataSickParams_s::P), 472, 4, part_entityStatePinataSickParams_s::kMembers};

namespace part_entityStatePinataSleepParams_s {
using P = ::detip::native::entity::entityStatePinataSleepParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.params.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.netSyncCharacteristics, kU32, 1, 184),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.netSyncUnknown_BC, kU32, 1, 188),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.body, kRuntime, 4, 192),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.state.unknown_C4, kZero, 4, 196),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.animLabel, kChar, 32, 200),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.loopTime, kF32, 1, 232),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.useLoopTime, kU32, 1, 236),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.noDeflection, kU32, 1, 240),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.canMove, kU32, 1, 244),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.canBeSquashed, kU32, 1, 248),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.waitForButton, kI32, 1, 252),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.waitForEnd, kU32, 1, 256),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.transitionDb.data, kChar, 64, 260),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.standTransition.buttonState, kU32, 1, 324),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.standQuickTransition.buttonState, kU32, 1, 328),
    DETIP_OBJPARAMS_MEMBER(anim2Stand.squashTransition.buttonState, kU32, 1, 332),
    DETIP_OBJPARAMS_MEMBER(twitchMinDelay, kF32, 1, 336),
    DETIP_OBJPARAMS_MEMBER(twitchMaxDelay, kF32, 1, 340),
    DETIP_OBJPARAMS_MEMBER(unknown_158, kZero, 8, 344),
};
}  // namespace part_entityStatePinataSleepParams_s
extern const Part kPart_entityStatePinataSleepParams_s{"entityStatePinataSleepParams_s", sizeof(part_entityStatePinataSleepParams_s::P), alignof(part_entityStatePinataSleepParams_s::P), 352, 4, part_entityStatePinataSleepParams_s::kMembers};

namespace part_entityStatePinataSquashParams_s {
using P = ::detip::native::entity::entityStatePinataSquashParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(state.params.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(state.params.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(state.params.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(state.params.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(state.params.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(state.netSyncCharacteristics, kU32, 1, 184),
    DETIP_OBJPARAMS_MEMBER(state.netSyncUnknown_BC, kU32, 1, 188),
    DETIP_OBJPARAMS_MEMBER(state.body, kRuntime, 4, 192),
    DETIP_OBJPARAMS_MEMBER(state.unknown_C4, kZero, 4, 196),
    DETIP_OBJPARAMS_MEMBER(params.intoScaleYControlPoints, kF32, 4, 200),
    DETIP_OBJPARAMS_MEMBER(params.intoCore.scaleYControlPointsMax, kF32, 1, 216),
    DETIP_OBJPARAMS_MEMBER(params.intoCore.duration, kF32, 1, 220),
    DETIP_OBJPARAMS_MEMBER(params.intoCore.xzScaleMax, kF32, 1, 224),
    DETIP_OBJPARAMS_MEMBER(params.loopScaleYControlPoints, kF32, 1, 228),
    DETIP_OBJPARAMS_MEMBER(params.loopCore.scaleYControlPointsMax, kF32, 1, 232),
    DETIP_OBJPARAMS_MEMBER(params.loopCore.duration, kF32, 1, 236),
    DETIP_OBJPARAMS_MEMBER(params.loopCore.xzScaleMax, kF32, 1, 240),
    DETIP_OBJPARAMS_MEMBER(params.outOfScaleYControlPoints, kF32, 60, 244),
    DETIP_OBJPARAMS_MEMBER(params.outOfCore.scaleYControlPointsMax, kF32, 1, 484),
    DETIP_OBJPARAMS_MEMBER(params.outOfCore.duration, kF32, 1, 488),
    DETIP_OBJPARAMS_MEMBER(params.outOfCore.xzScaleMax, kF32, 1, 492),
    DETIP_OBJPARAMS_MEMBER(params.dustFXAid.text, kChar, 128, 496),
    DETIP_OBJPARAMS_MEMBER(params.numEmitters, kU32, 1, 624),
    DETIP_OBJPARAMS_MEMBER(params.stayDownTimeMin, kF32, 1, 628),
    DETIP_OBJPARAMS_MEMBER(params.standTransition.buttonState, kU32, 1, 632),
    DETIP_OBJPARAMS_MEMBER(params.standTransition.stickTolerance, kF32, 1, 636),
    DETIP_OBJPARAMS_MEMBER(params.standTransition.speedTolerance, kF32, 1, 640),
    DETIP_OBJPARAMS_MEMBER(params.swimTransition.location, kI32, 1, 644),
};
}  // namespace part_entityStatePinataSquashParams_s
extern const Part kPart_entityStatePinataSquashParams_s{"entityStatePinataSquashParams_s", sizeof(part_entityStatePinataSquashParams_s::P), alignof(part_entityStatePinataSquashParams_s::P), 648, 4, part_entityStatePinataSquashParams_s::kMembers};

namespace part_entityStatePinataStandParams_s {
using P = ::detip::native::entity::entityStatePinataStandParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(state.params.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(state.params.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(state.params.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(state.params.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(state.params.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(state.netSyncCharacteristics, kU32, 1, 184),
    DETIP_OBJPARAMS_MEMBER(state.netSyncUnknown_BC, kU32, 1, 188),
    DETIP_OBJPARAMS_MEMBER(state.body, kRuntime, 4, 192),
    DETIP_OBJPARAMS_MEMBER(state.unknown_C4, kZero, 4, 196),
    DETIP_OBJPARAMS_MEMBER(movementType, kU32, 1, 200),
    DETIP_OBJPARAMS_MEMBER(standAnim, kChar, 32, 204),
    DETIP_OBJPARAMS_MEMBER(walkTransition.buttonState, kU32, 1, 236),
    DETIP_OBJPARAMS_MEMBER(walkTransition.stickTolerance, kF32, 1, 240),
    DETIP_OBJPARAMS_MEMBER(unknown_F4, kHex, 4, 244),
    DETIP_OBJPARAMS_MEMBER(tiptoeTransition.speedTolerance, kF32, 1, 248),
    DETIP_OBJPARAMS_MEMBER(unknown_FC, kZero, 4, 252),
};
}  // namespace part_entityStatePinataStandParams_s
extern const Part kPart_entityStatePinataStandParams_s{"entityStatePinataStandParams_s", sizeof(part_entityStatePinataStandParams_s::P), alignof(part_entityStatePinataStandParams_s::P), 256, 4, part_entityStatePinataStandParams_s::kMembers};

namespace part_entityStatePinataStrafeParams_s {
using P = ::detip::native::entity::entityStatePinataStrafeParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(state.params.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(state.params.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(state.params.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(state.params.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(state.params.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(state.netSyncCharacteristics, kU32, 1, 184),
    DETIP_OBJPARAMS_MEMBER(state.netSyncUnknown_BC, kU32, 1, 188),
    DETIP_OBJPARAMS_MEMBER(state.body, kRuntime, 4, 192),
    DETIP_OBJPARAMS_MEMBER(state.unknown_C4, kZero, 4, 196),
    DETIP_OBJPARAMS_MEMBER(standTransition.buttonState, kU32, 1, 200),
    DETIP_OBJPARAMS_MEMBER(unknown_CC, kZero, 4, 204),
};
}  // namespace part_entityStatePinataStrafeParams_s
extern const Part kPart_entityStatePinataStrafeParams_s{"entityStatePinataStrafeParams_s", sizeof(part_entityStatePinataStrafeParams_s::P), alignof(part_entityStatePinataStrafeParams_s::P), 208, 4, part_entityStatePinataStrafeParams_s::kMembers};

namespace part_entityStatePinataTestAnimParams_s {
using P = ::detip::native::entity::entityStatePinataTestAnimParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(state.params.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(state.params.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(state.params.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(state.params.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(state.params.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(state.netSyncCharacteristics, kU32, 1, 184),
    DETIP_OBJPARAMS_MEMBER(state.netSyncUnknown_BC, kU32, 1, 188),
    DETIP_OBJPARAMS_MEMBER(state.body, kRuntime, 4, 192),
    DETIP_OBJPARAMS_MEMBER(state.unknown_C4, kZero, 4, 196),
    DETIP_OBJPARAMS_MEMBER(standTransition.buttonState, kU32, 1, 200),
    DETIP_OBJPARAMS_MEMBER(standTransition.stickTolerance, kF32, 1, 204),
    DETIP_OBJPARAMS_MEMBER(standTransition.speedTolerance, kF32, 1, 208),
    DETIP_OBJPARAMS_MEMBER(unknown_D4, kZero, 4, 212),
};
}  // namespace part_entityStatePinataTestAnimParams_s
extern const Part kPart_entityStatePinataTestAnimParams_s{"entityStatePinataTestAnimParams_s", sizeof(part_entityStatePinataTestAnimParams_s::P), alignof(part_entityStatePinataTestAnimParams_s::P), 216, 4, part_entityStatePinataTestAnimParams_s::kMembers};

namespace part_entityStatePinataTiptoeParams_s {
using P = ::detip::native::entity::entityStatePinataTiptoeParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(state.params.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(state.params.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(state.params.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(state.params.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(state.params.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(state.netSyncCharacteristics, kU32, 1, 184),
    DETIP_OBJPARAMS_MEMBER(state.netSyncUnknown_BC, kU32, 1, 188),
    DETIP_OBJPARAMS_MEMBER(state.body, kRuntime, 4, 192),
    DETIP_OBJPARAMS_MEMBER(state.unknown_C4, kZero, 4, 196),
    DETIP_OBJPARAMS_MEMBER(tiptoeAnim, kChar, 32, 200),
    DETIP_OBJPARAMS_MEMBER(standTransition.buttonState, kU32, 1, 232),
    DETIP_OBJPARAMS_MEMBER(standTransition.stickTolerance, kF32, 1, 236),
    DETIP_OBJPARAMS_MEMBER(standTransition.speedTolerance, kF32, 1, 240),
    DETIP_OBJPARAMS_MEMBER(walkTransition.buttonState, kU32, 1, 244),
    DETIP_OBJPARAMS_MEMBER(walkTransition.stickTolerance, kF32, 1, 248),
    DETIP_OBJPARAMS_MEMBER(unknown_FC, kZero, 4, 252),
};
}  // namespace part_entityStatePinataTiptoeParams_s
extern const Part kPart_entityStatePinataTiptoeParams_s{"entityStatePinataTiptoeParams_s", sizeof(part_entityStatePinataTiptoeParams_s::P), alignof(part_entityStatePinataTiptoeParams_s::P), 256, 4, part_entityStatePinataTiptoeParams_s::kMembers};

namespace part_entityStatePinataTurnParams_s {
using P = ::detip::native::entity::entityStatePinataTurnParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(state.params.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(state.params.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(state.params.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(state.params.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(state.params.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(state.netSyncCharacteristics, kU32, 1, 184),
    DETIP_OBJPARAMS_MEMBER(state.netSyncUnknown_BC, kU32, 1, 188),
    DETIP_OBJPARAMS_MEMBER(state.body, kRuntime, 4, 192),
    DETIP_OBJPARAMS_MEMBER(state.unknown_C4, kZero, 4, 196),
    DETIP_OBJPARAMS_MEMBER(standTransition.buttonState, kU32, 1, 200),
    DETIP_OBJPARAMS_MEMBER(turnTolerance, kF32, 1, 204),
};
}  // namespace part_entityStatePinataTurnParams_s
extern const Part kPart_entityStatePinataTurnParams_s{"entityStatePinataTurnParams_s", sizeof(part_entityStatePinataTurnParams_s::P), alignof(part_entityStatePinataTurnParams_s::P), 208, 4, part_entityStatePinataTurnParams_s::kMembers};

namespace part_entityStatePinataWalkParams_s {
using P = ::detip::native::entity::entityStatePinataWalkParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(state.params.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(state.params.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(state.params.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(state.params.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(state.params.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(state.params.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(state.params.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(state.params.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(state.netSyncCharacteristics, kU32, 1, 184),
    DETIP_OBJPARAMS_MEMBER(state.netSyncUnknown_BC, kU32, 1, 188),
    DETIP_OBJPARAMS_MEMBER(state.body, kRuntime, 4, 192),
    DETIP_OBJPARAMS_MEMBER(state.unknown_C4, kZero, 4, 196),
    DETIP_OBJPARAMS_MEMBER(walkAnim, kChar, 32, 200),
    DETIP_OBJPARAMS_MEMBER(runAnim, kChar, 32, 232),
    DETIP_OBJPARAMS_MEMBER(unknown_108, kZero, 128, 264),
    DETIP_OBJPARAMS_MEMBER(standTransition.buttonState, kU32, 1, 392),
    DETIP_OBJPARAMS_MEMBER(standTransition.stickTolerance, kF32, 1, 396),
    DETIP_OBJPARAMS_MEMBER(standTransition.speedTolerance, kF32, 1, 400),
    DETIP_OBJPARAMS_MEMBER(unknown_194, kHex, 4, 404),
    DETIP_OBJPARAMS_MEMBER(tiptoeTransition.speedTolerance, kF32, 1, 408),
    DETIP_OBJPARAMS_MEMBER(unknown_19C, kZero, 4, 412),
    DETIP_OBJPARAMS_MEMBER(moveUsingCurrentYaw, kU32, 1, 416),
    DETIP_OBJPARAMS_MEMBER(movementType, kU32, 1, 420),
};
}  // namespace part_entityStatePinataWalkParams_s
extern const Part kPart_entityStatePinataWalkParams_s{"entityStatePinataWalkParams_s", sizeof(part_entityStatePinataWalkParams_s::P), alignof(part_entityStatePinataWalkParams_s::P), 424, 4, part_entityStatePinataWalkParams_s::kMembers};
// clang-format on

}  // namespace detip::native::assets::objparams
