// entity_avatar_pinata_bifplant_soil, native: the soil effect under a plant.

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_support.h"
#include "game/fx/fx.h"
#include "game/scene/scene_types.h"

namespace detip::native::entity {

namespace {

}  // namespace

// _entityAvatarPinataBifPlantInstSoilOn(inst, scale, tag): the soil effect of tag started where the plant stands (on
// the ground, turned as the plant, sized by its model and scale), unless it plays already.
void _entityAvatarPinataBifPlantInstSoilOn(avatar::avatarInst_s* inst, float scale, const char* tag) {
  entityAvatarPinataBifPlantInst_s* plant = BifPlantOf(inst);
  app::appScene_s* scene = inst->scene;
  if (plant->soilFx != -1) {
    return;
  }
  ml::mlVec pos;
  ml::mlRot_s rot;
  avatar::avatarPosGet(inst, &pos);
  avatar::avatarRotGetPYR(inst, &rot);
  avatar::dbOpCodeRunTime_s* runTime = avatar::avatarGetFxRunTime();
  runTime->flags = 5u;
  runTime->wp = {pos.x, 0.0f, pos.z};
  runTime->pyr = rot;
  const float size = inst->_model.scale.z * inst->scale.z;
  runTime->scale = size * scale;
  runTime->flags = avatar::kRunTimeHasWp | avatar::kRunTimeHasPYR | avatar::kRunTimeHasScale;
  uint8_t aid[avatar::kAidSize];
  asset::statsCommonGetStatsAidFromTag(tag, aid);
  plant->soilFx = fx::fxNextGenSceneExecAsset(&scene->fxNextGen, aid, runTime);
}
DETIP_NATIVE(sub_823106E8, _entityAvatarPinataBifPlantInstSoilOn);

}  // namespace detip::native::entity
