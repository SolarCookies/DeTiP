#pragma once

// generator, native: what the native seed generator calls that has no native version yet. Declared only, with the
// guest symbol or offset each stands for. The pinata tags, the game event and journal messages, the garden and the
// app scene come from the visitor generator's pending header, which declares them for both.

#include <cstdint>

#include "game/generator/generator_types.h"
#include "game/generator2/generator2_pending.h"  // support::supportPinataTagIsUsable, supportPinataMsg_Send_GameEvent, supportPinataMsg_Send_JournalEntryUnlock, garden::gardenMain_s, app::appScene_s
#include "game/scene/scene_fwd.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::scene {

// sceneControlFindControllerFromObjDefId(controllers, objDefId) (sub_8225E990): the controller of that object
// definition, or null.
sceneControl_s* sceneControlFindControllerFromObjDefId(sceneControlList_s* controllers, uint32_t objDefId);

}  // namespace detip::native::scene

namespace detip::native::app {

// The scene's controllers: the list at +236 of the scene. Read inline.
scene::sceneControlList_s* appSceneGetControllers(const appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::garden {

// The garden's Seedos controller at +19224 (0x4B18), null when it has none. Read inline.
scene::sceneControl_s* gardenMainGetSeedosController(const gardenMain_s* garden);

}  // namespace detip::native::garden

