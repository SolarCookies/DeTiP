#pragma once

// entity_scenecontrol_pinata_ruffians_appeartable, native: the ruffians' appear table and the profile shop load
// controller's constructor and tick (each marked with its guest symbol where it is defined).

#include <cstdint>

#include "game/ds/ds_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_play_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians_types.h"
#include "game/scene/scene_control_types.h"

namespace detip::native::entity::scenecontrol {

// The profile shop load controller's constructor and tick (its class table is entity_scenecontrol_pinata_play.cpp's).
int32_t entitySceneControlPinataProfileShopLoad_meInstConstruct(entitySceneControlPinataProfileShopLoadInst_s* inst);
void entitySceneControlPinataProfileShopLoad_meEnterShop(entitySceneControlPinataProfileShopLoadInst_s* inst);

// The appear table: a list of entitySceneControlPinataRuffiansAppearParams_s.
void entitySceneControlPinataRuffiansAppearTableInit(const char* aid, ds::dsList2_s* list);
entitySceneControlPinataRuffiansAppearParams_s* entitySceneControlPinataRuffiansAppearTableGetCurrentAppearParams(ds::dsList2_s* table);
uint32_t entitySceneControlPinataRuffiansAppearTableGetNumberOfRuffiansToAppear(const entitySceneControlPinataRuffiansAppearParams_s* params);
int32_t entitySceneControlPinataRuffiansAppearTableGetTypeOfRuffiansToAppear(const entitySceneControlPinataRuffiansAppearParams_s* params);

}  // namespace detip::native::entity::scenecontrol
