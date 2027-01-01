#pragma once

// The house interiors' light (bedroom and mate room): the pre tiling draw each room runs before the frame's tiling,
// which draws the shadow buffers of the room's spot lights for the draw modes the room is lit with (5 and 6, see
// scene_pinata_lighting.cpp meSelectLightingEnvironment and the model shader's room light). Native in
// entity_scenecontrol_pinata_houseinterior_lighting.cpp.

namespace detip::native::scene {

struct sceneControlObjInst_s;

}  // namespace detip::native::scene

namespace detip::native::entity::scenecontrol {

// entitySceneControlPinataHouseInteriorBedroom_meInstPreTilingDraw(inst) (sub_823DB760): the bedroom's spot light
// shadow (draw mode 5), whatever the number of main lights.
void entitySceneControlPinataHouseInteriorBedroom_meInstPreTilingDraw(scene::sceneControlObjInst_s* inst);

// entitySceneControlPinataHouseInteriorMateRoom_meInstPreTilingDraw(inst) (sub_823DD8A8): the mate room's spot light
// shadow with one main light (draw mode 5), or its two spot lights' shadows with more (draw mode 6).
void entitySceneControlPinataHouseInteriorMateRoom_meInstPreTilingDraw(scene::sceneControlObjInst_s* inst);

}  // namespace detip::native::entity::scenecontrol
