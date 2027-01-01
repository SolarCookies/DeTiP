#pragma once

// scene, native: the pinata path finding area's structures (scene_pinata_astar.cpp, scene_pinata_astar/,
// scene_pinata_imap.cpp, scene_pinata_imap/, scene_pinata_trigger.cpp): the proximity workspace over the pinata game's
// A* graph and its weight tables, the passability map, and the garden's triggers with the messages they send. Names
// follow stage 1 (the beta PDB has none of these).

#include <cstddef>
#include <cstdint>

#include "game/astar/astar_types.h"
#include "game/ds/ds_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_astar_types.h"
#include "game/scene/scene_fwd.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::imap {

struct imapInst_s;  // an influence map (game/imap)

}  // namespace detip::native::imap

namespace detip::native::astar {

struct aStarInst_s;  // an A* search (game/astar)

}  // namespace detip::native::astar

namespace detip::native::scene {

// scenePinataAStarPPWorkspace_s: the proximity maps over the pinata game's A* graph (sceneMainPinataWorkspace_s +0x840,
// 60 bytes): each solid node adds weights to the proximity counts of the nodes around it, and the nodes whose counts
// changed wait on the dirty list for the flush into the graph's free space radii. The first 28 bytes are the header
// scenePinataAStarPPWorkspace_Serialise saves as "__pinataAStar".
struct scenePinataAStarPPWorkspace_s {
  Ptr<app::appScene_s> scene;                // +0x00
  Ptr<sceneAStarWorkspace_s> sceneAStar;     // +0x04 the scene's A* workspace, whose data is the graph
  int32_t numberOfNodes;                     // +0x08 the graph's nodes, both layers
  Ptr<ds::dsBitArray_s> dirtyBits;           // +0x0C a bit per node, set while it is on the dirty list
  Ptr<ds::dsList_s> dirtyList;               // +0x10 int32_t node indices, room for 512 at first
  uint8_t unknown_14[4];                     // +0x14
  Ptr<astar::aStarNodeList_s> nodeList;      // +0x18 an empty node list of the graph, made by the init
  int32_t numNodesBaseX;                     // +0x1C
  int32_t numNodesBaseZ;                     // +0x20
  int32_t numNodesOverlayX;                  // +0x24
  int32_t numNodesOverlayZ;                  // +0x28
  Ptr<void> proximityTables[4];              // +0x2C weight tables (uint32_t): the standard, A, edge and B tables
};

// The slots of scenePinataAStarPPWorkspace_s.proximityTables.
inline constexpr int kPinataAStarTableStandard = 0;
inline constexpr int kPinataAStarTableA = 1;
inline constexpr int kPinataAStarTableEdge = 2;
inline constexpr int kPinataAStarTableB = 3;

// The proximity levels a node's free space radius is looked up by (1 to 10; 0 is no proximity).
inline constexpr int kPinataAStarProximityLevels = 11;

// scenePinataAStarPPTables_s (name proposed): the proximity weight tables, each a block of cells read row by row, and
// the free space radius of each proximity level: the guest's constant data at 0x820DA134 (1204 bytes) in its order.
// The workspace points at four of them, so natively the block is an arena object made once
// (scenePinataAStarPPGetTables).
struct scenePinataAStarPPTables_s {
  uint32_t edge[3 * 3];                // 0x820DA134 a layer change near the grid's edge
  uint32_t standard[7 * 7];            // 0x820DA158 around a node
  uint32_t layerChange256[3 * 3];      // 0x820DA21C
  uint32_t a[3 * 7];                   // 0x820DA240
  uint32_t layerChange512[3 * 3];      // 0x820DA294
  uint32_t step4[3 * 7];               // 0x820DA2B8
  uint32_t layerChange1024[3 * 3];     // 0x820DA30C
  uint32_t step3[3 * 7];               // 0x820DA330
  uint32_t layerChange2048[3 * 3];     // 0x820DA384
  uint32_t step2[7 * 3];               // 0x820DA3A8
  uint32_t b[3 * 5];                   // 0x820DA3FC
  uint32_t step1[7 * 3];               // 0x820DA438
  uint32_t neighbour4[3 * 5];          // 0x820DA48C
  uint32_t neighbour8[3 * 5];          // 0x820DA4C8
  uint32_t neighbour2[5 * 3];          // 0x820DA504
  uint32_t neighbour1[5 * 3];          // 0x820DA540
  uint32_t safetyBase[3];              // 0x820DA57C the base grid's border rings, outermost first
  uint32_t safetyOverlay[2];           // 0x820DA588 the overlay grid's
  float radiusBase[kPinataAStarProximityLevels];     // 0x820DA590 by proximity level, for base nodes
  float radiusOverlay[kPinataAStarProximityLevels];  // 0x820DA5BC for overlay nodes
};

// scenePinataIMapWorkspace_s: the pinata game's passability map (pointed at from sceneMainPinataWorkspace_s +0x838, 16
// bytes, made by sceneMainPinataMakeAfterBackground): its map, whose cells keep eight passability values, the cells
// logged for a reset, the search the passabilities are worked out with, and the scene.
struct scenePinataIMapWorkspace_s {
  Ptr<imap::imapInst_s> inst;       // +0x00 null until the map is made
  Ptr<ds::dsList_s> dirtyList;      // +0x04 imapCoord_s blocks: the cells reset at the next tick
  Ptr<astar::aStarInst_s> search;   // +0x08
  Ptr<app::appScene_s> scene;       // +0x0C
};

// The passability values a map cell keeps: two halves of four (influences 0 to 3 and 4 to 7).
inline constexpr uint32_t kPinataIMapPassabilityValues = 4;

// scenePinataTriggerWorkspace_s (name proposed): a garden's triggers (gardenMain_s +19200, 20 bytes, made by
// gardenMainPostBackgroundConstruct): the triggers and the trigger avatars that can set them off, each in its list.
struct scenePinataTriggerWorkspace_s {
  Ptr<garden::gardenMain_s> garden;      // +0x00
  ds::dsLinkedListNode_s triggerList;    // +0x04 scenePinataTrigger_s, through their node
  ds::dsLinkedListNode_s avatarList;     // +0x0C scenePinataTriggerAvatar_s, through their node
};

// scenePinataTrigger_s (name proposed): a sphere around an avatar (48 bytes, scenePinataTriggerInit). Its touching
// list links to the trigger avatars inside it ("activatorList" in a save).
struct scenePinataTrigger_s {
  ds::dsLinkedListNode_s node;           // +0x00 in the workspace's triggerList
  ds::dsLinkedListNode_s touching;       // +0x08 the sentinel of its scenePinataTriggerLink_s list
  int32_t touchCount;                    // +0x10
  Ptr<avatar::avatarInst_s> avatar;      // +0x14 the avatar it belongs to
  ml::mlVec position;                    // +0x18 its centre, the avatar's position when made
  float radius;                          // +0x24
  int32_t enabled;                       // +0x28
  int32_t activated;                     // +0x2C set by each tick while something touches it
};

// scenePinataTriggerAvatar_s (name proposed): an avatar that can set triggers off (32 bytes,
// scenePinataTriggerRegisterAvatar). Its touching list links to the triggers it is inside ("activatedList" in a save).
struct scenePinataTriggerAvatar_s {
  ds::dsLinkedListNode_s node;           // +0x00 in the workspace's avatarList
  ds::dsLinkedListNode_s touching;       // +0x08 the sentinel of its scenePinataTriggerLink_s list
  int32_t touchCount;                    // +0x10
  Ptr<avatar::avatarInst_s> avatar;      // +0x14
  float radius;                          // +0x18
  int32_t enabled;                       // +0x1C
};

// scenePinataTriggerLink_s (name proposed): one touch, as seen from one side (12 bytes): the other side's trigger or
// trigger avatar.
struct scenePinataTriggerLink_s {
  ds::dsLinkedListNode_s node;  // +0x00 in its owner's touching list
  Ptr<void> target;             // +0x08 a scenePinataTrigger_s or a scenePinataTriggerAvatar_s
};

// The messages (objMsg_e) the triggers send: a trigger avatar entered a trigger (sent through
// supportPinataMsg_Send_SceneTriggerActivated) and left it. Both go to the trigger's avatar and to the trigger avatar's.
inline constexpr uint32_t kMsgPinataSceneTriggerActivated = 323;
inline constexpr uint32_t kMsgPinataSceneTriggerDeactivated = 324;

struct scenePinataMsgTrigger_s {
  obj::objMsg_s msg;
  Ptr<scenePinataTrigger_s> trigger;             // +0x04
  Ptr<avatar::avatarInst_s> triggerAvatar;       // +0x08 the trigger's avatar
  Ptr<avatar::avatarInst_s> activatorAvatar;     // +0x0C the trigger avatar's avatar
};

static_assert(sizeof(scenePinataAStarPPTables_s) == 1204);
#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(scenePinataAStarPPWorkspace_s) == 60 && sizeof(scenePinataIMapWorkspace_s) == 16 && sizeof(scenePinataTriggerWorkspace_s) == 20);
static_assert(sizeof(scenePinataTrigger_s) == 48 && sizeof(scenePinataTriggerAvatar_s) == 32 && sizeof(scenePinataTriggerLink_s) == 12 && sizeof(scenePinataMsgTrigger_s) == 16);
static_assert(offsetof(scenePinataAStarPPWorkspace_s, nodeList) == 0x18 && offsetof(scenePinataAStarPPWorkspace_s, numNodesBaseX) == 0x1C && offsetof(scenePinataAStarPPWorkspace_s, proximityTables) == 0x2C);
static_assert(offsetof(scenePinataTrigger_s, position) == 0x18 && offsetof(scenePinataTrigger_s, activated) == 0x2C && offsetof(scenePinataTriggerAvatar_s, enabled) == 0x1C);
#endif

}  // namespace detip::native::scene
