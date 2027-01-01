#pragma once

// The judged show's light: the pre tiling draw the show runs before the frame's tiling (its class table's scene pass at
// +0xB4), which draws the shadow buffers of the show's spot lights for the draw modes it is lit with (5 and 6, see
// scene_pinata_lighting.cpp meSelectLightingEnvironment and the model shader's room light). Native in
// entity_scenecontrol_pinata_competitionshow_lighting.cpp.

namespace detip::native::scene {

struct sceneControlObjInst_s;

}  // namespace detip::native::scene

namespace detip::native::entity::scenecontrol {

// entitySceneControlPinataCompetitionShow_meInstPreTilingDraw(inst) (sub_823B8698): the main spot's shadow with one main
// light (draw mode 5), or the first two spots' shadows with more (draw mode 6).
void entitySceneControlPinataCompetitionShow_meInstPreTilingDraw(scene::sceneControlObjInst_s* inst);

}  // namespace detip::native::entity::scenecontrol
