#pragma once

// imap, native: what the native influence map code calls that has no native version yet. Declared only, with the guest
// symbol each stands for; they get their definitions when their modules go native.
//
// A few are not guest functions but fields the original reads inline from structures that have no native layout yet
// (the scene, the avatar, the garden, thread messages). They are declared as accessors, with the guest address or
// offset the original reads, and are replaced by plain field reads once those structures are native. Declarations
// other pending headers already have (the scene's clock, the time scale, the thread id, the guest CRT's string copy and
// printf) are repeated here word for word, so this module does not pull in theirs.

#include <cstdint>

#include "game/astar/astar_types.h"
#include "game/ds/ds_types.h"
#include "game/imap/imap_types.h"
#include "game/pinataobj/pinataobj.h"
#include "game/scene/scene_fwd.h"
#include "ml/ml_types.h"

namespace detip::native::thread {

struct threadMsg_s;  // a message between game threads: a 16 byte header, then its payload

}  // namespace detip::native::thread

namespace detip::native::app {

// appSceneGetActiveScene() (sub_821C9F78): the active unit's scene (the scene workspace 0x83D26F70, +0xC60 unit, its
// +4), null without one. The scratch policies read it inline. (Also in cam_pending.h.)
appScene_s* appSceneGetActiveScene();

// The scene's +0xC2C: its time, which a refreshed cell's freshness is set to. Read inline. (Also in light_pending.h.)
float appSceneGetLightSecs(const appScene_s* scene);

// The scene's +0xC3C: above 0 while it is paused. Read inline. (Also in cam_pending.h.)
float appSceneGetPauseSecs(const appScene_s* scene);

// The scene's +0xC24: the seconds of its tick. Read inline. (Also in cam_pending.h.)
float appSceneGetTickSecs(const appScene_s* scene);

// The game's time scale (0x83D30254). Read inline. (Also in cam_pending.h.)
float appGetTimeScale();

// The scene's +212: its A* workspace, whose first word is its graph (aStarData_s) and second its node states
// (aStarNodeInst_s, +216). Read inline.
scene::sceneAStar_s* appSceneGetAStar(app::appScene_s* scene);
astar::aStarData_s* appSceneGetAStarData(const appScene_s* scene);
astar::aStarNodeInst_s* appSceneGetAStarNodeInstances(const appScene_s* scene);

// The scene's game (+18944) and that one's garden (+2276), its passability map (+2104) and its list of placed objects
// (+2176, a dsPageList_s held in place). Read inline. With a null scene the original reads guest address 0 + 18944.
garden::gardenMain_s* appSceneGetGarden(const appScene_s* scene);
scene::scenePinataIMap_s* appSceneGetPinataIMap(const appScene_s* scene);
ds::dsPageList_s* appSceneGetPlacedObjects(appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::scene {

struct scenePinataSearchFlags_s;  // what a meFindClose search asks of an avatar (game/scene/scene_pinata_foodsource_types.h)

// sceneAStarListGrabNodesBox(astar, min, max) (sub_8225A500): a new node list of the nodes in the box, or null.
astar::aStarNodeList_s* sceneAStarListGrabNodesBox(sceneAStar_s* aStar, const ml::mlVec* min, const ml::mlVec* max);

// sceneAStarListRegister(list, layer) (sub_8225A748) and sceneAStarListUnregister(list, layer) (sub_8225A798): the
// node list entered into the scene's A* for the time of a trial, and taken out again.
void sceneAStarListRegister(astar::aStarNodeList_s* nodeList, int32_t representation);
void sceneAStarListUnregister(astar::aStarNodeList_s* nodeList, int32_t representation);

// sceneRegionGetBoundingBoxXZ(regions, region, min, max) (sub_8226A5B0).
int32_t sceneRegionGetBoundingBoxXZ(sceneRegions_s* regions, uint32_t region, ml::mlVec* min, ml::mlVec* max);

// scenePinataIMapGetCellPassability(imap, cell, entry, crossing) (sub_825417E8): the four sides' passabilities of the
// cell, from the scene's map.
void scenePinataIMapGetCellPassability(scenePinataIMap_s* imap, uint32_t cell, float* entry, float* crossing);

// The scene map's first word (+0): nonzero when it holds passability. Read inline.
uint32_t scenePinataIMapHasPassability(const scenePinataIMap_s* imap);

}  // namespace detip::native::scene

namespace detip::native::garden {

struct gardenMain_s;  // a garden (game/garden)

// gardenRegionContainsPosition(regions, pos, region) (sub_8226A270): nonzero when pos lies in the region.
int32_t gardenRegionContainsPosition(scene::sceneRegions_s* regions, const ml::mlVec* pos, uint32_t region);

// gardenRegionClipOffset(garden, kind, pos, inset) (sub_824E7DF8): pos pulled inside the garden's region, inset from its
// edge.
int32_t gardenRegionClipOffset(garden::gardenMain_s* garden, uint32_t kind, ml::mlVec* pos, float inset);

}  // namespace detip::native::garden

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (sub_821EBC08).
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

// The avatar's +248: its scene. Read inline.
app::appScene_s* avatarGetScene(const avatarInst_s* avatar);

// The avatar's stats (+2412) and their +312: its perception range. Read inline.
float avatarGetPerceptionRange(const avatarInst_s* avatar);

// meFindClose (sub_82547110) is native: game/scene/scene_pinata_foodsource.h.

}  // namespace detip::native::avatar

namespace detip::native::support {

// supportAStarFillPPSeedFill(fill, position, isIncludedContext, actionContext) (sub_82286D20): the flood fill of the
// workspace's graph from the node at position (as game/support/support_core.h has it).
void supportAStarFillPPSeedFill(supportAStarFillWorkspace_s* fill, const ml::mlVec* position, void* isIncludedContext, void* actionContext);

// supportPinataAStarIsNodeBlockedEx(aStarData, node, from, surfaces, height, checkOccupancy) (sub_82560628; native,
// support_pinata_world.h).
int32_t supportPinataAStarIsNodeBlockedEx(const astar::aStarData_s* aStarData, int32_t node, int32_t from, const astar::aStarSurfaceTable_s* surfaces, float size, uint32_t checkOccupancy);

// supportPinataIMapCellGetUnoccupiedAStarWp(imap, cell, outPos, mode, radius, filter, scene) (sub_8257E420): nonzero
// when the cell has an unoccupied A* spot, written to outPos.
int32_t supportPinataIMapCellGetUnoccupiedAStarWp(const imap::imapInst_s* imap, const imap::imapCoord_s* cell, ml::mlVec* outWp, uint32_t regionId, float radius, const astar::aStarSurfaceTable_s* surfaces, app::appScene_s* scene);

// supportPinataTrappedCalculateIsTrapped(aStarData, surfaceTable, layer, pos, min, max, radius, nodeListPtr)
// (sub_825A6020).
uint32_t supportPinataTrappedCalculateIsTrapped(const astar::aStarData_s* aStarData, const astar::aStarSurfaceTable_s* surfaceTable, uint32_t count, const ml::mlVec* centre, const ml::mlVec* min, const ml::mlVec* max, float radius, Ptr<astar::aStarNodeList_s>* nodeListPtr);

}  // namespace detip::native::support

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340): at most count characters of src into dst of size bytes, terminated;
// the guest CRT's own. (Also in obj_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);

// sprintf_s(buffer, size, format, ...) (sub_82ADE598): the guest CRT's printf into size bytes. (Also in stats_pending.h.)
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);

}  // namespace detip::native::libcmt

namespace detip::native::thread {

// threadMsgCreate(msgId, destination, msgPtr) (sub_8228D690): a new message to the thread, its mailbox left locked.
void threadMsgCreate(uint32_t msgId, uint32_t destination, threadMsg_s** msg);

// threadMsgGetNextMail() (sub_8228D790): the calling thread's next message, or null.
threadMsg_s* threadMsgGetNextMail();

// threadMsgSend(msg), inlined by the original: the destination mailbox's nested lock released and its event set.
void threadMsgSend(threadMsg_s* msg);

// threadMsg_s.msgId (+4) and the payload after the header (+16). Read inline.
uint32_t threadMsgGetId(const threadMsg_s* msg);
void* threadMsgGetPayload(threadMsg_s* msg);

}  // namespace detip::native::thread

namespace detip::native::ml {

// mlThreadId(): the calling thread's slot, 0 to 5 (KeTlsGetValue of the thread id slot, inlined). (Also in
// weather_pending.h.)
uint32_t mlThreadId();

}  // namespace detip::native::ml

