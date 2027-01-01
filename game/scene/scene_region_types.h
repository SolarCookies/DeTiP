#pragma once

// scene, native: the region area's structures (scene_region.cpp, scene_region_box.cpp, scene_pathobject.cpp and
// scene_pinata/scene_pinata_count.cpp, scene_pinata_script2.cpp, scene_pinata_effect.cpp): the scene's regions, its
// path objects, the closest object search of the partition, and the records of the pinata scene script's commands.
//
// The beta PDB names the two workspaces but not the region or the path object; their field names are the ones their
// serialisers save them by (the beta's own field names, which the serialise macros quote). Offsets are the retail ones
// stage 1 uses, checked in 32 bit pointer mode.

#include <cstddef>
#include <cstdint>

#include "game/astar/astar_types.h"
#include "game/ds/ds_types.h"
#include "game/prim/prim_types.h"
#include "game/scene/scene_fwd.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::avatar {

struct avatarInst_s;  // an object in the world (stage 1 game/avatar)

}  // namespace detip::native::avatar

namespace detip::native::scene {

// The shape of a region (sceneRegion_s.type): a circle is a sphere, or a cylinder with kSceneRegionFlagXZOnly.
inline constexpr uint16_t kSceneRegionTypeCircle = 0;
inline constexpr uint16_t kSceneRegionTypeBox = 1;

// sceneRegion_s.flags: the region is tested across only, a circle as an upright cylinder and a box without its height.
// The other bits are what a region search's mask meets.
inline constexpr uint32_t kSceneRegionFlagXZOnly = 0x80;

// sceneRegionCircle_s: a sphere or cylinder region's shape (20 bytes, sceneRegionCircle_Serialise).
struct sceneRegionCircle_s {
  ml::mlVec position;
  float radius;
  float radSqr;  // the radius squared, kept by the region markers
};

// sceneRegionBox_s: a box region's shape (28 bytes, sceneRegionBox_Serialise): its centre, its half sizes and its yaw.
// A box whose radiusY is 0 takes the larger of the other two as its half height where the height is tested.
struct sceneRegionBox_s {
  ml::mlVec position;
  float radiusX;
  float radiusY;
  float radiusZ;
  float yaw;
};

// sceneRegion_s: a region of the scene's regions (64 bytes, a block of sceneRegionWorkspace_s.regionList; made by
// meMakeRegion, saved by sceneRegion_Serialise). regionId is the kind the searches by kind look for (a marker's region
// id); tag, when set, limits the searches that pass an id to it. The extra data are what the region marker gives (its
// camera mode, distance, pivot and alert).
struct sceneRegion_s {
  uint32_t regionId;
  uint32_t flags;
  uint16_t type;          // kSceneRegionType*
  uint16_t parentMarker;  // the unique id of the marker it came from
  Ptr<sceneRegionWorkspace_s> regionWorkspace;
  int32_t extraData1;
  int32_t extraData2;
  int32_t extraData3;
  int32_t extraData4;
  uint32_t tag;  // 0 for none
  union {
    sceneRegionCircle_s circle;  // type kSceneRegionTypeCircle
    sceneRegionBox_s box;        // type kSceneRegionTypeBox
  };
};

// sceneRegionWorkspace_s: the scene's regions (sceneMainWorkspace_s +0xB08, 28 bytes): the region list (blocks of
// sceneRegion_s) and the flags of all its regions together, which a search tests first.
struct sceneRegionWorkspace_s {
  Ptr<app::appScene_s> scene;
  ds::dsList2_s regionList;
  uint32_t allUnitsFlags;
};

// The name the other native modules gave the region workspace.
using sceneRegions_s = sceneRegionWorkspace_s;

// scenePathObjectWorkspace_s: the scene's path objects (sceneMainWorkspace_s +0xAD4, 52 bytes): the page list the
// scenePathObject_s blocks come from.
struct scenePathObjectWorkspace_s {
  Ptr<app::appScene_s> scene;
  ds::dsPageList_s pathObjectList;
};

// The name the avatar and actor modules gave the path object workspace.
using scenePathObjectSystem_s = scenePathObjectWorkspace_s;

// What a path object runs as its nodes are registered on the A* graph and before they are released: (scene, its node
// list, representation).
using scenePathObjectCallback = void (*)(app::appScene_s* scene, astar::aStarNodeList_s* list, uint32_t representation);

// scenePathObject_s.flags: the object raises the cost of the nodes around it (its extra cost zone), and the footprint
// update only takes the old nodes away (set across the first of scenePathObjectSwitchAstarRepresentation's two updates).
inline constexpr uint32_t kScenePathObjectFlagExtraCost = 0x10;
inline constexpr uint32_t kScenePathObjectFlagRemoveOnly = 0x20;

// scenePathObject_s: an object of the scene's path system, what an avatar occupies the A* graph with (164 bytes, a
// block of scenePathObjectWorkspace_s.pathObjectList; made by scenePathObjectInsert). Its first word is its page's in
// use word, cleared when it is freed.
struct scenePathObject_s {
  Ptr<scenePathObjectWorkspace_s> pathObjectWorkspace;  // +0x00
  Ptr<avatar::avatarInst_s> avatar;                     // +0x04
  uint32_t flags;                                       // +0x08 kScenePathObjectFlag*
  uint32_t flightModel;                                 // +0x0C
  uint32_t occupancyModel;                              // +0x10 1 a cylinder, 2 the avatar's volume records
  uint32_t volumeMask;                                  // +0x14 the volume records of the avatar it stands for
  uint32_t representation;                              // +0x18 the A* representation its nodes count in
  uint32_t surfacesAffectedBy;                          // +0x1C
  Ptr<astar::aStarInst_s> aStarInstance;                // +0x20 its path search, or null
  Ptr<astar::aStarNodeList_s> nodeList;                 // +0x24 the nodes it occupies, while registered
  Fn<scenePathObjectCallback> nodeListUpdated;          // +0x28 run once its nodes are registered
  Fn<scenePathObjectCallback> nodeListPreRelease;       // +0x2C run before its nodes are released
  Ptr<astar::aStarNodeList_s> extraCostNodeList;        // +0x30 the nodes of its extra cost zone, or null
  float extraCostRadius;                                // +0x34 how far the zone reaches past its cylinder
  prim::PrimCylinder_s cylinder;                        // +0x38 the shape it was given
  prim::PrimCylinder_s previousCylinder;                // +0x58 the shape of the last tick
  float pathingRadius;                                  // +0x78
  ds::dsList2_s avoidList;                              // +0x7C scenePathObjectAvoidUnit_s blocks
  ds::dsList2_s extraCostIgnoreList;                    // +0x90 Ptr<avatar::avatarInst_s> blocks, the avatars it overlaps
};

// scenePathObjectAvoidUnit_s: one path object another avoids (12 bytes, scenePathObjectAvoidUnit_Serialise): the nodes
// around it, within its cylinder's radius plus distance, cost more while the hot spot is set.
struct scenePathObjectAvoidUnit_s {
  Ptr<scenePathObject_s> pathObject;
  Ptr<astar::aStarNodeList_s> hotSpotNodeList;  // null while not set
  float distance;
};

// The filter of scenePartitionFindClosest: nonzero keeps the partition entry.
using scenePartitionClosestFilterFunc = int32_t (*)(scenePartitionInst_s* inst, void* filterData);

// The bytes of an asset id as the pinata scene code copies one. (The pinata scene script's commands, the level script
// ops 0xB8 to 0xC3, are the script module's records: game/script/script_types.h.)
inline constexpr uint32_t kSceneScriptAidSize = 8;

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(sceneRegionCircle_s) == 20 && sizeof(sceneRegionBox_s) == 28 && sizeof(sceneRegion_s) == 64);
static_assert(offsetof(sceneRegion_s, regionWorkspace) == 12 && offsetof(sceneRegion_s, tag) == 32 && offsetof(sceneRegion_s, circle) == 36 && offsetof(sceneRegion_s, box) == 36);
static_assert(sizeof(sceneRegionWorkspace_s) == 28 && sizeof(scenePathObjectWorkspace_s) == 52);
static_assert(sizeof(scenePathObject_s) == 164 && offsetof(scenePathObject_s, aStarInstance) == 32 && offsetof(scenePathObject_s, extraCostNodeList) == 48);
static_assert(offsetof(scenePathObject_s, cylinder) == 56 && offsetof(scenePathObject_s, pathingRadius) == 120 && offsetof(scenePathObject_s, avoidList) == 124);
static_assert(offsetof(scenePathObject_s, extraCostIgnoreList) == 144 && sizeof(scenePathObjectAvoidUnit_s) == 12);
#endif

}  // namespace detip::native::scene
