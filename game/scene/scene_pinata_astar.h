#pragma once

// scene, native: the functions of the pinata path finding area of the scene module (scene_pinata_astar.cpp,
// scene_pinata_astar/, scene_pinata_imap.cpp, scene_pinata_imap/, scene_pinata_trigger.cpp), by the source file they
// mirror. Each is marked with its guest symbol where it is defined.
//
// The proximity workspace (scenePinataAStarPPWorkspace_s) keeps the pinata game's A* graph's free space radii: every
// solid node adds weights to the proximity counts of the nodes around it, the nodes whose counts change are marked
// dirty, and each scene tick the dirty nodes' radii are set from their proximity levels. The passability map
// (scenePinataIMapWorkspace_s) logs the cells whose passability may have changed and resets them each tick. The
// triggers (scenePinataTriggerWorkspace_s) are spheres around avatars that tell both sides when a trigger avatar enters
// or leaves one.

#include <cstdint>

#include "game/astar/astar_types.h"
#include "game/imap/imap_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_pinata_astar_types.h"
#include "ml/ml_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::scene {

// What scenePinataForEachAvatarOfDefinition calls for each avatar: the avatar and the data it was given (the original's
// callers pass message senders, supportPinataMsg_Send_EggHatched and supportPinataMsg_Send_LeaveGarden).
using scenePinataAvatarCallback = void (*)(avatar::avatarInst_s* avatar, avatar::avatarInst_s* data);

// scene_pinata_astar.cpp
void sceneMainPinataAStarDirtyNodeList(scenePinataAStarPPWorkspace_s* pp, const astar::aStarNodeList_s* nodeList, uint32_t representation, uint32_t increment);  // solid nodes' maps applied
void meApplyProximityMapOwnLayer(scenePinataAStarPPWorkspace_s* pp, const astar::aStarData_s* data, int32_t node, uint32_t increment);  // the 7 by 7 map, clipped
void sceneMainPinataAStarFlushDirtyNodesToAStar(scenePinataAStarPPWorkspace_s* pp);  // dirty nodes' radii set, the list emptied
void sceneMainPinataAStarPathObjectNodeListPreRelease(app::appScene_s* scene, astar::aStarNodeList_s* list, uint32_t representation);  // a path object's maps taken off
void sceneMainPinataAStarPathObjectNodeListUpdated(app::appScene_s* scene, astar::aStarNodeList_s* list, uint32_t representation);     // a path object's maps applied
int32_t scenePinataForEachAvatarOfDefinition(uint32_t definition, scenePinataAvatarCallback callback, avatar::avatarInst_s* data);  // how many were called
void scenePinataAStarFunctionAddressInstall();  // native only: the two path object callbacks a save points to

// scene_pinata_astar/scene_pinata_astar_pp.cpp
const scenePinataAStarPPTables_s* scenePinataAStarPPGetTables();  // native only: the weight tables at 0x820DA134
void meApplyProximityMapSafetyBorder(scenePinataAStarPPWorkspace_s* pp, uint32_t layer, int32_t sizeX, int32_t sizeZ, const uint32_t* table, uint32_t rings, astar::aStarData_s* graph, const astar::aStarData_s* data);
uint32_t _sceneMainPinataAStarPPFlushDirtyNodesToAStar(const astar::aStarData_s* data, int32_t node);  // the node's proximity level, 0 for none
void meApplyProximityMapStandard(scenePinataAStarPPWorkspace_s* pp, const astar::aStarData_s* data, int32_t node, uint32_t amount, uint32_t increment);  // one cell's weight, the node marked dirty
void _sceneMainPinataAStarPPDirtyNodeList(scenePinataAStarPPWorkspace_s* pp, const astar::aStarData_s* data, int32_t node, uint32_t increment);  // the full 7 by 7 map
void meApplyProximityMapStep(scenePinataAStarPPWorkspace_s* pp, const astar::aStarData_s* data, int32_t node, uint32_t direction, uint32_t increment);
void meApplyProximityMapLayerChangeAtEdge(scenePinataAStarPPWorkspace_s* pp, const astar::aStarData_s* data, int32_t node, int32_t from, uint32_t increment);
void meApplyProximityMapLayerChange(scenePinataAStarPPWorkspace_s* pp, const astar::aStarData_s* data, int32_t node, int32_t from, uint32_t increment);
void meApplyProximityMapNeighbour(scenePinataAStarPPWorkspace_s* pp, const astar::aStarData_s* data, int32_t node, int32_t neighbour, uint32_t increment);
void meApplyProximityMapLayerChanges(scenePinataAStarPPWorkspace_s* pp, const astar::aStarData_s* data, int32_t node, uint32_t increment);
void meInitialiseFreespaceForAStarSafetyHits(scenePinataAStarPPWorkspace_s* pp);  // the garden's safety borders and solid nodes
void _scenePinataAStarPPInit(scenePinataAStarPPWorkspace_s* aStar, app::appScene_s* scene);  // the workspace over the scene's graph

