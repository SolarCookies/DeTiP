// The objparams records' member tables, avatar family (docs/native_install.md 10.4, Objparams): for each params
// struct below, every member an objparams asset's json gives or the asset holds, with where it is in the native struct
// and in the console's asset, for the objparams loader (objparams.cpp) and its check. Written by
// tools/detip/objparams_records/gen.py from the structs as they are; run it again when one changes.

#include <cstddef>
#include <utility>

#include "assets/loaders/objparams/objparams_members.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bag/entity_avatar_pinata_bag_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_biftree/entity_avatar_pinata_biftree_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bud/entity_avatar_pinata_bud_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cameratarget/entity_avatar_pinata_cameratarget_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_egg/entity_avatar_pinata_egg_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_flowerhead/entity_avatar_pinata_flowerhead_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fruit/entity_avatar_pinata_fruit_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_houseblock/entity_avatar_pinata_houseblock_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_money/entity_avatar_pinata_money_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce/entity_avatar_pinata_produce_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_prop/entity_avatar_pinata_prop_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed/entity_avatar_pinata_seed_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_slotmachine/entity_avatar_pinata_slotmachine_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_sweet/entity_avatar_pinata_sweet_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_trap/entity_avatar_pinata_trap_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_vegetable/entity_avatar_pinata_vegetable_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_wateringcan_types.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"

