#pragma once

// entity strategy, native: what the animal message, interrupt, interrupt method table, interest, investigate reaction,
// directed and smash files call that is not native yet (one part of the module's pending declarations, gathered into
// entity_strategy_pending.h when the module is done). Each is declared with its stage 1 symbol; the accessors of fields
// other modules have not pinned yet say which guest offset they read.

#include <cstdint>

#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_feelings.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_happymeter.h"
#include "game/entity/entity_body_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_fight2.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_netcorrect.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/game/game.h"
#include "game/garden/garden.h"
#include "game/garden/garden_access.h"
#include "game/pinataobj/pinataobj.h"
#include "game/requirements/requirements.h"
#include "game/scene/scene_obj.h"
#include "game/support/support_avatar/support_avatar.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "ml/ml_rnd.h"
#include "ml/ml_types.h"
#include "ml/ml_vec_b1.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::actor {

struct actorMindInst_s;
struct actorMindPinataMemory_s;

}  // namespace detip::native::actor

namespace detip::native::astar {

struct aStarNodeList_s;
struct aStarSurfaceTable_s;

}  // namespace detip::native::astar

namespace detip::native::garden {

struct gardenMain_s;  // a garden's main workspace

}  // namespace detip::native::garden

namespace detip::native::scene {

struct sceneRegion_s;
struct sceneRegionWorkspace_s;
struct scenePinataFoodSource_s;

}  // namespace detip::native::scene

namespace detip::native::support {

struct supportPinataTagGroup_Unit_s;

}  // namespace detip::native::support

namespace detip::native::stats {

struct statsCommon_s;

}  // namespace detip::native::stats

namespace detip::native::avatar {

struct avatarInst_s;

// avatarPosGet(avatar, pos) (sub_821EBC08): the avatar's position. (As in avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

// avatarPosGetDistanceToAvatar(inst, other): native in game/avatar/avatar.h, which cannot be included beside
// actor_support.h yet (actor_body_pending.h declares avatarAnimTableGetAnimTableEntry and others with other types).
float avatarPosGetDistanceToAvatar(avatarInst_s* inst, avatarInst_s* other);

// A bif plant's weed special ability (+0x1130), which the investigate reaction reads inline of a sleeping plant.
// (Native in avatar_inst_fields.cpp, as in bif_pending.h.)
uint32_t* avatarInstGetBifPlantSpecialAbility(avatarInst_s* avatar);

}  // namespace detip::native::avatar

namespace detip::native::pinataactor {

// pinataactorStatsGetAggressionLevel(actor): native in game/pinataactor/pinataactor.h, declared here because that header
// cannot be included beside game/asset/asset.h yet (stats_pending.h, which it brings in, declares assetIdArrayAllocX
// with another return type).
int32_t pinataactorStatsGetAggressionLevel(avatar::avatarInst_s* actor);

}  // namespace detip::native::pinataactor

namespace detip::native::entity {

using avatar::avatarPosGet;

// meFindClose (sub_82547110) is native: game/scene/scene_pinata_foodsource.h.

// An entity avatar's stats (the reference at +2468 of a house, tree or toy pod, its +0).
stats::statsCommon_s* entityAvatarPinataGetStats(avatar::avatarInst_s* avatar);

// game/requirements and game/pinataobj.

// The asset reference of a label (gameAssetRefGetAid).

}  // namespace detip::native::entity
