#pragma once

// scene, native: the pinata target and fence area's structures (scene_pinata_target.cpp, scene_pinata_target/,
// scene_pinata_fence/): the targets the pinata game's actors head for, the groups that hold them, and the garden's
// fences (its gates, the panel grid and the post grid). The beta PDB has none of these; the names come from the
// serialisers' strings where they have them and are proposed otherwise.

#include <cstddef>
#include <cstdint>

#include "game/ds/ds_types.h"
#include "game/scene/scene_fwd.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::db {

struct dbLocatorUnit_s;  // a locator of a model (game/db)

}  // namespace detip::native::db

namespace detip::native::scene {

// sceneTargetWorkspace_s: the scene's timer list (sceneMainWorkspace_s +0xBF8, 8 bytes). The beta calls a timer a
// target: each sceneTimer_s links its sceneListNode into this sentinel (scene_control_types.h), which is why
// marker_pending.h's appSceneGetTimers reads +0xBF8.
struct sceneTargetWorkspace_s {
  ds::dsLinkedListNode_s listSentinel;
};

// The target groups and targets of the pinata game (sceneMainPinataWorkspace_s +0x7D4, 100 bytes): two page lists
// and the scene's handles (sceneMainPinataConstruct builds it). Every target and group is held through a counted
// handle from handleWorkspace.
struct scenePinataTargetWorkspace_s {
  ds::dsPageList_s groupList;                    // +0x00 scenePinataTargetGroupUnit_s blocks
  ds::dsPageList_s targetList;                   // +0x30 scenePinataTargetUnion_s blocks
  Ptr<ds::dsHandleWorkspace_s> handleWorkspace;  // +0x60 the scene's (sceneMainWorkspace_s.handleWorkspace)
};

struct scenePinataTargetGroupUnit_s;

// A target's internal type (scenePinataTarget_s.typeInternal): what it stands on.
inline constexpr int32_t kScenePinataTargetLandCircle = 0;  // a circle a flyer lands in
inline constexpr int32_t kScenePinataTargetPathNode = 1;    // a node of an avatar's vertex path
inline constexpr int32_t kScenePinataTargetPerch = 2;       // a perch of an avatar's vertex path

// scenePinataTarget_s: what every target has (36 bytes, scenePinataTarget_Serialise).
struct scenePinataTarget_s {
  Ptr<avatar::avatarInst_s> owner;            // +0x00 its group's avatar
  Ptr<scenePinataTargetGroupUnit_s> group;    // +0x04
  ml::mlVec pos;                              // +0x08
  int32_t type;                               // +0x14 the support module's target type bits
  int32_t typeInternal;                       // +0x18 kScenePinataTarget*
  int32_t size;                               // +0x1C the sizes it takes: a land circle's mode, a path's or perch's flags
  int32_t positionType;                       // +0x20 a path's direction; 2 puts a near type on a free spot by its node
};

// A perch target's own fields.
struct scenePinataTargetPerch_s {
  Ptr<const db::dbLocatorUnit_s> locator;  // the perch's locator on its avatar's model
  int32_t perchIndex;                      // in its avatar's perch list
};

// scenePinataTargetUnion_s: a target with what its internal type adds (44 bytes, the target page list's block;
// scenePinataTargetUnion_Serialise).
struct scenePinataTargetUnion_s {
  scenePinataTarget_s target;  // +0x00
  union {
    float radius;                    // +0x24 a land circle's
    int32_t nodeIndex;               // +0x24 a path node's, in its avatar's vertex path data
    scenePinataTargetPerch_s perch;  // +0x24 a perch's
  };
};

// A group's bounding sphere (saved as a sub structure).
struct scenePinataTargetGroupSphere_s {
  ml::mlVec pos;
  float radius;
};

// scenePinataTargetGroupUnit_s (name proposed; other modules call the whole workspace scenePinataTargetGroup_s): a
// group of targets (52 bytes, the group page list's block; scenePinataTargetGroupSerialiseX).
struct scenePinataTargetGroupUnit_s {
  Ptr<avatar::avatarInst_s> owner;                // +0x00
  int32_t groupType;                              // +0x04 1 keeps its targets on their path's own nodes
  int32_t isEnabled;                              // +0x08 its targets are disabled while clear
  ds::dsList2_s targetList;                       // +0x0C Ptr<ds::dsHandleUnit_s> blocks, a handle per target
  uint8_t disableMask;                            // +0x20
  uint8_t unknown_21[3];                          // +0x21
  scenePinataTargetGroupSphere_s boundingSphere;  // +0x24
};

// scenePinataFenceGatesUnit_s: a gate of the garden's fence (12 bytes).
struct scenePinataFenceGatesUnit_s {
  ds::dsLinkedListNode_s node;       // +0x00 in the gates workspace's list
  Ptr<avatar::avatarInst_s> avatar;  // +0x08 the gate
};

// scenePinataFenceGatesWorkspace_s: the garden's gates (16 bytes, made by the garden's fence construct at the fence's
// +12): the garden's size and half width, and the gate list's sentinel.
struct scenePinataFenceGatesWorkspace_s {
  int32_t sizeOfGarden;                       // +0x00
  float gardenHalfWidth;                      // +0x04
  ds::dsLinkedListNode_s gateListSentinel;    // +0x08 scenePinataFenceGatesUnit_s nodes after it
};

// scenePinataFencePanels_s: the fence panels of a garden (36 bytes, at the fence's +4): a byte of panel bits per grid
// cell in two layers of rows (panels along x, then along z), the grid 32 units larger than the garden in 16 unit cells.
struct scenePinataFencePanels_s {
  Ptr<app::appScene_s> owner;        // +0x00 the garden's scene
  Ptr<garden::gardenMain_s> garden;  // +0x04
  int32_t size;                      // +0x08 the garden's size
  int32_t spanX;                     // +0x0C the size the grid covers along x
  int32_t spanZ;                     // +0x10 along z
  int32_t rowSize;                   // +0x14 cells a row
  int32_t rows;                      // +0x18 rows a layer
  int32_t updates;                   // +0x1C set while the node radii are to be worked out again
  Ptr<uint8_t> grid;                 // +0x20 rows * 2 * rowSize bytes, null for a garden without a size
};

// The panel bit that does not block (a gate's opening); the others change the A* nodes around them.
inline constexpr uint32_t kScenePinataFencePanelOpening = 4;

// scenePinataFencePosts_s: the fence posts of a garden (12 bytes, at the fence's +8): the avatar of the post standing
// at each cell corner, (size / 16 + 1) corners a row.
struct scenePinataFencePosts_s {
  int32_t size;                                // +0x00 the garden's size
  float halfSpan;                              // +0x04 the garden's half size
  Ptr<Ptr<avatar::avatarInst_s>> grid;         // +0x08 null for a garden without a size
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(sceneTargetWorkspace_s) == 8 && sizeof(scenePinataTargetWorkspace_s) == 100);
static_assert(sizeof(scenePinataTarget_s) == 36 && sizeof(scenePinataTargetUnion_s) == 44 && sizeof(scenePinataTargetGroupUnit_s) == 52);
static_assert(offsetof(scenePinataTargetUnion_s, radius) == 0x24 && offsetof(scenePinataTargetUnion_s, perch) == 0x24 && offsetof(scenePinataTargetGroupUnit_s, boundingSphere) == 0x24);
static_assert(sizeof(scenePinataFenceGatesUnit_s) == 12 && sizeof(scenePinataFenceGatesWorkspace_s) == 16);
static_assert(sizeof(scenePinataFencePanels_s) == 36 && sizeof(scenePinataFencePosts_s) == 12);
#endif

}  // namespace detip::native::scene
