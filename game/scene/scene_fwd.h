#pragma once

// scene, native: the names of the scene module's structures and of the other modules' structures it points at, so
// the scene's headers can point at each other's structures in any order. The structures themselves are in
// scene_types.h and the area headers it includes.

namespace detip::native::app {

struct appScene_s;  // the scene, sceneMainWorkspace_s in the beta (scene_types.h)

}  // namespace detip::native::app

namespace detip::native::avatar {

struct avatarInst_s;  // an object in the world (stage 1 game/avatar)

}  // namespace detip::native::avatar

namespace detip::native::garden {

struct gardenMain_s;  // the pinata garden (stage 1 game/garden)

}  // namespace detip::native::garden

namespace detip::native::generator2 {

struct generator2Generator_s;  // the animal generator (game/generator2)

}  // namespace detip::native::generator2

namespace detip::native::scene {

// The scene and the pinata game's workspace it holds (scene_types.h).
struct sceneMainPinataWorkspace_s;

// The scene's own workspaces and units, by area (the area headers).
struct sceneActionWorkspace_s;
struct sceneAStarWorkspace_s;
struct sceneControlWorkspace_s;
struct sceneControlObjInst_s;
struct sceneEffectsWorkspace_s;
struct sceneExtentWorkspace_s;
struct sceneFlagsWorkspace_s;
struct sceneLightWorkspace_s;
struct sceneLookAtWorkspace_s;
struct sceneLookAt_s;
struct sceneMainKillWorkspace_s;
struct sceneMainLoadWorkspace_s;
struct sceneMainLoadBackgroundWorkspace_s;
struct sceneMarkerWorkspace_s;
struct sceneMultiplayerWorkspace_s;
struct sceneObjWorkspace_s;
struct sceneObjDeflectWorkspace_s;
struct sceneObjHitWorkspace_s;
struct sceneObjHitWorkspaceMain_s;
struct scenePartitionWorkspace_s;
struct scenePartitionCubeWorkspace_s;
struct scenePartitionInst_s;
struct scenePathObjectWorkspace_s;
struct sceneRegionWorkspace_s;
struct sceneRegion_s;
struct sceneSkyDomeWorkspace_s;
struct sceneTargetWorkspace_s;
struct sceneTimerWorkspace_s;
struct sceneTimer_s;
struct sceneSfxWorkspace_s;
struct sceneSfxOneShotWorkspace_s;
struct sceneSfxUnit_s;
struct sceneStreamWorkspace_s;

// The pinata game's workspaces (the pinata area headers).
struct scenePinataAStarPPWorkspace_s;
struct scenePinataFoodSourceWorkspace_s;
struct scenePinataFoodSource_s;
struct scenePinataIMapWorkspace_s;
struct scenePinataLightingWorkspace_s;
struct scenePinataTargetWorkspace_s;

// The names stage 1 and the other native modules give the scene's workspaces. A header that needs one of these names
// includes this header; it never forward declares the name as a struct of its own, which would clash with the alias.
using sceneMainWorkspace_s = app::appScene_s;
using scenePinata_s = sceneMainPinataWorkspace_s;
using sceneAStar_s = sceneAStarWorkspace_s;
using sceneControlList_s = sceneControlWorkspace_s;
using sceneControl_s = sceneControlObjInst_s;
using sceneTime_s = sceneTimerWorkspace_s;
using sceneRegions_s = sceneRegionWorkspace_s;
using scenePathObjectSystem_s = scenePathObjectWorkspace_s;
using sceneSfx_s = sceneSfxWorkspace_s;
using scenePartitionCube_s = scenePartitionCubeWorkspace_s;
using scenePinataIMap_s = scenePinataIMapWorkspace_s;
using scenePinataTargetGroup_s = scenePinataTargetWorkspace_s;
using scenePinataFoodSources_s = scenePinataFoodSourceWorkspace_s;

}  // namespace detip::native::scene
