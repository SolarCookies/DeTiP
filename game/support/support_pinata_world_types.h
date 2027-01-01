#pragma once

// support pinata world, native: the structures of the support files that work on the garden's ground and growth (stage
// 1 game/support/support_pinata: the A* support and its occupancy, reach and trace, the trapped fill, the targets, the
// helpers and Dastardos's path, and the bif support, its journal and its message relay), on host types. Same names and
// field order as the guest's, a guest pointer a Ptr; the guest sizes are checked in 32 bit pointer mode.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/stats/stats_types.h"
#include "ml/ml_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::astar {

struct aStarData_s;
struct aStarNodeList_s;
struct aStarSurfaceTable_s;

}  // namespace detip::native::astar

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataDastardosWorkspace_s;  // the garden's Dastardos workspace (game/entity)

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::support {

// supportPinataAStarFillIsNodeClear's context (12 bytes): the graph, the surface table its solidity is read from and
// the size of the avatar the node must hold (0 for any).
struct supportPinataAStarFillContext_s {
  Ptr<const astar::aStarData_s> data;
  Ptr<const astar::aStarSurfaceTable_s> surfaces;
  float size;
};

// One block of an animal mind's path ignore list (entityMindPinataAnimalPathIgnore_s.list, 8 bytes on the guest): the
// avatar ignored and why (meAddAllGatesToActorIgnoreList writes 0).
struct supportPinataPathIgnoreUnit_s {
  Ptr<avatar::avatarInst_s> avatar;
  uint32_t reason;
};

// supportPinataTrappedFill_s: the flood fill's state (132 bytes, in its caller's frame). The node it visits, where it
// came from and its depth make a queue entry; the queue is read at `read` and written at `write`.
struct supportPinataTrappedFillQueueEntry_s {
  int32_t node;
  int32_t parent;  // -1 for the first node
  uint32_t depth;
};

inline constexpr uint32_t kTrappedFillNeighbours = 12;

struct supportPinataTrappedFill_s {
  Ptr<const astar::aStarData_s> data;          // +0x00
  ml::mlVec min;                               // +0x04 the box the fill keeps to (x and z are tested)
  ml::mlVec max;                               // +0x10
  uint32_t maxDepth;                           // +0x1C -1 for no limit
  float radius;                                // +0x20
  uint32_t clearQueued;                        // +0x24 the visited marks cleared as the queue is dropped, else all at the end
  uint8_t unknown_28[24];                      // +0x28
  Ptr<supportPinataTrappedFillQueueEntry_s> queue;  // +0x40 the queue's buffer
  Ptr<supportPinataTrappedFillQueueEntry_s> read;   // +0x44
  Ptr<supportPinataTrappedFillQueueEntry_s> write;  // +0x48
  uint32_t queueSize;                          // +0x4C bytes
  int32_t neighbours[kTrappedFillNeighbours];  // +0x50 the successors of the node being visited
  uint32_t neighbourCount;                     // +0x80
};

// What the fill tests a node with: the graph, its surface table and the height a node must reach to block the fill (0
// for none).
struct supportPinataTrappedFillParams_s {
  Ptr<const astar::aStarData_s> data;
  Ptr<const astar::aStarSurfaceTable_s> surfaces;
  float blockHeight;
};

// What the fill counts: the nodes reached, the most to count, the list they are put on (when there is one) and the
// graph.
struct supportPinataTrappedFillResult_s {
  uint32_t count;
  uint32_t limit;
  Ptr<Ptr<astar::aStarNodeList_s>> list;
  Ptr<const astar::aStarData_s> data;
};

// The modes of Dastardos's path (entitySceneControlPinataDastardosInstRuntime_s.pathMode).
inline constexpr uint32_t kDastardosPathModeIdle = 0;
inline constexpr uint32_t kDastardosPathModePlan = 1;
inline constexpr uint32_t kDastardosPathModeFirstWalk = 2;
inline constexpr uint32_t kDastardosPathModeMiddleWalk = 3;
inline constexpr uint32_t kDastardosPathModeLastWalk = 4;
inline constexpr uint32_t kDastardosPathModeReplan = 6;

// One part anim of a journal plant (a block of the journal's lists, 24 bytes): the anim's asset id, the mixer stream it
// plays on, the growth stage it belongs to and whether it plays on its own.
struct supportPinataBifJournalPartAnim_s {
  uint8_t aid[8];   // assetId_s
  uint32_t stream;  // +0x08
  int32_t stage;    // +0x0C
  int32_t alone;    // +0x10
  uint32_t unknown_14;
};

// supportPinataBifJournalData_s: a plant the journal shows (36 bytes): its catalyst and default part anims (each a
// dsList2_s of supportPinataBifJournalPartAnim_s), its bif kind (1 to 5), the stage playing, the stage count, the
// animating state (2 growing, 3 cycling), the catalyst shown, the anims' speed and the time to the next start.
struct supportPinataBifJournalData_s {
  Ptr<ds::dsList2_s> catalysts;  // +0x00 the bif module's vegetable boost list
  Ptr<ds::dsList2_s> defaults;   // +0x04
  int32_t kind;                  // +0x08
  int32_t stage;                 // +0x0C
  int32_t stages;                // +0x10
  int32_t state;                 // +0x14
  uint32_t catalyst;             // +0x18
  float speed;                   // +0x1C
  float timer;                   // +0x20
};

// supportPinataBifMsgRelayGrowthStage_s: the message relay of a growth stage (16 bytes): the stage's members (each a
// bif part linked at its groupLink), whether the catching up message went out and the stage.
struct supportPinataBifMsgRelayGrowthStage_s {
  ds::dsLinkedListNode_s members;  // +0x00 its nextPtr is the first member's groupLink
  uint32_t hasReceivedFinishedMsg;  // +0x08
  int32_t finishedGrowing;          // +0x0C
};

// supportPinataBifStats_s: a plant's or tree's stats as the bif support files read them, the bif common record both
// kinds' records start with (statsAvatarBifCommon_s, game/stats/stats_types.h): the spec's growth stage count, the
// catalyst items asset (miscAid), the journal's anim speed (journalAnimCycleDurScale), and the camera distance bands
// and the blend threshold of each band past them (animBlending). A plant's flags are its own record's plantMask.
using supportPinataBifStats_s = stats::statsAvatarBifCommon_s;

// statsAvatarBifPlant_s.plantMask: what the journal shows a plant as.
inline constexpr uint32_t kBifStatsPlantFlowers = 0x1;
inline constexpr uint32_t kBifStatsPlantWaterFlower = 0x2;
inline constexpr uint32_t kBifStatsPlantWeed = 0x4;
inline constexpr uint32_t kBifStatsPlantVegetable = 0x8;


#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(supportPinataAStarFillContext_s) == 12 && sizeof(supportPinataPathIgnoreUnit_s) == 8);
static_assert(sizeof(supportPinataTrappedFill_s) == 132 && offsetof(supportPinataTrappedFill_s, queue) == 64 && offsetof(supportPinataTrappedFill_s, neighbours) == 80);
static_assert(sizeof(supportPinataTrappedFillParams_s) == 12 && sizeof(supportPinataTrappedFillResult_s) == 16);
static_assert(sizeof(supportPinataBifJournalData_s) == 36 && sizeof(supportPinataBifMsgRelayGrowthStage_s) == 16);
#endif
static_assert(sizeof(supportPinataTrappedFillQueueEntry_s) == 12 && sizeof(supportPinataBifJournalPartAnim_s) == 24);

}  // namespace detip::native::support
