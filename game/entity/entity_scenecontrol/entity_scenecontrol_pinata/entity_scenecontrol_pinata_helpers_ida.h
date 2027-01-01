#pragma once

// entity scenecontrol pinata helpers (from the IDB), native (stage 2): the room the garden's helper types have left
// (retail 0x823DA2C0 and 0x823DA328, never decompiled in stage 1
// game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_helpers.cpp, converted straight
// from the IDB).

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_helpers_types.h"
#include "game/garden/garden_types.h"

namespace detip::native::entity {

// In namespace entity as garden_pending.h declares them (the crate's, the slot machine's and support's pending headers
// declare them in garden).
uint32_t Space_823DA2C0(garden::gardenMain_s* garden);
uint32_t Space_823DA328(garden::gardenMain_s* garden, int32_t tag);

}  // namespace detip::native::entity

// ---------------------------------------------------------------------------------------------------------------------
// Pending: meGetIndexFromHelperTag (sub_823D9EA0) is native in entity_scenecontrol_pinata_helpers.cpp but inside its
// unnamed namespace; declared with its native signature until that file exports it. (As in
// support_pinata_world_pending.h.)
// ---------------------------------------------------------------------------------------------------------------------

namespace detip::native::entity::scenecontrol {

int32_t meGetIndexFromHelperTag(entitySceneControlPinataHelpersHelperTypeList_s* lists, int32_t tag);

}  // namespace detip::native::entity::scenecontrol
