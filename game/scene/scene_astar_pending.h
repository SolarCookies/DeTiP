#pragma once

// scene, native: what the A* area (scene_astar.cpp and scene_astar/) calls that has no native version yet. Declared
// only, with the guest symbol each stands for; they get their definitions when their modules or areas go native.
//
// A few are not guest functions but fields the original reads inline from structures that have no native layout yet
// (the avatar, its drawn model, a model's A* units, a region). They are declared as accessors with the guest offset the
// original reads. Declarations other pending headers already have are repeated here word for word, so this area does
// not pull in theirs.

#include <cstdint>

#include "game/astar/astar_types.h"
#include "game/db/db_types.h"
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_pinata_target.h"
#include "game/scene/scene_region.h"
#include "ml/ml_types.h"

namespace detip::native::model {

struct modelInst_s;  // an avatar's model

}  // namespace detip::native::model

namespace detip::native::scene {

struct sceneRegion_s;           // a region of the scene's regions
struct sceneRegionWorkspace_s;  // the scene's regions (scene_region_types.h)

}  // namespace detip::native::scene

namespace detip::native::app {

// appSceneIsThreadId(scene, id) (sub_821CACD0): whether the scene's thread id is id. (Also in scene_misc_pending.h.)
bool appSceneIsThreadId(const appScene_s* scene, int32_t id);

// appSceneGetThreadId(scene): the scene's thread id (app/app_scene.h).
int32_t appSceneGetThreadId(const appScene_s* scene);

// The scene's first background (pinatabgInst_s): its node at +1644 is 2400 into it; null when there is none. (Also in
// scene_obj_pending.h, bif_pending.h and fx_pending.h.)
avatar::avatarInst_s* appSceneGetFirstBackground(const appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::avatar {

// avatarInst_s fields read inline: its drawn model (+596) and its model asset (+600). (Also in bif_pending.h and
// actor_body_pending.h.)
model::modelInst_s* avatarInstGetModel(const avatarInst_s* avatar);
db::dbModel_s* avatarInstGetDbModel(const avatarInst_s* avatar);

}  // namespace detip::native::avatar

namespace detip::native::model {

// A drawn model's mask of the surfaces a volume of an id stands for (the word at +0x20 + 4 * id of the glModel_s). Read
// inline by the volume list occupancy callback.
uint32_t modelInstGetVolumeTypeMask(const modelInst_s* model, int32_t id);

}  // namespace detip::native::model

namespace detip::native::debug {

// dbFindChunk(chunk, mask, type, id) (sub_82200728, stage 1 game/debug): the next volume after chunk with a surface
// in mask, of the type (0 for any) and the id (-1 for any); null when none. (Also in db_pending.h.)
const db::dbModelVolume_s* dbFindChunk(const void* chunk, uint32_t mask, uint32_t type, uint32_t id);

}  // namespace detip::native::debug

namespace detip::native::scene {

// scene, another area (scene_region): not yet declared there.

// scene, another area (scene_pinata_target): not yet declared there.

}  // namespace detip::native::scene