namespace detip::native::assets::objparams {

// clang-format off
namespace part_avatarParams_s {
using P = ::detip::native::avatar::avatarParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(objParams.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(objParams.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(objParams.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(objParams.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(objParams.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(objParams.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(objParams.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(objParams.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(objParams.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(objParams.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(objParams.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(objParams.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(objParams.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(objParams.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(objParams.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(objParams.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(objParams.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(objParams.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(objParams.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(objParams.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(position.x, kF32, 1, 184),
    DETIP_OBJPARAMS_MEMBER(position.y, kF32, 1, 188),
    DETIP_OBJPARAMS_MEMBER(position.z, kF32, 1, 192),
    DETIP_OBJPARAMS_MEMBER(rotation.p, kF32, 1, 196),
    DETIP_OBJPARAMS_MEMBER(rotation.y, kF32, 1, 200),
    DETIP_OBJPARAMS_MEMBER(rotation.r, kF32, 1, 204),
    DETIP_OBJPARAMS_MEMBER(scale, kF32, 1, 208),
    DETIP_OBJPARAMS_MEMBER(modelScale, kF32, 1, 212),
    DETIP_OBJPARAMS_MEMBER(modelAid, kAid, 1, 216),
    DETIP_OBJPARAMS_MEMBER(skeletonAid, kAid, 1, 224),
    DETIP_OBJPARAMS_MEMBER(animAid, kAid, 1, 232),
    DETIP_OBJPARAMS_MEMBER(animName, kU8, 8, 240),
    DETIP_OBJPARAMS_MEMBER(animTableAid, kAid, 1, 248),
    DETIP_OBJPARAMS_MEMBER(calloutAid, kAid, 1, 256),
    DETIP_OBJPARAMS_MEMBER(emitterAid, kAid, 1, 264),
    DETIP_OBJPARAMS_MEMBER(emitterJoint, kU16, 1, 272),
    DETIP_OBJPARAMS_MEMBER(unknown_112, kZero, 6, 274),
    DETIP_OBJPARAMS_MEMBER(markerUniqueId, kU16, 1, 280),
    DETIP_OBJPARAMS_MEMBER(markerChildId, kU16, 1, 282),
    DETIP_OBJPARAMS_MEMBER(shadowType, kI32, 1, 284),
    DETIP_OBJPARAMS_MEMBER(unknown_120, kZero, 4, 288),
    DETIP_OBJPARAMS_MEMBER(netSyncType, kU32, 1, 292),
    DETIP_OBJPARAMS_MEMBER(expressions[0].aid, kAid, 1, 296),
    DETIP_OBJPARAMS_MEMBER(expressions[0].blendTime, kF32, 1, 304),
    DETIP_OBJPARAMS_MEMBER(expressions[1].aid, kAid, 1, 312),
    DETIP_OBJPARAMS_MEMBER(expressions[1].blendTime, kF32, 1, 320),
    DETIP_OBJPARAMS_MEMBER(expressions[2].aid, kAid, 1, 328),
    DETIP_OBJPARAMS_MEMBER(expressions[2].blendTime, kF32, 1, 336),
    DETIP_OBJPARAMS_MEMBER(expressions[3].aid, kAid, 1, 344),
    DETIP_OBJPARAMS_MEMBER(expressions[3].blendTime, kF32, 1, 352),
    DETIP_OBJPARAMS_MEMBER(expressions[4].aid, kAid, 1, 360),
    DETIP_OBJPARAMS_MEMBER(expressions[4].blendTime, kF32, 1, 368),
    DETIP_OBJPARAMS_MEMBER(expressions[5].aid, kAid, 1, 376),
    DETIP_OBJPARAMS_MEMBER(expressions[5].blendTime, kF32, 1, 384),
    DETIP_OBJPARAMS_MEMBER(expressions[6].aid, kAid, 1, 392),
    DETIP_OBJPARAMS_MEMBER(expressions[6].blendTime, kF32, 1, 400),
    DETIP_OBJPARAMS_MEMBER(expressions[7].aid, kAid, 1, 408),
    DETIP_OBJPARAMS_MEMBER(expressions[7].blendTime, kF32, 1, 416),
    DETIP_OBJPARAMS_MEMBER(expressions[8].aid, kAid, 1, 424),
    DETIP_OBJPARAMS_MEMBER(expressions[8].blendTime, kF32, 1, 432),
    DETIP_OBJPARAMS_MEMBER(expressions[9].aid, kAid, 1, 440),
    DETIP_OBJPARAMS_MEMBER(expressions[9].blendTime, kF32, 1, 448),
};
}  // namespace part_avatarParams_s
extern const Part kPart_avatarParams_s{"avatarParams_s", sizeof(part_avatarParams_s::P), alignof(part_avatarParams_s::P), 456, 8, part_avatarParams_s::kMembers};

namespace part_entityAvatarPinataBagParams_s {
using P = ::detip::native::entity::entityAvatarPinataBagParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(displayHeight, kF32, 1, 0),
    DETIP_OBJPARAMS_MEMBER(fertiliseRadius, kF32, 1, 4),
    DETIP_OBJPARAMS_MEMBER(animSpeed, kF32, 1, 8),
    DETIP_OBJPARAMS_MEMBER(unknown_274, kZero, 4, 12),
    DETIP_OBJPARAMS_MEMBER(fx, kAid, 1, 16),
    DETIP_OBJPARAMS_MEMBER(texture, kChar, 128, 24),
};
}  // namespace part_entityAvatarPinataBagParams_s
extern const Part kPart_entityAvatarPinataBagParams_s{"entityAvatarPinataBagParams_s", sizeof(part_entityAvatarPinataBagParams_s::P), alignof(part_entityAvatarPinataBagParams_s::P), 152, 4, part_entityAvatarPinataBagParams_s::kMembers};

namespace part_entityAvatarPinataBifPlantParams_s {
using P = ::detip::native::entity::entityAvatarPinataBifPlantParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(unknown_268, kChar, 128, 0),
};
}  // namespace part_entityAvatarPinataBifPlantParams_s
extern const Part kPart_entityAvatarPinataBifPlantParams_s{"entityAvatarPinataBifPlantParams_s", sizeof(part_entityAvatarPinataBifPlantParams_s::P), alignof(part_entityAvatarPinataBifPlantParams_s::P), 128, 1, part_entityAvatarPinataBifPlantParams_s::kMembers};

namespace part_entityAvatarPinataBifTreeParams_s {
using P = ::detip::native::entity::entityAvatarPinataBifTreeParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(name, kChar, 128, 0),
};
}  // namespace part_entityAvatarPinataBifTreeParams_s
extern const Part kPart_entityAvatarPinataBifTreeParams_s{"entityAvatarPinataBifTreeParams_s", sizeof(part_entityAvatarPinataBifTreeParams_s::P), alignof(part_entityAvatarPinataBifTreeParams_s::P), 128, 1, part_entityAvatarPinataBifTreeParams_s::kMembers};

namespace part_entityAvatarPinataBudParams_s {
using P = ::detip::native::entity::entityAvatarPinataBudParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(squashAsset, kChar, 128, 0),
    DETIP_OBJPARAMS_MEMBER(wobbleAsset, kChar, 128, 128),
};
}  // namespace part_entityAvatarPinataBudParams_s
extern const Part kPart_entityAvatarPinataBudParams_s{"entityAvatarPinataBudParams_s", sizeof(part_entityAvatarPinataBudParams_s::P), alignof(part_entityAvatarPinataBudParams_s::P), 256, 1, part_entityAvatarPinataBudParams_s::kMembers};

namespace part_entityAvatarPinataCompetitorParams_s {
using P = ::detip::native::entity::entityAvatarPinataCompetitorParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(avatar.objParams.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(avatar.objParams.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(avatar.objParams.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(avatar.objParams.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(avatar.objParams.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(avatar.objParams.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(avatar.objParams.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(avatar.objParams.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(avatar.objParams.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(avatar.objParams.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(avatar.objParams.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(avatar.objParams.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(avatar.objParams.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(avatar.objParams.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(avatar.objParams.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(avatar.objParams.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(avatar.objParams.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(avatar.objParams.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(avatar.objParams.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(avatar.objParams.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(avatar.position.x, kF32, 1, 184),
    DETIP_OBJPARAMS_MEMBER(avatar.position.y, kF32, 1, 188),
    DETIP_OBJPARAMS_MEMBER(avatar.position.z, kF32, 1, 192),
    DETIP_OBJPARAMS_MEMBER(avatar.rotation.p, kF32, 1, 196),
    DETIP_OBJPARAMS_MEMBER(avatar.rotation.y, kF32, 1, 200),
    DETIP_OBJPARAMS_MEMBER(avatar.rotation.r, kF32, 1, 204),
    DETIP_OBJPARAMS_MEMBER(avatar.scale, kF32, 1, 208),
    DETIP_OBJPARAMS_MEMBER(avatar.modelScale, kF32, 1, 212),
    DETIP_OBJPARAMS_MEMBER(avatar.modelAid, kAid, 1, 216),
    DETIP_OBJPARAMS_MEMBER(avatar.skeletonAid, kAid, 1, 224),
    DETIP_OBJPARAMS_MEMBER(avatar.animAid, kAid, 1, 232),
    DETIP_OBJPARAMS_MEMBER(avatar.animName, kU8, 8, 240),
    DETIP_OBJPARAMS_MEMBER(avatar.animTableAid, kAid, 1, 248),
    DETIP_OBJPARAMS_MEMBER(avatar.calloutAid, kAid, 1, 256),
    DETIP_OBJPARAMS_MEMBER(avatar.emitterAid, kAid, 1, 264),
    DETIP_OBJPARAMS_MEMBER(avatar.emitterJoint, kU16, 1, 272),
    DETIP_OBJPARAMS_MEMBER(avatar.unknown_112, kZero, 6, 274),
    DETIP_OBJPARAMS_MEMBER(avatar.markerUniqueId, kU16, 1, 280),
    DETIP_OBJPARAMS_MEMBER(avatar.markerChildId, kU16, 1, 282),
    DETIP_OBJPARAMS_MEMBER(avatar.shadowType, kI32, 1, 284),
    DETIP_OBJPARAMS_MEMBER(avatar.unknown_120, kZero, 4, 288),
    DETIP_OBJPARAMS_MEMBER(avatar.netSyncType, kU32, 1, 292),
    DETIP_OBJPARAMS_MEMBER(avatar.expressions[0].aid, kAid, 1, 296),
    DETIP_OBJPARAMS_MEMBER(avatar.expressions[0].blendTime, kF32, 1, 304),
    DETIP_OBJPARAMS_MEMBER(avatar.expressions[1].aid, kAid, 1, 312),
    DETIP_OBJPARAMS_MEMBER(avatar.expressions[1].blendTime, kF32, 1, 320),
    DETIP_OBJPARAMS_MEMBER(avatar.expressions[2].aid, kAid, 1, 328),
    DETIP_OBJPARAMS_MEMBER(avatar.expressions[2].blendTime, kF32, 1, 336),
    DETIP_OBJPARAMS_MEMBER(avatar.expressions[3].aid, kAid, 1, 344),
    DETIP_OBJPARAMS_MEMBER(avatar.expressions[3].blendTime, kF32, 1, 352),
    DETIP_OBJPARAMS_MEMBER(avatar.expressions[4].aid, kAid, 1, 360),
    DETIP_OBJPARAMS_MEMBER(avatar.expressions[4].blendTime, kF32, 1, 368),
    DETIP_OBJPARAMS_MEMBER(avatar.expressions[5].aid, kAid, 1, 376),
    DETIP_OBJPARAMS_MEMBER(avatar.expressions[5].blendTime, kF32, 1, 384),
    DETIP_OBJPARAMS_MEMBER(avatar.expressions[6].aid, kAid, 1, 392),
    DETIP_OBJPARAMS_MEMBER(avatar.expressions[6].blendTime, kF32, 1, 400),
    DETIP_OBJPARAMS_MEMBER(avatar.expressions[7].aid, kAid, 1, 408),
    DETIP_OBJPARAMS_MEMBER(avatar.expressions[7].blendTime, kF32, 1, 416),
    DETIP_OBJPARAMS_MEMBER(avatar.expressions[8].aid, kAid, 1, 424),
    DETIP_OBJPARAMS_MEMBER(avatar.expressions[8].blendTime, kF32, 1, 432),
    DETIP_OBJPARAMS_MEMBER(avatar.expressions[9].aid, kAid, 1, 440),
    DETIP_OBJPARAMS_MEMBER(avatar.expressions[9].blendTime, kF32, 1, 448),
    DETIP_OBJPARAMS_MEMBER(race.tag, kI32, 1, 456),
    DETIP_OBJPARAMS_MEMBER(race.mode, kU32, 1, 460),
    DETIP_OBJPARAMS_MEMBER(race.padIndex, kZero, 4, 464),
    DETIP_OBJPARAMS_MEMBER(race.tuning, kRuntime, 4, 468),
    DETIP_OBJPARAMS_MEMBER(race.race, kRuntime, 4, 472),
    DETIP_OBJPARAMS_MEMBER(race.laneParamA, kU32, 1, 476),
    DETIP_OBJPARAMS_MEMBER(race.laneParamB, kU32, 1, 480),
    DETIP_OBJPARAMS_MEMBER(race.user, kU8, 1, 484),
    DETIP_OBJPARAMS_MEMBER(race.unknown_1E5, kZero, 3, 485),
    DETIP_OBJPARAMS_MEMBER(race.slot, kU32, 1, 488),
    DETIP_OBJPARAMS_MEMBER(race.role, kU32, 1, 492),
    DETIP_OBJPARAMS_MEMBER(race.animSpeeds, kRuntime, 4, 496),
    DETIP_OBJPARAMS_MEMBER(unknown_1F4, kZero, 4, 500),
    DETIP_OBJPARAMS_MEMBER(iconAid, kAid, 1, 504),
    DETIP_OBJPARAMS_MEMBER(emitterAids, kAid, 6, 512),
};
}  // namespace part_entityAvatarPinataCompetitorParams_s
extern const Part kPart_entityAvatarPinataCompetitorParams_s{"entityAvatarPinataCompetitorParams_s", sizeof(part_entityAvatarPinataCompetitorParams_s::P), alignof(part_entityAvatarPinataCompetitorParams_s::P), 560, 8, part_entityAvatarPinataCompetitorParams_s::kMembers};

namespace part_entityAvatarPinataEggParams_s {
using P = ::detip::native::entity::entityAvatarPinataEggParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(unknown_268, kZero, 8, 0),
};
}  // namespace part_entityAvatarPinataEggParams_s
extern const Part kPart_entityAvatarPinataEggParams_s{"entityAvatarPinataEggParams_s", sizeof(part_entityAvatarPinataEggParams_s::P), alignof(part_entityAvatarPinataEggParams_s::P), 8, 1, part_entityAvatarPinataEggParams_s::kMembers};

namespace part_entityAvatarPinataFlowerHeadParams_s {
using P = ::detip::native::entity::entityAvatarPinataFlowerHeadParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(squashAsset, kChar, 128, 0),
    DETIP_OBJPARAMS_MEMBER(wobbleAsset, kChar, 128, 128),
};
}  // namespace part_entityAvatarPinataFlowerHeadParams_s
extern const Part kPart_entityAvatarPinataFlowerHeadParams_s{"entityAvatarPinataFlowerHeadParams_s", sizeof(part_entityAvatarPinataFlowerHeadParams_s::P), alignof(part_entityAvatarPinataFlowerHeadParams_s::P), 256, 1, part_entityAvatarPinataFlowerHeadParams_s::kMembers};

namespace part_entityAvatarPinataFruitParams_s {
using P = ::detip::native::entity::entityAvatarPinataFruitParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(squashAsset, kChar, 128, 0),
    DETIP_OBJPARAMS_MEMBER(wobbleAsset, kChar, 128, 128),
};
}  // namespace part_entityAvatarPinataFruitParams_s
extern const Part kPart_entityAvatarPinataFruitParams_s{"entityAvatarPinataFruitParams_s", sizeof(part_entityAvatarPinataFruitParams_s::P), alignof(part_entityAvatarPinataFruitParams_s::P), 256, 1, part_entityAvatarPinataFruitParams_s::kMembers};

namespace part_entityAvatarPinataHouseBlockParams_s {
using P = ::detip::native::entity::entityAvatarPinataHouseBlockParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(fxExplodeAid, kChar, 128, 0),
};
}  // namespace part_entityAvatarPinataHouseBlockParams_s
extern const Part kPart_entityAvatarPinataHouseBlockParams_s{"entityAvatarPinataHouseBlockParams_s", sizeof(part_entityAvatarPinataHouseBlockParams_s::P), alignof(part_entityAvatarPinataHouseBlockParams_s::P), 128, 1, part_entityAvatarPinataHouseBlockParams_s::kMembers};

namespace part_entityAvatarPinataMoneyParams_s {
using P = ::detip::native::entity::entityAvatarPinataMoneyParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(tuning.collectRate, kF32, 1, 0),
    DETIP_OBJPARAMS_MEMBER(tuning.collectDistance, kF32, 1, 4),
    DETIP_OBJPARAMS_MEMBER(tuning.pickUpDistance, kF32, 1, 8),
    DETIP_OBJPARAMS_MEMBER(tuning.disappearHeight, kF32, 1, 12),
    DETIP_OBJPARAMS_MEMBER(flareTexture, kAid, 1, 16),
};
}  // namespace part_entityAvatarPinataMoneyParams_s
extern const Part kPart_entityAvatarPinataMoneyParams_s{"entityAvatarPinataMoneyParams_s", sizeof(part_entityAvatarPinataMoneyParams_s::P), alignof(part_entityAvatarPinataMoneyParams_s::P), 24, 8, part_entityAvatarPinataMoneyParams_s::kMembers};

namespace part_entityAvatarPinataProduceParams_s {
using P = ::detip::native::entity::entityAvatarPinataProduceParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(squashAsset, kChar, 128, 0),
    DETIP_OBJPARAMS_MEMBER(wobbleAsset, kChar, 128, 128),
};
}  // namespace part_entityAvatarPinataProduceParams_s
extern const Part kPart_entityAvatarPinataProduceParams_s{"entityAvatarPinataProduceParams_s", sizeof(part_entityAvatarPinataProduceParams_s::P), alignof(part_entityAvatarPinataProduceParams_s::P), 256, 1, part_entityAvatarPinataProduceParams_s::kMembers};

namespace part_entityAvatarPinataPropParams_s {
using P = ::detip::native::entity::entityAvatarPinataPropParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(vibration, kF32, 42, 0),
    DETIP_OBJPARAMS_MEMBER(moveRise, kF32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(moveSpline, kF32, 42, 172),
    DETIP_OBJPARAMS_MEMBER(unknown_3BC, kZero, 4, 340),
};
}  // namespace part_entityAvatarPinataPropParams_s
extern const Part kPart_entityAvatarPinataPropParams_s{"entityAvatarPinataPropParams_s", sizeof(part_entityAvatarPinataPropParams_s::P), alignof(part_entityAvatarPinataPropParams_s::P), 344, 4, part_entityAvatarPinataPropParams_s::kMembers};

namespace part_entityAvatarPinataSeedParams_s {
using P = ::detip::native::entity::entityAvatarPinataSeedParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(squashAsset, kChar, 128, 0),
    DETIP_OBJPARAMS_MEMBER(wobbleAsset, kChar, 128, 128),
};
}  // namespace part_entityAvatarPinataSeedParams_s
extern const Part kPart_entityAvatarPinataSeedParams_s{"entityAvatarPinataSeedParams_s", sizeof(part_entityAvatarPinataSeedParams_s::P), alignof(part_entityAvatarPinataSeedParams_s::P), 256, 1, part_entityAvatarPinataSeedParams_s::kMembers};

namespace part_entityAvatarPinataSlotMachineParams_s {
using P = ::detip::native::entity::entityAvatarPinataSlotMachineParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(textureDefault, kAid, 1, 0),
    DETIP_OBJPARAMS_MEMBER(textureBack, kAid, 1, 8),
    DETIP_OBJPARAMS_MEMBER(textureFrame, kAid, 1, 16),
    DETIP_OBJPARAMS_MEMBER(unknown_280, kHex, 8, 24),
    DETIP_OBJPARAMS_MEMBER(textureSlotA, kAid, 1, 32),
    DETIP_OBJPARAMS_MEMBER(textureSlotB, kAid, 1, 40),
    DETIP_OBJPARAMS_MEMBER(textureSlotC, kAid, 1, 48),
    DETIP_OBJPARAMS_MEMBER(aids, kAid, 4, 56),
    DETIP_OBJPARAMS_MEMBER(kindAids, kAid, 45, 88),
    DETIP_OBJPARAMS_MEMBER(aidsB, kAid, 2, 448),
};
}  // namespace part_entityAvatarPinataSlotMachineParams_s
extern const Part kPart_entityAvatarPinataSlotMachineParams_s{"entityAvatarPinataSlotMachineParams_s", sizeof(part_entityAvatarPinataSlotMachineParams_s::P), alignof(part_entityAvatarPinataSlotMachineParams_s::P), 464, 1, part_entityAvatarPinataSlotMachineParams_s::kMembers};

namespace part_entityAvatarPinataSweetParams_s {
using P = ::detip::native::entity::entityAvatarPinataSweetParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(init.velocity.x, kF32, 1, 0),
    DETIP_OBJPARAMS_MEMBER(init.velocity.y, kF32, 1, 4),
    DETIP_OBJPARAMS_MEMBER(init.velocity.z, kF32, 1, 8),
    DETIP_OBJPARAMS_MEMBER(init.spin.p, kF32, 1, 12),
    DETIP_OBJPARAMS_MEMBER(init.spin.y, kF32, 1, 16),
    DETIP_OBJPARAMS_MEMBER(init.spin.r, kF32, 1, 20),
    DETIP_OBJPARAMS_MEMBER(init.squashAid, kChar, 128, 24),
};
}  // namespace part_entityAvatarPinataSweetParams_s
extern const Part kPart_entityAvatarPinataSweetParams_s{"entityAvatarPinataSweetParams_s", sizeof(part_entityAvatarPinataSweetParams_s::P), alignof(part_entityAvatarPinataSweetParams_s::P), 152, 4, part_entityAvatarPinataSweetParams_s::kMembers};

namespace part_entityAvatarPinataToyParams_s {
using P = ::detip::native::entity::entityAvatarPinataToyParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(squashAsset, kChar, 128, 0),
    DETIP_OBJPARAMS_MEMBER(wobbleAsset, kChar, 128, 128),
};
}  // namespace part_entityAvatarPinataToyParams_s
extern const Part kPart_entityAvatarPinataToyParams_s{"entityAvatarPinataToyParams_s", sizeof(part_entityAvatarPinataToyParams_s::P), alignof(part_entityAvatarPinataToyParams_s::P), 256, 1, part_entityAvatarPinataToyParams_s::kMembers};

namespace part_entityAvatarPinataVegetableParams_s {
using P = ::detip::native::entity::entityAvatarPinataVegetableParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(squashAsset, kChar, 128, 0),
    DETIP_OBJPARAMS_MEMBER(wobbleAsset, kChar, 128, 128),
};
}  // namespace part_entityAvatarPinataVegetableParams_s
extern const Part kPart_entityAvatarPinataVegetableParams_s{"entityAvatarPinataVegetableParams_s", sizeof(part_entityAvatarPinataVegetableParams_s::P), alignof(part_entityAvatarPinataVegetableParams_s::P), 256, 1, part_entityAvatarPinataVegetableParams_s::kMembers};

namespace part_entityAvatarPinataWateringCanParams_s {
using P = ::detip::native::entity::entityAvatarPinataWateringCanParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(darkenGroundTexture, kChar, 128, 0),
};
}  // namespace part_entityAvatarPinataWateringCanParams_s
extern const Part kPart_entityAvatarPinataWateringCanParams_s{"entityAvatarPinataWateringCanParams_s", sizeof(part_entityAvatarPinataWateringCanParams_s::P), alignof(part_entityAvatarPinataWateringCanParams_s::P), 128, 1, part_entityAvatarPinataWateringCanParams_s::kMembers};

namespace part_pinataavatarParams_s {
using P = ::detip::native::pinataavatar::pinataavatarParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(juice.tag, kI32, 1, 0),
    DETIP_OBJPARAMS_MEMBER(juice.creationPlayedTime, kF32, 1, 4),
    DETIP_OBJPARAMS_MEMBER(juice.age, kF32, 1, 8),
    DETIP_OBJPARAMS_MEMBER(juice.owner, kI32, 1, 12),
    DETIP_OBJPARAMS_MEMBER(juice.creator, kRuntime, 4, 16),
    DETIP_OBJPARAMS_MEMBER(juice.pickedUpBy, kRuntime, 4, 20),
    DETIP_OBJPARAMS_MEMBER(juice.pickingUp, kRuntime, 4, 24),
    DETIP_OBJPARAMS_MEMBER(juice.gameScale, kF32, 1, 28),
    DETIP_OBJPARAMS_MEMBER(unknown_1E8, kChar, 128, 32),
};
}  // namespace part_pinataavatarParams_s
extern const Part kPart_pinataavatarParams_s{"pinataavatarParams_s", sizeof(part_pinataavatarParams_s::P), alignof(part_pinataavatarParams_s::P), 160, 4, part_pinataavatarParams_s::kMembers};
// clang-format on

}  // namespace detip::native::assets::objparams