// scene_pinata_imap.cpp
void meAddCellToDirtyList(scenePinataIMapWorkspace_s* imap, const imap::imapCoord_s* cell);
int32_t scenePinataIMapWorkspace_Serialise(serialise::serialiseStream_s* stream, scenePinataIMapWorkspace_s* imap);
void scenePinataIMapTick(scenePinataIMapWorkspace_s* imap);  // the logged cells reset to fully passable
void scenePinataIMapLogPassibilityDirtyDonut(scenePinataIMapWorkspace_s* imap, const ml::mlVec* pos, float innerRadius, float radius);
void scenePinataIMapLogPassibilityDirtyXZBox(scenePinataIMapWorkspace_s* imap, const ml::mlVec* min, const ml::mlVec* max);
void scenePinataIMapGetCellPassability(scenePinataIMapWorkspace_s* imap, uint32_t cell, float* entry, float* crossing);

// The map's first word: nonzero once the workspace has its map (other modules read it inline).
inline uint32_t scenePinataIMapHasPassability(const scenePinataIMapWorkspace_s* imap) {
  return imap->inst != nullptr ? 1u : 0u;
}

// scene_pinata_imap/scene_pinata_imap_cellformat.cpp
obj::objFunc_s* scenePinataIMapCellFormatClassFuncGet();
int32_t scenePinataIMapCellFormat_meInstConstruct(imap::imapCellFormatInst_s* inst);
imap::imapCellFormatInst_s* scenePinataIMapCellFormat_meCopyConstruct(const imap::imapCellFormatInst_s* src);
void scenePinataIMapCellFormat_meCreateInfluences(imap::imapCellFormatInst_s* inst);  // eight blank influences
void scenePinataIMapClassFuncGetInstall();  // native only: the cell format class's getter on the class table

// scene_pinata_trigger.cpp
scenePinataTrigger_s* scenePinataTriggerInit(scenePinataTriggerWorkspace_s* triggers, avatar::avatarInst_s* avatar, float radius);
void scenePinataTriggerFree(scenePinataTrigger_s* trigger);
scenePinataTriggerAvatar_s* scenePinataTriggerRegisterAvatar(scenePinataTriggerWorkspace_s* triggers, avatar::avatarInst_s* avatar, float radius);
void scenePinataTriggerUnregisterAvatar(scenePinataTriggerAvatar_s* activator);
void meAddTriggeredTriggerToLists(scenePinataTriggerAvatar_s* activator, scenePinataTrigger_s* trigger);
void meRemoveTriggeredTriggerFromLists(scenePinataTriggerAvatar_s* activator, scenePinataTrigger_s* trigger);
int32_t scenePinataTriggeredTrigger_Serialise(serialise::serialiseStream_s* stream, scenePinataTriggerLink_s* link);   // a trigger avatar's link
int32_t scenePinataTriggeringAvatar_Serialise(serialise::serialiseStream_s* stream, scenePinataTriggerLink_s* link);   // a trigger's link
void scenePinataTriggerTick(scenePinataTriggerWorkspace_s* triggers);
int32_t scenePinataTrigger_Serialise(serialise::serialiseStream_s* stream, scenePinataTrigger_s* trigger);
int32_t scenePinataTriggerAvatar_Serialise(serialise::serialiseStream_s* stream, scenePinataTriggerAvatar_s* activator);

}  // namespace detip::native::scene
